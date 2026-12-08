/* Included in shell.c after slider/action declarations. */
#include "pb626-gesture-x11.h"
static struct {Window window;PgDrag drag;int view,page,app,quick;bool active;unsigned long at;} pg_page;
static Target *pg_page_target(Shell *s,Window w,int direction){
    Target *t=w==overlay?overlay_targets:s->targets;
    int n=w==overlay?noverlay:s->target_count;
    for(int i=0;i<n;i++)if(t[i].enabled&&(direction==0?(t[i].action==PREV||t[i].action==NEXT):
        t[i].action==(direction>0?NEXT:PREV)))return &t[i];
    return NULL;
}
/* Edge exit is offered only where the actual back button is available.
 * Do not close the desktop, editor, shutter or an unrelated modal. */
static Target *pg_back_target(Shell *s,Window w){
    if(w==overlay||s->quick||s->view==HOME||s->view==EDIT)return NULL;
    for(int i=0;i<s->target_count;i++)if(s->targets[i].enabled&&s->targets[i].action==BACK)return &s->targets[i];
    return NULL;
}
static void pg_page_cancel(Shell *s){
    if(pg_page.active){pg_page.active=false;ku_cancel(&s->input);pressed_window=None;}
}
static bool pg_page_event(Shell *s,XButtonEvent *e,int press){
    if(e->button!=Button1)return false;
    if(press){
        pg_page.active=false;
        PgConfig cfg=pg_cached_config();
        if(!cfg.enabled||!cfg.pages||!pg_touch_tag(s->d,e->window,e->time)||s->blank.window||session_suspending||
           (modal&&!wifi_form_mapped)||dropdown||navigation_busy(s))return false;
        if(e->window!=(s->quick?overlay:wifi_form_mapped?wifi_form_window:s->win)||
           (!pg_page_target(s,e->window,0)&&!pg_back_target(s,e->window)))return false;
        Target *t=e->window==overlay?overlay_targets:s->targets;
        int n=e->window==overlay?noverlay:s->target_count;
        for(int i=0;i<n;i++)if(ku_contains(t[i].rect,e->x,e->y)){
            if(slider_target(t[i])||t[i].action==QUERY||t[i].action==FORM_FIELD||
               t[i].action==EXT_TEXT||t[i].action==EXT_FILTER)return false;
            break;
        }
        pg_page.window=e->window;pg_page.drag=pg_drag_begin(e->x_root,e->y_root);pg_page.active=true;
        pg_page.at=monotonic_ms();pg_page.view=s->view;pg_page.page=s->page;pg_page.app=s->app_page;pg_page.quick=quick_page;
        return false;
    }
    if(!pg_page.active)return false;
    bool had_motion=pg_page.drag.moved;
    int delta=pg_drag_finish(&pg_page.drag,e->x_root,e->y_root,max(56,root_w/10));
    bool valid=e->window==pg_page.window&&pg_page.view==s->view&&pg_page.page==s->page&&
        pg_page.app==s->app_page&&pg_page.quick==quick_page&&!session_suspending&&!s->blank.window&&
        !navigation_busy(s)&&(!modal||wifi_form_mapped);
    pg_page.active=false;
    if(!pg_page.drag.moved&&valid)return false;
    if(!had_motion&&monotonic_ms()-pg_page.at>1000)valid=false;
    ku_cancel(&s->input);pressed_window=None;
    if(valid&&delta){
        Target *t=pg_page_target(s,e->window,delta);
        if(!t)t=pg_back_target(s,e->window);
        if(t){Target target=*t;action(s,target.action,target.arg,target.rect,target.rect.x);}
    }
    return true;
}
static bool pg_page_motion(Shell *s,XMotionEvent *e){
    if(!pg_page.active||e->window!=pg_page.window)return false;
    if(!(e->state&Button1Mask)){pg_page_cancel(s);return false;}
    bool had_motion=pg_page.drag.moved;
    if(pg_drag_motion(&pg_page.drag,e->x_root,e->y_root)){
        if(!had_motion&&pressed_window==None){pg_page_cancel(s);return true;}
        ku_cancel(&s->input);pressed_window=None;
    }
    return pg_page.drag.moved;
}
