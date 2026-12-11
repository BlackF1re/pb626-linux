import os, math, argparse, pathlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import vtk
from vtk.util.numpy_support import numpy_to_vtk, vtk_to_numpy
import trimesh
from trimesh.visual.material import PBRMaterial
from trimesh.visual.texture import TextureVisuals

OUT=pathlib.Path(__file__).resolve().parent
W,H=1200,420
BG=(239,239,235)
parts=[]
# millimetres: x right, y up, z toward front. Front maximum z=0; back z=-8.3.
def mesh(name,v,f,color,rough=.8,tex=None,uv=None):
    v=np.array(v,float); f=np.array(f,int)
    parts.append(dict(name=name,v=v,f=f,color=color,rough=rough,tex=tex,uv=uv))

def rounded(x0,x1,y0,y1,radii,n=18):
    # clockwise viewed from the front? start top right, proceed CCW.
    if isinstance(radii,(float,int)): radii=[radii]*4
    r=radii
    centers=[(x1-r[0],y1-r[0]),(x0+r[1],y1-r[1]),(x0+r[2],y0+r[2]),(x1-r[3],y0+r[3])]
    return np.array([(cx+rr*math.cos(a),cy+rr*math.sin(a)) for (cx,cy),rr,start in zip(centers,r,[0,90,180,270]) for a in np.deg2rad(np.linspace(start,start+90,n,endpoint=True))])

def ringmesh(name,rings,color,rough=.8):
    n=len(rings[0]); f=[]
    for j in range(len(rings)-1):
        for i in range(n):
            a=j*n+i;b=j*n+(i+1)%n;c=(j+1)*n+(i+1)%n;d=(j+1)*n+i
            f.extend([(a,b,c),(a,c,d)])
    mesh(name,np.concatenate(rings),f,color,rough)

def outline(inset=0):
    return rounded(-57.3+inset,57.3-inset,-87.2+inset,87.2-inset,[max(.25,6-inset),max(.25,6-inset),max(.25,17-inset),max(.25,17-inset)])

def ring(xy,z):
    z=np.broadcast_to(z,len(xy));return np.c_[xy,z]

# Continuous shell, mm. The bottom thickening follows a curved S-blend.
def smooth(t):
    t=np.clip(t,0,1);return t*t*t*(10+t*(-15+6*t))
def halfwidth(y):
    y=np.asarray(y)
    return np.where(y>81.2,51.3+np.sqrt(np.maximum(0,36-(y-81.2)**2)),np.where(y< -70.2,40.3+np.sqrt(np.maximum(0,289-(y+70.2)**2)),57.3))
def transition(x,y):
    center=-51+12*(np.asarray(x)/57.3)**2
    return smooth((center+19-np.asarray(y))/38)
def profile(x,y):
    y=np.asarray(y);x=np.asarray(x)
    base=4.65+.75*smooth((87.2-y)/174.4)
    return -(base+2.88*transition(x,y))
def seam_y(y):return -1.95-.65*smooth((-np.asarray(y)+87.2)/174.4)
def boundary_depth(x,y):
    # Connector wall retains the actual thicker bottom, with rounded corners.
    return seam_y(y)-.38-3.65*smooth((-np.asarray(y)-72)/15.2)*smooth((halfwidth(y)-np.abs(x))/12)
def surface_z(x,y):
    d=np.maximum(0,halfwidth(y)-np.abs(x))
    def roll(t):
        t=np.clip(t,0,1);return np.sqrt(np.maximum(0,1-(1-t)**2))
    z0=boundary_depth(x,y)
    return z0+(profile(x,y)-z0)*roll(d/10.0)*roll((87.2-y)/9.0)*roll((y+87.2)/7.5)
ys=np.unique(np.round(np.r_[np.linspace(-87.2,87.2,151),outline(0)[:,1],np.linspace(-76,-26,60)],6))
us=np.linspace(-1,1,101)
y,u=np.meshgrid(ys,us,indexing='ij');x=halfwidth(y)*u
v=np.stack([x,y,surface_z(x,y)],axis=-1).reshape(-1,3)
f=[];nu=len(us);ny=len(ys)
for j in range(ny-1):
    for i in range(nu-1):
        a=j*nu+i;b=a+1;c=a+nu+1;d=a+nu
        f.extend([(a,c,b),(a,d,c)])
