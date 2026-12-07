/* File picker shares the same direction/threshold and touch-only marker. */
#include "pb626-gesture-x11.h"
static struct {bool active,moved;int x,y,axis,page;} pg_picker;
static bool pg_picker_event(Picker *p,XEvent *e){
    if(e->type==ConfigureNotify||e->type==UnmapNotify||e->type==KeyPress){
        pg_picker.active=false;return false;
    }
    if(e->type==ButtonPress&&e->xbutton.button==Button1){
        PgConfig c=pg_cached_config();
        pg_picker.active=c.enabled&&c.pages&&pages(p)>1&&pg_touch_tag(p->d,p->win,e->xbutton.time);
        pg_picker.x=e->xbutton.x_root;pg_picker.y=e->xbutton.y_root;pg_picker.page=p->page;
        pg_picker.axis=PG_PENDING;pg_picker.moved=false;
        return false;
    }
    if(!pg_picker.active)return false;
    if(e->type==MotionNotify){
        int dx=e->xmotion.x_root-pg_picker.x,dy=e->xmotion.y_root-pg_picker.y;
        if(abs(dx)>=16||abs(dy)>=16){
            pg_picker.moved=true;
            if(pg_picker.axis==PG_PENDING)pg_picker.axis=pg_axis(dx,dy,16);
        }
    }else if(e->type==ButtonRelease&&e->xbutton.button==Button1){
        int dx=e->xbutton.x_root-pg_picker.x,dy=e->xbutton.y_root-pg_picker.y;
        int axis=pg_picker.axis==PG_PENDING?pg_axis(dx,dy,16):pg_picker.axis;
        pg_picker.active=false;
        if(!pg_picker.moved&&abs(dx)<16&&abs(dy)<16)return false;
        int delta=pg_page_delta(axis,dx,dy,p->w/10>56?p->w/10:56);
        if(pg_picker.page==p->page&&delta&&p->page+delta>=0&&p->page+delta<pages(p)){
            p->page+=delta;p->focus=-1;draw(p);
        }
        return true;
    }
    return false;
}
