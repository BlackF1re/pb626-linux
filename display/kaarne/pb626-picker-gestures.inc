/* File picker shares the same direction/threshold and touch-only marker. */
#include "pb626-gesture-x11.h"
static struct {bool active;PgDrag drag;int page;} pg_picker;
static bool pg_picker_event(Picker *p,XEvent *e){
    if(e->type==ConfigureNotify||e->type==UnmapNotify||e->type==KeyPress){
        pg_picker.active=false;return false;
    }
    if(e->type==ButtonPress&&e->xbutton.button==Button1){
        PgConfig c=pg_cached_config();
        pg_picker.active=c.enabled&&c.pages&&pages(p)>1&&pg_touch_tag(p->d,p->win,e->xbutton.time);
        pg_picker.drag=pg_drag_begin(e->xbutton.x_root,e->xbutton.y_root);pg_picker.page=p->page;
        return false;
    }
    if(!pg_picker.active)return false;
    if(e->type==MotionNotify){
        pg_drag_motion(&pg_picker.drag,e->xmotion.x_root,e->xmotion.y_root);
    }else if(e->type==ButtonRelease&&e->xbutton.button==Button1){
        pg_picker.active=false;
        int delta=pg_drag_finish(&pg_picker.drag,e->xbutton.x_root,e->xbutton.y_root,p->w/10>56?p->w/10:56);
        if(!pg_picker.drag.moved)return false;
        if(pg_picker.page==p->page&&delta&&p->page+delta>=0&&p->page+delta<pages(p)){
            p->page+=delta;p->focus=-1;draw(p);
        }
        return true;
    }
    return false;
}