# Exact indexed perimeter; rear surface and sidewall share vertices.
ids=np.array([j*nu+nu-1 for j in range(ny)]+[(ny-1)*nu+i for i in range(nu-2,-1,-1)]+[j*nu for j in range(ny-2,-1,-1)]+[i for i in range(1,nu-1)])
perim=v[ids,:2];n=len(ids)
rear_seam=ring(perim,seam_y(perim[:,1]));start=len(v)
v=np.concatenate([v,rear_seam])
for i in range(n):
    j=(i+1)%n; f.extend([(ids[i],ids[j],start+j),(ids[i],start+j,start+i)])
mesh('Continuous convex black rear cover',v,f,(43,44,44),.93)
# Same perimeter tessellation on all mating boundaries: no gaps or T-junctions.
def mapped(x0,x1,y0,y1,rt,rb):
    yy=y0+(perim[:,1]+87.2)/174.4*(y1-y0)
    half=(x1-x0)/2;cx=(x0+x1)/2
    hw=np.where(yy>y1-rt,half-rt+np.sqrt(np.maximum(0,rt*rt-(yy-(y1-rt))**2)),np.where(yy<y0+rb,half-rb+np.sqrt(np.maximum(0,rb*rb-(yy-(y0+rb))**2)),half))
    return np.c_[cx+perim[:,0]/halfwidth(perim[:,1])*hw,yy]
def outer(inset):return mapped(-57.3+inset,57.3-inset,-87.2+inset,87.2-inset,max(.25,6-inset),max(.25,17-inset))
bezel_inner=mapped(-45.9,45.9,-50.1,73.6,.95,.95)
screen=mapped(-45.3,45.3,-49.5,73.0,.65,.65)
ringmesh('Graphite front shell',[rear_seam,ring(perim,-1.55),ring(outer(.18),-.90),ring(outer(.65),-.25),ring(outer(1.35),0),ring(bezel_inner,0)],(105,105,103),.78)
ringmesh('Recessed display lip',[ring(bezel_inner,0),ring(screen,-.68)],(38,39,38),.88)
def cap(name,xy,z,color,rough=.8,reverse=False):
    v=np.vstack([ring(xy,z),[np.mean(xy[:,0]),np.mean(xy[:,1]),z]])
    f=[(len(xy),i,(i+1)%len(xy)) for i in range(len(xy))]
    if reverse:f=[x[::-1] for x in f]
    mesh(name,v,f,color,rough)
