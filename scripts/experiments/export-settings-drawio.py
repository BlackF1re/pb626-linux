#!/usr/bin/env python3
"""Convert actual Kaarne paint traces to one editable diagrams.net canvas."""
import sys, re, io, base64, collections
from pathlib import Path
import xml.etree.ElementTree as E
from PIL import Image

out=Path(sys.argv[1]); source=Path(sys.argv[2]); rev=sys.argv[3]; upstream=sys.argv[4]
assert re.fullmatch(r'[0-9a-f]{40}', rev) and re.fullmatch(r'[0-9a-f]{40}', upstream), 'Expected exact Git revisions'
pages=[]
for file in sorted(out.glob("*.tsv")):
    state=None
    for line in file.read_text().splitlines():
        a=line.split("\t")
        if a[0]=="PAGE":
            name,w,h,ref=a[1:]
            state={"name":name,"w":int(w),"h":int(h),"ref":ref,"ops":[],"kind":file.stem}
        elif a[0]=="END":
            if state is None: raise ValueError("END without PAGE")
            pages.append(state);state=None
        elif state is not None: state["ops"].append(a)
    assert state is None
assert pages,"No source traces"
parents={}
for m in re.finditer(r'\{\s*\.id="([^"]+)"[^{}]*?\.parent="([^"]+)"',source.read_text()):
    parents[m[1]]=m[2]
parents.update({"network":"settings","battery":"settings","display":"settings","appearance":"settings","panels":"settings","input":"settings","desktop":"settings","reset":"settings","lock-view":"settings","status-panel":"panels","tray":"panels","status-order":"status-panel","status-catalog":"status-order","panel-detail":"panels","panel-layout-horizontal":"panel-detail","panel-layout-vertical":"panel-detail","panel-catalog":"panel-layout-horizontal","widgets":"desktop","pages":"desktop","quick-editor":"appearance","quick-side":"quick-editor","quick-catalog":"quick-editor","shutter":"home","home":"settings","idle-dim":"battery","idle-blank":"battery","idle-sleep":"battery","idle-off":"battery","powersave":"battery","lock":"settings","lock-setup":"lock","search-0":"settings","search-1":"settings","search-2":"settings"})
parents={k:{"root":"settings","power":"battery","personalization":"appearance"}.get(v,v) for k,v in parents.items()}
def classify(p):
    name=p["name"]
    if p["kind"]=="lock":
        idx=classify.lock;classify.lock+=1
        return ("lock" if idx==0 else "lock-setup",idx,0)
    m=re.fullmatch(r'(?:theme-\d+-)?(.+?)(?:-v(\d+))?-(\d+)',name)
    if not m:return name,0,0
    return m[1],int(m[2] or 0),int(m[3])
classify.lock=0
groups=collections.defaultdict(list)
for p in pages:
    k,v,n=classify(p)
    if p["kind"]=="lock" and v>=6:continue
    if re.fullmatch(r'widget-\d+',k):parents[k]="widgets"
    p.update(key=k,variant=v,number=n)
    # Keep all pagination; eliminate byte-identical traces only.
    groups[k].append(p)
sections=["network","battery","display","pb626.usb","appearance","desktop","panels","input","lock","reset","settings"]
def section(key):
    seen=set()
    while key not in sections and key not in seen:
        seen.add(key);key=parents.get(key,"settings")
    return key if key in sections else "settings"
rootdoc=E.Element("mxfile",host="app.diagrams.net",agent="PB626 Kaarne source trace")
diagram=E.SubElement(rootdoc,"diagram",id="settings-map",name="Kaarne — editable settings")
model=E.SubElement(diagram,"mxGraphModel",dx="1200",dy="800",grid="0",guides="1",page="0",pageScale="1",background="#e9edf2")
root=E.SubElement(model,"root")
E.SubElement(root,"mxCell",id="0")
E.SubElement(root,"mxCell",id="links",value="Navigation links",parent="0")
E.SubElement(root,"mxCell",id="1",value="Editable screens",parent="0")
E.SubElement(root,"mxCell",id="reference",value="Original X11 frames (hidden)",parent="0",visible="0")
serial=0
def ident():
    global serial
    serial+=1;return "c"+str(serial)
def cell(parent,x,y,w,h,style,value="",id=None):
    c=E.SubElement(root,"mxCell",id=id or ident(),value=value,parent=parent,style=style,vertex="1")
    E.SubElement(c,"mxGeometry",x=str(x),y=str(y),width=str(w),height=str(h),**{"as":"geometry"})
    return c.get("id")
def gray(v):return "#"+("%02x"%max(0,min(255,int(v))))*3
def pic(parent,x,y,w,h,path):
    if not path.is_absolute():path=out/path
    with Image.open(path) as im:
        buf=io.BytesIO();im.save(buf,format="PNG")
    return cell(parent,x,y,w,h,"shape=image;imageAspect=0;image=data:image/png,"+base64.b64encode(buf.getvalue()).decode()+";")
