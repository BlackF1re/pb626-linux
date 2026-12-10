#!/usr/bin/env python3
"""PB626 opt-in RAM undervolt lab; boot via FEL, sweep via serial.
The host journal is durable. A transport timeout never silently becomes
a failed voltage or triggers another SPL. No eMMC writes."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import time

GRID = {408:1000,432:1000,480:1100,528:1100,576:1100,600:1200,
        624:1200,648:1300,672:1300,696:1300,720:1300,744:1300,768:1300,
        816:1300,864:1300,912:1350,960:1400,1008:1400}
FLOOR, STEP, MARGIN, ROUNDS = 1000, 25, 25, 12
OLD = [(1008000,1400000),(912000,1350000),(864000,1300000),
       (624000,1200000),(576000,1200000),(432000,1200000)]
NEW = [(f*1000,v*1000) for f,v in reversed(list(GRID.items()))]

def require(ok, msg):
    if not ok:
        raise RuntimeError(msg)

def checked(kit, name):
    sums = {line.split(maxsplit=1)[1].lstrip("*"):line.split()[0]
            for line in (kit/"SHA256SUMS").read_text().splitlines() if line.strip()}
    data = (kit/name).read_bytes()
    require(hashlib.sha256(data).hexdigest() == sums.get(name), "Hash mismatch: "+name)
    return data

def module(kit, name):
    checked(kit, name)
    spec = importlib.util.spec_from_file_location("lab_"+name.replace("-","_"), kit/name)
    obj = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(obj)
    return obj

def revision(kit):
    rev = checked(kit,"native/BUILD-COMMIT").decode().strip()
    require(re.fullmatch("[0-9a-f]{40}",rev) and
            checked(kit,"recovery/BUILD-COMMIT").decode().strip()==rev,
            "Mismatched kit revisions")
    return rev

def pairs(table):
    return b"".join(struct.pack(">II",f,v) for f,v in table)

def props(b):
    magic,total,off,strings,reserve,ver,compat,cpu,slen,size=struct.unpack_from(">10I",b)
    require(magic==0xd00dfeed and ver>=17 and
            40<=reserve<off<=off+size<=strings<=strings+slen<=total<=len(b),
            "Unsupported FDT")
    pos,end,stack,out=off,off+size,[],{}
    while pos+4<=end:
        token=struct.unpack_from(">I",b,pos)[0]; pos+=4
        if token==1:
            stop=b.index(b"\0",pos,end); stack.append(b[pos:stop].decode("ascii"))
            pos=(stop+4)&~3
        elif token==2:
            stack.pop()
        elif token==3:
            n,no=struct.unpack_from(">II",b,pos);pos+=8
            require(pos+n<=end and no<slen,"Invalid FDT property")
            stop=b.index(b"\0",strings+no,strings+slen)
            key=("/".join(stack) or "/",b[strings+no:stop].decode("ascii"))
            require(key not in out,"Duplicate property")
            out[key]=(pos,n,b[pos:pos+n]);pos=(pos+n+3)&~3
        elif token==4:
            continue
        elif token==9:
            require(not stack,"Unbalanced FDT")
            return out
        else:
            raise RuntimeError("Invalid FDT token")
    raise RuntimeError("Missing FDT end")

def replace(b,key,value):
    old=props(b);p,n,_=old[key];end=(p+n+3)&~3
    padded=value+b"\0"*(-len(value)%4);delta=len(padded)-(end-p)
    data=bytearray(b[:p]+padded+b[end:]);struct.pack_into(">I",data,p-8,len(value))
    for h in (4,12,36):
        struct.pack_into(">I",data,h,struct.unpack_from(">I",b,h)[0]+delta)
    require({k:v[2] for k,v in props(data).items()}==
            {k:value if k==key else v[2] for k,v in old.items()},"Unexpected DT change")
    return bytes(data)

def boot(kit, profile):
    rev=revision(kit)
    m=module(kit,"windows-fel.py")
    key=("/cpus/cpu@0","operating-points")
    native=checked(kit,"native/pb626-elan-emmc-native.dtb")
    require(props(native)[key][2]==pairs(NEW),"Unexpected native OPP table")
    name="pb626-elan-emmc-windows-rndis.dtb" if profile=="rndis" else "pb626-elan-emmc-backup.dtb"
    tree=checked(kit,"recovery/"+name)
    kernel=checked(kit,"recovery/pb626-megi-zImage")
    ramfs=checked(kit,"recovery/pb626-megi-initramfs.cpio.gz")
    entry=checked(kit,"host/direct-entry.bin")
    checked(kit,"host/sunxi-fel.exe")
    m.validate_dtb(tree,profile,len(ramfs))
    gate=("/chosen","pb626,emmc-backup")
    require(props(tree)[key][2]==pairs(OLD) and props(tree)[gate][2]==b"",
            "Unexpected recovery DTB")
    tree=replace(replace(tree,key,pairs(NEW)),gate,b"uv-lab-v1\0")
    m.validate_dtb(tree,profile,len(ramfs))
    require(len(entry)==52 and hashlib.sha256(entry).hexdigest()==m.ENTRY_SHA,
            "Invalid FEL entry")
    require(kernel[0x24:0x28]==bytes.fromhex("18286f01") and
            0<len(kernel)<0x1200000 and 0<len(tree)<0x1e00000 and
            0<len(ramfs)<0xb000000,"Invalid RAM extents")
    print("UV lab /",rev,"/ RAM only. COLD FEL required.")
    require(input("Type FEL: ").strip()=="FEL","Cancelled")
    fel=kit/"host/sunxi-fel.exe";spl=m.prepare(kit)
    with tempfile.TemporaryDirectory(prefix="pb626-uv-") as d:
        t=Path(d);(t/"spl.bin").write_bytes(spl.read_bytes())
        print(m.probe(fel,t),flush=True)
        env=os.environ.copy();env["PB626_FEL_KEEP_MMU_OFF"]="1"
        m.invoke(fel,["-v","version","spl","spl.bin","version"],t,timeout=40,env=env)
        for data,base,label in [(kernel,0x42000000,"Kernel"),(tree,0x43200000,"UV lab DTB"),
                                (ramfs,0x45000000,"Initramfs"),(entry,0x41000000,"Entry")]:
            m.upload(fel,t,data,base,label)
        try:
            r=m.invoke(fel,["-v","version","execute","0x41000000"],t,timeout=25,check=False)
            print("Execute returned",r.returncode)
        except subprocess.TimeoutExpired:
            print("Execute timeout. Never retry SPL in this power cycle.")
    print("Check recovery COM and heartbeat before sweep.")

def save(path,state):
    temp=path.with_name(path.name+".tmp")
    with temp.open("w",encoding="utf-8") as f:
        json.dump(state,f,indent=2)
        f.write("\n");f.flush();os.fsync(f.fileno())
    os.replace(temp,path)

def acceptable(t,base):
    return t is not None and t<=base+max(0.02,base*0.01)

def sweep(kit, args):
    rev=revision(kit);path=args.state.resolve()
    s=json.loads(path.read_text()) if path.exists() else {
        "rev":rev,"grid":GRID,"rounds":ROUNDS,"rows":{},"events":[],"pending":None}
    require(s["rev"]==rev and s["rounds"]==ROUNDS,"State belongs to a different build/test")
    if s["pending"]:
        pending=s["pending"]
        require(args.mark_failed or args.retry_pending,
                "Pending trial: "+str(pending)+"; cold boot lab, then explicitly choose --mark-failed (confirmed hang) or --retry-pending (transport)")
        if args.mark_failed:
            require(pending["phase"]=="scan","Cannot classify a nominal/final failure as an undervolt threshold")
            row=s["rows"][str(pending["f"])]
            row["fail"]={"mv":pending["mv"],"reason":"confirmed hang"}
            s["events"].append({"event":"confirmed_hang",**pending})
        else:
            s["events"].append({"event":"explicit_retry",**pending})
        s["pending"]=None;save(path,s)
    else:
        require(not(args.mark_failed or args.retry_pending),"No pending trial")
    m=module(kit,"serial-recovery.py")
    try:
        r=m.Recovery(args.port)
    except ImportError:
        raise RuntimeError("Install pyserial in the Python used for sweep (py -m pip install pyserial).")
    def call(f,v,phase,power):
        pending={"f":f,"mv":v,"phase":phase,"at":time.time()}
        s["pending"]=pending;save(path,s)
        print(f"{phase}: {f} MHz / {v} mV",flush=True)
        rows=r.run(f"/usr/libexec/pb626-uv-trial.sh trial {f*1000} {v*1000} {GRID[f]*1000} {ROUNDS} {int(power)}",timeout=55)
        result=[re.fullmatch(r"UV_RESULT (\d+) (\d+) (PASS|HASH_FAIL) (NA|[0-9.]+)",x) for x in rows]
        result=[x for x in result if x]
        require(len(result)==1,"Missing or ambiguous trial result; pending retained")
        rf,rv,status,t=result[0].groups()
        require(int(rf)==f*1000 and int(rv)==v*1000,"Mismatched trial result")
        elapsed=float(t) if t!="NA" else None
        require(status!="PASS" or (elapsed is not None and elapsed>0),"Bad timing")
        data={"event":"trial",**pending,"status":status,"seconds":elapsed,
              "power":[x for x in rows if x.startswith("UV_POWER ")]}
        s["events"].append(data);s["pending"]=None;save(path,s)
        print(status,elapsed,data["power"],flush=True)
        return data
    try:
        rows=r.run("/usr/libexec/pb626-uv-trial.sh prepare",timeout=40)
        expected="UV_READY "+" ".join(str(f*1000) for f in GRID)
        require(expected in rows,"Unexpected OPP list or not UV lab recovery")
        for f,nom in GRID.items():
            row=s["rows"].setdefault(str(f),{"nominal":nom})
            if "recommended" in row:
                continue
            if "baseline" not in row:
                a=call(f,nom,"baseline",True)
                require(a["status"]=="PASS","Nominal baseline failed")
                row["baseline"]=a["seconds"];row["last_pass"]=nom
                row["baseline_power"]=a["power"];save(path,s)
            while "fail" not in row and row["last_pass"]>FLOOR:
                v=row["last_pass"]-STEP
                a=call(f,v,"scan",False)
                if a["status"]=="PASS" and not acceptable(a["seconds"],row["baseline"]):
                    a=call(f,v,"scan",False)
                if a["status"]=="PASS" and acceptable(a["seconds"],row["baseline"]):
                    row["last_pass"]=v
                else:
                    row["fail"]={"mv":v,"reason":"hash" if a["status"]!="PASS" else "time"}
                save(path,s)
            v=min(nom,row["last_pass"]+MARGIN)
            if nom==FLOOR:
                row["recommended"]=nom;row["final_seconds"]=row["baseline"]
                row["final_power"]=row["baseline_power"]
            else:
                a=call(f,v,"confirm",True)
                require(a["status"]=="PASS" and acceptable(a["seconds"],row["baseline"]),
                        "Recommended OPP failed confirmation; stop for review")
                row["recommended"]=v;row["final_seconds"]=a["seconds"];row["final_power"]=a["power"]
            save(path,s)
            print(f"Candidate {f} MHz: {row['recommended']} mV (lowest pass {row['last_pass']})",flush=True)
    finally:
        r.close()
    print("Calibration complete; results:",path)
    print("No permanent OPP changes; each trial restored nominal voltage.")

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("action",choices=["boot","sweep"])
    ap.add_argument("--kit",type=Path,default=Path.cwd())
    ap.add_argument("--profile",choices=["ncm","rndis"],default="ncm")
    ap.add_argument("--port")
    ap.add_argument("--state",type=Path,default=Path("pb626-uv-results.json"))
    group=ap.add_mutually_exclusive_group()
    group.add_argument("--mark-failed",action="store_true")
    group.add_argument("--retry-pending",action="store_true")
    a=ap.parse_args()
    if a.action=="boot":
        boot(a.kit.resolve(),a.profile)
    else:
        require(a.port,"--port COMx required")
        sweep(a.kit.resolve(),a)
if __name__=="__main__":
    try:
        main()
    except (RuntimeError,OSError,ValueError,KeyError,struct.error,subprocess.SubprocessError) as e:
        raise SystemExit("ERROR: "+str(e))
