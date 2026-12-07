/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Included only in the normal Kaarne keyboard, not in USB HID keyboard.
 * One XI2 passive grab on the physical ELAN touchscreen; no resident daemon. */
#include "pb626-gesture.h"
#include <stdint.h>
#include <sys/stat.h>

static struct {
    int device,physical,touch,source,x,y,last_x,last_y,axis;
    int scroll_x,scroll_y,menu_width,menu_press,start,end,handle_drag,handle_anchor,handle_dx,handle_dy;
    int handle_x[2],handle_y[2],menu_count,menu_actions[4];
    gint64 handle_last;
    Time selection_time,clipboard_time;
    bool live,accepted,down,primary,editable,canvas_open,menu_visible,selection_pending,paste_only;
    guint timer,finish;
    Window target,menu,primary_owner,handles[2];
    PgConfig config;
    AtspiAccessible *object;
    char *selected,*clipboard;
    KuCanvas canvas;
} tg;

static Atom tg_atom(Keyboard *k,const char *name){return XInternAtom(k->display,name,False);}
static Window tg_active(Keyboard *k){
    Atom type;int fmt;unsigned long n,rest;unsigned char *p=NULL;Window w=None;
    if(XGetWindowProperty(k->display,k->root,k->active,0,1,False,XA_WINDOW,&type,&fmt,&n,&rest,&p)==Success&&
       type==XA_WINDOW&&fmt==32&&n==1)w=*(unsigned long *)p;
    if(p)XFree(p);
    return w;
}
static Window tg_parent(Keyboard *k,Window w){
    Window root,parent,*children=NULL;unsigned n;
    if(!XQueryTree(k->display,w,&root,&parent,&children,&n))return None;
    if(children)XFree(children);
    return parent;
}
static bool tg_within(Keyboard *k,Window child,Window parent){
    for(int i=0;i<24&&child&&child!=k->root;i++,child=tg_parent(k,child))
        if(child==parent)return true;
    return false;
}
static Window tg_at(Keyboard *k,int x,int y){
    Window w=k->root,child;int lx,ly;
    for(int i=0;i<24;i++){
        if(!XTranslateCoordinates(k->display,k->root,w,x,y,&lx,&ly,&child)||!child)break;
        w=child;
    }
    return w;
}
enum TgWindowKind {TG_SEMANTIC,TG_NATIVE,TG_BYPASS};
/* Gesture exclusions apply only to gesture recognition, not the OSK's
 * independent editable-focus recovery. Native/secure windows bypass both. */
static enum TgWindowKind tg_window_kind(Keyboard *k,Window w,const PgConfig *config){
    for(int i=0;i<24&&w&&w!=k->root;i++,w=tg_parent(k,w)){
        if(w==tg.menu||w==k->window||w==tg.handles[0]||w==tg.handles[1])return TG_BYPASS;
        char *name=NULL;XClassHint hint={0};
        XFetchName(k->display,w,&name);XGetClassHint(k->display,w,&hint);
        const char *cl=hint.res_class?hint.res_class:"",*res=hint.res_name?hint.res_name:"",*title=name?name:"";
        enum TgWindowKind kind=TG_SEMANTIC;
        if(!g_ascii_strncasecmp(cl,"kaarne",6)||!strncmp(title,"Kaarne",6))kind=TG_NATIVE;
        if(config&&(pg_excluded(config,cl)||pg_excluded(config,res)))kind=TG_BYPASS;
        if(!g_ascii_strcasecmp(cl,"koreader")||!g_ascii_strcasecmp(res,"koreader")||
           !g_ascii_strncasecmp(cl,"xsecurelock",11)||!g_ascii_strncasecmp(res,"xsecurelock",11)||
           !g_ascii_strncasecmp(title,"Kaarne Sleep",12)||!g_ascii_strncasecmp(title,"Kaarne Unlock",13)||!g_ascii_strncasecmp(cl,"auth_kaarne",11)||
           !g_ascii_strncasecmp(cl,"saver_kaarne",12))kind=TG_BYPASS;
        if(name)XFree(name);
        if(hint.res_class)XFree(hint.res_class);
        if(hint.res_name)XFree(hint.res_name);
        if(kind!=TG_SEMANTIC)return kind;
    }
    return TG_SEMANTIC;
}
static unsigned long tg_pid(Keyboard *k,Window w){
    Atom atom=tg_atom(k,"_NET_WM_PID");
    for(int i=0;i<24&&w&&w!=k->root;i++,w=tg_parent(k,w)){
        Atom type;int fmt;unsigned long n,rest,pid=0;unsigned char *p=NULL;
        if(XGetWindowProperty(k->display,w,atom,0,1,False,XA_CARDINAL,&type,&fmt,&n,&rest,&p)==Success&&
           type==XA_CARDINAL&&fmt==32&&n==1)pid=*(unsigned long *)p;
        if(p)XFree(p);
        if(pid)return pid;
    }
    return 0;
}
static AtspiAccessible *tg_hit_at(Keyboard *k,Window target,int x,int y){
    unsigned long pid=tg_pid(k,target);
    if(!pid)return NULL;
    AtspiAccessible *desktop=atspi_get_desktop(0);
    if(!desktop)return NULL;
    AtspiAccessible *app=NULL,*hit=NULL;
    gint64 deadline=g_get_monotonic_time()+150000;
    int count=atspi_accessible_get_child_count(desktop,NULL);
    for(int i=0;i<count&&i<48&&g_get_monotonic_time()<deadline;i++){
        AtspiAccessible *a=atspi_accessible_get_child_at_index(desktop,i,NULL);
        if(a&&atspi_accessible_get_process_id(a,NULL)==pid){app=a;break;}
        g_clear_object(&a);
    }
    g_object_unref(desktop);
    if(!app)return NULL;
    count=atspi_accessible_get_child_count(app,NULL);
    for(int i=0;i<count&&i<16&&!hit&&g_get_monotonic_time()<deadline;i++){
        AtspiAccessible *a=atspi_accessible_get_child_at_index(app,i,NULL);
        AtspiComponent *c=a?atspi_accessible_get_component_iface(a):NULL;
        if(c&&atspi_component_contains(c,x,y,ATSPI_COORD_TYPE_SCREEN,NULL)){
            hit=atspi_component_get_accessible_at_point(c,x,y,ATSPI_COORD_TYPE_SCREEN,NULL);
            if(!hit)hit=g_object_ref(a);
        }
        g_clear_object(&c);g_clear_object(&a);
    }
    g_object_unref(app);
    for(int i=0;i<8&&hit&&g_get_monotonic_time()<deadline;i++){
        AtspiComponent *c=atspi_accessible_get_component_iface(hit);
        AtspiAccessible *next=c?atspi_component_get_accessible_at_point(c,x,y,ATSPI_COORD_TYPE_SCREEN,NULL):NULL;
        g_clear_object(&c);
        if(!next||next==hit){g_clear_object(&next);break;}
        g_object_unref(hit);hit=next;
    }
    return hit;
}
/* A click may recover missed focus only inside the active X11 client.
 * Unlike clipboard/selection, password fields are legitimate OSK targets. */
