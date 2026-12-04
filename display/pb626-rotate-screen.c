/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Rotate the single virtual X11 output and absolute input coordinates as one
 * server-grab transaction. The E Ink bridge consumes RandR orientation. */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/XInput2.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MAX_TOUCH 32
static const Rotation rotations[]={RR_Rotate_0,RR_Rotate_90,RR_Rotate_180,RR_Rotate_270};
static const float matrix[4][9]={
    {1,0,0,0,1,0,0,0,1},
    {0,1,0,-1,0,1,0,0,1},
    {-1,0,1,0,-1,1,0,0,1},
    {0,-1,1,1,0,0,0,0,1}
};
static void multiply(float out[9],const float a[9],const float b[9]){
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        out[3*i+j]=0;for(int k=0;k<3;k++)out[3*i+j]+=a[3*i+k]*b[3*k+j];
    }
}
static void touch_matrix(float out[9],int old,int next,const float original[9]){
    float delta[9];multiply(delta,matrix[next],matrix[(4-old)%4]);multiply(out,delta,original);
}
static int rotation_index(Rotation r){
    for(int i=0;i<4;i++)if(r==rotations[i])return i;
    return -1;
}
static int xerror;
static int on_error(Display *d,XErrorEvent *e){(void)d;xerror=e->error_code;return 0;}
typedef struct {int id;float before[9],after[9];} Touch;
static bool collect_touch(Display *d,int old,int next,Touch touches[MAX_TOUCH],int *count,Atom *prop,Atom *floating){
    int major=2,minor=2;
    if(XIQueryVersion(d,&major,&minor)!=Success||major<2)return false;
    *prop=XInternAtom(d,"Coordinate Transformation Matrix",True);
    *floating=XInternAtom(d,"FLOAT",True);
    int n=0;XIDeviceInfo *devices=XIQueryDevice(d,XIAllDevices,&n);
    if(!devices)return false;
    bool ok=true;*count=0;
    for(int i=0;i<n&&ok;i++){
        XIDeviceInfo *dev=&devices[i];
        if(dev->use!=XISlavePointer&&dev->use!=XIFloatingSlave)continue;
        bool absolute=false,direct=false;
        for(int j=0;j<dev->num_classes;j++){
            XIAnyClassInfo *cls=dev->classes[j];
            if(cls->type==XITouchClass&&((XITouchClassInfo *)cls)->mode==XIDirectTouch)direct=true;
            if(cls->type==XIValuatorClass&&((XIValuatorClassInfo *)cls)->mode==XIModeAbsolute)absolute=true;
        }
        if(!direct&&!absolute)continue;
        if(!*prop||!*floating||*count==MAX_TOUCH){ok=false;break;}
        Atom actual;int format;unsigned long items,remaining;unsigned char *data=NULL;
        if(XIGetProperty(d,dev->deviceid,*prop,0,9,False,*floating,&actual,&format,&items,&remaining,&data)!=Success||
           actual!=*floating||format!=32||items!=9||remaining||!data){
            if(data)XFree(data);
            ok=false;break;
        }
        Touch *t=&touches[(*count)++];t->id=dev->deviceid;memcpy(t->before,data,sizeof t->before);XFree(data);
        for(int j=0;j<9;j++)if(!isfinite(t->before[j]))ok=false;
        touch_matrix(t->after,old,next,t->before);
    }
    XIFreeDeviceInfo(devices);return ok;
}
static bool set_touch(Display *d,const Touch *t,int count,Atom prop,Atom floating,bool restore){
    xerror=0;
    for(int i=0;i<count;i++){
        /* XInput2's API takes a mutable buffer even for a property write. */
        float values[9];
        memcpy(values,restore?t[i].before:t[i].after,sizeof values);
        XIChangeProperty(d,t[i].id,prop,floating,32,PropModeReplace,(unsigned char *)values,9);
    }
    XSync(d,False);return !xerror;
}
typedef struct {RRCrtc crtc;RROutput output;RRMode mode;int w,h,mmw,mmh,old;Rotation supported;} ScreenState;
static bool get_screen(Display *d,Window root,ScreenState *s){
    XRRScreenResources *res=XRRGetScreenResourcesCurrent(d,root);
    if(!res)return false;
    int count=0;bool ok=false;*s=(ScreenState){0};
    for(int i=0;i<res->ncrtc;i++){
        XRRCrtcInfo *ci=XRRGetCrtcInfo(d,res,res->crtcs[i]);if(!ci)continue;
        if(ci->mode!=None&&ci->noutput){
            count++;
            if(ci->noutput==1&&ci->x==0&&ci->y==0){
                s->crtc=res->crtcs[i];s->output=ci->outputs[0];s->mode=ci->mode;
                s->old=rotation_index(ci->rotation);s->supported=ci->rotations;
                for(int m=0;m<res->nmode;m++)if(res->modes[m].id==ci->mode){
                    s->w=(int)res->modes[m].width;s->h=(int)res->modes[m].height;
                }
            }
        }
        XRRFreeCrtcInfo(ci);
    }
    XRRFreeScreenResources(res);
    int screen=DefaultScreen(d);XWindowAttributes wa;
    if(count==1&&s->crtc&&s->old>=0&&s->w==760&&s->h==1024&&XGetWindowAttributes(d,root,&wa)){
        int expected_w=s->old%2?s->h:s->w,expected_h=s->old%2?s->w:s->h;
        if(wa.width==expected_w&&wa.height==expected_h){
            s->mmw=DisplayWidthMM(d,screen);s->mmh=DisplayHeightMM(d,screen);
            if(s->mmw<=0||s->mmh<=0){s->mmw=s->old%2?122:90;s->mmh=s->old%2?90:122;}
            ok=true;
        }
    }
    return ok;
}
static bool configure(Display *d,Window root,const ScreenState *s,int rotation){
    XRRScreenResources *r=XRRGetScreenResourcesCurrent(d,root);if(!r)return false;
    xerror=0;
    Status status=XRRSetCrtcConfig(d,r,s->crtc,CurrentTime,0,0,None,RR_Rotate_0,NULL,0);
    XRRFreeScreenResources(r);XSync(d,False);
    if(status!=RRSetConfigSuccess||xerror)return false;
    int w=rotation%2?s->h:s->w,h=rotation%2?s->w:s->h;
    bool swap=(rotation%2)!=(s->old%2);
    XRRSetScreenSize(d,root,w,h,swap?s->mmh:s->mmw,swap?s->mmw:s->mmh);
    XSync(d,False);if(xerror)return false;
    r=XRRGetScreenResourcesCurrent(d,root);if(!r)return false;
    RROutput out=s->output;
    status=XRRSetCrtcConfig(d,r,s->crtc,CurrentTime,0,0,s->mode,rotations[rotation],&out,1);
    XRRFreeScreenResources(r);XSync(d,False);
    if(status!=RRSetConfigSuccess||xerror)return false;
    ScreenState after;
    return get_screen(d,root,&after)&&after.old==rotation;
}
static int self_test(void){
    for(int a=0;a<4;a++)for(int b=0;b<4;b++){
        float tmp[9],undo[9];
        touch_matrix(tmp,a,b,matrix[a]);
        for(int j=0;j<9;j++)if(tmp[j]!=matrix[b][j])return 1;
        touch_matrix(undo,b,a,tmp);
        for(int j=0;j<9;j++)if(undo[j]!=matrix[a][j])return 1;
    }
    /* Physical top-left maps to the corresponding logical screen corner. */
    if(matrix[1][2]!=0||matrix[1][5]!=1||matrix[3][2]!=1||matrix[3][5]!=0)return 1;
    puts("All orientation and inverse touch transformations: OK");return 0;
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return self_test();
    if(argc!=2||strcmp(argv[1],"next"))return 2;
    Display *d=XOpenDisplay(NULL);if(!d)return 1;
    Window root=DefaultRootWindow(d);ScreenState state;
    int event,error,major=1,minor=3,rc=1;
    if(!XRRQueryExtension(d,&event,&error)||!XRRQueryVersion(d,&major,&minor)||major<1||(major==1&&minor<2)){XCloseDisplay(d);return 1;}
    XSetErrorHandler(on_error);XGrabServer(d);
    if(!get_screen(d,root,&state))goto done;
    int next=(state.old+1)%4;
    if(!(state.supported&rotations[next]))goto done;
    Touch touches[MAX_TOUCH];int count=0;Atom prop,floating;
    if(!collect_touch(d,state.old,next,touches,&count,&prop,&floating))goto done;
    if(!configure(d,root,&state,next)||!set_touch(d,touches,count,prop,floating,false)){
        bool screen_ok=configure(d,root,&state,state.old);
        bool input_ok=set_touch(d,touches,count,prop,floating,true);
        rc=screen_ok&&input_ok?1:3;goto done;
    }
    rc=0;
done:XUngrabServer(d);XSync(d,False);XCloseDisplay(d);return rc;
}
