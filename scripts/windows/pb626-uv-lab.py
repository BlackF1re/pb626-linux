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
FLOOR, STEP, MARGIN, ROUNDS = 700, 25, 25, 4
OLD = [(1008000,1400000),(912000,1350000),(864000,1300000),
       (624000,1200000),(576000,1200000),(432000,1200000)]
NEW = [(f*1000,v*1000) for f,v in reversed(list(GRID.items()))]

def require(ok, msg):
    if not ok:
        raise RuntimeError(msg)

def checked(kit, name):
    sums = {line.split(maxsplit=1)[1].lstrip("*").removeprefix("./"):line.split()[0]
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

def revision(kit):
    rev=checked(kit,"recovery/BUILD-COMMIT").decode().strip()
    require(re.fullmatch("[0-9a-f]{40}",rev),"Invalid kit revision")
    return rev

def rail_path(p):
    ph=p["/cpus/cpu@0","cpu-supply"][2]
    paths=[k[0] for k,v in p.items() if k[1]=="phandle" and v[2]==ph]
    require(len(paths)==1,"CPU rail phandle")
    path=paths[0]
    require(p[path,"regulator-name"][2]==b"vdd-cpu\0","Not CPU DCDC2")
    return path

def validate(kit):
    rev=revision(kit)
    m=module(kit,"windows-fel.py")
    module(kit,"serial-recovery.py")
    tree=checked(kit,"recovery/pb626-uv.dtb")
    kernel=checked(kit,"recovery/pb626-megi-zImage")
    ramfs=checked(kit,"recovery/pb626-megi-initramfs.cpio.gz")
    entry=checked(kit,"host/direct-entry.bin")
    checked(kit,"host/sunxi-fel.exe")
    # Validate every packaged file before FEL, including portable Python and pyserial.
    for line in (kit/"SHA256SUMS").read_text().splitlines():
        name=line.split(maxsplit=1)[1].lstrip("*").removeprefix("./")
        require(not Path(name).is_absolute() and ".." not in Path(name).parts,"Invalid manifest path")
        checked(kit,name)
    p=props(tree)
    def eq(path,key,value): require(p[path,key][2]==value,"Unexpected DT: "+path+"/"+key)
    eq("/cpus/cpu@0","operating-points",pairs(NEW))
    eq("/chosen","pb626,emmc-backup",b"uv-lab-v2\0")
    require(("/chosen","pb626,emmc-root") not in p,"Native DT")
    for n in ("1c11000","1c0f000"):
        eq("/soc/mmc@"+n,"status",b"disabled\0")
    eq(rail_path(p),"regulator-min-microvolt",struct.pack(">I",700000))
    eq(rail_path(p),"regulator-max-microvolt",struct.pack(">I",1400000))
    eq("/memory@40000000","reg",struct.pack(">II",0x40000000,0x10000000))
    eq("/chosen","linux,initrd-start",struct.pack(">I",0x45000000))
    eq("/chosen","linux,initrd-end",struct.pack(">I",0x45000000+len(ramfs)))
    require(len(entry)==52 and hashlib.sha256(entry).hexdigest()==m.ENTRY_SHA,"Invalid entry")
    require(hashlib.sha256(checked(kit,"fel-inputs/pb626-spl.bin")).hexdigest()==m.SPL_SHA,"Invalid SPL")
    require(kernel[0x24:0x28]==bytes.fromhex("18286f01") and 0<len(kernel)<0x1200000
            and 0<len(tree)<0x1e00000 and 0<len(ramfs)<4194304,"RAM extents")
    import serial
    require(serial.VERSION=="3.5","Unexpected pyserial version")
    print("Verified UV lab kit",rev,flush=True)
    return m,rev,tree,kernel,ramfs,entry

def boot(kit, bundle):
    m,rev,tree,kernel,ramfs,entry=bundle
    print("Cold power cycle, enter FEL (Menu + USB). Never repeat SPL in the same cycle.")
    require(input("Type FEL: ").strip()=="FEL","Cancelled")
    fel=kit/"host/sunxi-fel.exe";spl=m.prepare(kit)
    with tempfile.TemporaryDirectory(prefix="pb626-uv-") as d:
        t=Path(d);(t/"spl.bin").write_bytes(spl.read_bytes())
        print(m.probe(fel,t),flush=True)
        env=os.environ.copy();env["PB626_FEL_KEEP_MMU_OFF"]="1"
        m.invoke(fel,["-v","version","spl","spl.bin","version"],t,timeout=40,env=env)
        for data,base,label in [(kernel,0x42000000,"Kernel"),(tree,0x43200000,"UV DTB"),
                                (ramfs,0x45000000,"Initramfs"),(entry,0x41000000,"Entry")]:
            m.upload(fel,t,data,base,label)
        try:
            r=m.invoke(fel,["-v","version","execute","0x41000000"],t,timeout=25,check=False)
            print("Execute returned",r.returncode)
        except subprocess.TimeoutExpired:
            print("Execute timeout; check ACM. Do not repeat SPL.")

def save(path,s):
    temp=path.with_name(path.name+".tmp")
    with temp.open("w",encoding="utf-8") as f:
        json.dump(s,f,indent=2);f.write("\n");f.flush();os.fsync(f.fileno())
    os.replace(temp,path)
    import csv
    csvpath=path.with_suffix(".csv")
    tmp=csvpath.with_name(csvpath.name+".tmp")
    with tmp.open("w",newline="",encoding="utf-8") as f:
        keys=["mhz","nominal_mv","lowest_pass_mv","fail_mv","bound","candidate_mv","status"]
        w=csv.DictWriter(f,fieldnames=keys);w.writeheader()
        for fr,row in s["rows"].items():
            w.writerow(dict(mhz=fr,nominal_mv=GRID[int(fr)],lowest_pass_mv=row.get("last_pass"),
                 fail_mv=row.get("fail",{}).get("mv"),bound=row.get("bound"),
                 candidate_mv=row.get("candidate"),status=row.get("status","in_progress")))
        f.flush();os.fsync(f.fileno())
    os.replace(tmp,csvpath)

def floor_for(s,f):
    # Prior SHA-only hangs: 696/720 MHz at 1000 mV. Do not repeat.
    return min(GRID[f],max(s["floor"],1025 if f>=696 else FLOOR))

def apply_result(s,p,status,elapsed=None,details=None):
    f,v,phase=p["f"],p["mv"],p["phase"]
    row=s["rows"].setdefault(str(f),{})
    s["events"].append(dict(p,status=status,seconds=elapsed,details=details or []))
    s["pending"]=None
    if phase=="baseline":
        if status!="PASS":
            row["status"]="nominal_failed";return
        row.update(baseline=elapsed,last_pass=v)
    elif phase=="scan":
        if status=="PASS":
            row["last_pass"]=v
        else:
            row["fail"]={"mv":v,"reason":status}
            row["bound"]="observed_failure"
            s["floor"]=max(s["floor"],v+STEP)
    elif phase=="confirm":
        if status=="PASS":
            row.update(candidate=v,status="confirmed_short")
        elif v>=GRID[f]:
            row["status"]="nominal_failed"
        else:
            row.setdefault("confirm_fail",[]).append(v)
            row["next_confirm"]=v+STEP
            s["floor"]=max(s["floor"],v+STEP)

def next_point(s,f):
    row=s["rows"].setdefault(str(f),{})
    nom=GRID[f]
    if row.get("status")=="nominal_failed": raise RuntimeError("Nominal failure: stop and investigate")
    if "candidate" in row: return None
    if "baseline" not in row: return (nom,"baseline")
    floor=floor_for(s,f)
    if "fail" not in row and row["last_pass"]>floor:
        return (row["last_pass"]-STEP,"scan")
    row.setdefault("bound","hardware_floor" if floor==FLOOR else "adaptive_floor")
    return (row.get("next_confirm",min(nom,row["last_pass"]+MARGIN)),"confirm")

def serial_port(override):
    from serial.tools import list_ports
    deadline=time.monotonic()+60
    while time.monotonic()<deadline:
        ports=[x for x in list_ports.comports() if x.vid==0x0525 and x.pid==0xa4a7
               and (not override or x.device.upper()==override.upper())]
        exact=[x for x in ports if "PB626UVLAB" in (x.serial_number or "")]
        if len(exact)==1: return exact[0].device
        if len(ports)==1: return ports[0].device
        time.sleep(1)
    raise RuntimeError("UV ACM not found or ambiguous; use --port COMx")

def session(kit,rev,port):
    m=module(kit,"serial-recovery.py")
    r=m.Recovery(serial_port(port))
    try:
        rows=r.run("cat /etc/pb626-uv-build; cat /proc/sys/kernel/random/boot_id",timeout=15)
        require(rev in rows,"Wrong recovery build")
        ids=[x for x in rows if re.fullmatch(r"[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}",x)]
        require(len(ids)==1,"Missing boot ID")
        ready=r.run("/usr/libexec/pb626-uv-trial.sh prepare",timeout=40)
        require("UV_READY "+rev+" "+" ".join(str(f*1000) for f in GRID) in ready,"Wrong UV recovery/grid")
        return r,ids[0]
    except BaseException:
        r.close();raise

def run_trial(r,p,log):
    import secrets
    f,v,phase=p["f"],p["mv"],p["phase"]
    cmd=f"/usr/libexec/pb626-uv-trial.sh trial {f*1000} {v*1000} {GRID[f]*1000} {ROUNDS} {int(phase!='scan')}"
    marker="UVEND_"+secrets.token_hex(8)
    r.s.write((cmd+"; printf '\\n"+marker+"=%s\\n' $?\n").encode("ascii"));r.s.flush()
    deadline=time.monotonic()+(150 if phase!="scan" else 65)
    details=[];results=[]
    while True:
        line=r.line(deadline)
        if line.startswith("UV_"):
            print(line,flush=True);details.append(line)
            with log.open("a",encoding="utf-8") as fp:
                fp.write(line+"\n");fp.flush();os.fsync(fp.fileno())
        if line.startswith("UV_RESULT "):
            results.append(re.fullmatch(r"UV_RESULT (\d+) (\d+) (PASS|HASH_FAIL|STRESS_FAIL) (NA|[0-9.]+)",line))
        if re.fullmatch(marker+r"=\d+",line):
            require(line==marker+"=0","Recovery trial infrastructure error; do not mark as voltage fail")
            break
    require(len(results)==1 and results[0],"Missing result")
    rf,rv,status,t=results[0].groups()
    require((int(rf),int(rv))==(f*1000,v*1000),"Wrong trial")
    elapsed=None if t=="NA" else float(t)
    require(status!="PASS" or (elapsed is not None and elapsed>0),"Missing timing")
    return status,elapsed,details

def resolve_pending(s,bootid,path,choice):
    p=s["pending"]
    if not p:return
    if choice=="hang":
        require(p["boot"]!=bootid,"Confirmed hang requires a fresh cold FEL boot")
        apply_result(s,p,"HANG")
    elif choice=="retry":
        require(p["boot"]!=bootid,"Retry requires fresh cold FEL boot")
        s["events"].append(dict(p,status="RETRY_REQUESTED"));s["pending"]=None
    else: raise RuntimeError("Unresolved trial retained")
    save(path,s)

def sweep(kit,args,bundle):
    rev=bundle[1];path=args.state.resolve();log=path.with_suffix(".log")
    s=json.loads(path.read_text()) if path.exists() else {
        "schema":2,"rev":rev,"floor":FLOOR,"rows":{},"events":[],"pending":None,
        "prior_known_hangs":[[696,1000],[720,1000]]}
    require(s["schema"]==2 and s["rev"]==rev,"Use new v2 state (different test/build)")
    # A lock prevents two host processes changing the same OPP/journal.
    lock=path.with_suffix(".lock")
    fd=os.open(lock,os.O_CREAT|os.O_EXCL|os.O_WRONLY)
    os.close(fd)
    try:
        if args.action=="run": boot(kit,bundle)
        while True:
            r,bootid=session(kit,rev,args.port)
            try:
                if s["pending"]:
                    p=s["pending"]
                    print("Unresolved",p,flush=True)
                    choice=args.pending or input("Confirmed hardware hang = hang; transport issue = retry; anything else = stop: ").strip()
                    resolve_pending(s,bootid,path,choice)
                    args.pending=None
                try:
                    for f in GRID:
                        while (point:=next_point(s,f)) is not None:
                            v,phase=point
                            p={"f":f,"mv":v,"phase":phase,"boot":bootid,"at":time.time()}
                            s["pending"]=p;save(path,s)
                            print(f"{phase}: {f} MHz / {v} mV (floor {floor_for(s,f)})",flush=True)
                            with log.open("a",encoding="utf-8") as fp:
                                fp.write(json.dumps(p)+"\n");fp.flush();os.fsync(fp.fileno())
                            status,elapsed,details=run_trial(r,p,log)
                            # Repeat suspicious timing once at the same voltage, not a lower one.
                            row=s["rows"][str(f)]
                            if status=="PASS" and phase!="baseline" and elapsed>row["baseline"]+max(.03,row["baseline"]*.02):
                                status,elapsed,more=run_trial(r,p,log);details+=more
                                if status=="PASS" and elapsed>row["baseline"]+max(.03,row["baseline"]*.02):
                                    status="TIME_FAIL"
                            apply_result(s,p,status,elapsed,details);save(path,s)
                            print(status,elapsed,flush=True)
                    print("Complete; see",path,path.with_suffix(".csv"),log)
                    return
                except (RuntimeError,OSError) as exc:
                    if not s["pending"]: raise
                    print("Interrupted:",exc,"Pending saved:",s["pending"],flush=True)
            finally:
                r.close()
            if input("Cold power cycle and enter FEL to resume? Type YES: ").strip()!="YES":
                return
            boot(kit,bundle)
    finally:
        lock.unlink(missing_ok=True)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("action",choices=["validate","boot","run","sweep"])
    ap.add_argument("--kit",type=Path,default=Path(__file__).resolve().parent)
    ap.add_argument("--port")
    ap.add_argument("--state",type=Path,default=Path("pb626-uv-v2.json"))
    ap.add_argument("--pending",choices=["hang","retry"])
    a=ap.parse_args();kit=a.kit.resolve();bundle=validate(kit)
    if a.action=="validate":return
    if a.action=="boot":boot(kit,bundle)
    else:sweep(kit,a,bundle)
if __name__=="__main__":
    try:main()
    except (RuntimeError,OSError,ValueError,KeyError,struct.error,subprocess.SubprocessError) as e:
        raise SystemExit("ERROR: "+str(e))