# Monochrome SVG on white X11 canvas, then the scalar reference path.
import cairosvg,io,subprocess,tempfile
logo=Image.open(io.BytesIO(cairosvg.svg2png(url=str(OUT/'debian-symbol.svg'),output_width=1800,output_height=2057))).convert('RGBA')
logo=logo.crop(logo.getbbox());logo.thumbnail((610,740),Image.Resampling.LANCZOS)
canvas=Image.new('RGB',(758,1024),(255,255,255))
canvas.paste((0,0,0),((758-logo.width)//2,(1024-logo.height)//2),logo.getchannel('A'))
canvas.save(OUT/'debian-x11-input.png')
rgb=np.asarray(canvas,dtype=np.uint16)
words=((rgb[:,:,0]>>3)<<11)|((rgb[:,:,1]>>2)<<5)|(rgb[:,:,2]>>3)
with tempfile.TemporaryDirectory() as tmp:
    exe=pathlib.Path(tmp)/'eink_reference'
    subprocess.run(['cc','-O2',str(OUT/'eink_reference.c'),'-lm','-o',str(exe)],check=True)
    raw=subprocess.run([str(exe)],input=words.astype('<u2').tobytes(),capture_output=True,check=True).stdout
levels=np.frombuffer(raw,dtype=np.uint8).reshape(1024,758)
assert levels.max()<=15 and levels.min()==0 and levels.max()==15
Image.fromarray(levels*17).save(OUT/'debian-eink-levels.png')
# Nominal black/white reflectance mapping is presentation only, not firmware.
arr=np.rint(23+levels.astype(float)*212/15).astype('uint8')
display=Image.fromarray(arr).convert('RGBA');display.save(OUT/'debian-eink.png')
# One opaque textured panel, no coplanar logo overlay.
sv=np.vstack([ring(screen,-.68),[0,11.75,-.68]])
sf=[(len(screen),i,(i+1)%len(screen)) for i in range(len(screen))]
suv=np.c_[(sv[:,0]+45.3)/90.6,(sv[:,1]+49.5)/122.5]
mesh('Debian E Ink panel',sv,sf,(255,255,255),1,display,suv)
# front key well / buttons; outer shape asymmetric rounded chin.
keywell=rounded(-45.4,45.4,-76.1,-63.4,[.8,.8,7,7])
cap('Inset black key well',keywell,.025,(20,21,21),.95)
# buttons as shaped little solids; use true seam gap. central rocker has no middle seam.
def button(name,x0,x1,lr,rr):
    a=rounded(x0,x1,-75.65,-63.9,[.35,.35,lr,rr])
    b=rounded(x0+.35,x1-.35,-75.3,-64.25,[.25,.25,max(.25,lr-.35),max(.25,rr-.35)])
    ringmesh(name+' bevel',[ring(a,.04),ring(b,.28)],(48,49,48),.85)
    cap(name,b,.28,(57,58,57),.86)
button('Home key',-44.95,-28.15,6.6,.4)
button('Combined page rocker',-27.75,27.75,.4,.4)
button('Menu key',28.15,44.95,.4,6.6)
# decals are actual transparent texture planes, attached to geometry, not overlay text.
FONT='/usr/share/fonts/truetype/lato/Lato-Regular.ttf'
BOLD='/usr/share/fonts/truetype/lato/Lato-Bold.ttf'

def decal(name,img,center,width,height,axis='front',z=0):
    x,y=center; a=width/2;b=height/2
    if axis=='front':v=[[x-a,y-b,z],[x+a,y-b,z],[x+a,y+b,z],[x-a,y+b,z]]
    elif axis=='back':
        nu,nv=24,8
        uv=np.array([(i/nu,j/nv) for j in range(nv+1) for i in range(nu+1)])
        xx=x+a-2*a*uv[:,0]; yy=y-b+2*b*uv[:,1]
        v=np.c_[xx,yy,surface_z(xx,yy)-.10]
        f=[]
        for j in range(nv):
            for i in range(nu):
                k=j*(nu+1)+i; f.extend([(k,k+1,k+nu+2),(k,k+nu+2,k+nu+1)])
        mesh(name,v,f,(255,255,255),1,img,uv);return
    else: # bottom: x across, texture y maps depth (front at top)
        v=[[x-a,-87.23,y-b],[x+a,-87.23,y-b],[x+a,-87.23,y+b],[x-a,-87.23,y+b]]
    mesh(name,v,[(0,1,2),(0,2,3)],(255,255,255),1,img,np.array([[0,0],[1,0],[1,1],[0,1]],float))

def textimg(text,color,size=100,font=FONT):
    f=ImageFont.truetype(font,size); bb=f.getbbox(text); im=Image.new('RGBA',(bb[2]-bb[0]+8,bb[3]-bb[1]+8));d=ImageDraw.Draw(im);d.text((4-bb[0],4-bb[1]),text,font=f,fill=color);return im
im=textimg('PocketBook',(133,134,132,255));decal('Front brand',im,(0,-56.8),26,26*im.height/im.width,z=.04)
im=textimg('PocketBook',(157,158,155,255));decal('Rear brand',im,(0,30),43,43*im.height/im.width,'back',-6.27)
im=textimg('Touch Lux 3',(128,129,126,255),font=FONT);decal('Rear model name',im,(0,21.5),36,36*im.height/im.width,'back',-6.28)
im=textimg('CE 0678   EAC',(74,75,74,255));decal('Rear regulatory marks',im,(0,-70),31,31*im.height/im.width,'back')
im=textimg('PocketBook 626',(67,68,67,255));decal('Rear identification',im,(0,-76),20,20*im.height/im.width,'back')
# icons reflect home/back/forward/menu.
for x,kind in [(-36.5,'home'),(-14,'back'),(14,'next'),(36.5,'menu')]:
    im=Image.new('RGBA',(128,128));d=ImageDraw.Draw(im);c=(221,222,218,255)
    if kind=='home':
        d.polygon([(19,60),(64,22),(109,60),(98,60),(98,105),(30,105),(30,60)],fill=c);d.rectangle((55,73,74,105),fill=(0,0,0,0))
    elif kind=='back':d.polygon([(28,64),(91,28),(91,100)],fill=c)
    elif kind=='next':d.polygon([(100,64),(37,28),(37,100)],fill=c)
    else:
        for y in [39,64,89]:d.ellipse((22,y-5,32,y+5),fill=c);d.rounded_rectangle((43,y-4,103,y+4),3,fill=c)
    decal('Key icon '+kind,im,(x,-69.9),3.1,3.1,z=.30)
# Bottom edge: separate physical surface of lower cover lies at y=-87.2.
# place dark recessed port inserts into bottom profile, not holes in the render silhouette.
def port(name,x,w,h,z,color=(13,14,14),r=.4):
    # rectangle in x/z plane with outward -Y normal
    a=rounded(x-w/2,x+w/2,z-h/2,z+h/2,r,n=8)
    depth=-87.23-({'USB rim':.02,'Micro USB opening':.05,'USB tongue':.08,'Power button surround':.02,'Power button':.05}.get(name,.04)); vv=np.array([[a0,depth,a1] for a0,a1 in a]); vv=np.vstack([vv,[x,depth,z]])
    ff=[(len(a),i,(i+1)%len(a)) for i in range(len(a))]
    mesh(name,vv,ff,color,.8)
# bottom rear cover rolls out; port inserts sit on actual lower wall, model a wall strip
# extend the bottom profile at middle (within bottom straight edge).
# Connector wall is part of the rear sidewall above.
port('USB rim',-23,7.8,2.8,-3.8,(72,73,72),.65);port('Micro USB opening',-23,6.7,2.1,-3.8,(12,13,13),.38)
port('USB tongue',-23,4.9,.36,-4.08,(109,110,108),.1)
port('microSD slot',-1,11.3,1.6,-3.8,(12,13,13),.3)
port('Power button surround',22,9,3,-3.8,(16,17,17),1.5)
port('Power button',22,8.1,2.45,-3.8,(56,57,56),1.1)
# Two top-edge accessory slots observed on original.
for x in (-29,29):
    q=rounded(x-2.1,x+2.1,-2.0,-1.05,.25,n=8)
    vv=np.array([[a,87.23,b] for a,b in q]);vv=np.vstack([vv,[x,87.23,-1.525]])
    mesh('Top cover attachment slot',vv,[(len(q),i,(i+1)%len(q)) for i in range(len(q))],(14,15,15),.9)

# save editable mesh to glb; each named component separate, transparent textures retained.
def export():
    scene=trimesh.Scene()
    for p in parts:
        m=trimesh.Trimesh(p['v']/1000,p['f'],process=False)
        if p['tex'] is None:
            mat=PBRMaterial(name=p['name'],baseColorFactor=[*p['color'],255],roughnessFactor=p['rough'],metallicFactor=0,doubleSided=True)
            m.visual=TextureVisuals(material=mat)
        else:
            mat=PBRMaterial(name=p['name'],baseColorTexture=p['tex'],baseColorFactor=[255,255,255,255],roughnessFactor=1,metallicFactor=0,alphaMode='OPAQUE' if p['name']=='Debian E Ink panel' else 'BLEND',doubleSided=True)
            m.visual=TextureVisuals(uv=p['uv'],material=mat)
        scene.add_geometry(m,node_name=p['name'],geom_name=p['name'])
    (OUT/'pb626-model.glb').write_bytes(scene.export(file_type='glb'))

# actual 3D renderer, with studio lighting. Device occupies right half, text is composited.
def render(n=240):
    ren=vtk.vtkRenderer();ren.SetBackground(*(x/255 for x in BG));ren.SetBackgroundAlpha(0)
    win=vtk.vtkRenderWindow();win.SetOffScreenRendering(1);win.SwapBuffersOff();win.SetAlphaBitPlanes(1);win.SetMultiSamples(0);win.SetSize(1200,H*2);win.AddRenderer(ren)
    ren.SetUseFXAA(False);ren.AutomaticLightCreationOff()
    assembly=vtk.vtkAssembly()
    for p in parts:
        points=vtk.vtkPoints();points.SetData(numpy_to_vtk(p['v'].astype(np.float32),deep=True));polys=vtk.vtkCellArray()
        for face in p['f']:polys.InsertNextCell(3,face.tolist())
        pd=vtk.vtkPolyData();pd.SetPoints(points);pd.SetPolys(polys)
        if p['uv'] is not None:pd.GetPointData().SetTCoords(numpy_to_vtk(p['uv'].astype(np.float32),deep=True))
        normals=vtk.vtkPolyDataNormals();normals.SetInputData(pd);normals.ConsistencyOn();normals.SplittingOn();normals.SetFeatureAngle(50);
        if p['name']=='Continuous convex black rear cover':normals.SplittingOff()
        normals.ComputePointNormalsOn();normals.ComputeCellNormalsOff()
        mapper=vtk.vtkPolyDataMapper();mapper.SetInputConnection(normals.GetOutputPort());a=vtk.vtkActor();a.SetMapper(mapper)
        prop=a.GetProperty();prop.SetColor(*(c/255 for c in p['color']));prop.SetInterpolationToPhong();prop.SetAmbient(.32);prop.SetDiffuse(.72);prop.SetSpecular(.15 if p['rough']<.9 else .035);prop.SetSpecularPower(24)
        if p['tex'] is not None:
            im=np.asarray(p['tex'].transpose(Image.Transpose.FLIP_TOP_BOTTOM)).copy();h,w=im.shape[:2];vi=vtk.vtkImageData();vi.SetDimensions(w,h,1);vi.GetPointData().SetScalars(numpy_to_vtk(im.reshape(-1,4),deep=True,array_type=vtk.VTK_UNSIGNED_CHAR));texture=vtk.vtkTexture();texture.SetInputData(vi);texture.InterpolateOn();a.SetTexture(texture);prop.LightingOff()
        if p['name']=='Continuous convex black rear cover':prop.SetSpecular(.11);prop.SetSpecularPower(18)
        if p['name']=='Debian E Ink panel':prop.SetAmbient(.85);prop.SetDiffuse(.20);prop.SetSpecular(0);a.ForceOpaqueOn()
        assembly.AddPart(a)
    ren.AddActor(assembly)
    # camera looks slightly upward to reveal lower edge, orthographic turntable.
    cam=ren.GetActiveCamera();cam.SetPosition(0,-52,600);cam.SetFocalPoint(0,0,0);cam.SetViewUp(0,1,0);cam.ParallelProjectionOn();cam.SetParallelScale(115)
    for pos,intensity in [((-220,300,450),.83),((300,140,280),.32),((100,280,-400),.80),((-250,-90,-200),.37),((60,-450,-130),.47),((0,480,190),.42)]:
        light=vtk.vtkLight();light.SetLightTypeToSceneLight();light.SetPosition(*pos);light.SetFocalPoint(0,0,0);light.SetIntensity(intensity);ren.AddLight(light)
    cam.SetClippingRange(400,800)
    # static left typography, neutral, no extraneous specs.
    base=Image.new('RGB',(W,H),BG);d=ImageDraw.Draw(base)
    font='/usr/share/fonts/opentype/inter/InterDisplay-SemiBold.otf';regular='/usr/share/fonts/opentype/inter/Inter-Regular.otf'
    d.text((92,124),'pb626-linux',font=ImageFont.truetype(font,68),fill=(30,31,31))
    d.text((96,211),'Debian runs natively on PocketBook 626 Plus.',font=ImageFont.truetype(regular,23),fill=(73,75,73))
    d.text((96,245),'Kaarne UI adapts the Linux desktop to E Ink.',font=ImageFont.truetype(regular,23),fill=(73,75,73))
    frame_dir=OUT/'frames';frame_dir.mkdir(exist_ok=True)
    capture=vtk.vtkWindowToImageFilter();capture.SetInput(win);capture.SetInputBufferTypeToRGBA();capture.ReadFrontBufferOff();capture.ShouldRerenderOff()
    for i in range(n):
        phase=math.radians(-39)+2*math.pi*i/n
        angle=math.degrees(phase-.42*math.sin(phase));assembly.SetOrientation(0,angle,0);win.Render();capture.Modified();capture.Update()
        arr=vtk_to_numpy(capture.GetOutput().GetPointData().GetScalars()).reshape(H*2,1200,4)[::-1].copy()
        # transparent rendering: use rgba alpha; background when alpha=0 is irrelevant
        # diagnostic removed
        model=Image.fromarray(arr,'RGBA').resize((600,H),Image.Resampling.LANCZOS);frame=base.copy().convert('RGBA')
        shadow=Image.new('RGBA',(W,H));sd=ImageDraw.Draw(shadow);width=24+99*abs(math.cos(math.radians(angle)));cx=880
        sd.ellipse((cx-width,371,cx+width,386),fill=(0,0,0,65));shadow=shadow.filter(ImageFilter.GaussianBlur(13));frame=Image.alpha_composite(frame,shadow);frame.alpha_composite(model,(580,0));frame.convert('RGB').save(frame_dir/f'{i:04d}.png')
        if i==0:frame.convert('RGB').save(OUT/'header.png')
        if i%30==0: print('frame',i,flush=True)

if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--frames',type=int,default=240);a=ap.parse_args();export();render(a.frames)
