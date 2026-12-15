/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Exercise the actual shell/picker gesture adapters against X11 properties.
 * Only rendering and final action dispatch are replaced by recording stubs;
 * these are pointer-emulated events, not physical XI2 touch sequences. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <unistd.h>
#include "pb626-gesture-x11.h"

typedef struct { int x,y,w,h; } KuRect;
typedef struct { KuRect rect; int action,arg; bool enabled; } Target;
typedef struct {
    Display *d;
    Window win;
    struct { Window window; } blank;
    int view,page,app_page,quick,target_count,input;
    Target targets[4];
} Shell;
enum { PREV=1,NEXT,QUERY,FORM_FIELD,EXT_TEXT,EXT_FILTER,SLIDER,BACK,HOME,EDIT };
static Window overlay,pressed_window,wifi_form_window;
static bool session_suspending,modal,wifi_form_mapped,dropdown,busy;
static int noverlay,quick_page,root_w=760,dispatched;
static Target overlay_targets[2];
static uint64_t now=UINT64_C(4294967396);
static uint64_t monotonic_ms(void){return now;}
static int max(int a,int b){return a>b?a:b;}
static bool navigation_busy(Shell *s){(void)s;return busy;}
static bool slider_target(Target t){return t.action==SLIDER;}
static bool ku_contains(KuRect r,int x,int y){
    return x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;
}
static void ku_cancel(int *input){*input=0;}
static void action(Shell *s,int a,int arg,KuRect r,int x){
    (void)s;(void)arg;(void)r;(void)x;dispatched=a;
}
#include "pb626-page-gestures.inc"

typedef struct { Display *d; Window win; int page,w,focus; } Picker;
static int draws;
static int pages(Picker *p){(void)p;return 3;}
static void draw(Picker *p){(void)p;draws++;}
#include "pb626-picker-gestures.inc"

