/* Shared registry and presentation; XEmbed clients retain their own sockets.
 * SNI entries will use the same serials and native renderer. */
#include "pb626-tray.h"
static PtTray tray;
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
    if(s->panel_model_active){
        for(int i=0;i<s->panel_model.count;i++){
            const PanelSpec *p=&s->panel_model.panels[i];
            if(p->enabled&&pn_external_find(p,e->key)>=0&&universal_panel_shown(i))return i;
        }
        for(int i=0;i<s->panel_model.count;i++)if(s->panel_model.panels[i].enabled&&
            pn_find(&s->panel_model.panels[i],PN_TRAY)>=0&&universal_panel_shown(i))return i;
    }
    return -1;
}
static int tray_collect(Shell *s,int owner,const char *key,bool unassigned,PtEntry *list[PT_LIMIT]){
    int n=0;
    for(int i=0;i<PT_LIMIT;i++){
        PtEntry *e=&tray.entries[i];if(!e->serial||!e->mapped||tray_owner(s,e)!=owner)continue;
        if(key&&strcmp(key,e->key))continue;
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
static unsigned tray_status_serial[PT_LIMIT];
static int tray_status_previous_count=-1;
static bool tray_rect_equal(KuRect a,KuRect b){return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;}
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
        pt_place(&tray,list[i],s->top,r.x+(r.w-size)/2,r.y+(r.h-size)/2,size);
        tray_status_hits[tray_status_count].rect=r;tray_status_hits[tray_status_count++].serial=list[i]->serial;
        tray_status_serial[i]=list[i]->serial;
    }
    if(overflow&&cap>0){
        KuRect r=vertical?(KuRect){area.x,area.y+visible*cell,thick,cell}:(KuRect){area.x+visible*cell,area.y,cell,thick};
        if(reset){char label[24];snprintf(label,sizeof label,"+%d",n-visible);ku_text(&s->ui,r,KU_META,KU_INK,label,true);}
        tray_status_hits[tray_status_count].rect=r;tray_status_hits[tray_status_count++].serial=0;
    }
    tray_status_prior=area;tray_status_previous_count=n;
    pt_end(&tray,s->top);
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
        pt_place(&tray,e,s->win,r.x+(r.w-size)/2,r.y+4,size);
        ku_text(&s->ui,(KuRect){r.x+4,r.y+60,r.w-8,26},KU_META,KU_INK,e->label,true);
    }
    pt_end(&tray,s->win);
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}