static AtspiAccessible *tg_keyboard_field(Keyboard *k,Window focus,int x,int y){
    Window target=tg_at(k,x,y),active=tg_active(k);
    if(!active)active=focus;
    if(!tg_within(k,target,active)||!tg_within(k,focus,active)||tg_window_kind(k,target,NULL)!=TG_SEMANTIC)return NULL;
    AtspiAccessible *field=tg_hit_at(k,target,x,y);
    if(!field)return NULL;
    if(!osk_field(field,false))g_clear_object(&field);
    return field;
}
static bool tg_editable(AtspiAccessible *a){
    if(!a||atspi_accessible_get_role(a,NULL)==ATSPI_ROLE_PASSWORD_TEXT)return false;
    AtspiStateSet *s=atspi_accessible_get_state_set(a);
    bool ok=s&&atspi_state_set_contains(s,ATSPI_STATE_EDITABLE)&&
        atspi_state_set_contains(s,ATSPI_STATE_ENABLED)&&!atspi_state_set_contains(s,ATSPI_STATE_DEFUNCT);
    g_clear_object(&s);
    AtspiEditableText *e=ok?atspi_accessible_get_editable_text_iface(a):NULL;
    ok=e!=NULL;g_clear_object(&e);return ok;
}
static bool tg_semantics(Keyboard *k,bool select){
    g_clear_object(&tg.object);tg.object=tg_hit_at(k,tg.target,tg.x,tg.y);
    if(!tg.object)return false;
    AtspiRole role=atspi_accessible_get_role(tg.object,NULL);
    if(role==ATSPI_ROLE_PASSWORD_TEXT||role==ATSPI_ROLE_SLIDER||role==ATSPI_ROLE_SCROLL_BAR||
       role==ATSPI_ROLE_PUSH_BUTTON||role==ATSPI_ROLE_CHECK_BOX||role==ATSPI_ROLE_RADIO_BUTTON||
       role==ATSPI_ROLE_COMBO_BOX||role==ATSPI_ROLE_MENU_ITEM)return false;
    AtspiText *text=atspi_accessible_get_text_iface(tg.object);
    bool has_text=text!=NULL;g_clear_object(&text);
    if(select)return has_text&&(role==ATSPI_ROLE_TEXT||role==ATSPI_ROLE_ENTRY||role==ATSPI_ROLE_PARAGRAPH||
        role==ATSPI_ROLE_DOCUMENT_FRAME||role==ATSPI_ROLE_DOCUMENT_WEB||role==ATSPI_ROLE_TERMINAL||
        role==ATSPI_ROLE_LABEL||tg_editable(tg.object));
    if(has_text)return true;
    AtspiAccessible *node=g_object_ref(tg.object);
    bool scroll=false;
    for(int i=0;i<8&&node;i++){
        AtspiRole r=atspi_accessible_get_role(node,NULL);
        if(r==ATSPI_ROLE_SCROLL_PANE||r==ATSPI_ROLE_VIEWPORT||r==ATSPI_ROLE_DOCUMENT_WEB||
           r==ATSPI_ROLE_DOCUMENT_FRAME||r==ATSPI_ROLE_LIST||r==ATSPI_ROLE_TABLE||
           r==ATSPI_ROLE_TREE||r==ATSPI_ROLE_TERMINAL){scroll=true;break;}
        AtspiAccessible *parent=atspi_accessible_get_parent(node,NULL);
        g_object_unref(node);node=parent;
    }
    g_clear_object(&node);return scroll;
}
static void tg_pointer(Keyboard *k,int x,int y){
    XTestFakeMotionEvent(k->display,DefaultScreen(k->display),x,y,CurrentTime);
}
static void tg_button(Keyboard *k,unsigned b,bool press){XTestFakeButtonEvent(k->display,b,press,CurrentTime);}
static void tg_hide(Keyboard *k){
    if(tg.menu_visible)XUnmapWindow(k->display,tg.menu);
    tg.menu_visible=false;tg.menu_press=0;tg.selection_pending=false;tg.paste_only=false;tg.handle_drag=0;
    for(int i=0;i<2;i++)if(tg.handles[i])XUnmapWindow(k->display,tg.handles[i]);
    if(tg.finish){g_source_remove(tg.finish);tg.finish=0;}
    g_clear_pointer(&tg.selected,g_free);g_clear_object(&tg.object);tg.editable=false;
}
static void tg_end_timer(void){if(tg.timer){g_source_remove(tg.timer);tg.timer=0;}}
static void tg_allow(Keyboard *k,int mode){
    XIAllowTouchEvents(k->display,tg.source,tg.touch,k->root,mode);
    XFlush(k->display);
}
static void tg_cancel(Keyboard *k){
    tg_end_timer();
    if(tg.down){tg_button(k,Button1,false);tg.down=false;}
    if(tg.live&&!tg.accepted)tg_allow(k,XIRejectTouch);
    tg.live=false;tg.accepted=false;tg_hide(k);XFlush(k->display);
}
static void tg_accept(Keyboard *k){tg_allow(k,XIAcceptTouch);tg.accepted=true;}
static void tg_reject(Keyboard *k){tg_end_timer();tg_allow(k,XIRejectTouch);tg.live=false;tg.accepted=false;g_clear_object(&tg.object);}
static gboolean tg_hold(gpointer data){
    Keyboard *k=data;tg.timer=0;
    if(!tg.live||tg.axis!=PG_PENDING)return G_SOURCE_REMOVE;
    if(!tg.config.select||!tg_semantics(k,true)){tg_reject(k);return G_SOURCE_REMOVE;}
    tg_accept(k);tg.axis=PG_HOLD;
    tg_pointer(k,tg.x,tg.y);tg_button(k,Button1,true);tg.down=true;XFlush(k->display);
    return G_SOURCE_REMOVE;
}
static bool tg_range(AtspiAccessible *a,int *start,int *end,char **str){
    if(!a||atspi_accessible_get_role(a,NULL)==ATSPI_ROLE_PASSWORD_TEXT)return false;
    AtspiText *text=atspi_accessible_get_text_iface(a);
    if(!text)return false;
    AtspiRange *range=atspi_text_get_n_selections(text,NULL)==1?atspi_text_get_selection(text,0,NULL):NULL;
    bool ok=false;
    if(range&&range->start_offset>=0&&range->end_offset>range->start_offset&&range->end_offset-range->start_offset<=32768){
        char *value=atspi_text_get_text(text,range->start_offset,range->end_offset,NULL);
        if(value&&*value&&strlen(value)<=65536&&g_utf8_validate(value,-1,NULL)){
            *start=range->start_offset;*end=range->end_offset;*str=value;ok=true;
        }else g_free(value);
    }
    g_free(range);g_object_unref(text);return ok;
}
static bool tg_keyboard_free(Keyboard *k){
    int rc=XGrabKeyboard(k->display,k->root,False,GrabModeAsync,GrabModeAsync,CurrentTime);
    if(rc!=GrabSuccess)return false;
    XUngrabKeyboard(k->display,CurrentTime);XFlush(k->display);return true;
}
static bool tg_same_target(Keyboard *k){
    Window active=tg_active(k);
    return active&&tg_within(k,tg.target,active);
}
enum { TG_COPY=1,TG_CUT,TG_PASTE,TG_ALL };
static bool tg_focused_editable(void){
    if(!tg_editable(tg.object))return false;
    AtspiStateSet *set=atspi_accessible_get_state_set(tg.object);
    bool ok=set&&atspi_state_set_contains(set,ATSPI_STATE_FOCUSED);
    g_clear_object(&set);return ok;
}
static int tg_bottom(Keyboard *k,int height){
    return k->visible&&k->bounds.y>0?MIN(height,k->bounds.y):height;
}
static void tg_draw_menu(Keyboard *k){
    if(!tg.canvas_open||!tg.menu_visible)return;
    const char *lang=g_getenv("LANGUAGE");if(!lang||!*lang)lang=setlocale(LC_MESSAGES,NULL);
    bool ru=lang&&!strncmp(lang,"ru",2);
    const char *labels[]={NULL,ru?"Копировать":"Copy",ru?"Вырезать":"Cut",ru?"Вставить":"Paste",ru?"Выделить всё":"Select all"};
    ku_clear(&tg.canvas,(KuRect){0,0,tg.menu_width,64});
    ku_surface(&tg.canvas,(KuRect){0,0,tg.menu_width,64},8,KU_PAPER,KU_INK,2);
    for(int i=0;i<tg.menu_count;i++){
        int x=i*tg.menu_width/tg.menu_count,right=(i+1)*tg.menu_width/tg.menu_count;
        int action=tg.menu_actions[i];
        ku_button(&tg.canvas,(KuRect){x+4,4,right-x-8,56},labels[action],KU_SECONDARY_BUTTON,tg.menu_press==action?KU_FOCUSED:0);
    }
    XFlush(k->display);
}
static int tg_menu_hit(int x,int y){
    if(!tg.menu_visible||!tg.menu_count||x<0||y<0||x>=tg.menu_width||y>=64)return 0;
    return tg.menu_actions[MIN(tg.menu_count-1,x*tg.menu_count/tg.menu_width)];
}
static Window tg_create_popup(Keyboard *k,const char *name,long events){
    XSetWindowAttributes attr={.override_redirect=True,.background_pixel=WhitePixel(k->display,DefaultScreen(k->display)),.event_mask=events};
    Window w=XCreateWindow(k->display,k->root,0,0,1,1,0,CopyFromParent,InputOutput,CopyFromParent,
        CWOverrideRedirect|CWBackPixel|CWEventMask,&attr);
    if(w){
        XStoreName(k->display,w,name);
        XWMHints hints={.flags=InputHint,.input=False};XSetWMHints(k->display,w,&hints);
    }
    return w;
}
static bool tg_make_window(Keyboard *k){
    if(!tg.menu)tg.menu=tg_create_popup(k,"Kaarne Selection",ExposureMask|ButtonPressMask|ButtonReleaseMask);
    return tg.menu!=None;
}
static void tg_draw_handle(Keyboard *k,int i){
    Window w=tg.handles[i];if(!w)return;
    GC gc=XCreateGC(k->display,w,0,NULL);if(!gc)return;
    XSetForeground(k->display,gc,WhitePixel(k->display,DefaultScreen(k->display)));XFillRectangle(k->display,w,gc,0,0,32,38);
    XSetForeground(k->display,gc,BlackPixel(k->display,DefaultScreen(k->display)));
    XFillRectangle(k->display,w,gc,14,0,4,16);XFillArc(k->display,w,gc,4,10,24,24,0,360*64);
    XFreeGC(k->display,gc);XFlush(k->display);
}
static bool tg_refresh_range(void){
    int start,end;char *selected=NULL;
    if(!tg_range(tg.object,&start,&end,&selected))return false;
    g_free(tg.selected);tg.selected=selected;tg.start=start;tg.end=end;return true;
}
static bool tg_current_range(void){
    int start,end;char *selected=NULL;
    bool ok=tg.selected&&tg_range(tg.object,&start,&end,&selected)&&start==tg.start&&end==tg.end&&!strcmp(selected,tg.selected);
    g_free(selected);return ok;
}
static void tg_show_menu(Keyboard *k){
    if((!tg.selected&&!tg.paste_only)||!tg_same_target(k)){tg_hide(k);return;}
    XWindowAttributes root;
    if(!XGetWindowAttributes(k->display,k->root,&root)){tg_hide(k);return;}
    int bottom=tg_bottom(k,root.height),ax=tg.last_x,top=tg.last_y,low=tg.last_y+12;
    int count=0;
    if(!tg.primary&&tg.selected&&tg.object){
        AtspiText *text=atspi_accessible_get_text_iface(tg.object);
        if(text){
            count=atspi_text_get_character_count(text,NULL);
            AtspiRect *range=atspi_text_get_range_extents(text,tg.start,tg.end,ATSPI_COORD_TYPE_SCREEN,NULL);
            if(range&&range->width>0&&range->height>0&&range->y>=0&&range->y<bottom){
                ax=range->x+range->width/2;top=range->y;low=range->y+range->height;
            }
            g_free(range);
            for(int i=0;i<2;i++){
                AtspiRect *rect=tg.config.handles?atspi_text_get_character_extents(text,i?tg.end-1:tg.start,ATSPI_COORD_TYPE_SCREEN,NULL):NULL;
                if(rect&&rect->width>0&&rect->height>0&&rect->y>=0&&rect->y+rect->height+38<=bottom){
                    int x=rect->x+(i?rect->width:0),y=rect->y+rect->height;
                    if(x>=0&&x<root.width){
                        if(!tg.handles[i])tg.handles[i]=tg_create_popup(k,"Kaarne Selection Handle",ExposureMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask);
                        if(tg.handles[i]){
                            tg.handle_x[i]=x;tg.handle_y[i]=rect->y+rect->height/2;
                            XMoveResizeWindow(k->display,tg.handles[i],CLAMP(x-16,0,MAX(0,root.width-32)),y,32,38);
                            XMapRaised(k->display,tg.handles[i]);tg_draw_handle(k,i);
                        }
                    }else if(tg.handles[i])XUnmapWindow(k->display,tg.handles[i]);
                }else if(tg.handles[i])XUnmapWindow(k->display,tg.handles[i]);
                g_free(rect);
            }
            g_object_unref(text);
        }
    }
    tg.menu_count=0;tg.menu_press=0;
    if(tg.selected){
        tg.menu_actions[tg.menu_count++]=TG_COPY;
        if(tg.editable)tg.menu_actions[tg.menu_count++]=TG_CUT;
        if(!tg.primary&&count>tg.end-tg.start&&count<=32768)tg.menu_actions[tg.menu_count++]=TG_ALL;
    }else if(tg.paste_only)tg.menu_actions[tg.menu_count++]=TG_PASTE;
    if(!tg.config.menu||!tg.menu_count||!tg_make_window(k))return;
    tg.menu_width=MIN(root.width,178*tg.menu_count+4);
    int x=CLAMP(ax-tg.menu_width/2,0,MAX(0,root.width-tg.menu_width));
    int y=top>=76?top-72:low+(tg.config.handles?42:8);
    y=CLAMP(y,0,MAX(0,bottom-64));
    XMoveResizeWindow(k->display,tg.menu,x,y,(unsigned)tg.menu_width,64);
    if(!tg.canvas_open){
        tg.canvas_open=ku_open(&tg.canvas,k->display,tg.menu,DefaultVisual(k->display,DefaultScreen(k->display)),DefaultColormap(k->display,DefaultScreen(k->display)));
        if(!tg.canvas_open){tg_hide(k);return;}
    }
    tg.menu_visible=true;XMapRaised(k->display,tg.menu);tg_draw_menu(k);
}
static gboolean tg_finish(gpointer data){
    Keyboard *k=data;tg.finish=0;
    if(!tg_same_target(k)||!tg_keyboard_free(k)){tg_hide(k);return G_SOURCE_REMOVE;}
    if(tg_refresh_range()){
        tg.editable=tg_focused_editable();tg_show_menu(k);
    }else if(tg.config.menu&&tg.object&&atspi_accessible_get_role(tg.object,NULL)==ATSPI_ROLE_TERMINAL){
        /* VTE and other accessible terminals may publish a native PRIMARY
         * selection even when their accessible range is unavailable. */
        Window owner=XGetSelectionOwner(k->display,XA_PRIMARY);
        if(owner&&tg_within(k,owner,tg_active(k))&&tg_make_window(k)){
            tg.primary_owner=owner;tg.primary=true;tg.selection_pending=true;
            XConvertSelection(k->display,XA_PRIMARY,tg_atom(k,"UTF8_STRING"),tg_atom(k,"_PB626_SELECTION"),tg.menu,tg.selection_time);
            XFlush(k->display);
        }
    }else if(tg.config.menu&&tg_focused_editable()&&XGetSelectionOwner(k->display,tg_atom(k,"CLIPBOARD"))){
        tg.editable=true;tg.paste_only=true;tg_show_menu(k);
    }
    return G_SOURCE_REMOVE;
}
static void tg_move_handle(Keyboard *k,int x,int y,bool final){
    if(!tg.handle_drag||!tg_same_target(k)||!tg_keyboard_free(k)){tg_hide(k);return;}
    gint64 now=g_get_monotonic_time();
    if(!final&&now-tg.handle_last<80000)return;
    tg.handle_last=now;
    AtspiText *text=atspi_accessible_get_text_iface(tg.object);
    if(!text){tg_hide(k);return;}
    int offset=atspi_text_get_offset_at_point(text,x+tg.handle_dx,y+tg.handle_dy,ATSPI_COORD_TYPE_SCREEN,NULL);
    if(offset>=0){
        int start=tg.handle_drag==1?MIN(offset,tg.handle_anchor-1):tg.handle_anchor;
        int end=tg.handle_drag==1?tg.handle_anchor:MAX(offset+1,tg.handle_anchor+1);
        if(start>=0&&end>start&&end-start<=32768&&end<=atspi_text_get_character_count(text,NULL))
            atspi_text_set_selection(text,0,start,end,NULL);
    }
    g_object_unref(text);
    if(!tg_refresh_range()){tg_hide(k);return;}
    if(final){tg.handle_drag=0;tg.editable=tg_focused_editable();tg_show_menu(k);}
}
static void tg_scroll(Keyboard *k,int x,int y){
    int *remainder=tg.axis==PG_HORIZONTAL?&tg.scroll_x:&tg.scroll_y;
    *remainder+=tg.axis==PG_HORIZONTAL?x-tg.last_x:y-tg.last_y;
    int step=tg.config.step;
    tg_pointer(k,tg.x,tg.y);
    for(int i=0;i<8&&abs(*remainder)>=step;i++){
        unsigned b=tg.axis==PG_HORIZONTAL?(*remainder>0?6u:7u):(*remainder>0?4u:5u);
        tg_button(k,b,true);tg_button(k,b,false);
        *remainder+=*remainder>0?-step:step;
    }
    XFlush(k->display);
}
static void tg_touch(Keyboard *k,int kind,XIDeviceEvent *e){
    int x=(int)e->root_x,y=(int)e->root_y;
    if(kind==XI_TouchBegin){
        if(e->sourceid!=tg.physical){XIAllowTouchEvents(k->display,e->deviceid,e->detail,k->root,XIRejectTouch);XFlush(k->display);return;}
        if(tg.live){
            XIAllowTouchEvents(k->display,e->deviceid,e->detail,k->root,tg.accepted?XIAcceptTouch:XIRejectTouch);
            tg_cancel(k);return;
        }
        tg.config=pg_cached_config();
        Window w=tg_at(k,x,y);enum TgWindowKind mode=tg_window_kind(k,w,&tg.config);
        if(w==tg.menu||w==tg.handles[0]||w==tg.handles[1]){XIAllowTouchEvents(k->display,e->deviceid,e->detail,k->root,XIRejectTouch);XFlush(k->display);return;}
        tg_hide(k);
        tg.source=e->deviceid;tg.touch=e->detail;tg.target=w;tg.live=true;tg.accepted=false;
        tg.x=tg.last_x=x;tg.y=tg.last_y=y;tg.axis=PG_PENDING;tg.scroll_x=tg.scroll_y=0;tg.primary=false;
        if(mode==TG_NATIVE&&tg.config.enabled&&tg.config.pages){
            unsigned long stamp=e->time;
            XChangeProperty(k->display,w,tg_atom(k,"_PB626_TOUCH_BEGIN"),XA_CARDINAL,32,PropModeReplace,(unsigned char *)&stamp,1);
        }
        if(mode!=TG_SEMANTIC||!tg.config.enabled||(!tg.config.scroll&&!tg.config.select)||w==k->root||!tg_keyboard_free(k)){tg_reject(k);return;}
        tg.timer=g_timeout_add((guint)tg.config.hold,tg_hold,k);
        return;
    }
    if(!tg.live||e->detail!=tg.touch||e->deviceid!=tg.source)return;
    if(kind==XI_TouchUpdate){
        if(tg.axis==PG_PENDING){
            int dx=x-tg.x,dy=y-tg.y;
            if(abs(dx)<16&&abs(dy)<16)return;
            tg_end_timer();int axis=pg_axis(dx,dy,16);
            if(axis==PG_PENDING){if(abs(dx)<36&&abs(dy)<36)return;axis=abs(dx)>abs(dy)?PG_HORIZONTAL:PG_VERTICAL;}
            if(!tg.config.scroll||!tg_semantics(k,false)){tg_reject(k);return;}
            tg_accept(k);tg.axis=axis;
        }
        if(tg.axis==PG_HOLD){tg_pointer(k,x,y);XFlush(k->display);}
        else tg_scroll(k,x,y);
        tg.last_x=x;tg.last_y=y;
        return;
    }
    if(kind==XI_TouchEnd){
        tg_end_timer();
        if(!tg.accepted){tg_reject(k);return;}
        if(tg.down){
            tg_pointer(k,x,y);tg_button(k,Button1,false);tg.down=false;
            /* A stationary hold selects one word through the app's native double-click. */
            if(abs(x-tg.x)<16&&abs(y-tg.y)<16){tg_button(k,Button1,true);tg_button(k,Button1,false);}
            tg.last_x=x;tg.last_y=y;tg.selection_time=e->time;
            if(tg.config.menu||tg.config.handles)tg.finish=g_timeout_add(90,tg_finish,k);
        }
        /* Scrolling and holds without selection UI no longer need the
         * remote accessible once the touch sequence ends. */
        if(!tg.finish)g_clear_object(&tg.object);
        tg.live=false;tg.accepted=false;XFlush(k->display);
    }
}
static void tg_copy(Keyboard *k,bool cut,Time time){
    if(!tg.selected||!tg_same_target(k)||!tg_keyboard_free(k))return;
    if(!tg.primary){if(!tg_current_range())return;}
    else if(XGetSelectionOwner(k->display,XA_PRIMARY)!=tg.primary_owner)return;
    if(cut){
        if(tg.primary||!tg.editable||!tg_focused_editable())return;
        AtspiEditableText *edit=atspi_accessible_get_editable_text_iface(tg.object);
        if(edit){atspi_editable_text_cut_text(edit,tg.start,tg.end,NULL);g_object_unref(edit);}
        return;
    }
    g_free(tg.clipboard);tg.clipboard=g_strdup(tg.selected);tg.clipboard_time=time;
    XSetSelectionOwner(k->display,tg_atom(k,"CLIPBOARD"),tg.menu,time);XFlush(k->display);
}
static void tg_paste(Keyboard *k){
    if(!tg.paste_only||!tg_same_target(k)||!tg_keyboard_free(k)||!tg_focused_editable()||
       !XGetSelectionOwner(k->display,tg_atom(k,"CLIPBOARD")))return;
    AtspiText *text=atspi_accessible_get_text_iface(tg.object);
    if(!text)return;
    int caret=atspi_text_get_caret_offset(text,NULL),n=atspi_text_get_n_selections(text,NULL);
    g_object_unref(text);
    if(caret<0||n!=0)return;
    AtspiEditableText *edit=atspi_accessible_get_editable_text_iface(tg.object);
    if(edit){atspi_editable_text_paste_text(edit,caret,NULL);g_object_unref(edit);}
}
static void tg_select_all(Keyboard *k){
    if(tg.primary||!tg_same_target(k)||!tg_keyboard_free(k)||!tg_current_range())return;
    AtspiText *text=atspi_accessible_get_text_iface(tg.object);
    if(!text)return;
    int count=atspi_text_get_character_count(text,NULL);
    bool ok=count>0&&count<=32768&&atspi_text_set_selection(text,0,0,count,NULL);
    g_object_unref(text);
    if(ok&&tg_refresh_range())tg_show_menu(k);
}
static bool tg_event(Keyboard *k,XEvent *e){
    if(e->type==GenericEvent&&e->xcookie.extension==k->xi_opcode&&
       (e->xcookie.evtype==XI_TouchBegin||e->xcookie.evtype==XI_TouchUpdate||e->xcookie.evtype==XI_TouchEnd)){
        if(XGetEventData(k->display,&e->xcookie)){
            tg_touch(k,e->xcookie.evtype,e->xcookie.data);XFreeEventData(k->display,&e->xcookie);
        }
        return true;
    }
    if(e->type==SelectionRequest&&e->xselectionrequest.owner==tg.menu){
        XSelectionRequestEvent *q=&e->xselectionrequest;
        XEvent reply={0};reply.xselection.type=SelectionNotify;reply.xselection.display=q->display;
        reply.xselection.requestor=q->requestor;reply.xselection.selection=q->selection;reply.xselection.target=q->target;
        reply.xselection.time=q->time;reply.xselection.property=None;
        Atom property=q->property?q->property:q->target,utf=tg_atom(k,"UTF8_STRING"),targets=tg_atom(k,"TARGETS");
        if(tg.clipboard&&q->selection==tg_atom(k,"CLIPBOARD")){
            if(q->target==targets){Atom list[]={targets,utf,tg_atom(k,"TIMESTAMP"),tg_atom(k,"TEXT")};XChangeProperty(k->display,q->requestor,property,XA_ATOM,32,PropModeReplace,(unsigned char *)list,4);reply.xselection.property=property;}
            else if(q->target==tg_atom(k,"TIMESTAMP")){unsigned long stamp=tg.clipboard_time;XChangeProperty(k->display,q->requestor,property,XA_INTEGER,32,PropModeReplace,(unsigned char *)&stamp,1);reply.xselection.property=property;}
            else if(q->target==utf||q->target==tg_atom(k,"TEXT")){XChangeProperty(k->display,q->requestor,property,utf,8,PropModeReplace,(unsigned char *)tg.clipboard,(int)strlen(tg.clipboard));reply.xselection.property=property;}
        }
        XSendEvent(k->display,q->requestor,False,0,&reply);XFlush(k->display);return true;
    }
    if(e->type==SelectionClear&&e->xselectionclear.window==tg.menu){g_clear_pointer(&tg.clipboard,g_free);return true;}
    if(e->type==SelectionNotify&&e->xselection.requestor==tg.menu){
        Atom prop=e->xselection.property,type;int fmt;unsigned long n,rest;unsigned char *p=NULL;
        if(tg.selection_pending&&e->xselection.time==tg.selection_time&&e->xselection.selection==XA_PRIMARY&&prop==tg_atom(k,"_PB626_SELECTION")&&tg_same_target(k)&&XGetSelectionOwner(k->display,XA_PRIMARY)==tg.primary_owner&&
           XGetWindowProperty(k->display,tg.menu,prop,0,16384,True,tg_atom(k,"UTF8_STRING"),&type,&fmt,&n,&rest,&p)==Success&&
           type==tg_atom(k,"UTF8_STRING")&&fmt==8&&n&&n<=65536&&!rest&&g_utf8_validate((char *)p,(gssize)n,NULL)){
            g_clear_pointer(&tg.selected,g_free);tg.selected=g_strndup((char *)p,n);tg_show_menu(k);
        }
        if(p)XFree(p);
        tg.selection_pending=false;
        return true;
    }
    for(int i=0;i<2;i++)if(tg.handles[i]&&e->xany.window==tg.handles[i]){
        if(e->type==Expose&&e->xexpose.count==0)tg_draw_handle(k,i);
        if(e->type==ButtonPress&&e->xbutton.button==Button1&&tg_same_target(k)&&tg_keyboard_free(k)&&tg_current_range()){
            tg.handle_drag=i+1;tg.handle_anchor=i?tg.start:tg.end;
            tg.handle_dx=tg.handle_x[i]-e->xbutton.x_root;tg.handle_dy=tg.handle_y[i]-e->xbutton.y_root;tg.handle_last=0;
            if(tg.menu_visible)XUnmapWindow(k->display,tg.menu);
            tg.menu_visible=false;
        }
        if(e->type==MotionNotify&&tg.handle_drag==i+1)tg_move_handle(k,e->xmotion.x_root,e->xmotion.y_root,false);
        if(e->type==ButtonRelease&&e->xbutton.button==Button1&&tg.handle_drag==i+1)tg_move_handle(k,e->xbutton.x_root,e->xbutton.y_root,true);
        return true;
    }
    if(tg.menu&&e->xany.window==tg.menu){
        if(e->type==Expose&&e->xexpose.count==0)tg_draw_menu(k);
        if(e->type==ButtonPress&&e->xbutton.button==Button1){tg.menu_press=tg_menu_hit(e->xbutton.x,e->xbutton.y);tg_draw_menu(k);}
        if(e->type==ButtonRelease&&e->xbutton.button==Button1){
            int hit=tg_menu_hit(e->xbutton.x,e->xbutton.y);
            if(hit&&hit==tg.menu_press){
                if(hit==TG_ALL){tg_select_all(k);tg.menu_press=0;tg_draw_menu(k);return true;}
                if(hit==TG_PASTE)tg_paste(k);
                else tg_copy(k,hit==TG_CUT,e->xbutton.time);
            }
            tg_hide(k);
        }
        return true;
    }
    /* No WM_CLASS/title queries for unrelated window mappings in idle. */
    if(e->type==MapNotify&&(tg.live||tg.object||tg.selected||tg.paste_only||tg.menu_visible||tg.selection_pending)&&
       e->xmap.window!=tg.menu&&e->xmap.window!=k->window&&e->xmap.window!=tg.handles[0]&&e->xmap.window!=tg.handles[1]&&
       tg_window_kind(k,e->xmap.window,&tg.config)==TG_BYPASS)tg_cancel(k);
    if(e->type==ClientMessage&&e->xclient.message_type==tg_atom(k,"_KAARNE_SESSION_LIFECYCLE")&&e->xclient.data.l[0]>=1&&e->xclient.data.l[0]<=4)tg_cancel(k);
    if((e->type==ConfigureNotify&&e->xconfigure.window==k->root)||
       (e->type==PropertyNotify&&e->xproperty.atom==k->active&&(tg.menu_visible||tg.selected||tg.paste_only)&&!tg_same_target(k)))tg_cancel(k);
    return false;
}
/* Xorg device names are arbitrary. Match the board's stable evdev alias. */
static bool tg_board_touch(Keyboard *k,int id,const struct stat *board){
    Atom property=XInternAtom(k->display,"Device Node",True),type=None;
    int format=0;unsigned long count=0,rest=0;unsigned char *data=NULL;
    bool match=false;
    if(property!=None&&XIGetProperty(k->display,id,property,0,1024,False,XA_STRING,
                                    &type,&format,&count,&rest,&data)==Success&&
       type==XA_STRING&&format==8&&count>0&&count<4096&&!rest&&data){
        char node[4096];struct stat st;
        memcpy(node,data,count);node[count]=0;
        match=!stat(node,&st)&&S_ISCHR(st.st_mode)&&st.st_rdev==board->st_rdev;
    }
    if(data)XFree(data);
    return match;
}
static void tg_init(Keyboard *k){
    if(!getenv("PB626_SYSTEM_GESTURES")||!k->xi_opcode)return;
    struct stat board;
    if(stat("/dev/input/pb626_touch",&board)||!S_ISCHR(board.st_mode)){
        fprintf(stderr,"PB626: touch alias unavailable; using native input\n");return;
    }
    int n=0;XIDeviceInfo *devices=XIQueryDevice(k->display,XIAllDevices,&n);
    if(!devices)return;
    for(int i=0;i<n;i++){
        if(!devices[i].enabled||devices[i].use!=XISlavePointer)continue;
        bool direct=false;
        for(int j=0;j<devices[i].num_classes;j++)if(devices[i].classes[j]->type==XITouchClass&&
            ((XITouchClassInfo *)devices[i].classes[j])->mode==XIDirectTouch)direct=true;
        if(!direct||!tg_board_touch(k,devices[i].deviceid,&board))continue;
        unsigned char bits[XIMaskLen(XI_TouchEnd)]={0};
        XISetMask(bits,XI_TouchBegin);XISetMask(bits,XI_TouchUpdate);XISetMask(bits,XI_TouchEnd);
        int grab=devices[i].attachment;
        XIEventMask mask={grab,sizeof bits,bits};
        XIGrabModifiers mods={XIAnyModifier,0};
        if(XIGrabTouchBegin(k->display,grab,k->root,False,&mask,1,&mods)==Success&&mods.status==GrabSuccess){
            tg.device=grab;tg.physical=devices[i].deviceid;
            fprintf(stderr,"PB626: XI2 gestures active (source %d, master %d)\n",tg.physical,tg.device);
        }else fprintf(stderr,"PB626: XI2 touch grab unavailable; using native input\n");
        break;
    }
    if(!tg.device)fprintf(stderr,"PB626: no usable board touch grab; using native input\n");
    XIFreeDeviceInfo(devices);XFlush(k->display);
}
static void tg_shutdown(Keyboard *k){
    tg_cancel(k);
    if(tg.device){XIGrabModifiers mods={XIAnyModifier,0};XIUngrabTouchBegin(k->display,tg.device,k->root,1,&mods);}
    if(tg.canvas_open)ku_close(&tg.canvas);
    g_clear_pointer(&tg.clipboard,g_free);
    if(tg.menu)XDestroyWindow(k->display,tg.menu);
    for(int i=0;i<2;i++)if(tg.handles[i])XDestroyWindow(k->display,tg.handles[i]);
}