def text(parent,x,y,w,h,value,size=24,color="#000000",bold=False,center=False,font="DejaVu Sans"):
    return cell(parent,x,y,w,h,f"text;html=0;whiteSpace=nowrap;overflow=hidden;spacing=0;verticalAlign=middle;align={'center' if center else 'left'};fontSize={size};fontColor={color};fontStyle={int(bold)};fontFamily={font};fillColor=none;strokeColor=none;",value)
def line(parent,color,width,pts):
    c=E.SubElement(root,"mxCell",id=ident(),edge="1",parent=parent,style=f"edgeStyle=none;rounded=0;strokeColor={gray(color)};strokeWidth={width};startArrow=none;endArrow=none;")
    g=E.SubElement(c,"mxGeometry",relative="1",**{"as":"geometry"})
    for key,p in (("sourcePoint",pts[0]),("targetPoint",pts[-1])):E.SubElement(g,"mxPoint",x=str(p[0]),y=str(p[1]),**{"as":key})
    if len(pts)>2:
        a=E.SubElement(g,"Array",**{"as":"points"})
        for p in pts[1:-1]:E.SubElement(a,"mxPoint",x=str(p[0]),y=str(p[1]))
def rectangle(parent,x,y,w,h,rad,fill,border,stroke):
    if w<=0 or h<=0:return
    def one(x,y,w,h,r,c):
        cell(parent,x,y,w,h,f"rounded={int(r>0)};absoluteArcSize=1;arcSize={2*max(0,r)};fillColor={gray(c)};strokeColor=none;")
    if stroke:
        one(x,y,w,h,rad,border)
        if w>2*stroke and h>2*stroke:one(x+stroke,y+stroke,w-2*stroke,h-2*stroke,rad-stroke,fill)
    else:one(x,y,w,h,rad,fill)
def render(p,x,y):
    w,h=p["w"],p["h"];name=p["name"]
    gid=cell("1",x,y,w,h,"group;","")
    rectangle(gid,0,0,w,h,0,255,255,0)
    count=0
    for a in p["ops"]:
        tag=a[0]
        if tag=="RECT":rectangle(gid,*map(int,a[1:]))
        elif tag=="TEXT":
            q=list(map(int,a[1:9]));tx,ty,tw,th,sz,c,center,bold=q
            text(gid,tx,ty,tw,th,bytes.fromhex(a[10]).decode("utf-8",errors="replace"),sz,gray(c),bool(bold),bool(center),bytes.fromhex(a[9]).decode("utf-8",errors="replace"));count+=1
        elif tag=="PATH":line(gid,int(a[1]),int(a[2]),[tuple(map(int,z.split(","))) for z in a[3:]])
        elif tag=="IMAGE":
            ix,iy,iw,ih=map(int,a[1:5])
            # Never use an entire screenshot as an editable screen.
            if iw<w or ih<h:pic(gid,ix,iy,iw,ih,Path(a[5]))
        else:raise ValueError(tag)
    with Image.open(out/p["ref"]) as im:assert im.size==(w,h)
    pic("reference",x,y,w,h,Path(p["ref"]))
    text("1",x,y-42,w,36,name,18,"#344256",True)
    return gid,count
text("1",60,25,8000,62,"Kaarne / editable settings map — source trace "+"PB626 "+rev[:12]+" / Kaarne "+upstream[:12],42,"#172336",True)
text("1",60,95,8000,36,"Light / portrait / original X11 coordinates. Double-click groups to edit individual objects. Reference layer is hidden.",22,"#344256")
first={};rendered=0;texts=0;Y=200
for sect in ["settings"]+sections[:-1]:
    keys=sorted((k for k in groups if section(k)==sect),key=lambda k:(k!=sect,k))
    if not keys:continue
    text("1",60,Y,9000,60,sect.upper(),32,"#172336",True);Y+=90
    row=col=0
    for k in keys:
        for p in sorted(groups[k],key=lambda p:(p["variant"],p["number"])):
            x=60+col*900;y=Y+row*1200
            gid,n=render(p,x,y);texts+=n;rendered+=1
            first.setdefault(k,gid)
            col+=1
            if col==8:row+=1;col=0
    Y+=(row+(col>0))*1200+140
for k,v in parents.items():
    if k not in first or v not in first or k==v:continue
    e=E.SubElement(root,"mxCell",id=ident(),edge="1",parent="links",source=first[v],target=first[k],style="edgeStyle=orthogonalEdgeStyle;rounded=1;strokeColor=#65788c;strokeWidth=2;endArrow=block;endFill=1;")
    E.SubElement(e,"mxGeometry",relative="1",**{"as":"geometry"})
assert rendered>=45 and texts>=250,(rendered,texts)
E.ElementTree(rootdoc).write(out/"PB626_Kaarne_editable_settings.drawio",encoding="utf-8",xml_declaration=True)
print(f"Exported {rendered} editable screens, {texts} editable text objects, one sheet")
