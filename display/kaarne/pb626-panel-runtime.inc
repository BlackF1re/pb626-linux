/* Included after the shared dock() implementation. No extra process.
 * Status bar stays outside the universal model and owns its whole edge. */
enum { PN_CELLS=PN_ITEMS+PT_LIMIT+12 };
typedef struct {
    KuRect rect;int item,arg,on,found;Window client;
    char label[128],app[128];WidgetData widget;
} PanelCell;
typedef struct {
    Window win;bool shown,valid;int width,height,theme,font,edge,count,tab_offset;
    PanelCell cells[PN_CELLS];
} PanelRuntime;
static PanelRuntime universal[PN_LIMIT];
static struct {Window panel,client;int item,arg,index;KuRect rect;unsigned long at;} panel_press;
static void universal_cancel(void){memset(&panel_press,0,sizeof panel_press);}
static int universal_index(Window w){
    if(w)for(int i=0;i<PN_LIMIT;i++)if(universal[i].win==w)return i;
    return -1;
}
static bool universal_owns(Window w){return universal_index(w)>=0;}
static bool universal_panel_shown(int i){return i>=0&&i<PN_LIMIT&&universal[i].shown;}
static unsigned universal_widget_mask(Shell *s){
    unsigned mask=0;
    if(!s->panel_model_active||panel_mode||fullscreen_active)return 0;
    for(int i=0;i<s->panel_model.count;i++)if(universal[i].shown){
        PanelSpec *p=&s->panel_model.panels[i];
        for(int j=0;j<p->count;j++)if(p->items[j]>=PN_WIDGET_FIRST&&p->items[j]<PN_EXTERNAL_FIRST)mask|=1u<<(p->items[j]-PN_WIDGET_FIRST);
    }
    return mask;
}
static void universal_legacy_summary(Shell *s){
    if(!s->panel_model_active)return;
    int keys=0;bool first=true;
    for(int i=0;i<s->panel_model.count;i++){
        PanelSpec *p=&s->panel_model.panels[i];if(!p->enabled)continue;
        for(int j=0;j<p->count;j++)if(p->items[j]<4){
            keys|=1<<p->items[j];if(first){s->panel_position=p->edge;first=false;}
        }
    }
    /* Keep quick navigation as a fallback unless all three destinations exist. */
    s->panel_visible=(keys&7)==7;s->panel_keys=keys?keys:7;
    if(!s->panel_visible)s->status_visible=1;
}
static bool universal_navigation_visible(Shell *s){
    unsigned keys=0;
    for(int i=0;i<s->panel_model.count;i++)if(universal[i].shown){
        const PanelSpec *p=&s->panel_model.panels[i];
        for(int j=0;j<p->count;j++)if(p->items[j]>=PN_HOME&&p->items[j]<=PN_WINDOWS)keys|=1u<<p->items[j];
    }
    return (keys&7u)==7u;
}
static void universal_hide(Shell *s){
    for(int i=0;i<PN_LIMIT;i++)if(universal[i].win&&universal[i].shown){
        dock(s,universal[i].win,universal[i].edge,24,0);universal[i].shown=false;universal[i].valid=false;
    }
}
static void universal_geometry(Shell *s){
    for(int i=0;i<PN_LIMIT;i++){
        PanelRuntime *v=&universal[i];v->valid=false;
        PanelSpec *p=i<s->panel_model.count?&s->panel_model.panels[i]:NULL;
        if(!p||!p->enabled||panel_mode){
            if(v->win){pt_begin(&tray,v->win);pt_end(&tray,v->win);}
            if(v->win)dock(s,v->win,v->edge,24,0);
            v->shown=false;continue;
        }
        int available=p->edge<2?root_h-margins[0]-margins[1]:root_w-margins[2]-margins[3];
        int thickness=min(p->thick,available-240);
        if(thickness<24){
            if(v->win){pt_begin(&tray,v->win);pt_end(&tray,v->win);}
            if(v->win)dock(s,v->win,v->edge,24,0);
            v->shown=false;continue;
        }
        if(!v->win){
            v->win=create_window(s,0,64,64);
            if(!v->win)continue;
            set_atoms(s,v->win,s->net_type,&s->dock_type,1);
            XWMHints hint={0};hint.flags=InputHint;hint.input=False;XSetWMHints(s->d,v->win,&hint);
        }
        v->edge=p->edge;XStoreName(s->d,v->win,p->name);
        dock(s,v->win,p->edge,thickness,1);v->shown=!fullscreen_active;
    }
    if(!fullscreen_active&&!panel_mode)widget_refresh_sources(s,universal_widget_mask(s));
}
static KuRect universal_rect(bool vertical,int start,int extent,int thick){
    return vertical?(KuRect){0,start,thick,extent}:(KuRect){start,0,extent,thick};
}
static bool universal_same(const PanelCell *a,const PanelCell *b){
    return a->rect.x==b->rect.x&&a->rect.y==b->rect.y&&a->rect.w==b->rect.w&&a->rect.h==b->rect.h&&
        a->item==b->item&&a->arg==b->arg&&a->on==b->on&&a->found==b->found&&a->client==b->client&&
        !strcmp(a->label,b->label)&&!strcmp(a->app,b->app)&&widget_equal(&a->widget,&b->widget);
}
static void universal_paint(Shell *s,const PanelCell *c,int edge){
    KuRect r=c->rect;bool vertical=edge>=2;
    if(c->item==PN_SPACER)return;
    if(c->item>=PN_EXTERNAL_FIRST||c->item==PN_TRAY){
        PtEntry *e=c->arg>0?pt_serial(&tray,(unsigned)c->arg):NULL;
        if(e&&e->kind!=PT_XEMBED)tray_paint_icon(s,e,r);
        else if(!c->client)ku_text(&s->ui,r,KU_META,KU_INK,c->label,true);
        return;
    }
    if(c->item>=PN_WIDGET_FIRST){
        widget_tile(s,r,&c->widget,false,false);return;
    }
    if(c->item==PN_TABS&&c->client){
        int side=min(28,min(r.w,r.h)-8);
        if(side>0){
            KuRect icon={vertical?r.x+(r.w-side)/2:r.x+4,vertical?r.y+4:r.y+(r.h-side)/2,side,side};
            window_icon(s,c->client,icon,c->app,KU_PAPER,true);
            KuRect label=vertical?(KuRect){r.x+2,r.y+side+6,r.w-4,r.h-side-8}:(KuRect){r.x+side+8,r.y,r.w-side-12,r.h};
            if(label.w>0&&label.h>0)ku_text(&s->ui,label,KU_META,KU_INK,c->label,vertical);
        }
    }else{
        const KuIcon icons[]={KU_HOME,KU_GRID,KU_WINDOWS,KU_KEYBOARD,KU_WINDOWS,KU_SETTINGS,KU_DOWN,KU_POWER,KU_REFRESH,KU_GRID,KU_GRID};
        KuIcon icon=c->item==PN_TABS?KU_DOWN:icons[c->item];
        int side=min(36,min(r.w,r.h)-12);
        if(side>0){
            KuRect q={r.x+(r.w-side)/2,r.y+(r.h-side)/2,side,side};
            int tw=ku_text_width(&s->ui,KU_META,c->label);
            if(!vertical&&r.w>=side+tw+24){q.x=r.x+(r.w-side-tw-8)/2;ku_text(&s->ui,(KuRect){q.x+side+8,r.y,tw,r.h},KU_META,KU_INK,c->label,false);}
            ku_icon(&s->ui,q,icon,KU_INK);
        }
    }
    if(c->on){KuRect mark=nav_mark(r,edge);ku_surface(&s->ui,mark,1,KU_INK,KU_INK,0);}
}
static void universal_append(PanelCell next[PN_CELLS],int *count,PanelCell c){
    if(*count<PN_CELLS&&c.rect.w>0&&c.rect.h>0)next[(*count)++]=c;
}
static void universal_draw_one(Shell *s,int index,bool force){
    if(index<0||index>=s->panel_model.count)return;
    PanelRuntime *v=&universal[index];PanelSpec *p=&s->panel_model.panels[index];
    if(!v->shown||!v->win||fullscreen_active||panel_mode)return;
    XWindowAttributes a;if(!XGetWindowAttributes(s->d,v->win,&a)||a.map_state!=IsViewable)return;
    bool vertical=p->edge>=2;int length=vertical?a.height:a.width,thick=vertical?a.width:a.height;
    if(length<=0||thick<=0)return;
    PanelCell next[PN_CELLS]={0};int count=0,flex=0,normal=0;
    for(int i=0;i<p->count;i++)if(p->items[i]==PN_TABS||p->items[i]==PN_SPACER||p->items[i]==PN_TRAY)flex++;else normal++;
    int fixed=flex?min(max(64,thick),length/max(1,p->count)):length/max(1,p->count);
    int remaining=max(0,length-fixed*normal),used=0,fi=0;
    bool weighted=pn_weighted(p);int weight_total=0,weight_used=0;
    if(weighted)for(int i=0;i<p->count;i++)weight_total+=pn_weight(p,p->items[i]);
    Window active=active_window(s);
    for(int i=0;i<p->count;i++){
        int id=p->items[i];bool grow=id==PN_TABS||id==PN_SPACER||id==PN_TRAY;
        int extent=grow?(remaining*(fi+1)/max(1,flex)-remaining*fi/max(1,flex)):fixed;
        if(grow)fi++;
        if(weighted){int weight=pn_weight(p,id);extent=length*(weight_used+weight)/max(1,weight_total)-length*weight_used/max(1,weight_total);weight_used+=weight;}
        if(i==p->count-1)extent=length-used;
        KuRect rect=universal_rect(vertical,used,extent,thick);used+=extent;
        if(extent<=0)continue;
        if(id==PN_TABS){
            int room=extent/max(64,thick),n=s->window_count;
            if(n<=0){PanelCell c={.rect=rect,.item=id,.arg=-2};snprintf(c.label,sizeof c.label,"%s",_("Windows"));universal_append(next,&count,c);continue;}
            if(room<2&&n>1){PanelCell c={.rect=rect,.item=id,.arg=-2};snprintf(c.label,sizeof c.label,"%d",n);universal_append(next,&count,c);continue;}
            int capacity=min(max(1,room),12);
            if(v->tab_offset>=n)v->tab_offset=0;
            bool more=v->tab_offset>0||n>capacity;
            int visible=min(n-v->tab_offset,capacity-(more?1:0));visible=max(1,visible);
            int cells=visible+(more?1:0),start=used-extent;
            for(int j=0;j<cells;j++){
                int l=extent*j/cells,r=extent*(j+1)/cells;
                PanelCell c={.rect=universal_rect(vertical,start+l,r-l,thick),.item=id,.arg=-1};
                if(j<visible){
                    c.client=s->windows[v->tab_offset+j];c.arg=visible;
                    title_for(s,c.client,c.label,sizeof c.label,c.app,sizeof c.app);
                    c.on=c.client==active;int app=app_find(s,c.app);c.found=app>=0&&icon_get(s,s->apps[app].id)?1:0;
                }else{c.arg=visible;snprintf(c.label,sizeof c.label,"…");}
                universal_append(next,&count,c);
            }
        }else if(id==PN_TRAY||id>=PN_EXTERNAL_FIRST){
            PtEntry *list[PT_LIMIT];const char *key=id>=PN_EXTERNAL_FIRST?p->external[id-PN_EXTERNAL_FIRST]:NULL;
            int n=tray_collect(s,index,key,id==PN_TRAY,list),cap=max(1,extent/max(24,min(thick,48)));
            int shown=min(n,cap);bool more=n>cap;if(more)shown--;
            int cells=max(1,shown+(more?1:0)),start=used-extent;
            for(int j=0;j<cells;j++){
                int l=extent*j/cells,r=extent*(j+1)/cells;
                PanelCell c={.rect=universal_rect(vertical,start+l,r-l,thick),.item=id,.arg=0};
                if(j<shown){c.client=list[j]->client;c.arg=(int)list[j]->serial;c.found=(int)list[j]->revision;}
                else if(more)snprintf(c.label,sizeof c.label,"+%d",n-shown);
                else snprintf(c.label,sizeof c.label,"%.95s",key?tray_key_name(key):_("System tray"));
                universal_append(next,&count,c);
            }
        }else{
            PanelCell c={.rect=rect,.item=id,.arg=0};
            snprintf(c.label,sizeof c.label,"%s",panel_item_name(id));
            c.on=id<3&&s->visible&&s->view==id;
            if(id>=PN_WIDGET_FIRST&&id<PN_EXTERNAL_FIRST)c.widget=widget_data(s,id-PN_WIDGET_FIRST,true);
            universal_append(next,&count,c);
        }
    }
    bool reset=force||!v->valid||v->width!=a.width||v->height!=a.height||v->edge!=p->edge||v->theme!=s->theme||v->font!=s->font_percent||v->count!=count;
    if(!reset)for(int i=0;i<count;i++)if(memcmp(&v->cells[i].rect,&next[i].rect,sizeof(KuRect))){reset=true;break;}
    Drawable prior=s->ui.drawable;
    ku_target(&s->ui,v->win);ku_font_scale(&s->ui,max(40,s->font_percent*min(thick,64)/64));
    if(reset)ku_clear(&s->ui,(KuRect){0,0,a.width,a.height});
    for(int i=0;i<count;i++)if(reset||!universal_same(&v->cells[i],&next[i])){
        KuRect r=next[i].rect;ku_clip(&s->ui,r);
        if(!reset)ku_clear(&s->ui,r);
        universal_paint(s,&next[i],p->edge);ku_unclip(&s->ui);
    }
    if(reset||count){
        /* Only redraw the seam when geometry changed. */
        if(reset){KuRect seam=p->edge==0?(KuRect){0,0,a.width,2}:p->edge==1?(KuRect){0,a.height-2,a.width,2}:
            p->edge==2?(KuRect){a.width-2,0,2,a.height}:(KuRect){0,0,2,a.height};
            ku_surface(&s->ui,seam,0,KU_LINE,KU_LINE,0);}
    }
    pt_begin(&tray,v->win);
    for(int i=0;i<count;i++)if((next[i].item==PN_TRAY||next[i].item>=PN_EXTERNAL_FIRST)&&next[i].arg>0){
        PtEntry *e=pt_serial(&tray,(unsigned)next[i].arg);KuRect r=next[i].rect;int size=max(1,min(48,min(r.w,r.h)-4));
        if(e)pt_place(&tray,e,v->win,r.x+(r.w-size)/2,r.y+(r.h-size)/2,size);
    }
    pt_end(&tray,v->win);
    memcpy(v->cells,next,sizeof next);v->count=count;v->valid=true;v->width=a.width;v->height=a.height;
    v->theme=s->theme;v->font=s->font_percent;v->edge=p->edge;
    ku_font_scale(&s->ui,s->font_percent);
    if(prior)ku_target(&s->ui,prior);
}
static void universal_draw(Shell *s,bool force){
    if(!s->panel_model_active||panel_mode||fullscreen_active)return;
    bool tabs=false;for(int i=0;i<s->panel_model.count;i++)if(universal[i].shown&&pn_find(&s->panel_model.panels[i],PN_TABS)>=0)tabs=true;
    if(tabs)read_windows(s);
    for(int i=0;i<s->panel_model.count;i++)universal_draw_one(s,i,force);
}
static int universal_hit(PanelRuntime *p,int x,int y){
    for(int i=0;i<p->count;i++)if(ku_contains(p->cells[i].rect,x,y))return i;
    return -1;
}
static void universal_tap(Shell *s,int index,int item,int arg,Window client){
    PanelSpec *p=&s->panel_model.panels[index];
    if(item==PN_TABS){
        if(client){activate(s,client);return;}
        if(arg>=1){PanelRuntime *v=&universal[index];v->tab_offset=v->tab_offset+arg>=s->window_count?0:v->tab_offset+arg;universal_draw_one(s,index,true);return;}
        action(s,GO,WINDOWS,(KuRect){0},0);return;
    }
    if(item==PN_TRAY||item>=PN_EXTERNAL_FIRST){if(arg>0){PtEntry *e=pt_serial(&tray,(unsigned)arg);if(e&&e->kind!=PT_XEMBED){action(s,TRAY_ACTIVATE,arg,(KuRect){0},0);return;}}action(s,GO,TRAY_VIEW,(KuRect){0},0);return;}
    if(item>=PN_WIDGET_FIRST&&item<PN_EXTERNAL_FIRST){action(s,QUICK_WIDGET,item-PN_WIDGET_FIRST,(KuRect){0},0);return;}
    if(item>=0&&item<3){action(s,GO,item,(KuRect){0},0);return;}
    if(item==PN_KEYBOARD){action(s,KEYBOARD,0,(KuRect){0},0);return;}
    if(item==PN_SETTINGS){action(s,GO,SETTINGS,(KuRect){0},0);return;}
    if(item==PN_QUICK){action(s,QUICK_OPEN,0,(KuRect){0},0);return;}
    if(item==PN_POWER){action(s,GO,POWER,(KuRect){0},0);return;}
    if(item==PN_REFRESH){action(s,REFRESH,0,(KuRect){0},0);return;}
    if(p->tap==PN_TAP_QUICK)action(s,QUICK_OPEN,0,(KuRect){0},0);
    else if(p->tap>=PN_TAP_HOME&&p->tap<=PN_TAP_SETTINGS){const int views[]={HOME,APPS,WINDOWS,SETTINGS};action(s,GO,views[p->tap-PN_TAP_HOME],(KuRect){0},0);}
}
static int universal_deadline(Shell *s){
    int i=universal_index(panel_press.panel);
    if(i<0||!panel_press.client||i>=s->panel_model.count)return -1;
    unsigned long elapsed=monotonic_ms()-panel_press.at,hold=(unsigned long)s->panel_model.panels[i].hold;
    return elapsed>=hold?0:(int)(hold-elapsed);
}
static void universal_tick(Shell *s){
    if(!panel_press.panel)return;
    if(s->quick||modal||session_suspending||s->blank.window||fullscreen_active||panel_mode){universal_cancel();return;}
    if(universal_deadline(s)!=0)return;
    int panel=universal_index(panel_press.panel),hit=panel_press.index;
    if(panel<0||hit<0||hit>=universal[panel].count||universal[panel].cells[hit].client!=panel_press.client){universal_cancel();return;}
    Window root,child,client=panel_press.client;int rx,ry,x,y;unsigned mask;
    bool inside=XQueryPointer(s->d,panel_press.panel,&root,&child,&rx,&ry,&x,&y,&mask)&&
        (mask&Button1Mask)&&ku_contains(panel_press.rect,x,y);
    universal_cancel();
    if(inside){XWindowAttributes a;if(XGetWindowAttributes(s->d,client,&a))close_window(s,client);}
}
static bool universal_event(Shell *s,XEvent *e){
    int index=universal_index(e->xany.window);
    if(index<0)return false;
    PanelRuntime *v=&universal[index];
    if(!s->panel_model_active||index>=s->panel_model.count)return true;
    if(e->type==Expose&&e->xexpose.count==0)universal_draw_one(s,index,true);
    if(e->type==ConfigureNotify){v->valid=false;universal_cancel();universal_draw_one(s,index,true);}
    if(e->type==UnmapNotify)universal_cancel();
    if(e->type==MotionNotify&&panel_press.panel==v->win&&!ku_contains(panel_press.rect,e->xmotion.x,e->xmotion.y))universal_cancel();
    if(e->type==ButtonPress||e->type==ButtonRelease){
        if((e->xbutton.button!=Button1&&e->xbutton.button!=Button3&&e->xbutton.button!=Button2)||!v->shown||modal||session_suspending||s->blank.window)return true;
        if(s->quick){universal_cancel();if(e->type==ButtonRelease)quick_close(s,true);return true;}
        int hit=universal_hit(v,e->xbutton.x,e->xbutton.y);
        if(e->xbutton.button!=Button1){if(e->type==ButtonRelease&&hit>=0){PanelCell *c=&v->cells[hit];if(c->item==PN_TRAY||c->item>=PN_EXTERNAL_FIRST)tray_invoke(s,pt_serial(&tray,(unsigned)c->arg),e->xbutton.button,e->xbutton.x_root,e->xbutton.y_root);}return true;}
        if(e->type==ButtonPress){
            universal_cancel();panel_press.panel=v->win;panel_press.index=hit;panel_press.at=monotonic_ms();
            if(hit>=0){PanelCell *c=&v->cells[hit];panel_press.item=c->item;panel_press.arg=c->arg;panel_press.client=c->item==PN_TABS?c->client:None;panel_press.rect=c->rect;}
            else{panel_press.item=-1;panel_press.rect=(KuRect){0,0,v->width,v->height};}
        }else{
            bool same=panel_press.panel==v->win&&panel_press.index==hit&&ku_contains(panel_press.rect,e->xbutton.x,e->xbutton.y);
            if(same&&hit>=0){PanelCell *c=&v->cells[hit];same=c->item==panel_press.item&&c->arg==panel_press.arg&&(c->item!=PN_TABS||c->client==panel_press.client);}
            int id=panel_press.item,arg=panel_press.arg;Window client=panel_press.client;
            bool held=monotonic_ms()-panel_press.at>=750;
            universal_cancel();if(same){
                PtEntry *entry=(id==PN_TRAY||id>=PN_EXTERNAL_FIRST)&&arg>0?pt_serial(&tray,(unsigned)arg):NULL;
                if(held&&entry&&entry->kind==PT_SNI)tray_invoke(s,entry,Button3,e->xbutton.x_root,e->xbutton.y_root);
                else universal_tap(s,index,id,arg,client);
            }
        }
    }
    return true;
}
