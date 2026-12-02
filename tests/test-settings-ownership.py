import os
import runpy
import sys
import types
from pathlib import Path
from types import SimpleNamespace
# Inject only the apt module; the production planner is exercised, never
# commit a package transaction on the CI host.
sys.modules["apt"]=types.ModuleType("apt")
sys.modules["apt_pkg"]=types.ModuleType("apt_pkg")
m=runpy.run_path("display/pb626-package-control")
class Package:
    def __init__(self,name,auto=False,priority="optional",protected=False,desktop=False):
        self.name=self.fullname=name;self.essential=False;self.is_installed=True
        self.installed=SimpleNamespace(priority=priority,record={"Protected":"yes" if protected else "no"},version="1",installed_size=1024)
        self.installed_files=["/usr/share/applications/"+name+".desktop"] if desktop else []
        self.is_auto_installed=auto;self.is_auto_removable=False;self.marked_delete=False
        self.dependency=None
    def mark_delete(self,**kwargs):
        self.marked_delete=True
        if self.dependency:self.dependency.is_auto_removable=True
class Cache:
    broken_count=0
    def __init__(self,*packages):self.items={p.name:p for p in packages}
    def __iter__(self):return iter(self.items.values())
    def __getitem__(self,name):return self.items[name]
    def get_changes(self):return [p for p in self if p.marked_delete]
app=Package("example",desktop=True);dependency=Package("example-lib",auto=True);old=Package("old-orphan",auto=True)
old.is_auto_removable=True;app.dependency=dependency
assert m["plan"](Cache(app,dependency,old),"example")==[["example","1",1024],["example-lib","1",1024]]
assert not old.marked_delete
for name in ("kaarne","pb626-runtime","systemd","apt","libc6"):
    p=Package(name,desktop=True)
    try:m["plan"](Cache(p),name)
    except ValueError:pass
    else:raise AssertionError("Protected package accepted: "+name)
print("Package planning: newly orphaned dependencies only; protected packages refused")
