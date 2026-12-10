import importlib.util
from pathlib import Path
p=Path(__file__).resolve().parents[1]/"scripts/windows/pb626-uv-lab.py"
spec=importlib.util.spec_from_file_location("uv",p)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
s={"floor":700,"rows":{},"events":[],"pending":None}
def result(f,v,phase,status):
    m.apply_result(s,dict(f=f,mv=v,phase=phase),status,1.0)
assert m.next_point(s,408)==(1000,"baseline")
result(408,1000,"baseline","PASS")
assert m.next_point(s,408)==(975,"scan")
result(408,875,"scan","PASS")
result(408,850,"scan","HANG")
assert m.next_point(s,408)==(900,"confirm")
result(408,900,"confirm","PASS")
assert m.next_point(s,408) is None
result(432,1000,"baseline","PASS")
assert m.next_point(s,432)==(900,"scan")
result(432,900,"scan","PASS")
assert m.next_point(s,432)==(875,"scan")
result(432,875,"scan","PASS")
assert m.next_point(s,432)==(900,"confirm")
assert s["rows"]["432"]["bound"]=="adaptive_floor"
result(432,900,"confirm","PASS")
result(480,1100,"baseline","PASS")
assert m.next_point(s,480)==(900,"scan")
result(480,900,"scan","KERNEL_FAIL")
assert m.next_point(s,480)==(1000,"scan")
result(480,1000,"scan","PASS")
assert m.next_point(s,480)==(950,"scan")
result(480,950,"scan","PASS")
assert m.next_point(s,480)==(925,"scan")
result(480,925,"scan","PASS")
assert m.next_point(s,480)==(950,"confirm")
assert m.floor_for(s,528)==925
assert m.floor_for(s,696)==1025
result(480,950,"confirm","PASS")
assert m.next_point(s,480) is None
old={"schema":2,"rev":m.LEGACY_REV,"floor":875,"rows":{"408":{"candidate":900,"last_pass":875,"baseline":3.3},"480":{"baseline":2.82,"last_pass":900}},"pending":{"f":480,"mv":875,"phase":"scan","boot":"old"},"events":[]}
m.migrate(old,"new")
assert old["rows"]["408"]["candidate"]==900
assert old["rows"]["480"]["legacy_baseline"]==2.82
assert "baseline" not in old["rows"]["480"]
assert old["pending"]["mv"]==875
m.apply_result(old,old["pending"],"KERNEL_FAIL")
assert m.next_point(old,480)==(1100,"baseline")
m.apply_result(old,dict(f=480,mv=1100,phase="baseline"),"PASS",1.4)
assert old["rows"]["480"]["last_pass"]==900
assert m.next_point(old,480)==(925,"confirm")
assert m.KERNEL_FAULT.search("Internal error: Oops: 805 [#4] ARM")
print("PASS adaptive prediction/bracket, migration and kernel fault handling")
