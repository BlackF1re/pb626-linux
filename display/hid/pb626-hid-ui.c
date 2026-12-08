/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Native, manual USB peripheral UI. The system keyboard is compiled from the
 * very same pinned source, with only the output sink changed in HID mode. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool pb_keyboard_key(int fd,unsigned code,bool shift,bool altgr);
#define PB626_HID_KEYBOARD
#define main pb_local_keyboard_main
#include "keyboard.c"
#undef main
#undef PB626_HID_KEYBOARD

enum { MODE_KEYBOARD, MODE_PAD, MODE_GAME };
enum { AREA_EXIT=-2, AREA_NONE=-1, AREA_PAD=0, AREA_LEFT=1, AREA_RIGHT=2,
       AREA_DPAD=3, AREA_GAME=10 };
enum { TOUCH_BEGIN, TOUCH_UPDATE, TOUCH_END };
enum { PAD_UNDECIDED, PAD_SCROLL_X, PAD_SCROLL_Y, PAD_SCROLL_BOTH, PAD_PINCH };
enum {
    FRAME_WAIT_MS = 2, CURSOR_STEP_MS = 8, CURSOR_SPREAD_MS = 32,
    TAP_MS = 250, TAP_PAIR_JOIN_MS = 100, TAP_DISTANCE = 8,
    DRAG_REPEAT_MS = 350, DRAG_DISTANCE = 36, PAIR_RESUME_MS = 250
};

