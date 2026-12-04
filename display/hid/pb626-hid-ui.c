/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Native, manual USB peripheral UI. The system keyboard is compiled from the
 * very same pinned source, with only the output sink changed in HID mode. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <math.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool pb_keyboard_key(int fd,unsigned code,bool shift,bool altgr);
#define main pb_local_keyboard_main
#include "hid-keyboard.c"
#undef main

enum { MODE_KEYBOARD, MODE_PAD, MODE_GAME };
enum { AREA_EXIT=-2, AREA_NONE=-1, AREA_PAD=0, AREA_LEFT=1, AREA_RIGHT=2,
       AREA_DPAD=3, AREA_GAME=10 };
typedef struct { bool active; unsigned id; int area; double x,y,sx,sy; uint64_t at; bool tap; } Contact;
typedef struct {
    Display *d; Window root,win; KuCanvas ui; Keyboard keyboard;
    Atom physical,active; Window old_focus;
    int mode,w,h,fd,lease,guard_status;pid_t guard;
    char state[256];bool ready,configured,quit,failed,direct;
    uint64_t deadline;int xi;
    KuRect exit,pad,left,right,dpad,game[8]; Contact t[2];
    int sensitivity,acceleration,scroll,pinch,pages,map[10];
    unsigned phys,mouse_buttons,game_buttons; int gx,gy,gesture;
    double dx,dy,wheel,pair_y,pair_dist;
    uint64_t pair_at;
} Hid;
static volatile sig_atomic_t stopped;
static bool write_failed;
static uint64_t now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void stop_signal(int sig){(void)sig;stopped=1;}
static int bound(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static bool report(int fd,const unsigned char *data,size_t size){
    if(fd<0)return false;
    struct pollfd p={fd,POLLOUT,0};int rc;
    do rc=poll(&p,1,80);while(rc<0&&errno==EINTR&&!stopped);
    if(rc>0&&(p.revents&POLLOUT)&&write(fd,data,size)==(ssize_t)size)return true;
    write_failed=true;return false;
}
static unsigned usage(unsigned code){
    /* Linux evdev keycode +8 is the Xorg evdev mapping used by this reader. */
    static const unsigned char table[256]={
        [KEY_A]=4,[KEY_B]=5,[KEY_C]=6,[KEY_D]=7,[KEY_E]=8,[KEY_F]=9,[KEY_G]=10,
        [KEY_H]=11,[KEY_I]=12,[KEY_J]=13,[KEY_K]=14,[KEY_L]=15,[KEY_M]=16,[KEY_N]=17,
        [KEY_O]=18,[KEY_P]=19,[KEY_Q]=20,[KEY_R]=21,[KEY_S]=22,[KEY_T]=23,[KEY_U]=24,
        [KEY_V]=25,[KEY_W]=26,[KEY_X]=27,[KEY_Y]=28,[KEY_Z]=29,
        [KEY_1]=30,[KEY_2]=31,[KEY_3]=32,[KEY_4]=33,[KEY_5]=34,[KEY_6]=35,
        [KEY_7]=36,[KEY_8]=37,[KEY_9]=38,[KEY_0]=39,[KEY_ENTER]=40,[KEY_ESC]=41,
        [KEY_BACKSPACE]=42,[KEY_TAB]=43,[KEY_SPACE]=44,[KEY_MINUS]=45,[KEY_EQUAL]=46,
        [KEY_LEFTBRACE]=47,[KEY_RIGHTBRACE]=48,[KEY_BACKSLASH]=49,[KEY_SEMICOLON]=51,
        [KEY_APOSTROPHE]=52,[KEY_GRAVE]=53,[KEY_COMMA]=54,[KEY_DOT]=55,[KEY_SLASH]=56,
        [KEY_CAPSLOCK]=57,[KEY_F1]=58,[KEY_F2]=59,[KEY_F3]=60,[KEY_F4]=61,
        [KEY_F5]=62,[KEY_F6]=63,[KEY_F7]=64,[KEY_F8]=65,[KEY_F9]=66,[KEY_F10]=67,
        [KEY_F11]=68,[KEY_F12]=69,[KEY_INSERT]=73,[KEY_HOME]=74,[KEY_PAGEUP]=75,
        [KEY_DELETE]=76,[KEY_END]=77,[KEY_PAGEDOWN]=78,[KEY_RIGHT]=79,[KEY_LEFT]=80,
        [KEY_DOWN]=81,[KEY_UP]=82,[KEY_102ND]=100
    };
    return code>=8&&code-8<sizeof table?table[code-8]:0;
}
static bool key_tap(int fd,unsigned key,unsigned mod){
    if(!key||key>101)return false;
    unsigned char press[8]={(unsigned char)mod,0,(unsigned char)key},zero[8]={0};
    return report(fd,press,sizeof press)&&report(fd,zero,sizeof zero);
}
static bool pb_keyboard_key(int fd,unsigned code,bool shift,bool altgr){
    unsigned key=usage(code);
    return key&&key_tap(fd,key,(shift?2u:0u)|(altgr?64u:0u));
}
static void load_prefs(Hid *h){
    const char *name=h->mode==MODE_KEYBOARD?"hid-keyboard":h->mode==MODE_PAD?"hid-touchpad":"hid-controller";
    char *path=g_build_filename(g_get_user_config_dir(),"kaarne",name,NULL);
    FILE *f=fopen(path,"r");g_free(path);
    h->sensitivity=100;h->acceleration=50;h->scroll=4;h->pinch=1;h->pages=1;
    for(int i=0;i<10;i++)h->map[i]=i+1;
    if(!f)return;
    int v[10],n=h->mode==MODE_KEYBOARD?1:h->mode==MODE_PAD?5:10;
    int count=0;while(count<n&&fscanf(f,"%d",&v[count])==1)count++;
    fclose(f);if(count!=n)return;
    if(h->mode==MODE_KEYBOARD)h->pages=bound(v[0],0,2);
    else if(h->mode==MODE_PAD){h->sensitivity=bound(v[0],25,300);h->acceleration=bound(v[1],0,200);
        h->scroll=bound(v[2],1,10);h->pinch=v[3]==1;h->pages=bound(v[4],0,3);}
    else for(int i=0;i<10;i++)h->map[i]=bound(v[i],0,16);
}
static bool lease_start(Hid *h,const char *profile){
    int in[2],out[2];
    if(pipe2(in,O_CLOEXEC)<0)return false;
    if(pipe2(out,O_CLOEXEC)<0){close(in[0]);close(in[1]);return false;}
    pid_t p=fork();
    if(p==0){
        if(dup2(in[0],STDIN_FILENO)<0||dup2(out[1],STDOUT_FILENO)<0)_exit(126);
        close(in[0]);close(in[1]);close(out[0]);close(out[1]);
        execl("/usr/bin/doas","doas","-n","/usr/libexec/pb626/button-actions/control","operation","hid-session",profile,(char *)NULL);
        _exit(127);
    }
    close(in[0]);close(out[1]);
    if(p<0){close(in[1]);close(out[0]);return false;}
    h->guard=p;h->lease=in[1];
    struct pollfd f={out[0],POLLIN|POLLHUP,0};
    char response[320]={0};size_t n=0;uint64_t deadline=now()+22000;
    while(n+1<sizeof response&&now()<deadline&&!stopped){
        if(poll(&f,1,100)<=0)continue;
        ssize_t z=read(out[0],response+n,sizeof response-1-n);
        if(z<=0)break;
        n+=(size_t)z;response[n]=0;if(strchr(response,'\n'))break;
    }
    close(out[0]);char node[64],state[256],extra;
    if(sscanf(response,"%63s %255s %c",node,state,&extra)!=2||
       strncmp(node,"/dev/hidg",9)||!node[9]||strspn(node+9,"0123456789")!=strlen(node+9)||
       strncmp(state,"/sys/class/udc/",15)||!g_str_has_suffix(state,"/state"))return false;
    h->fd=open(node,O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    struct stat st;
    if(h->fd<0||fstat(h->fd,&st)<0||!S_ISCHR(st.st_mode))return false;
    g_strlcpy(h->state,state,sizeof h->state);h->deadline=now()+30000;return true;
}
static bool usb_configured(Hid *h){
    char s[40];FILE *f=fopen(h->state,"r");
    if(!f)return false;
    bool ok=fgets(s,sizeof s,f)&&!strcmp(s,"configured\n");fclose(f);return ok;
}
static bool mouse(Hid *h,unsigned buttons,int x,int y,int scroll){
    unsigned char r[5]={1,(unsigned char)(buttons&31),(unsigned char)bound(x,-127,127),
        (unsigned char)bound(y,-127,127),(unsigned char)bound(scroll,-127,127)};
    return report(h->fd,r,sizeof r);
}
static void neutral(Hid *h){
    if(h->fd<0||!h->configured)return;
    unsigned char r[9]={0};
    if(h->mode==MODE_PAD){mouse(h,0,0,0,0);r[0]=2;report(h->fd,r,9);}
    else report(h->fd,r,h->mode==MODE_KEYBOARD?8:4);
}
static void game_report(Hid *h){
    unsigned char r[4]={(unsigned char)h->gx,(unsigned char)h->gy,(unsigned char)h->game_buttons,(unsigned char)(h->game_buttons>>8)};
    report(h->fd,r,sizeof r);
}
static unsigned mapped(Hid *h,int n){return n>=0&&n<10&&h->map[n]>0?1u<<(h->map[n]-1):0;}
static void sync_buttons(Hid *h){
    if(h->mode==MODE_PAD){
        unsigned b=h->pages==1?h->phys:h->pages==3?h->phys<<3:0;
        for(int i=0;i<2;i++)if(h->t[i].active){
            if(h->t[i].area==AREA_LEFT)b|=1;
            if(h->t[i].area==AREA_RIGHT)b|=2;
        }
        if(b!=h->mouse_buttons){h->mouse_buttons=b;if(h->configured)mouse(h,b,0,0,0);}
    }else if(h->mode==MODE_GAME){
        unsigned b=(h->phys&1?mapped(h,8):0)|(h->phys&2?mapped(h,9):0);int x=0,y=0;
        for(int i=0;i<2;i++)if(h->t[i].active){
            Contact *t=&h->t[i];
            if(t->area==AREA_DPAD){
                int cx=h->dpad.x+h->dpad.w/2,cy=h->dpad.y+h->dpad.h/2;
                int dead=h->dpad.w/7;
                x=t->x<cx-dead?-127:t->x>cx+dead?127:0;
                y=t->y<cy-dead?-127:t->y>cy+dead?127:0;
            }else if(t->area>=AREA_GAME)b|=mapped(h,t->area-AREA_GAME);
        }
        if(b!=h->game_buttons||x!=h->gx||y!=h->gy){
            h->game_buttons=b;h->gx=x;h->gy=y;if(h->configured)game_report(h);
        }
    }
}
static int pad_points(Hid *h,double *x,double *y,double *distance){
    Contact *p[2];int n=0;for(int i=0;i<2;i++)if(h->t[i].active&&h->t[i].area==AREA_PAD)p[n++]=&h->t[i];
    *x=*y=*distance=0;
    if(n){*x=p[0]->x;*y=p[0]->y;}
    if(n==2){*x=(*x+p[1]->x)/2;*y=(*y+p[1]->y)/2;*distance=hypot(p[0]->x-p[1]->x,p[0]->y-p[1]->y);}
    return n;
}
static int take_delta(double *x){
    int n=bound((int)*x,-127,127);*x-=n;return n;
}
static void pad_motion(Hid *h,int n,double x,double y,double dist,double nx,double ny,double nd){
    if(!h->configured)return;
    double dx=nx-x,dy=ny-y,dd=nd-dist;
    if(n==1){
        double scale=h->sensitivity/100.0*(1.0+h->acceleration/100.0*fmin(hypot(dx,dy)/40.0,1.0));
        h->dx+=dx*scale;h->dy+=dy*scale;
        int a=take_delta(&h->dx),b=take_delta(&h->dy);if(a||b)mouse(h,h->mouse_buttons,a,b,0);
    }else if(n==2){
        if(!h->gesture){
            /* Let both contacts update before deciding; sequential XI events
               from a single frame otherwise look like a false pinch. */
            dy=ny-h->pair_y;dd=nd-h->pair_dist;
            if(now()-h->pair_at<40||fabs(dd)+fabs(dy)<6.0)return;
            h->gesture=h->pinch&&fabs(dd)>fabs(dy)*1.6?2:1;
        }
        h->wheel+=(h->gesture==2?dd:-dy)*h->scroll/80.0;
        int w=take_delta(&h->wheel);if(!w)return;
        if(h->gesture==2){
            unsigned char mod[9]={2,1},zero[9]={2};
            if(report(h->fd,mod,sizeof mod))mouse(h,h->mouse_buttons,0,0,w);
            report(h->fd,zero,sizeof zero);
        }else mouse(h,h->mouse_buttons,0,0,w);
    }
}
static int region(Hid *h,double x,double y){
    if(ku_contains(h->exit,(int)x,(int)y))return AREA_EXIT;
    if(h->mode==MODE_PAD){
        if(ku_contains(h->left,(int)x,(int)y))return AREA_LEFT;
        if(ku_contains(h->right,(int)x,(int)y))return AREA_RIGHT;
        if(ku_contains(h->pad,(int)x,(int)y))return AREA_PAD;
    }else if(h->mode==MODE_GAME){
        if(ku_contains(h->dpad,(int)x,(int)y))return AREA_DPAD;
        for(int i=0;i<8;i++)if(ku_contains(h->game[i],(int)x,(int)y))return AREA_GAME+i;
    }
    return AREA_NONE;
}
static void touch(Hid *h,unsigned id,int kind,double x,double y){
    int j=-1;for(int i=0;i<2;i++)if(h->t[i].active&&h->t[i].id==id)j=i;
    if(kind==0){
        if(j>=0)return;
        for(int i=0;i<2;i++)if(!h->t[i].active){j=i;break;}
        if(j<0)return;
        if(!h->configured&&region(h,x,y)!=AREA_EXIT)return;
        h->t[j]=(Contact){.active=true,.id=id,.area=region(h,x,y),.x=x,.y=y,.sx=x,.sy=y,.at=now(),.tap=true};
        if(h->t[1-j].active){h->t[j].tap=h->t[1-j].tap=false;}
        h->dx=h->dy=h->wheel=0;h->gesture=0;
        double cx;if(pad_points(h,&cx,&h->pair_y,&h->pair_dist)==2)h->pair_at=now();
        sync_buttons(h);return;
    }
    if(j<0)return;
    Contact *t=&h->t[j];double ox,oy,od,nx,ny,nd;
    int n=pad_points(h,&ox,&oy,&od);
    if(t->area==AREA_EXIT&&!ku_contains(h->exit,(int)x,(int)y))t->area=AREA_NONE;
    t->x=x;t->y=y;
    if(hypot(t->x-t->sx,t->y-t->sy)>8)t->tap=false;
    if(kind==1){
        if(h->mode==MODE_PAD&&t->area==AREA_PAD&&n==pad_points(h,&nx,&ny,&nd))pad_motion(h,n,ox,oy,od,nx,ny,nd);
        sync_buttons(h);return;
    }
    bool click=t->area==AREA_PAD&&t->tap&&n==1&&now()-t->at<250&&!h->mouse_buttons;
    if(t->area==AREA_EXIT&&now()-t->at>=650)h->quit=true;
    t->active=false;h->gesture=0;h->dx=h->dy=h->wheel=0;sync_buttons(h);
    if(click&&h->configured){mouse(h,1,0,0,0);mouse(h,0,0,0,0);}
}
static void physical(Hid *h,long k,long v){
    if(k==-1){h->phys=0;sync_buttons(h);return;}
    if(k==2||k==3){if(v==1)h->quit=true;return;}
    if(k<0||k>1||v<0||v>2||!h->configured)return;
    if(v==0)h->phys&=~(1u<<k);else h->phys|=1u<<k;
    if(h->mode==MODE_KEYBOARD&&v&&h->pages)
        key_tap(h->fd,h->pages==1?(k?78:75):(k?79:80),0);
    else if(h->mode==MODE_PAD&&h->pages==2&&v)mouse(h,h->mouse_buttons,0,0,k?-1:1);
    else sync_buttons(h);
}
static void layout(Hid *h){
    h->exit=(KuRect){12,8,80,64};
    h->pad=(KuRect){24,88,h->w-48,h->h-224};
    int half=(h->w-56)/2;
    h->left=(KuRect){24,h->h-124,half,100};
    h->right=(KuRect){32+half,h->h-124,h->w-56-half,100};
    int top=h->w<=h->h?MAX(88,h->h-MAX(360,h->h*55/100)):88;
    int space=h->h-top-24;
    int size=MAX(96,MIN((h->w-88)/2,space-160));
    int cell=size/3,gap=8;
    h->dpad=(KuRect){24,top+72+MAX(0,(space-144-size)/2),size,size};
    int xx=h->w-24-size,yy=h->dpad.y;
    h->game[0]=(KuRect){xx+cell,yy+2*cell,cell-gap,cell-gap};
    h->game[1]=(KuRect){xx+2*cell,yy+cell,cell-gap,cell-gap};
    h->game[2]=(KuRect){xx,yy+cell,cell-gap,cell-gap};
    h->game[3]=(KuRect){xx+cell,yy,cell-gap,cell-gap};
    h->game[4]=(KuRect){24,top,half,64};h->game[5]=(KuRect){32+half,top,h->w-56-half,64};
    h->game[6]=(KuRect){24,h->h-88,half,64};h->game[7]=(KuRect){32+half,h->h-88,h->w-56-half,64};
    if(h->mode==MODE_KEYBOARD){
        Keyboard *k=&h->keyboard;int height=h->w>h->h?h->h-80:MAX(200,h->h*k->height/100);
        height=MIN(height,h->h-80);
        k->bounds=(KuRect){0,0,h->w,height};
        XMoveResizeWindow(h->d,k->window,0,h->h-height,(unsigned)h->w,(unsigned)height);
        draw(k);
    }
}
static bool russian(void){const char *s=getenv("LANGUAGE");if(!s||!*s)s=setlocale(LC_MESSAGES,NULL);return s&&!strncmp(s,"ru",2);}
static const char *tr(const char *en,const char *ru){return russian()?ru:en;}
static void render(Hid *h){
    KuCanvas *u=&h->ui;ku_clear(u,(KuRect){0,0,h->w,h->h});
    ku_text(u,h->exit,KU_TITLE,KU_MUTED,"‹",true);
    ku_text(u,(KuRect){104,8,h->w-128,64},KU_TITLE,KU_INK,
        h->mode==MODE_KEYBOARD?tr("Keyboard","Клавиатура"):h->mode==MODE_PAD?tr("Touchpad","Тачпад"):tr("Controller","Контроллер"),false);
    if(!h->configured){
        ku_text(u,(KuRect){24,100,h->w-48,64},KU_BODY,KU_MUTED,h->failed?tr("USB connection failed","Не удалось подключить USB"):tr("Connect USB to a computer","Подключи USB к компьютеру"),true);
    }else if(h->mode==MODE_PAD){
        ku_surface(u,h->pad,12,KU_PAPER,KU_LINE,2);
        ku_button(u,h->left,tr("Left","ЛКМ"),KU_SECONDARY_BUTTON,0);
        ku_button(u,h->right,tr("Right","ПКМ"),KU_SECONDARY_BUTTON,0);
    }else if(h->mode==MODE_GAME){
        int z=h->dpad.w/3;KuRect d=h->dpad;
        for(int y=0;y<3;y++)for(int x=0;x<3;x++)if(x==1||y==1){
            KuRect b={d.x+x*z,d.y+y*z,z-4,z-4};
            ku_button(u,b,x==0?"←":x==2?"→":y==0?"↑":y==2?"↓":"",KU_SECONDARY_BUTTON,0);
        }
        const char *labels[]={"A","B","X","Y","L","R","Start","Select"};
        for(int i=0;i<8;i++)ku_button(u,h->game[i],labels[i],KU_SECONDARY_BUTTON,h->map[i]?0:KU_UNAVAILABLE);
    }else if(h->w<=h->h){
        ku_text(u,(KuRect){24,104,h->w-48,64},KU_SECONDARY,KU_MUTED,
            tr("Use the same keyboard layout on the computer","Выбери ту же раскладку на компьютере"),true);
    }
    if(h->mode==MODE_KEYBOARD&&h->keyboard.window){
        if(h->configured){XMapRaised(h->d,h->keyboard.window);draw(&h->keyboard);}
        else XUnmapWindow(h->d,h->keyboard.window);
    }
    XFlush(h->d);
}
static bool setup(Hid *h){
    h->d=XOpenDisplay(NULL);if(!h->d)return false;
    XSetErrorHandler(window_error);
    int sc=DefaultScreen(h->d);h->root=RootWindow(h->d,sc);
    h->w=DisplayWidth(h->d,sc);h->h=DisplayHeight(h->d,sc);
    if(h->w<360||h->h<360)return false;
    XSetWindowAttributes a={.override_redirect=True,.background_pixel=WhitePixel(h->d,sc)};
    h->win=XCreateWindow(h->d,h->root,0,0,(unsigned)h->w,(unsigned)h->h,0,CopyFromParent,InputOutput,CopyFromParent,CWOverrideRedirect|CWBackPixel,&a);
    XStoreName(h->d,h->win,"PocketBook HID");
    XSelectInput(h->d,h->win,ExposureMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask|FocusChangeMask|KeyPressMask|KeyReleaseMask|StructureNotifyMask);
    XSelectInput(h->d,h->root,StructureNotifyMask);
    if(!ku_open(&h->ui,h->d,h->win,DefaultVisual(h->d,sc),DefaultColormap(h->d,sc)))return false;
    ku_theme(&h->ui,0);
    h->physical=XInternAtom(h->d,"_LINUX_DESKTOP_BUTTON",False);
    h->active=XInternAtom(h->d,"_PB626_HID_ACTIVE",False);
    unsigned long yes=1;XChangeProperty(h->d,h->win,h->active,XA_CARDINAL,32,PropModeReplace,(unsigned char *)&yes,1);
    int revert;XGetInputFocus(h->d,&h->old_focus,&revert);
    if(h->mode==MODE_KEYBOARD){
        Keyboard *k=&h->keyboard;k->display=h->d;k->root=h->root;k->hid_mode=true;k->hid_fd=-1;k->visible=true;
        k->window=XCreateSimpleWindow(h->d,h->win,0,0,1,1,0,0,WhitePixel(h->d,sc));
        XSelectInput(h->d,k->window,ExposureMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask);
        if(!ku_open(&k->canvas,h->d,k->window,DefaultVisual(h->d,sc),DefaultColormap(h->d,sc)))return false;
        reload_map(k);preferences(k);ku_theme(&k->canvas,0);
    }else{
        int ev,err,major=2,minor=2;
        if(XQueryExtension(h->d,"XInputExtension",&h->xi,&ev,&err)&&XIQueryVersion(h->d,&major,&minor)==Success&&(major>2||(major==2&&minor>=2))){
            int n=0;XIDeviceInfo *devices=XIQueryDevice(h->d,XIAllDevices,&n);
            for(int i=0;devices&&i<n;i++)for(int j=0;j<devices[i].num_classes;j++){
                XIAnyClassInfo *c=devices[i].classes[j];
                if(c->type==XITouchClass&&((XITouchClassInfo *)c)->mode==XIDirectTouch)h->direct=true;
            }
            if(devices)XIFreeDeviceInfo(devices);
            if(h->direct){
                unsigned char bits[XIMaskLen(XI_TouchEnd)]={0};
                XISetMask(bits,XI_TouchBegin);XISetMask(bits,XI_TouchUpdate);XISetMask(bits,XI_TouchEnd);
                XIEventMask mask={XIAllMasterDevices,sizeof bits,bits};
                if(XISelectEvents(h->d,h->win,&mask,1)!=Success)return false;
            }
        }
    }
    layout(h);XMapRaised(h->d,h->win);XSetInputFocus(h->d,h->win,RevertToPointerRoot,CurrentTime);
    XSync(h->d,False);render(h);return true;
}
static void events(Hid *h){
    while(XPending(h->d)){
        XEvent e;XNextEvent(h->d,&e);
        if(e.type==ConfigureNotify&&e.xconfigure.window==h->root){
            if(e.xconfigure.width!=h->w||e.xconfigure.height!=h->h){
                neutral(h);memset(h->t,0,sizeof h->t);h->phys=h->mouse_buttons=h->game_buttons=0;h->gx=h->gy=0;
                h->w=e.xconfigure.width;h->h=e.xconfigure.height;
                if(h->w<360||h->h<360){h->quit=true;continue;}
                if(h->mode==MODE_KEYBOARD)clear_press(&h->keyboard);
                XMoveResizeWindow(h->d,h->win,0,0,(unsigned)h->w,(unsigned)h->h);layout(h);render(h);
            }
        }else if(e.type==ClientMessage&&e.xclient.message_type==h->physical&&e.xclient.format==32)physical(h,e.xclient.data.l[0],e.xclient.data.l[1]);
        else if(e.type==FocusOut&&e.xfocus.window==h->win)h->quit=true;
        else if(e.type==UnmapNotify&&e.xunmap.window==h->win)h->quit=true;
        else if(e.type==KeyPress){KeySym sym=XLookupKeysym(&e.xkey,0);
            if(sym==XK_Escape||sym==XK_Home||sym==XK_Menu)h->quit=true;
            else if(sym==XK_Page_Up||sym==XK_Page_Down)physical(h,sym==XK_Page_Down,1);
        }else if(e.type==KeyRelease){KeySym sym=XLookupKeysym(&e.xkey,0);if(sym==XK_Page_Up||sym==XK_Page_Down)physical(h,sym==XK_Page_Down,0);}
        else if(h->mode==MODE_KEYBOARD&&e.xany.window==h->keyboard.window){
            if(h->configured)process(&h->keyboard,&e);
        }else if(e.type==Expose&&e.xexpose.window==h->win&&e.xexpose.count==0)render(h);
        else if(h->direct&&e.type==GenericEvent&&e.xcookie.extension==h->xi&&XGetEventData(h->d,&e.xcookie)){
            if(e.xcookie.evtype==XI_TouchBegin||e.xcookie.evtype==XI_TouchUpdate||e.xcookie.evtype==XI_TouchEnd){
                XIDeviceEvent *v=e.xcookie.data;
                touch(h,(unsigned)v->detail,e.xcookie.evtype==XI_TouchBegin?0:e.xcookie.evtype==XI_TouchEnd?2:1,v->event_x,v->event_y);
            }
            XFreeEventData(h->d,&e.xcookie);
        }else if(!h->direct&&e.xany.window==h->win){
            if(e.type==ButtonPress&&e.xbutton.button==Button1)touch(h,1,0,e.xbutton.x,e.xbutton.y);
            else if(e.type==MotionNotify)touch(h,1,1,e.xmotion.x,e.xmotion.y);
            else if(e.type==ButtonRelease&&e.xbutton.button==Button1)touch(h,1,2,e.xbutton.x,e.xbutton.y);
        }
    }
}
static void cleanup(Hid *h){
    if(h->mode==MODE_KEYBOARD)clear_press(&h->keyboard);
    neutral(h);
    if(h->fd>=0)close(h->fd);
    if(h->lease>=0)close(h->lease); /* root lease restores idle mode on EOF */
    if(h->guard>0){
        uint64_t end=now()+2500;int status;
        while(waitpid(h->guard,&status,WNOHANG)==0&&now()<end){struct timespec t={0,20000000};nanosleep(&t,NULL);}
    }
    if(h->d){
        Window focus;int revert;XGetInputFocus(h->d,&focus,&revert);
        if(focus==h->win&&h->old_focus>PointerRoot){
            XWindowAttributes a;if(XGetWindowAttributes(h->d,h->old_focus,&a)&&a.map_state==IsViewable)
                XSetInputFocus(h->d,h->old_focus,RevertToPointerRoot,CurrentTime);
        }
        if(h->win)XDestroyWindow(h->d,h->win);
        XCloseDisplay(h->d);
    }
}
static bool within(KuRect r,int w,int h){return r.x>=0&&r.y>=0&&r.w>=64&&r.h>=64&&r.x+r.w<=w&&r.y+r.h<=h;}
static int layout_test(void){
    for(int mode=0;mode<3;mode++){
        Hid h={.fd=-1,.lease=-1,.mode=mode};
        load_prefs(&h);
        if(!setup(&h)){cleanup(&h);return 1;}
        h.configured=true;render(&h);XSync(h.d,False);
        bool ok=within(h.exit,h.w,h.h);
        if(mode==MODE_PAD){
            KuRect areas[]={h.exit,h.pad,h.left,h.right};
            for(int i=0;i<4;i++){ok=ok&&within(areas[i],h.w,h.h);
                for(int j=0;j<i;j++){KuRect q=ku_intersect(areas[i],areas[j]);ok=ok&&(!q.w||!q.h);}}
        }else if(mode==MODE_GAME){
            KuRect areas[10]={h.exit,h.dpad};
            memcpy(areas+2,h.game,sizeof h.game);
            for(int i=0;i<10;i++){ok=ok&&within(areas[i],h.w,h.h);
                for(int j=0;j<i;j++){KuRect q=ku_intersect(areas[i],areas[j]);ok=ok&&(!q.w||!q.h);}}
        }else{
            Keyboard *k=&h.keyboard;
            ok=ok&&k->count>0&&k->bounds.h<=h.h-80&&k->bounds.w==h.w;
            if(h.w>h.h)ok=ok&&k->bounds.h==h.h-80;
        }
        /* The exit target must not arm on a slide into it. */
        touch(&h,99,0,h.exit.x+h.exit.w+5,h.exit.y+8);
        touch(&h,99,1,h.exit.x+4,h.exit.y+8);
        ok=ok&&h.t[0].area!=AREA_EXIT;
        touch(&h,99,2,h.exit.x+4,h.exit.y+8);
        touch(&h,100,0,h.exit.x+4,h.exit.y+8);
        ok=ok&&h.t[0].area==AREA_EXIT;
        touch(&h,100,1,h.exit.x+h.exit.w+5,h.exit.y+8);
        ok=ok&&h.t[0].area!=AREA_EXIT;
        cleanup(&h);if(!ok)return 1;
    }
    puts("HID native layouts and exit capture: OK");return 0;
}
static int selftest(void){
    if(usage(KEY_A+8)!=4||usage(KEY_0+8)!=39||usage(KEY_PAGEUP+8)!=75||usage(0))return 1;
    Hid h={.mode=MODE_GAME,.w=760,.h=1024,.fd=-1};
    for(int i=0;i<10;i++)h.map[i]=i+1;
    layout(&h);
    if(mapped(&h,9)!=512||region(&h,h.game[0].x+1,h.game[0].y+1)!=AREA_GAME)return 1;
    h.mode=MODE_PAD;layout(&h);
    if(region(&h,h.left.x+1,h.left.y+1)!=AREA_LEFT||region(&h,h.right.x+1,h.right.y+1)!=AREA_RIGHT)return 1;
    double a=200.5;if(take_delta(&a)!=127||take_delta(&a)!=73)return 1;
    /* Test actual report encoding via a local pipe, never a real USB host. */
    int f[2];if(pipe2(f,O_NONBLOCK|O_CLOEXEC))return 1;
    unsigned char buf[32];h.fd=f[1];h.configured=true;
    h.sensitivity=100;h.acceleration=0;h.scroll=4;h.pinch=1;
    pad_motion(&h,1,0,0,0,20,-10,0);
    if(read(f[0],buf,5)!=5||buf[0]!=1||buf[2]!=20||buf[3]!=(unsigned char)-10)return 1;
    h.gesture=0;h.pair_at=now()-50;h.pair_y=100;h.pair_dist=50;
    pad_motion(&h,2,0,100,50,0,140,50);
    if(read(f[0],buf,5)!=5||h.gesture!=1||buf[4]!=(unsigned char)-2)return 1;
    h.gesture=0;h.wheel=0;h.pair_at=now()-50;h.pair_y=100;h.pair_dist=50;
    pad_motion(&h,2,0,100,50,0,100,90);
    if(read(f[0],buf,23)!=23||h.gesture!=2||buf[0]!=2||buf[1]!=1||buf[9]!=1||buf[13]!=2||buf[14]!=2||buf[15]!=0)return 1;
    if(!key_tap(f[1],4,2)||read(f[0],buf,16)!=16||buf[0]!=2||buf[2]!=4||buf[8]!=0)return 1;
    close(f[0]);close(f[1]);return 0;
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return selftest();
    if(argc==2&&!strcmp(argv[1],"--layout-test"))return layout_test();
    if(argc!=2)return 2;
    Hid h={.fd=-1,.lease=-1};
    if(!strcmp(argv[1],"keyboard"))h.mode=MODE_KEYBOARD;
    else if(!strcmp(argv[1],"touchpad"))h.mode=MODE_PAD;
    else if(!strcmp(argv[1],"controller"))h.mode=MODE_GAME;else return 2;
    setlocale(LC_ALL,"");signal(SIGTERM,stop_signal);signal(SIGINT,stop_signal);signal(SIGPIPE,SIG_IGN);
    load_prefs(&h);
    if(!setup(&h)){cleanup(&h);return 1;}
    if(!lease_start(&h,argv[1])){
        h.failed=true;render(&h);uint64_t until=now()+2500;
        while(!h.quit&&!stopped&&now()<until){events(&h);struct timespec t={0,20000000};nanosleep(&t,NULL);}
        cleanup(&h);return 1;
    }
    h.keyboard.hid_fd=h.fd;
    uint64_t check=0;
    while(!h.quit&&!stopped&&!write_failed){
        events(&h);
        if(h.mode==MODE_KEYBOARD)while(g_main_context_iteration(NULL,FALSE)){}
        if(now()>=check){
            check=now()+250;
            bool configured=usb_configured(&h);
            if(h.configured&&!configured)break;
            if(configured&&!h.configured){h.configured=true;neutral(&h);render(&h);}
            if(!h.configured&&now()>=h.deadline)break;
            Window focus;int revert;XGetInputFocus(h.d,&focus,&revert);if(focus!=h.win)break;
            if(waitpid(h.guard,&h.guard_status,WNOHANG)==h.guard){h.guard=0;break;}
        }
        for(int i=0;i<2;i++)if(h.t[i].active&&h.t[i].area==AREA_EXIT&&now()-h.t[i].at>=650)h.quit=true;
        struct pollfd p={ConnectionNumber(h.d),POLLIN,0};
        if(poll(&p,1,20)>0&&(p.revents&(POLLERR|POLLHUP|POLLNVAL)))break;
    }
    cleanup(&h);return write_failed?1:0;
}
