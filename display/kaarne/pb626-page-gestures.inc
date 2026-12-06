/* Included in shell.c after slider/action declarations. */
#include "pb626-gesture.h"
static struct {Window window;int x,y,axis,view,page,app,quick;bool active,moved;} pg_page;
static bool pg_touch_press(Shell *s,XButtonEvent *e){
    Atom tag=XInternAtom(s->d,"_PB626_TOUCH_BEGIN",True),type;int format;
    unsigned long count,rest;unsigned char *data=NULL;bool touch=false;
    if(tag!=None&&XGetWindowProperty(s->d,e->window,tag,0,1,True,XA_CARDINAL,
       &type,&format,&count,&rest,&data)==Success&&type==XA_CARDINAL&&format==32&&count==1)
        touch=(uint32_t)*(unsigned long *)data==(uint32_t)e->time;
    if(data)XFree(data);
    return touch;
}
static Target *pg_page_target(Shell *s,Window w,int direction){
    Target *t=w==overlay?overlay_targets:s->targets;
    int n=w==overlay?noverlay:s->target_count;
    for(int i=0;i<n;i++)if(t[i].enabled&&(direction==0?(t[i].action==PREV||t[i].action==NEXT):
        t[i].action==(direction>0?NEXT:PREV)))return &t[i];
    return NULL;
}
static void pg_page_cancel(Shell *s){
    if(pg_page.active){pg_page.active=false;ku_cancel(&s->input);pressed_window=None;}
}
static bool pg_page_event(Shell *s,XButtonEvent *e,int press){
    if(e->button!=Button1)return false;
    if(press){
        pg_page.active=false;
        PgConfig cfg=pg_config();
        if(!cfg.enabled||!cfg.pages||!pg_touch_press(s,e)||s->blank.window||session_suspending||
           (modal&&!wifi_form_mapped)||dropdown||navigation_busy(s))return false;
        if(e->window!=(s->quick?overlay:wifi_form_mapped?wifi_form_window:s->win)||
           !pg_page_target(s,e->window,0))return false;
        Target *t=e->window==overlay?overlay_targets:s->targets;
        int n=e->window==overlay?noverlay:s->target_count;
        for(int i=0;i<n;i++)if(ku_contains(t[i].rect,e->x,e->y)){
            if(slider_target(t[i])||t[i].action==QUERY||t[i].action==FORM_FIELD||
               t[i].action==EXT_TEXT||t[i].action==EXT_FILTER)return false;
            break;
        }
        pg_page.window=e->window;pg_page.x=e->x_root;pg_page.y=e->y_root;
        pg_page.axis=PG_PENDING;pg_page.moved=false;pg_page.active=true;
        pg_page.view=s->view;pg_page.page=s->page;pg_page.app=s->app_page;pg_page.quick=quick_page;
        return false;
    }
    if(!pg_page.active)return false;
    int dx=e->x_root-pg_page.x,dy=e->y_root-pg_page.y;
    int axis=pg_page.axis==PG_PENDING?pg_axis(dx,dy,16):pg_page.axis;
    bool moved=pg_page.moved||abs(dx)>=16||abs(dy)>=16;
    bool valid=e->window==pg_page.window&&pg_page.view==s->view&&pg_page.page==s->page&&
        pg_page.app==s->app_page&&pg_page.quick==quick_page&&!session_suspending&&!s->blank.window&&
        !navigation_busy(s)&&(!modal||wifi_form_mapped);
    pg_page.active=false;
    if(!moved&&valid)return false;
    ku_cancel(&s->input);pressed_window=None;
    int delta=pg_page_delta(axis,dx,dy,max(56,root_w/10));
    if(valid&&delta){
        Target *t=pg_page_target(s,e->window,delta);
        if(t){Target target=*t;action(s,target.action,target.arg,target.rect,target.rect.x);}
    }
    return true;
}
static bool pg_page_motion(Shell *s,XMotionEvent *e){
    if(!pg_page.active||e->window!=pg_page.window)return false;
    if(!(e->state&Button1Mask)){pg_page_cancel(s);return false;}
    int dx=e->x_root-pg_page.x,dy=e->y_root-pg_page.y;
    if(abs(dx)>=16||abs(dy)>=16){
        pg_page.moved=true;
        if(pg_page.axis==PG_PENDING)pg_page.axis=pg_axis(dx,dy,16);
        ku_cancel(&s->input);pressed_window=None;
    }
    return pg_page.moved;
}