typedef struct { bool active; unsigned id; int area; double x,y,sx,sy; uint64_t at; bool tap; } Contact;
typedef struct {
    int count;
    double x, y, span;
    double contact_x[2], contact_y[2];
} PadPosition;
typedef struct {
    double x, y, fraction_x, fraction_y;
    unsigned steps;
    Time sample_time;
    uint64_t next;
} PadCursor;
typedef struct {
    PadCursor cursor;
    PadPosition before, origin;
    Time frame_time;
    int frame_source, gesture;
    uint64_t frame_at, pair_at, lost_at, tap_at;
    double tap_x, tap_y, wheel, pan;
    unsigned drag_id;
    bool frame_pending, pair, pair_tap, drag, recent_tap;
} Touchpad;
typedef struct {
    Display *d; Window root,win; KuCanvas ui; Keyboard keyboard;
    Atom physical,active; Window old_focus;
    int mode,w,h,fd,lease;pid_t guard;
    char state[256];bool configured,quit,failed,direct;
    uint64_t deadline;int xi;
    KuRect exit,pad,left,right,dpad,game[8]; Contact t[2];
    int sensitivity,acceleration,scroll,pinch,pages,map[10];
    unsigned phys,mouse_buttons,game_buttons; int gx,gy;
    Touchpad motion;
    FILE *trace;unsigned trace_records;
} Hid;
static volatile sig_atomic_t stopped;
static bool write_failed;
static uint64_t now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void stop_signal(int sig){(void)sig;stopped=1;}
static int bound(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
/* Poll only until the next scheduled HID operation. GLib supplies its own
 * timeout and descriptors when the shared keyboard is active. */
static int poll_wait(const Hid *h,uint64_t at,uint64_t check){
    uint64_t deadline=check;
    for(int i=0;i<2;i++)
        if(h->t[i].active&&h->t[i].area==AREA_EXIT)
            deadline=MIN(deadline,h->t[i].at+650);
    if(h->mode==MODE_PAD&&h->configured){
        if(h->motion.frame_pending)deadline=MIN(deadline,h->motion.frame_at+FRAME_WAIT_MS);
        if(h->motion.cursor.next)deadline=MIN(deadline,h->motion.cursor.next);
    }
    return deadline<=at?0:(int)MIN(deadline-at,(uint64_t)INT_MAX);
}
/* Merge the shared keyboard's GLib sources into the X11 wait. The
 * context is owned only across prepare/query/check/dispatch, never across
 * an unrelated HID operation. A ready source must not delay X events. */
static bool hid_wait(Hid *h,int timeout){
    if(h->mode!=MODE_KEYBOARD){
        struct pollfd p={ConnectionNumber(h->d),POLLIN,0};
        return !(poll(&p,1,timeout)>0&&(p.revents&(POLLERR|POLLHUP|POLLNVAL)));
    }
    GMainContext *context=g_main_context_default();
    if(!g_main_context_acquire(context)){
        struct pollfd p={ConnectionNumber(h->d),POLLIN,0};
        return !(poll(&p,1,MIN(timeout,20))>0&&(p.revents&(POLLERR|POLLHUP|POLLNVAL)));
    }
    GPollFD local[16],*fds=local;
    gint priority,glib_timeout,n,capacity=15;
    gboolean ready=g_main_context_prepare(context,&priority);
    while((n=g_main_context_query(context,priority,&glib_timeout,fds,capacity))>capacity){
        if(fds!=local)g_free(fds);
        capacity=n;fds=g_new(GPollFD,(gsize)capacity+1);
    }
    if(ready)timeout=0;
    else if(glib_timeout>=0)timeout=MIN(timeout,glib_timeout);
    fds[n]=(GPollFD){.fd=ConnectionNumber(h->d),.events=G_IO_IN};
    gint rc=g_poll(fds,(guint)n+1,timeout);
    bool ok=rc<=0||!(fds[n].revents&(G_IO_ERR|G_IO_HUP|G_IO_NVAL));
    if(rc>=0&&g_main_context_check(context,priority,fds,n))g_main_context_dispatch(context);
    if(fds!=local)g_free(fds);
    g_main_context_release(context);return ok;
}
enum { TRACE_LIMIT=20000 };
static void trace_close(Hid *h){
    if(h->trace){if(fclose(h->trace))fprintf(stderr,"HID trace close failed\n");h->trace=NULL;}
}
static void trace_event(Hid *h,const char *format,...){
    if(!h->trace)return;
    va_list args;va_start(args,format);
    int rc=vfprintf(h->trace,format,args);va_end(args);
    if(rc<0||++h->trace_records>=TRACE_LIMIT)trace_close(h);
}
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
static bool mouse_write(Hid *h,unsigned buttons,int x,int y,int scroll,int pan,bool wait){
    unsigned char r[6]={1,(unsigned char)(buttons&31),(unsigned char)bound(x,-127,127),
        (unsigned char)bound(y,-127,127),(unsigned char)bound(scroll,-127,127),
        (unsigned char)bound(pan,-127,127)};
    if(wait)return report(h->fd,r,sizeof r);
    ssize_t n=write(h->fd,r,sizeof r);
    if(n==(ssize_t)sizeof r)return true;
    if(n>=0||(errno!=EAGAIN&&errno!=EINTR))write_failed=true;
    return false;
}
static bool mouse(Hid *h,unsigned buttons,int x,int y,int scroll,int pan){
    return mouse_write(h,buttons,x,y,scroll,pan,true);
}
static void neutral(Hid *h){
    if(h->fd<0||!h->configured)return;
    unsigned char r[9]={0};
    if(h->mode==MODE_PAD){mouse(h,0,0,0,0,0);r[0]=2;report(h->fd,r,9);}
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
        if(h->motion.drag)b|=1;
        for(int i=0;i<2;i++)if(h->t[i].active){
            if(h->t[i].area==AREA_LEFT)b|=1;
            if(h->t[i].area==AREA_RIGHT)b|=2;
        }
        if(b!=h->mouse_buttons){h->mouse_buttons=b;if(h->configured)mouse(h,b,0,0,0,0);}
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
static PadPosition pad_position(const Hid *h){
    const Contact *points[2];
    PadPosition pos={0};
    for(int i=0;i<2;i++)
        if(h->t[i].active&&h->t[i].area==AREA_PAD)points[pos.count++]=&h->t[i];
    for(int i=0;i<pos.count;i++){
        pos.contact_x[i]=points[i]->x;
        pos.contact_y[i]=points[i]->y;
    }
    if(pos.count){
        pos.x=points[0]->x;
        pos.y=points[0]->y;
    }
    if(pos.count==2){
        pos.x=(pos.x+points[1]->x)/2;
        pos.y=(pos.y+points[1]->y)/2;
        pos.span=hypot(points[0]->x-points[1]->x,points[0]->y-points[1]->y);
    }
    return pos;
}

static int take_delta(double *delta){
    int step=(int)fmin(fmax(*delta,-127),127);
    *delta-=step;
    return step;
}

typedef struct { int x,y; } CursorDelta;

/* Motion accounting is independent of the endpoint. Failed writes put
 * exactly the consumed integer motion back, including its sign. */
static CursorDelta cursor_take(PadCursor *c){
    return (CursorDelta){take_delta(&c->fraction_x),take_delta(&c->fraction_y)};
}
static void cursor_restore(PadCursor *c,CursorDelta d){
    c->fraction_x+=d.x;c->fraction_y+=d.y;
}
static bool cursor_pending(const PadCursor *c){
    return c->steps||fabs(c->fraction_x)>=1||fabs(c->fraction_y)>=1;
}
static bool cursor_advance(PadCursor *c,uint64_t at){
    if(!c->next||at<c->next)return false;
    if(c->steps){
        double x=c->x/c->steps,y=c->y/c->steps;
        c->x-=x;c->y-=y;c->steps--;
        c->fraction_x+=x;c->fraction_y+=y;
    }
    return true;
}
static void cursor_emit(Hid *h,bool wait){
    PadCursor *c=&h->motion.cursor;
    CursorDelta d=cursor_take(c);
    if((d.x||d.y)&&!mouse_write(h,h->mouse_buttons,d.x,d.y,0,0,wait))
        cursor_restore(c,d);
}
static void cursor_tick(Hid *h,uint64_t at){
    PadCursor *c=&h->motion.cursor;
    if(!cursor_advance(c,at))return;
    cursor_emit(h,false);
    c->next=cursor_pending(c)?at+CURSOR_STEP_MS:0;
}

static void cursor_finish(Hid *h){
    PadCursor *c=&h->motion.cursor;
    c->fraction_x+=c->x;c->fraction_y+=c->y;
    while(!write_failed&&(fabs(c->fraction_x)>=1||fabs(c->fraction_y)>=1))cursor_emit(h,true);
    *c=(PadCursor){0};
}

static void cursor_accumulate(PadCursor *c,double dx,double dy,Time stamp,uint64_t at,
                              int sensitivity,int acceleration){
    /* X11 preserves input timing when several events arrive in one batch. */
    uint32_t elapsed=(uint32_t)(stamp-c->sample_time);
    double speed=hypot(dx,dy)*16/fmax(elapsed,CURSOR_STEP_MS);
    double scale=sensitivity/100.0*(1+acceleration/100.0*fmin(speed/40,1));
    /* Limit the motion carried forward after a gap between sensor samples. */
    unsigned spread=(unsigned)fmin(elapsed,CURSOR_SPREAD_MS);
    unsigned steps=(spread+CURSOR_STEP_MS/2)/CURSOR_STEP_MS;
    c->sample_time=stamp;
    c->x+=dx*scale;c->y+=dy*scale;
    if(!c->next)c->next=at;
    c->steps=MAX(c->steps,MAX(steps,1u));
}
static void cursor_motion(Hid *h,double dx,double dy,Time stamp,uint64_t at){
    cursor_accumulate(&h->motion.cursor,dx,dy,stamp,at,h->sensitivity,h->acceleration);
}

/* Gesture interpretation is independent of X11 and USB I/O. The report
 * adapter below consumes the signed relative scroll/pinch deltas. */
typedef struct { int wheel,pan; bool pinch; } PadScroll;
static PadScroll pair_delta(Touchpad *p,PadPosition before,PadPosition pos,int pinch,int scroll){
    double dx=pos.x-before.x,dy=pos.y-before.y,span=pos.span-before.span;
    if(p->gesture==PAD_UNDECIDED){
        dx=pos.x-p->origin.x;
        dy=pos.y-p->origin.y;
        span=pos.span-p->origin.span;
        double travel=hypot(dx,dy);
        double ax=pos.contact_x[0]-p->origin.contact_x[0];
        double ay=pos.contact_y[0]-p->origin.contact_y[0];
        double bx=pos.contact_x[1]-p->origin.contact_x[1];
        double by=pos.contact_y[1]-p->origin.contact_y[1];
        double lesser_travel=fmin(hypot(ax,ay),hypot(bx,by));
        double alignment=ax*bx+ay*by;
        /* Don't resolve a gesture from the first finger's update alone. */
        bool separating=lesser_travel>=3&&alignment<0;
        bool anchored=lesser_travel<3&&fabs(span)>=28&&fabs(span)>=travel*1.8;
        if(pinch&&fabs(span)>=8&&fabs(span)>travel*1.8&&(separating||anchored))
            p->gesture=PAD_PINCH;
        else if(travel<8||lesser_travel<3||alignment<=0)return (PadScroll){0};
        else if(fabs(dx)>fabs(dy)*1.6)p->gesture=PAD_SCROLL_X;
        else if(fabs(dy)>fabs(dx)*1.6)p->gesture=PAD_SCROLL_Y;
        else p->gesture=PAD_SCROLL_BOTH;
        p->pair_tap=false;
    }else if(p->gesture==PAD_SCROLL_X||p->gesture==PAD_SCROLL_Y){
        /* An angled start should not lock out the dominant direction of the swipe. */
        double x=fabs(pos.x-p->origin.x),y=fabs(pos.y-p->origin.y);
        if(p->gesture==PAD_SCROLL_X&&y>=16&&y>x*1.6){
            p->gesture=PAD_SCROLL_Y;
            p->pan=0;
        }else if(p->gesture==PAD_SCROLL_Y&&x>=16&&x>y*1.6){
            p->gesture=PAD_SCROLL_X;
            p->wheel=0;
        }
    }
    if(p->gesture==PAD_PINCH)p->wheel+=span*scroll/56.0;
    if(p->gesture==PAD_SCROLL_Y||p->gesture==PAD_SCROLL_BOTH)p->wheel-=dy*scroll/40.0;
    if(p->gesture==PAD_SCROLL_X||p->gesture==PAD_SCROLL_BOTH)p->pan+=dx*scroll/40.0;
    return (PadScroll){take_delta(&p->wheel),take_delta(&p->pan),p->gesture==PAD_PINCH};
}
static void pair_motion(Hid *h,PadPosition before,PadPosition pos){
    PadScroll delta=pair_delta(&h->motion,before,pos,h->pinch,h->scroll);
    int wheel=delta.wheel,pan=delta.pan;
    if(!wheel&&!pan)return;
    if(delta.pinch){
        unsigned char mod[9]={2,1},zero[9]={2};
        if(report(h->fd,mod,sizeof mod))mouse(h,h->mouse_buttons,0,0,wheel,0);
        report(h->fd,zero,sizeof zero);
    }else mouse(h,h->mouse_buttons,0,0,wheel,pan);
}

static void flush_pad_frame(Hid *h){
    Touchpad *p=&h->motion;
    if(!p->frame_pending)return;
    p->frame_pending=false;
    PadPosition pos=pad_position(h);
    if(pos.count==2&&p->before.count==2)pair_motion(h,p->before,pos);
    else if(pos.count==1&&p->before.count==1&&!p->pair){
        double dx=pos.x-p->before.x,dy=pos.y-p->before.y;
        if(dx||dy)cursor_motion(h,dx,dy,p->frame_time,p->frame_at);
    }
}

static void pad_tick(Hid *h,uint64_t at){
    Touchpad *p=&h->motion;
    if(h->trace&&(p->frame_pending||p->cursor.next))
        trace_event(h,"tick %llu\n",(unsigned long long)at);
    if(p->frame_pending&&at-p->frame_at>=FRAME_WAIT_MS)flush_pad_frame(h);
    cursor_tick(h,at);
}

static void finish_pad_motion(Hid *h){
    flush_pad_frame(h);
    Time sample_time=h->motion.cursor.sample_time;
    cursor_finish(h);
    h->motion.cursor.sample_time=sample_time;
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
static void touch_begin(Hid *h,Contact *t,Contact *other,
                        unsigned id,double x,double y,Time stamp,uint64_t at){
    int area=region(h,x,y);
    if(!h->configured&&area!=AREA_EXIT)return;
    Touchpad *p=&h->motion;
    if(h->mode==MODE_PAD){
        if(area==AREA_PAD&&p->drag)area=AREA_NONE;
        if(area==AREA_PAD){
            /* The second contact changes the geometry of this frame. */
            p->frame_pending=false;
            if(!other->active||other->area!=AREA_PAD){
                cursor_finish(h);
                if(!other->active&&!p->pair&&!h->mouse_buttons&&p->recent_tap&&
                   at-p->tap_at<=DRAG_REPEAT_MS&&hypot(x-p->tap_x,y-p->tap_y)<=DRAG_DISTANCE){
                    p->drag=true;
                    p->drag_id=id;
                }
            }
        }else if(area==AREA_LEFT||area==AREA_RIGHT)finish_pad_motion(h);
        p->recent_tap=false;
    }
    *t=(Contact){.active=true,.id=id,.area=area,.x=x,.y=y,.sx=x,.sy=y,.at=at,.tap=true};
    if(h->mode==MODE_PAD&&area==AREA_PAD){
        PadPosition pos=pad_position(h);
        if(pos.count==2){
            p->cursor=(PadCursor){0};
            if(!p->pair){
                p->pair=true;
                p->pair_at=other->at;
                p->pair_tap=other->tap&&at-other->at<=TAP_PAIR_JOIN_MS&&!h->mouse_buttons;
            }else{
                p->pair_tap=false;
                if(at-p->lost_at>PAIR_RESUME_MS){
                    p->gesture=PAD_UNDECIDED;
                    p->wheel=p->pan=0;
                }
            }
            p->origin=pos;
        }else if(!p->pair)p->cursor.sample_time=stamp;
    }
    if(other->active&&!(h->mode==MODE_PAD&&area==AREA_PAD&&other->area==AREA_PAD)){
        t->tap=other->tap=false;
        p->pair_tap=false;
    }
    sync_buttons(h);
}

static void touch_end(Hid *h,Contact *t,uint64_t at){
    Touchpad *p=&h->motion;
    unsigned click=0;
    if(h->mode==MODE_PAD&&t->area==AREA_PAD){
        bool tap=t->tap&&at-t->at<TAP_MS;
        if(p->drag&&p->drag_id==t->id){
            cursor_finish(h);
            p->drag=false;
        }else if(p->pair){
            p->pair_tap=p->pair_tap&&tap;
            if(pad_position(h).count==2)p->lost_at=at;
        }else if(tap&&!h->mouse_buttons){
            cursor_finish(h);
            click=1;
            p->recent_tap=true;
            p->tap_at=at;
            p->tap_x=t->x;
            p->tap_y=t->y;
        }
    }else if(t->area==AREA_EXIT&&at-t->at>=650)h->quit=true;
    t->active=false;
    if(p->pair&&pad_position(h).count==0){
        if(p->pair_tap&&at-p->pair_at<TAP_MS&&!h->mouse_buttons)click=2;
        p->pair=p->pair_tap=false;
        p->gesture=PAD_UNDECIDED;
        p->wheel=p->pan=0;
    }
    sync_buttons(h);
    if(click&&h->configured){
        mouse(h,h->mouse_buttons|click,0,0,0,0);
        mouse(h,h->mouse_buttons,0,0,0,0);
    }
}

static void touch(Hid *h,unsigned id,int kind,double x,double y,Time stamp,int source,uint64_t at){
    if(h->trace&&h->configured)
        trace_event(h,"touch %llu %u %d %u %d %.17g %.17g\n",
                    (unsigned long long)at,id,kind,(uint32_t)stamp,source,x,y);
    Touchpad *p=&h->motion;
    if(p->frame_pending&&(p->frame_time!=stamp||p->frame_source!=source))flush_pad_frame(h);
    int j=-1;
    for(int i=0;i<2;i++)if(h->t[i].active&&h->t[i].id==id)j=i;
    if(kind==TOUCH_BEGIN){
        if(j>=0)return;
        for(int i=0;i<2;i++)if(!h->t[i].active){
            touch_begin(h,&h->t[i],&h->t[1-i],id,x,y,stamp,at);
            break;
        }
        return;
    }
    if(j<0)return;

    Contact *t=&h->t[j];
    if(h->mode==MODE_PAD&&t->area==AREA_PAD){
        if(kind==TOUCH_UPDATE&&!p->frame_pending){
            p->before=pad_position(h);
            p->frame_pending=true;
            p->frame_at=at;
            p->frame_time=stamp;
            p->frame_source=source;
        }else if(kind==TOUCH_END){
            /* Ignore movement from an incomplete two-contact frame. */
            if(p->pair)p->frame_pending=false;
            else flush_pad_frame(h);
        }
    }else if(kind==TOUCH_END&&(t->area==AREA_LEFT||t->area==AREA_RIGHT))finish_pad_motion(h);
    if(t->area==AREA_EXIT&&!ku_contains(h->exit,(int)x,(int)y))t->area=AREA_NONE;
    t->x=x;
    t->y=y;
    if(hypot(x-t->sx,y-t->sy)>TAP_DISTANCE){
        t->tap=false;
        if(t->area==AREA_PAD)p->pair_tap=false;
    }
    if(kind==TOUCH_END)touch_end(h,t,at);
    else sync_buttons(h);
}
static void physical(Hid *h,long k,long v){
    if(h->trace&&h->configured)trace_event(h,"physical %ld %ld\n",k,v);
    if(k==-1){
        if(h->mode==MODE_PAD&&h->configured&&h->phys&&(h->pages==1||h->pages==3))finish_pad_motion(h);
        h->phys=0;sync_buttons(h);return;
    }
    if(k==2||k==3){if(v==1)h->quit=true;return;}
    if(k<0||k>1||v<0||v>2||!h->configured)return;
    if(h->mode==MODE_PAD&&(h->pages==1||h->pages==3)&&
       ((h->phys&(1u<<k))!=0)!=(v!=0))finish_pad_motion(h);
    if(v==0)h->phys&=~(1u<<k);else h->phys|=1u<<k;
    if(h->mode==MODE_KEYBOARD&&v&&h->pages)
        key_tap(h->fd,h->pages==1?(k?78:75):(k?79:80),0);
    else if(h->mode==MODE_PAD&&h->pages==2&&v)mouse(h,h->mouse_buttons,0,0,k?-1:1,0);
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
    /* Bound each batch so that a backlog of X events cannot starve cursor ticks. */
    unsigned limit=h->mode==MODE_PAD?32:UINT_MAX;
    while(limit--&&XPending(h->d)){
        XEvent e;XNextEvent(h->d,&e);
        if(e.type==ConfigureNotify&&e.xconfigure.window==h->root){
            if(e.xconfigure.width!=h->w||e.xconfigure.height!=h->h){
                /* A trace describes one fixed layout. End it before a resize. */
                trace_close(h);
                neutral(h);memset(h->t,0,sizeof h->t);h->motion=(Touchpad){0};h->phys=h->mouse_buttons=h->game_buttons=0;h->gx=h->gy=0;
                h->w=e.xconfigure.width;h->h=e.xconfigure.height;
                if(h->w<360||h->h<360){h->quit=true;continue;}
                if(h->mode==MODE_KEYBOARD)clear_press(&h->keyboard);
                XMoveResizeWindow(h->d,h->win,0,0,(unsigned)h->w,(unsigned)h->h);layout(h);render(h);
            }
        }else if(e.type==ClientMessage&&e.xclient.message_type==h->physical&&e.xclient.format==32)physical(h,e.xclient.data.l[0],e.xclient.data.l[1]);
        else if(e.type==FocusOut&&e.xfocus.window==h->win){
            /* Transient grabs and queued focus events are not a real loss. */
            if(e.xfocus.mode==NotifyNormal&&e.xfocus.detail!=NotifyInferior){
                Window focus;int revert;XGetInputFocus(h->d,&focus,&revert);
                if(focus!=h->win&&(!h->keyboard.window||focus!=h->keyboard.window)){
                    fprintf(stderr,"PB626 HID: lost input focus\n");h->quit=true;
                }
            }
        }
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
                int kind=e.xcookie.evtype==XI_TouchBegin?TOUCH_BEGIN:
                         e.xcookie.evtype==XI_TouchEnd?TOUCH_END:TOUCH_UPDATE;
                touch(h,(unsigned)v->detail,kind,v->event_x,v->event_y,v->time,v->sourceid,now());
            }
            XFreeEventData(h->d,&e.xcookie);
        }else if(!h->direct&&e.xany.window==h->win){
            if(e.type==ButtonPress&&e.xbutton.button==Button1)touch(h,1,TOUCH_BEGIN,e.xbutton.x,e.xbutton.y,e.xbutton.time,0,now());
            else if(e.type==MotionNotify)touch(h,1,TOUCH_UPDATE,e.xmotion.x,e.xmotion.y,e.xmotion.time,0,now());
            else if(e.type==ButtonRelease&&e.xbutton.button==Button1)touch(h,1,TOUCH_END,e.xbutton.x,e.xbutton.y,e.xbutton.time,0,now());
        }
    }
}
static void cleanup(Hid *h){
    trace_close(h);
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
static gboolean hid_test_timer(gpointer data){
    *(bool *)data=true;return G_SOURCE_REMOVE;
}
static bool hid_wait_test(Hid *h){
    bool ready=false;guint timer=g_timeout_add(5,hid_test_timer,&ready);
    uint64_t deadline=now()+500;
    while(!ready&&now()<deadline){
        while(XPending(h->d)){XEvent e;XNextEvent(h->d,&e);}
        if(!hid_wait(h,50))break;
    }
    if(!ready)g_source_remove(timer);
    return ready;
}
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
            ok=ok&&hid_wait_test(&h);
        }
        /* The exit target must not arm on a slide into it. */
        touch(&h,99,TOUCH_BEGIN,h.exit.x+h.exit.w+5,h.exit.y+8,100,0,100);
        touch(&h,99,TOUCH_UPDATE,h.exit.x+4,h.exit.y+8,110,0,110);
        ok=ok&&h.t[0].area!=AREA_EXIT;
        touch(&h,99,TOUCH_END,h.exit.x+4,h.exit.y+8,120,0,120);
        touch(&h,100,TOUCH_BEGIN,h.exit.x+4,h.exit.y+8,130,0,130);
        ok=ok&&h.t[0].area==AREA_EXIT;
        touch(&h,100,TOUCH_UPDATE,h.exit.x+h.exit.w+5,h.exit.y+8,140,0,140);
        ok=ok&&h.t[0].area!=AREA_EXIT;
        cleanup(&h);if(!ok)return 1;
    }
    puts("HID native layouts and exit capture: OK");return 0;
}
static bool expect_reports(int fd,const unsigned char *expected,size_t size,const char *name){
    unsigned char buf[32];
    ssize_t n=read(fd,buf,sizeof buf);
    if((size==0&&n<0&&errno==EAGAIN)||
       (size>0&&n==(ssize_t)size&&memcmp(buf,expected,size)==0))return true;
    fprintf(stderr,"Unexpected HID reports for %s (read %zd, expected %zu)\n",name,n,size);
    return false;
}

