/* Shared registry and presentation; XEmbed clients retain their own sockets.
 * SNI entries share identities and the native monochrome renderer. */
#include "pb626-tray.h"
#include "pb626-sni.h"
#include "pb626-dbusmenu.h"
static PtTray tray;
static PsHost sni;
static PmMenu tray_menu;
static unsigned tray_press_serial,tray_press_button;
static unsigned long tray_press_at;
static int tray_press_hit=-1;
static void tray_paint_icon(Shell *s,PtEntry *e,KuRect r){
    if(e->kind==PT_WIDGET){
        if(r.w>=96&&r.h>=64){WidgetData data={.percent=e->percent};snprintf(data.title,sizeof data.title,"%.95s",e->label);snprintf(data.value,sizeof data.value,"%.95s",e->value);snprintf(data.extra,sizeof data.extra,"%.95s",e->detail);widget_tile(s,r,&data,false,false);}
        else ku_text(&s->ui,r,KU_META,KU_INK,*e->value?e->value:e->label,true);
        return;
    }
    int side=min(PT_ICON,min(r.w,r.h)-4);if(side<=0)return;
    if(e->has_pixels&&icon_image){
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            unsigned v=e->pixels[(y*PT_ICON/side)*PT_ICON+x*PT_ICON/side],alpha=v>>4,n=v&15u,bg=15;
            if(s->theme==1){n=15-n;bg=0;}else if(s->theme==2)n=n>=8?15:0;
            n=(n*alpha+bg*(15-alpha)+7)/15;XPutPixel(icon_image,x,y,gray[n]);
        }
        XPutImage(s->d,s->ui.drawable,s->ui.gc,icon_image,0,0,r.x+(r.w-side)/2,r.y+(r.h-side)/2,(unsigned)side,(unsigned)side);
    }else if(e->icon[0])themed_icon(s,r,e->icon,KU_GRID,KU_PAPER,KU_INK);
    else ku_icon(&s->ui,(KuRect){r.x+(r.w-side)/2,r.y+(r.h-side)/2,side,side},KU_GRID,KU_INK);
}
enum { PT_CATALOG_BASE=1000 };
static const char *tray_key_name(const char *key){
    for(int i=0;i<PT_LIMIT;i++)if(tray.entries[i].serial&&!strcmp(tray.entries[i].key,key))return tray.entries[i].label;
    return _("Unavailable tray item");
}
static int tray_catalog_ids(int ids[PT_LIMIT]){
    int n=0;
    for(int i=0;i<PT_LIMIT;i++)if(tray.entries[i].serial){
        bool duplicate=false;
        for(int j=0;j<n;j++)if(!strcmp(tray.entries[ids[j]].key,tray.entries[i].key))duplicate=true;
        if(!duplicate)ids[n++]=i;
    }
    return n;
}
static int tray_owner(Shell *s,const PtEntry *e){
    if(s->view==TRAY_VIEW&&s->visible)return -2;
    if(s->status_visible&&s->status_order_custom&&pso_pin_find(s->status_pins,e->key)>=0)return -1;
    if(s->panel_model_active){
        for(int i=0;i<s->panel_model.count;i++){
            const PanelSpec *p=&s->panel_model.panels[i];
            if(p->enabled&&pn_external_find(p,e->key)>=0&&universal_panel_shown(i))return i;
        }
        if(e->kind==PT_WIDGET)return -3;
        for(int i=0;i<s->panel_model.count;i++)if(s->panel_model.panels[i].enabled&&
            pn_find(&s->panel_model.panels[i],PN_TRAY)>=0&&universal_panel_shown(i))return i;
    }
    return e->kind==PT_WIDGET?-3:-1;
}
static int tray_collect(Shell *s,int owner,const char *key,bool unassigned,PtEntry *list[PT_LIMIT]){
    int n=0;
    for(int i=0;i<PT_LIMIT;i++){
        PtEntry *e=&tray.entries[i];if(!e->serial||!e->mapped||tray_owner(s,e)!=owner)continue;
        if(key&&strcmp(key,e->key))continue;
        if(owner==-1&&!key&&s->status_order_custom&&pso_pin_find(s->status_pins,e->key)>=0)continue;
        if(unassigned&&owner>=0&&pn_external_find(&s->panel_model.panels[owner],e->key)>=0)continue;
        list[n++]=e;
    }
    return n;
}
static void tray_park_all(void){
    for(int i=0;i<PT_LIMIT;i++)if(tray.entries[i].serial)pt_park(&tray,&tray.entries[i]);
}
static void tray_status_clear(Shell *s){
    pt_begin(&tray,s->top);pt_end(&tray,s->top);
}
static struct {KuRect rect;unsigned serial;} tray_status_hits[PT_LIMIT+1];
static int tray_status_count;
static KuRect tray_status_prior;
static unsigned tray_status_serial[PT_LIMIT],tray_status_revision[PT_LIMIT];
static int tray_status_previous_count=-1;
static bool tray_rect_equal(KuRect a,KuRect b){return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;}
static PtEntry *tray_status_pin(Shell *s,int slot){
    if(slot<0||slot>=PSO_COUNT-PSO_BASE||!s->status_pins[slot][0])return NULL;
    PtEntry *list[PT_LIMIT];int n=tray_collect(s,-1,s->status_pins[slot],false,list);
    return n?list[0]:NULL;
}
static void tray_status_place_pin(Shell *s,KuRect r,unsigned serial){
    PtEntry *e=pt_serial(&tray,serial);if(!e)return;
    int size=max(1,min(r.w,r.h)-4);
    if(e->kind==PT_XEMBED)pt_place(&tray,e,s->top,r.x+(r.w-size)/2,r.y+(r.h-size)/2,size);
    if(tray_status_count<PT_LIMIT+1){tray_status_hits[tray_status_count].rect=r;tray_status_hits[tray_status_count++].serial=serial;}
}
static int tray_status_extent(Shell *s,int available,int thick){
    if(!s->status_tray||available<24)return 0;
    PtEntry *list[PT_LIMIT];int n=tray_collect(s,-1,NULL,false,list);
    if(!n)return 0;
    int cell=max(24,min(48,thick-4)),cap=available/cell;
    return min(n,cap)*cell;
}
static void tray_status_draw(Shell *s,KuRect area,bool vertical,bool force){
    tray_status_count=0;pt_begin(&tray,s->top);
    PtEntry *list[PT_LIMIT];int n=tray_collect(s,-1,NULL,false,list);
    int length=vertical?area.h:area.w,thick=vertical?area.w:area.h;
    int cell=max(24,min(48,thick-4)),cap=length/cell;
    int visible=min(n,cap);bool overflow=n>cap;
    if(overflow&&visible>0)visible--;
    bool reset=force||!tray_rect_equal(area,tray_status_prior)||tray_status_previous_count!=n;
    for(int i=0;i<visible;i++)if(tray_status_serial[i]!=list[i]->serial)reset=true;
    if(reset&&area.w>0&&area.h>0)ku_clear(&s->ui,area);
    for(int i=0;i<visible;i++){
        KuRect r=vertical?(KuRect){area.x,area.y+i*cell,thick,cell}:(KuRect){area.x+i*cell,area.y,cell,thick};
        int size=max(1,min(r.w,r.h)-4);
        if(list[i]->kind==PT_XEMBED)pt_place(&tray,list[i],s->top,r.x+(r.w-size)/2,r.y+(r.h-size)/2,size);
        else if(reset||tray_status_revision[i]!=list[i]->revision){ku_clear(&s->ui,r);tray_paint_icon(s,list[i],r);}
        tray_status_revision[i]=list[i]->revision;
        tray_status_hits[tray_status_count].rect=r;tray_status_hits[tray_status_count++].serial=list[i]->serial;
        tray_status_serial[i]=list[i]->serial;
    }
    if(overflow&&cap>0){
        KuRect r=vertical?(KuRect){area.x,area.y+visible*cell,thick,cell}:(KuRect){area.x+visible*cell,area.y,cell,thick};
        if(reset){char label[24];snprintf(label,sizeof label,"+%d",n-visible);ku_text(&s->ui,r,KU_META,KU_INK,label,true);}
        tray_status_hits[tray_status_count].rect=r;tray_status_hits[tray_status_count++].serial=0;
    }
    tray_status_prior=area;tray_status_previous_count=n;
}
static int tray_status_hit(int x,int y){
    for(int i=0;i<tray_status_count;i++)if(ku_contains(tray_status_hits[i].rect,x,y))return i;
    return -1;
}
static void tray_browser(Shell *s){
    int y=heading(s,_("System tray"),1),w=s->w-48,cols=max(1,w/120);
    int rows=max(1,(s->body_h-y-PAGE_FOOTER-8)/100),per=cols*rows;
    PtEntry *list[PT_LIMIT];int n=tray_collect(s,-2,NULL,false,list),pages=max(1,(n+per-1)/per);
    s->app_page=clamp(s->app_page,0,pages-1);
    pt_begin(&tray,s->win);
    if(!n)text(s,(KuRect){24,y,w,64},KU_BODY,KU_MUTED,_("No tray items"));
    int cell=(w-(cols-1)*8)/cols;
    for(int i=0;i<per&&s->app_page*per+i<n;i++){
        PtEntry *e=list[s->app_page*per+i];
        KuRect r={24+(i%cols)*(cell+8),y+(i/cols)*100,cell,92};
        ku_surface(&s->ui,r,12,KU_PAPER,KU_CONTROL,1);
        int size=min(52,r.w-8);
        if(e->kind==PT_XEMBED)pt_place(&tray,e,s->win,r.x+(r.w-size)/2,r.y+4,size);
        else{
            tray_paint_icon(s,e,(KuRect){r.x,r.y,r.w,56});
            if(e->kind==PT_SNI&&e->menu[0]=='/'&&strcmp(e->menu,"/NO_DBUSMENU")){
                target(s,(KuRect){r.x,r.y,r.w,56},TRAY_ACTIVATE,(int)e->serial);
                target(s,(KuRect){r.x,r.y+56,r.w,36},TRAY_MENU_OPEN,(int)e->serial);
            }else target(s,r,TRAY_ACTIVATE,(int)e->serial);
        }
        ku_text(&s->ui,(KuRect){r.x+4,r.y+60,r.w-8,26},KU_META,KU_INK,e->label,true);
    }
    pt_end(&tray,s->win);
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}