static void tag(Display *d,Window w,Time time){
    unsigned long stamp=time;
    XChangeProperty(d,w,XInternAtom(d,"_PB626_TOUCH_BEGIN",False),
                    XA_CARDINAL,32,PropModeReplace,(unsigned char *)&stamp,1);
}
static XEvent button(Window w,int type,int x,int y,Time time){
    XEvent e={0};
    e.xbutton.type=type;e.xbutton.window=w;e.xbutton.button=Button1;
    e.xbutton.x=e.xbutton.x_root=x;e.xbutton.y=e.xbutton.y_root=y;
    e.xbutton.time=time;
    return e;
}
static XEvent motion(Window w,int x,int y){
    XEvent e={0};
    e.xmotion.type=MotionNotify;e.xmotion.window=w;
    e.xmotion.x_root=x;e.xmotion.y_root=y;e.xmotion.state=Button1Mask;
    return e;
}
static void shell_press(Shell *s,int x,int y,bool touch){
    XEvent e=button(s->win,ButtonPress,x,y,123);
    if(touch)tag(s->d,s->win,123);
    assert(!pg_page_event(s,&e.xbutton,1));
    pressed_window=s->win;s->input=1;dispatched=0;
}
static bool shell_release(Shell *s,int x,int y){
    XEvent e=button(s->win,ButtonRelease,x,y,124);
    return pg_page_event(s,&e.xbutton,0);
}
static void check_shell(Shell *s){
    /* A real mouse drag is not intercepted. */
    shell_press(s,400,250,false);
    assert(!pg_page.active&&!shell_release(s,200,250)&&!dispatched);
    /* A stationary tap retains the ordinary control path. */
    shell_press(s,400,250,true);
    assert(pg_page.at==now);
    assert(pg_page.active&&!shell_release(s,404,251)&&s->input==1&&!dispatched);
    /* Left/right navigation, sticky axis, and no release click. */
    shell_press(s,400,250,true);
    XEvent e=motion(s->win,300,250);
    assert(pg_page_motion(s,&e.xmotion)&&!s->input&&!pressed_window);
    assert(shell_release(s,200,250)&&dispatched==NEXT);
    shell_press(s,200,250,true);
    assert(shell_release(s,400,250)&&dispatched==PREV);
    /* A drag returning to its start still consumes the release. */
    shell_press(s,400,250,true);
    e=motion(s->win,380,250);
    assert(pg_page_motion(s,&e.xmotion));
    assert(shell_release(s,400,250)&&!dispatched);
    /* Vertical swipe cannot turn a page. */
    shell_press(s,400,250,true);
    e=motion(s->win,400,370);
    assert(pg_page_motion(s,&e.xmotion));
    assert(shell_release(s,200,370)&&!dispatched);
    /* No stale action after a view change or explicit cancellation. */
    shell_press(s,400,250,true);s->view++;
    assert(shell_release(s,200,250)&&!dispatched);
    shell_press(s,400,250,true);pg_page_cancel(s);
    assert(!pg_page.active&&!s->input&&!shell_release(s,200,250));
    /* Slider and modal paths must receive unmodified input. */
    shell_press(s,15,15,true);
    assert(!pg_page.active&&!shell_release(s,200,15));
    modal=true;shell_press(s,400,250,true);
    assert(!pg_page.active);modal=false;
    /* A menu with one page still accepts a swipe to its actual Back target. */
    s->targets[0]=(Target){.action=BACK,.enabled=true};s->target_count=1;
    shell_press(s,400,250,true);
    assert(pg_page.active&&shell_release(s,200,250)&&dispatched==BACK);
    s->view=HOME;shell_press(s,400,250,true);
    assert(!pg_page.active&&!shell_release(s,200,250)&&!dispatched);
}
static void picker_press(Picker *p,bool touch){
    XEvent e=button(p->win,ButtonPress,400,250,123);
    if(touch)tag(p->d,p->win,123);
    assert(!pg_picker_event(p,&e));
}
static bool picker_release(Picker *p,int x,int y){
    XEvent e=button(p->win,ButtonRelease,x,y,124);
    return pg_picker_event(p,&e);
}
static void check_picker(Picker *p){
    picker_press(p,false);
    assert(!picker_release(p,200,250)&&p->page==0&&!draws);
    picker_press(p,true);
    assert(!picker_release(p,404,251)&&p->page==0&&!draws);
    picker_press(p,true);
    assert(picker_release(p,200,250)&&p->page==1&&p->focus==-1&&draws==1);
    picker_press(p,true);
    assert(picker_release(p,600,250)&&p->page==0&&draws==2);
    picker_press(p,true);
    assert(picker_release(p,600,250)&&p->page==0&&draws==2);
    picker_press(p,true);
    XEvent e=motion(p->win,400,370);
    assert(!pg_picker_event(p,&e));
    assert(picker_release(p,200,370)&&p->page==0&&draws==2);
    picker_press(p,true);
    e=(XEvent){0};e.type=ConfigureNotify;
    assert(!pg_picker_event(p,&e));
    assert(!picker_release(p,200,250)&&p->page==0&&draws==2);
}
int main(void){
    char dir[]="/tmp/pb626-touch-test-XXXXXX";
    assert(mkdtemp(dir)&&setenv("XDG_CONFIG_HOME",dir,1)==0);
    Display *d=XOpenDisplay(NULL);assert(d);
    Window root=DefaultRootWindow(d);
    Window w=XCreateSimpleWindow(d,root,0,0,760,600,0,0,0);
    Window other=XCreateSimpleWindow(d,root,0,0,760,600,0,0,0);
    assert(!pg_touch_tag(d,w,123));
    tag(d,w,123);assert(!pg_touch_tag(d,other,123));
    assert(pg_touch_tag(d,w,123)&&!pg_touch_tag(d,w,123));
    tag(d,w,123);assert(!pg_touch_tag(d,w,124)&&!pg_touch_tag(d,w,123));
    Shell shell={.d=d,.win=w,.target_count=3,
        .targets={{.action=PREV,.enabled=true},{.action=NEXT,.enabled=true},
                  {.rect={0,0,100,100},.action=SLIDER,.enabled=true}}};
    check_shell(&shell);
    Picker picker={.d=d,.win=other,.w=760,.focus=3};
    check_picker(&picker);
    XCloseDisplay(d);assert(rmdir(dir)==0);
    puts("Shell/picker touch event adapters: OK");
    return 0;
}