static bool cursor_model_test(void){
    PadCursor c={.sample_time=(Time)UINT32_C(0xfffffff0)};
    /* Server timestamps wrap at 32 bits; wall clock remains monotonic. */
    cursor_accumulate(&c,32,-16,16,1000,100,0);
    if(c.steps!=4||c.next!=1000||c.x!=32||c.y!=-16)return false;
    if(cursor_advance(&c,999)||!cursor_advance(&c,1000))return false;
    CursorDelta d=cursor_take(&c);
    if(d.x!=8||d.y!=-4||c.steps!=3)return false;
    cursor_restore(&c,d);
    d=cursor_take(&c);
    if(d.x!=8||d.y!=-4)return false;
    for(int i=1;i<4;i++){
        if(!cursor_advance(&c,1000+(uint64_t)i*CURSOR_STEP_MS))return false;
        d=cursor_take(&c);
        if(d.x!=8||d.y!=-4)return false;
    }
    if(cursor_pending(&c))return false;
    c=(PadCursor){.fraction_x=-300.75,.fraction_y=200.5};
    d=cursor_take(&c);
    if(d.x!=-127||d.y!=127||!cursor_pending(&c))return false;
    cursor_restore(&c,d);
    if(c.fraction_x!=-300.75||c.fraction_y!=200.5)return false;
    c=(PadCursor){.sample_time=100};
    cursor_accumulate(&c,40,0,116,2000,150,100);
    return c.x==120&&c.y==0&&c.steps==2&&c.next==2000;
}