static void tray_invoke(Shell *s,PtEntry *e,unsigned button,int x,int y){
    if(!e||!e->mapped)return;
    if(e->kind==PT_WIDGET){if(button==Button1)pw_activate(&sni.widgets,e);return;}
    if(e->kind!=PT_SNI)return;
    if((button==Button3||(button==Button1&&e->item_is_menu))&&e->menu[0]=='/'&&strcmp(e->menu,"/NO_DBUSMENU")){
        action(s,TRAY_MENU_OPEN,(int)e->serial,(KuRect){0},0);return;
    }
    ps_activate(&sni,e,button,x,y);
}
static void tray_menu_view(Shell *s){
    PtEntry *e=pm_entry(&tray_menu);
    int y=heading(s,e?e->label:_("Application menu"),1),w=s->w-48;
    if(tray_menu.depth){row(s,(KuRect){24,y,w,64},_("Parent menu"),NULL,TRAY_MENU_BACK,0);y+=72;}
    if(tray_menu.pending){text(s,(KuRect){24,y,w,64},KU_BODY,KU_MUTED,_("Loading…"));return;}
    if(tray_menu.failed||!e){text(s,(KuRect){24,y,w,64},KU_BODY,KU_MUTED,_("Menu unavailable"));return;}
    int per=max(1,(s->body_h-y-PAGE_FOOTER)/64),pages=max(1,(tray_menu.count+per-1)/per);
    s->app_page=clamp(s->app_page,0,pages-1);
    for(int i=s->app_page*per;i<tray_menu.count&&i<(s->app_page+1)*per;i++,y+=64){
        PmItem *item=&tray_menu.items[i];KuRect rect={24,y,w,60};
        if(item->separator){ku_surface(&s->ui,(KuRect){24,y+30,w,1},0,KU_LINE,KU_LINE,0);continue;}
        char label[160];snprintf(label,sizeof label,"%s%.127s%s",item->toggle>=0?(item->toggle?"☑ ":"☐ "):"",item->label,item->submenu?"  ›":"");
        ku_button(&s->ui,rect,label,KU_QUIET,item->enabled?flags(s):KU_UNAVAILABLE);
        target_enabled(s,rect,TRAY_MENU_PICK,item->id,item->enabled);
    }
    if(!tray_menu.count)text(s,(KuRect){24,y,w,64},KU_BODY,KU_MUTED,_("No elements"));
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}
