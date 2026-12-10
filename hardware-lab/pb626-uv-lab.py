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
FLOOR, STEP, MARGIN, ROUNDS = 700, 25, 25, 2
LEGACY_REV = "114b2c106ac176c8e0b079ba5fb7e3c5195b1150"
KERNEL_FAULT = re.compile(r'Internal error: Oops|Oops:|Unable to handle kernel (?:paging request|NULL pointer)|Kernel panic - not syncing|BUG:|Unhandled fault|Bad mode in|undefined instruction')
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

def key(prompt, choices=None):
    print(prompt,flush=True)
    if os.name=="nt":
        import msvcrt
        while True:
            ch=msvcrt.getwch()
            if ch in ("\x00","\xe0"):
                msvcrt.getwch();continue
            ch=ch.lower()
            if ch in ("\x1b","\x03"): raise KeyboardInterrupt
            if choices is None or ch in choices: return ch
    else:
        while True:
            ch=input().strip().lower()
            if choices is None or ch in choices:return ch

def boot(kit, bundle):
    m,rev,tree,kernel,ramfs,entry=bundle
    print("Cold power cycle, enter FEL (Menu + USB). Never repeat SPL in the same cycle.")
    key("Press any key when cold FEL is ready (Esc / Ctrl+C to stop).")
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
    if phase.startswith("power_"):
        row[phase]={"status":status,"details":details or []}
        if status!="PASS": row["status"]="power_failed"
        return
    if phase=="baseline":
        if status!="PASS":
            row["status"]="nominal_failed";return
        row.update(baseline=elapsed,last_pass=min(v,row.get("last_pass",v)))
    elif phase=="scan":
        row["scan_started"]=True
        if status=="PASS":
            row["last_pass"]=min(v,row["last_pass"])
        else:
            if v>=row.get("fail",{}).get("mv",0):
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
    good=row["last_pass"]
    if "next_confirm" in row: return (row["next_confirm"],"confirm")
    if "fail" in row:
        bad=row["fail"]["mv"]
        if good-bad>STEP:
            # A predicted point failed: bracket against tested upper voltage.
            return ((bad//STEP+(good-bad)//(2*STEP))*STEP,"scan")
    elif good>floor:
        previous=[s["rows"].get(str(k),{}).get("last_pass") for k in GRID if k<f]
        previous=[v for v in previous if v is not None]
        if not row.get("scan_started") and previous:
            return (max(floor,min(good-STEP,previous[-1]+STEP)),"scan")
        return (good-STEP,"scan")
    row.setdefault("bound","hardware_floor" if floor==FLOOR else "adaptive_floor")
    return (min(nom,good+MARGIN),"confirm")

def migrate(s,rev):
    if s.get("schema")==3 and s.get("rev")==rev:return s
    require(s.get("schema")==2 and s.get("rev")==LEGACY_REV,
            "Different test/build; keep old JSON and use a new state file")
    s["schema"]=3
    s["previous_rev"]=s["rev"];s["rev"]=rev
    # The old four-hash tests remain valid evidence. Timings must be re-based.
    for row in s["rows"].values():
        if "candidate" not in row:
            if "baseline" in row:row["legacy_baseline"]=row.pop("baseline")
            if "last_pass" in row:row["scan_started"]=True
    s["events"].append({"event":"migrated_v2","previous_rev":LEGACY_REV})
    return s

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

class TrialInterrupted(RuntimeError):
    def __init__(self,message,confirmed_kernel=False):
        super().__init__(message);self.confirmed_kernel=confirmed_kernel

def append_log(log,line):
    with log.open("a",encoding="utf-8") as fp:
        fp.write(line+"\n");fp.flush();os.fsync(fp.fileno())

def run_trial(r,p,log):
    import secrets
    f,v,phase=p["f"],p["mv"],p["phase"]
    mode="power" if phase.startswith("power_") else phase
    cmd=f"/usr/libexec/pb626-uv-trial.sh trial {f*1000} {v*1000} {GRID[f]*1000} {ROUNDS} {mode}"
    marker="UVEND_"+secrets.token_hex(8)
    r.s.write((cmd+"; printf '\\n"+marker+"=%s\\n' $?\n").encode("ascii"));r.s.flush()
    deadline=time.monotonic()+(150 if mode in ("confirm","power") else 65)
    details=[];results=[];kernel=False
    while True:
        try:line=r.line(deadline)
        except (RuntimeError,OSError) as exc:
            raise TrialInterrupted(str(exc),kernel) from exc
        # Keep all lines, not only UV_*; this includes shell errors and framing.
        append_log(log,line)
        if line.startswith("UV_") or KERNEL_FAULT.search(line) or "Segmentation fault" in line:
            print(line,flush=True);details.append(line)
        if line=="UV_KERNEL_FAULT" or KERNEL_FAULT.search(line):
            kernel=True
        if line.startswith("UV_RESULT "):
            results.append(re.fullmatch(r"UV_RESULT (\d+) (\d+) (PASS|HASH_FAIL|STRESS_FAIL) (NA|[0-9.]+)",line))
        if re.fullmatch(marker+r"=\d+",line):
            if line!=marker+"=0" and not kernel:
                # A returned shell marker means no command is still running.
                # Read-only diagnostics, never issue another voltage change.
                try:
                    rows=r.run("dmesg; cat /proc/sys/kernel/tainted",timeout=15)
                    for entry in rows: append_log(log,entry)
                    kernel=any(KERNEL_FAULT.search(x) for x in rows)
                    if rows and rows[-1].isdigit():kernel|=bool(int(rows[-1])&128)
                    for entry in rows[-15:]: print(entry,flush=True)
                except (RuntimeError,OSError) as exc:append_log(log,"Diagnostic error: "+str(exc))
            if kernel:raise TrialInterrupted("Kernel fault; cold reboot required",True)
            if line!=marker+"=0":
                raise TrialInterrupted("Recovery command failed: "+line+"; see full log")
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
    require(p["boot"]!=bootid,"Pending trial requires a fresh cold FEL boot")
    if p.get("confirmed_kernel"):
        apply_result(s,p,"KERNEL_FAIL")
    elif choice in ("hang","kernel"):
        apply_result(s,p,"HANG" if choice=="hang" else "KERNEL_FAIL")
    elif choice=="retry":
        s["events"].append(dict(p,status="RETRY_REQUESTED"));s["pending"]=None
    else: raise RuntimeError("Unresolved trial retained")
    save(path,s)

def sweep(kit,args,bundle):
    rev=bundle[1];path=args.state.resolve();log=path.with_suffix(".log")
    lock=path.with_suffix(".lock")
    fd=os.open(lock,os.O_CREAT|os.O_EXCL|os.O_WRONLY);os.close(fd)
    try:
        s=json.loads(path.read_text()) if path.exists() else {
            "schema":3,"rev":rev,"floor":FLOOR,"rows":{},"events":[],"pending":None,
            "prior_known_hangs":[[696,1000],[720,1000]]}
        if s.get("schema")==2 and s.get("rev")==LEGACY_REV:
            backup=path.with_name(path.name+".v2-backup")
            if not backup.exists():
                with backup.open("xb") as fp:fp.write(path.read_bytes());fp.flush();os.fsync(fp.fileno())
        s=migrate(s,rev);save(path,s)
        if args.action=="run": boot(kit,bundle)
        while True:
            r,bootid=session(kit,rev,args.port)
            try:
                if s["pending"]:
                    p=s["pending"]
                    print("Unresolved",p,flush=True)
                    choice=args.pending
                    if not p.get("confirmed_kernel") and not choice:
                        ch=key("[H] confirmed hang / [K] observed kernel fault / [R] transport retry / [Q] stop", "hkrq")
                        choice={"h":"hang","k":"kernel","r":"retry","q":"stop"}[ch]
                    if choice=="stop":return
                    resolve_pending(s,bootid,path,choice)
                    args.pending=None
                def test(f,v,phase):
                    p={"f":f,"mv":v,"phase":phase,"boot":bootid,"at":time.time(),"rounds":ROUNDS}
                    s["pending"]=p;save(path,s)
                    print(f"{phase}: {f} MHz / {v} mV (floor {floor_for(s,f)})",flush=True)
                    append_log(log,json.dumps(p))
                    status,elapsed,details=run_trial(r,p,log)
                    row=s["rows"][str(f)]
                    if status=="PASS" and phase in ("scan","confirm") and elapsed>row["baseline"]+max(.03,row["baseline"]*.02):
                        status,elapsed,more=run_trial(r,p,log);details+=more
                        if status=="PASS" and elapsed>row["baseline"]+max(.03,row["baseline"]*.02):
                            details.append("TIMING_ANOMALY: repeated slow result; not used as voltage failure")
                    apply_result(s,p,status,elapsed,details);save(path,s)
                    print(status,elapsed,flush=True)
                try:
                    for f in GRID:
                        while (point:=next_point(s,f)) is not None:
                            test(f,*point)
                    if args.measure_power:
                        for f in GRID:
                            row=s["rows"][str(f)]
                            for phase,v in (("power_nominal",GRID[f]),("power_candidate",row["candidate"])):
                                if phase not in row:test(f,v,phase)
                                require(row[phase]["status"]=="PASS","Power stage failed; review candidate")
                    print("Complete; see",path,path.with_suffix(".csv"),log)
                    return
                except (RuntimeError,OSError) as exc:
                    if not s["pending"]: raise
                    if isinstance(exc,TrialInterrupted) and exc.confirmed_kernel:
                        s["pending"]["confirmed_kernel"]=True;save(path,s)
                    append_log(log,"Interrupted: "+str(exc))
                    print("Interrupted:",exc,"Pending saved:",s["pending"],flush=True)
            finally:
                r.close()
            # One prompt per reboot. Esc/Ctrl+C exits with durable pending point.
            boot(kit,bundle)
    finally:
        lock.unlink(missing_ok=True)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("action",choices=["validate","boot","run","sweep"])
    ap.add_argument("--kit",type=Path,default=Path(__file__).resolve().parent)
    ap.add_argument("--port")
    ap.add_argument("--state",type=Path,default=Path("pb626-uv-v2.json"))
    ap.add_argument("--pending",choices=["hang","kernel","retry"])
    ap.add_argument("--measure-power",action="store_true")
    a=ap.parse_args();kit=a.kit.resolve();bundle=validate(kit)
    if a.action=="validate":return
    if a.action=="boot":boot(kit,bundle)
    else:sweep(kit,a,bundle)
if __name__=="__main__":
    try:main()
    except KeyboardInterrupt:
        raise SystemExit("Stopped; journal retained")
    except (RuntimeError,OSError,ValueError,KeyError,struct.error,subprocess.SubprocessError) as e:
        raise SystemExit("ERROR: "+str(e))