static bool pair_delta_test(void){
    PadPosition start={.count=2,.x=100,.y=130,.span=60,
        .contact_x={100,100},.contact_y={100,160}};
    Touchpad p={.origin=start,.pair_tap=true};
    PadPosition moved=start;
    moved.contact_y[0]+=20;moved.y+=10;moved.span-=20;
    PadScroll d=pair_delta(&p,start,moved,0,4);
    if(d.wheel||d.pan||p.gesture!=PAD_UNDECIDED||!p.pair_tap)return false;
    PadPosition both=moved;
    both.contact_y[1]+=20;both.y+=10;both.span=60;
    d=pair_delta(&p,moved,both,0,4);
    if(d.wheel!=-2||d.pan||d.pinch||p.gesture!=PAD_SCROLL_Y||p.pair_tap)return false;
    p=(Touchpad){.origin=start,.pair_tap=true};
    moved=start;moved.contact_y[0]-=28;moved.contact_y[1]+=28;moved.span+=56;
    d=pair_delta(&p,start,moved,1,4);
    if(d.wheel!=4||d.pan||!d.pinch||p.gesture!=PAD_PINCH)return false;
    p=(Touchpad){.origin=start,.pair_tap=true};
    d=pair_delta(&p,start,moved,0,4);
    return !d.wheel&&!d.pan&&!d.pinch&&p.gesture==PAD_UNDECIDED&&p.pair_tap;
}
static bool poll_wait_test(void){
    Hid h={.mode=MODE_PAD,.configured=true};
    if(poll_wait(&h,1000,1250)!=250||poll_wait(&h,1251,1250)!=0)return false;
    h.motion.frame_pending=true;h.motion.frame_at=1000;
    if(poll_wait(&h,1000,1250)!=2||poll_wait(&h,1003,1250)!=0)return false;
    h.motion.frame_pending=false;h.motion.cursor.next=1008;
    if(poll_wait(&h,1000,1250)!=8||poll_wait(&h,1009,1250)!=0)return false;
    h.motion.cursor.next=0;
    h.t[1]=(Contact){.active=true,.area=AREA_EXIT,.at=400};
    if(poll_wait(&h,1000,1250)!=50||poll_wait(&h,1050,1250)!=0)return false;
    h.t[1].active=false;h.mode=MODE_GAME;
    if(poll_wait(&h,1000,1250)!=250)return false;
    h.mode=MODE_KEYBOARD;
    return poll_wait(&h,1000,1250)==250&&poll_wait(&h,1245,1250)==5;
}
static int selftest(void){
    if(!cursor_model_test()||!pair_delta_test()||!poll_wait_test())return 1;
    if(usage(KEY_A+8)!=4||usage(KEY_0+8)!=39||usage(KEY_PAGEUP+8)!=75||usage(0))return 1;
    Hid h={.mode=MODE_GAME,.w=760,.h=1024,.fd=-1};
    for(int i=0;i<10;i++)h.map[i]=i+1;
    layout(&h);
    if(mapped(&h,9)!=512||region(&h,h.game[0].x+1,h.game[0].y+1)!=AREA_GAME)return 1;
    h.mode=MODE_PAD;layout(&h);
    if(region(&h,h.left.x+1,h.left.y+1)!=AREA_LEFT||region(&h,h.right.x+1,h.right.y+1)!=AREA_RIGHT)return 1;
    double a=200.5;if(take_delta(&a)!=127||take_delta(&a)!=73)return 1;
    int f[2];if(pipe2(f,O_NONBLOCK|O_CLOEXEC))return 1;
    h.fd=f[1];h.configured=true;h.sensitivity=100;h.scroll=4;h.pinch=1;

    touch(&h,1,TOUCH_BEGIN,100,200,1000,17,1032);
    touch(&h,1,TOUCH_UPDATE,130,200,1032,17,1032);
    pad_tick(&h,1033);
    if(!expect_reports(f[0],NULL,0,"pending cursor frame"))return 1;
    for(int i=0;i<4;i++){
        pad_tick(&h,1034+(uint64_t)i*CURSOR_STEP_MS);
        unsigned char step[]={1,0,(unsigned char)(7+i%2),0,0,0};
        if(!expect_reports(f[0],step,sizeof step,"paced cursor"))return 1;
    }
    touch(&h,1,TOUCH_END,130,200,1070,17,1070);

    /* A busy USB endpoint must retain the motion and leave the session running. */
    unsigned char fill[256]={0};
    ssize_t count=0,n;
    while((n=write(f[1],fill,sizeof fill))>0)count+=n;
    if(errno!=EAGAIN)return 1;
    h.motion.cursor=(PadCursor){.fraction_x=9,.next=1080};
    cursor_tick(&h,1080);
    if(write_failed||h.motion.cursor.fraction_x!=9||h.motion.cursor.next!=1080+CURSOR_STEP_MS)return 1;
    while(count>0){
        n=read(f[0],fill,sizeof fill);
        if(n<=0)return 1;
        count-=n;
    }
    cursor_tick(&h,1080+CURSOR_STEP_MS);
    const unsigned char recovered[]={1,0,9,0,0,0};
    if(!expect_reports(f[0],recovered,sizeof recovered,"cursor resumes after a busy endpoint"))return 1;

    h.motion.cursor=(PadCursor){.sample_time=1000};
    cursor_motion(&h,12,0,1026,1026);
    if(h.motion.cursor.steps!=3)return 1;
    for(int i=0;i<3;i++){
        cursor_tick(&h,1026+(uint64_t)i*CURSOR_STEP_MS);
        const unsigned char step[]={1,0,4,0,0,0};
        if(!expect_reports(f[0],step,sizeof step,"slow sensor cadence"))return 1;
    }
    cursor_motion(&h,24,0,1126,1126);
    if(h.motion.cursor.steps!=4)return 1;
    for(int i=0;i<4;i++){
        cursor_tick(&h,1126+(uint64_t)i*CURSOR_STEP_MS);
        const unsigned char step[]={1,0,6,0,0,0};
        if(!expect_reports(f[0],step,sizeof step,"cursor after a long sensor gap"))return 1;
    }

    touch(&h,1,TOUCH_BEGIN,100,100,1100,17,1100);
    touch(&h,2,TOUCH_BEGIN,100,160,1101,17,1101);
    touch(&h,1,TOUCH_UPDATE,100,125,1140,17,1140);
    pad_tick(&h,1142);
    if(!expect_reports(f[0],NULL,0,"first finger moves before second"))return 1;
    touch(&h,2,TOUCH_UPDATE,100,185,1150,17,1151);
    pad_tick(&h,1153);
    const unsigned char vertical[]={1,0,0,0,254,0};
    if(!expect_reports(f[0],vertical,sizeof vertical,"two-finger vertical scroll"))return 1;
    touch(&h,2,TOUCH_END,100,185,1160,17,1160);
    touch(&h,1,TOUCH_UPDATE,120,125,1170,17,1170);
    pad_tick(&h,1172);
    if(!expect_reports(f[0],NULL,0,"missing second contact"))return 1;
    touch(&h,3,TOUCH_BEGIN,120,185,1190,17,1190);
    touch(&h,1,TOUCH_UPDATE,120,145,1210,17,1210);
    touch(&h,3,TOUCH_UPDATE,120,205,1210,17,1210);
    pad_tick(&h,1212);
    if(!expect_reports(f[0],vertical,sizeof vertical,"scroll after contact returns"))return 1;
    touch(&h,1,TOUCH_END,120,145,1220,17,1220);
    touch(&h,3,TOUCH_END,120,205,1220,17,1220);

    touch(&h,1,TOUCH_BEGIN,100,100,1300,17,1300);
    touch(&h,2,TOUCH_BEGIN,100,160,1301,17,1301);
    touch(&h,1,TOUCH_UPDATE,140,100,1350,17,1350);
    touch(&h,2,TOUCH_UPDATE,140,160,1350,17,1350);
    pad_tick(&h,1352);
    const unsigned char horizontal[]={1,0,0,0,0,4};
    if(!expect_reports(f[0],horizontal,sizeof horizontal,"two-finger horizontal scroll"))return 1;
    touch(&h,1,TOUCH_UPDATE,140,180,1360,17,1360);
    touch(&h,2,TOUCH_UPDATE,140,240,1360,17,1360);
    pad_tick(&h,1362);
    const unsigned char vertical_after_angled_start[]={1,0,0,0,248,0};
    if(!expect_reports(f[0],vertical_after_angled_start,sizeof vertical_after_angled_start,
                       "vertical scroll after horizontal onset"))return 1;
    touch(&h,1,TOUCH_END,140,180,1370,17,1370);
    touch(&h,2,TOUCH_END,140,240,1370,17,1370);

    touch(&h,1,TOUCH_BEGIN,120,200,1400,17,1400);
    touch(&h,2,TOUCH_BEGIN,180,200,1401,17,1401);
    touch(&h,1,TOUCH_UPDATE,100,200,1450,17,1450);
    touch(&h,2,TOUCH_UPDATE,200,200,1450,17,1450);
    pad_tick(&h,1452);
    const unsigned char pinch[]={2,1,0,0,0,0,0,0,0, 1,0,0,0,2,0, 2,0,0,0,0,0,0,0,0};
    if(!expect_reports(f[0],pinch,sizeof pinch,"pinch with Ctrl modifier"))return 1;
    touch(&h,1,TOUCH_UPDATE,122,200,1460,17,1460);
    touch(&h,2,TOUCH_UPDATE,178,200,1460,17,1460);
    pad_tick(&h,1462);
    const unsigned char reverse_pinch[]={2,1,0,0,0,0,0,0,0, 1,0,0,0,254,0, 2,0,0,0,0,0,0,0,0};
    if(!expect_reports(f[0],reverse_pinch,sizeof reverse_pinch,"reverse pinch"))return 1;
    touch(&h,1,TOUCH_END,122,200,1470,17,1470);
    touch(&h,2,TOUCH_END,178,200,1470,17,1470);

    touch(&h,1,TOUCH_BEGIN,100,200,1500,17,1500);
    touch(&h,1,TOUCH_END,100,200,1540,17,1540);
    const unsigned char click[]={1,1,0,0,0,0, 1,0,0,0,0,0};
    if(!expect_reports(f[0],click,sizeof click,"left tap"))return 1;
    touch(&h,2,TOUCH_BEGIN,105,200,1802,17,1802);
    const unsigned char drag_down[]={1,1,0,0,0,0};
    if(!expect_reports(f[0],drag_down,sizeof drag_down,"tap-drag press"))return 1;
    touch(&h,2,TOUCH_UPDATE,129,200,1826,17,1826);
    pad_tick(&h,1828);
    const unsigned char drag_step[]={1,1,8,0,0,0};
    if(!expect_reports(f[0],drag_step,sizeof drag_step,"tap-drag movement"))return 1;
    touch(&h,2,TOUCH_END,129,200,1830,17,1830);
    const unsigned char drag_end[]={1,1,16,0,0,0, 1,0,0,0,0,0};
    if(!expect_reports(f[0],drag_end,sizeof drag_end,"tap-drag release"))return 1;

    touch(&h,1,TOUCH_BEGIN,100,100,1900,17,1900);
    touch(&h,2,TOUCH_BEGIN,100,160,1930,17,1930);
    touch(&h,1,TOUCH_END,100,100,1990,17,1990);
    touch(&h,2,TOUCH_END,100,160,2000,17,2000);
    const unsigned char right_click[]={1,2,0,0,0,0, 1,0,0,0,0,0};
    if(!expect_reports(f[0],right_click,sizeof right_click,"two-finger tap"))return 1;
    const unsigned char key[]={2,0,4,0,0,0,0,0, 0,0,0,0,0,0,0,0};
    if(!key_tap(f[1],4,2)||!expect_reports(f[0],key,sizeof key,"keyboard"))return 1;
    close(f[0]);close(f[1]);return write_failed?1:0;
}
/* Reuse the production touch/tick/physical paths, but direct every report
 * into a private pipe. No X display, USB node, lease or preferences are read. */
