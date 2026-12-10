import importlib.util
from pathlib import Path
p=Path(__file__).resolve().parents[1]/"scripts/windows/pb626-uv-lab.py"
spec=importlib.util.spec_from_file_location("uv",p)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
s={"floor":700,"rows":{},"events":[],"pending":None}
assert m.next_point(s,408)==(1000,"baseline")
def result(f,v,phase,status):
    m.apply_result(s,dict(f=f,mv=v,phase=phase),status,1.0)
result(408,1000,"baseline","PASS")
assert m.next_point(s,408)==(975,"scan")
result(408,975,"scan","PASS")
result(408,950,"scan","HANG")
assert m.floor_for(s,432)==975
assert m.floor_for(s,696)==1025
assert m.next_point(s,408)==(1000,"confirm")
result(408,1000,"confirm","PASS")
assert m.next_point(s,408) is None
result(432,1000,"baseline","PASS")
result(432,975,"scan","PASS")
assert m.next_point(s,432)==(1000,"confirm")
assert s["rows"]["432"]["bound"]=="adaptive_floor"
result(696,1300,"baseline","PASS")
result(696,1275,"scan","HASH_FAIL")
assert m.floor_for(s,720)==1300
assert m.next_point(s,696)==(1300,"confirm")
result(696,1300,"confirm","PASS")
assert m.next_point(s,696) is None
print("PASS adaptive floor, distinct censored bound, failure and confirmation")