static bool replay_reports(int fd){
    unsigned char r[9];ssize_t n;
    while((n=read(fd,r,1))==1){
        int size=r[0]==1?6:r[0]==2?9:0;
        if(!size||read(fd,r+1,(size_t)size-1)!=size-1)return false;
        for(int i=0;i<size;i++)printf("%s%02x",i?" ":"",r[i]);
        putchar('\n');
    }
    return n<0&&errno==EAGAIN&&!ferror(stdout);
}
static int replay_pad(const char *path){
    FILE *in=fopen(path,"r");if(!in)return 1;
    Hid h={.mode=MODE_PAD,.fd=-1,.lease=-1,.configured=true};
    char line[512],extra;
    int version;
    if(!fgets(line,sizeof line,in)||
       sscanf(line,"PB626_PAD_TRACE %d %d %d %d %d %d %d %d %c",&version,&h.w,&h.h,
              &h.sensitivity,&h.acceleration,&h.scroll,&h.pinch,&h.pages,&extra)!=8||
       version!=1||h.w<360||h.w>4096||h.h<360||h.h>4096||
       h.sensitivity<25||h.sensitivity>300||h.acceleration<0||h.acceleration>200||
       h.scroll<1||h.scroll>10||h.pinch<0||h.pinch>1||h.pages<0||h.pages>3){
        fclose(in);return 2;
    }
    int f[2];if(pipe2(f,O_CLOEXEC|O_NONBLOCK)){fclose(in);return 1;}
    h.fd=f[1];layout(&h);
    unsigned count=0;uint64_t previous=0;bool valid=true;
    while(fgets(line,sizeof line,in)){
        unsigned long long at;unsigned id,stamp;int kind,source;double x,y;long k,v;
        if(++count>TRACE_LIMIT||!strchr(line,'\n')){valid=false;break;}
        if(sscanf(line,"touch %llu %u %d %u %d %lf %lf %c",&at,&id,&kind,&stamp,&source,&x,&y,&extra)==7){
            if(!at||at<previous||at>UINT64_MAX-1000||kind<TOUCH_BEGIN||kind>TOUCH_END||
               source<0||!isfinite(x)||!isfinite(y)||fabs(x)>8192||fabs(y)>8192){valid=false;break;}
            previous=at;touch(&h,id,kind,x,y,stamp,source,at);
        }else if(sscanf(line,"tick %llu %c",&at,&extra)==1){
            if(!at||at<previous||at>UINT64_MAX-1000){valid=false;break;}
            previous=at;pad_tick(&h,at);
        }else if(sscanf(line,"physical %ld %ld %c",&k,&v,&extra)==2){
            if(k< -1||k>3||v<0||v>2){valid=false;break;}
            physical(&h,k,v);
        }else{valid=false;break;}
        if(write_failed||!replay_reports(f[0])){valid=false;break;}
    }
    valid=valid&&!ferror(in);
    fclose(in);close(f[0]);close(f[1]);
    if(!valid)fprintf(stderr,"Invalid HID trace or report at record %u\n",count);
    return valid&&!fflush(stdout)?0:2;
}
static bool trace_start(Hid *h,const char *path){
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return false;
    h->trace=fdopen(fd,"w");if(!h->trace){close(fd);return false;}
    if(fprintf(h->trace,"PB626_PAD_TRACE 1 %d %d %d %d %d %d %d\n",
               h->w,h->h,h->sensitivity,h->acceleration,h->scroll,h->pinch,h->pages)<0){
        trace_close(h);return false;
    }
    return true;
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return selftest();
    if(argc==2&&!strcmp(argv[1],"--layout-test"))return layout_test();
    if(argc==3&&!strcmp(argv[1],"--replay-pad"))return replay_pad(argv[2]);
    const char *trace_path=argc==3&&!strcmp(argv[1],"--record-pad")?argv[2]:NULL;
    if(argc!=2&&!trace_path)return 2;
    const char *profile=trace_path?"touchpad":argv[1];
    Hid h={.fd=-1,.lease=-1};
    if(!strcmp(profile,"keyboard"))h.mode=MODE_KEYBOARD;
    else if(!strcmp(profile,"touchpad"))h.mode=MODE_PAD;
    else if(!strcmp(profile,"controller"))h.mode=MODE_GAME;else return 2;
    setlocale(LC_ALL,"");signal(SIGTERM,stop_signal);signal(SIGINT,stop_signal);signal(SIGPIPE,SIG_IGN);
    load_prefs(&h);
    if(!setup(&h)){fprintf(stderr,"PB626 HID: X11 setup failed (%s)\n",profile);cleanup(&h);return 1;}
    if(trace_path)setlocale(LC_NUMERIC,"C");
    if(trace_path&&!trace_start(&h,trace_path)){
        fprintf(stderr,"Cannot create HID trace: %s\n",strerror(errno));
        cleanup(&h);return 1;
    }
    if(!lease_start(&h,profile)){
        fprintf(stderr,"PB626 HID: USB lease setup failed (%s)\n",profile);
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
            if(h.configured&&!configured){fprintf(stderr,"PB626 HID: USB configuration lost\n");break;}
            if(configured&&!h.configured){h.configured=true;neutral(&h);render(&h);}
            if(!h.configured&&now()>=h.deadline){fprintf(stderr,"PB626 HID: USB enumeration timed out\n");break;}
            Window focus;int revert;XGetInputFocus(h.d,&focus,&revert);
            if(focus!=h.win&&(!h.keyboard.window||focus!=h.keyboard.window)){
                fprintf(stderr,"PB626 HID: focus check failed\n");break;
            }
            if(waitpid(h.guard,NULL,WNOHANG)==h.guard){fprintf(stderr,"PB626 HID: USB lease ended\n");h.guard=0;break;}
        }
        for(int i=0;i<2;i++)if(h.t[i].active&&h.t[i].area==AREA_EXIT&&now()-h.t[i].at>=650)h.quit=true;
        if(h.quit||stopped||write_failed)break;
        if(h.mode==MODE_PAD&&h.configured)pad_tick(&h,now());
        if(h.quit||stopped||write_failed)break;
        if(XPending(h.d))continue;
        if(!hid_wait(&h,poll_wait(&h,now(),check)))break;
    }
    cleanup(&h);return write_failed?1:0;
}
