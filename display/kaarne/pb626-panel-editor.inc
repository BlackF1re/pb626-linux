/* Included after native settings helpers. One draft, independent of the live model. */
static PanelSpec panel_draft;
static bool panel_draft_active,panel_catalog;
static int panel_edit_index=-1,panel_edit_selected=-1,panel_edit_order=-1;
static const char *panel_item_name(int id){
    const char *names[]={_("Home"),_("Applications"),_("Windows"),_("Keyboard"),_("Application tabs"),
        _("Settings"),_("Quick settings"),_("Power"),_("Full refresh"),_("Spacer"),_("System tray")};
    return id>=PN_WIDGET_FIRST&&id<PN_EXTERNAL_FIRST?widget_name(id-PN_WIDGET_FIRST):
        id>=0&&id<PN_WIDGET_FIRST?names[id]:_("Unknown");
}
static const char *panel_spec_item_name(const PanelSpec *p,int id){
    return id>=PN_EXTERNAL_FIRST&&id<PN_COUNT?tray_key_name(p->external[id-PN_EXTERNAL_FIRST]):panel_item_name(id);
}
static const char *panel_tap_name(int tap){
    const char *names[]={_("None"),_("Quick settings"),_("Home"),_("Applications"),_("Windows"),_("Settings")};
    return tap>=0&&tap<PN_TAP_COUNT?names[tap]:names[0];
}
static void panel_migrate(Shell *s,PanelModel *out){
    if(s->panel_model_active){*out=s->panel_model;return;}
    memset(out,0,sizeof *out);out->count=2;
    PanelSpec *p=&out->panels[0];*p=(PanelSpec){.enabled=s->panel_visible,.edge=s->panel_position,
        .thick=s->panel_height,.hold=s->tabs_hold};
    snprintf(p->name,sizeof p->name,"%s",_("Navigation panel"));
    for(int i=0;i<4;i++)if(s->panel_keys&(1<<i))p->items[p->count++]=i;
    p=&out->panels[1];*p=(PanelSpec){.enabled=s->tabs_visible,.edge=s->tabs_position,.thick=s->tabs_height,
        .hold=s->tabs_hold,.count=1,.items={PN_TABS}};
    snprintf(p->name,sizeof p->name,"%s",_("Application tabs"));
}
static bool panel_set_name(PanelSpec *p,const char *name){
    size_t n=strlen(name);
    if(!n||n>=sizeof p->name||strpbrk(name,"\r\n\t"))return false;
    /* Leading space would not round-trip through the record grammar. */
    if(name[0]==' '||name[n-1]==' ')return false;
    memcpy(p->name,name,n+1);return true;
}
static void panel_plus(Shell *s,KuRect r){
    ku_surface(&s->ui,r,12,KU_PAPER,KU_CONTROL,2);
    int d=min(30,min(r.w,r.h)-16),x=r.x+r.w/2,y=r.y+r.h/2;
    ku_surface(&s->ui,(KuRect){x-d/2,y-2,d,4},0,KU_INK,KU_INK,0);
    ku_surface(&s->ui,(KuRect){x-2,y-d/2,4,d},0,KU_INK,KU_INK,0);
    target(s,r,PN_NEW,0);
}
static void panel_settings(Shell *s){
    PanelModel model;panel_migrate(s,&model);
    int y=heading(s,_("Panels"),1);
    /* Keep the plus separate from the title and use a literal vector cross. */
    panel_plus(s,(KuRect){s->w-88,12,64,64});
    int count=model.count+2,per=max(1,(s->body_h-y-PAGE_FOOTER-4)/72),pages=max(1,(count+per-1)/per);
    s->app_page=clamp(s->app_page,0,pages-1);
    for(int i=s->app_page*per;i<count&&i<(s->app_page+1)*per;i++,y+=72){
        KuRect r={24,y,s->w-48,64};
        if(!i)settings_row(s,r,_("Status bar"),"@view-top-panel",KU_WINDOWS,GO,STATUS_LABEL_SETTINGS);
        else if(i==1)settings_row(s,r,_("System tray"),"@view-grid",KU_GRID,GO,TRAY_VIEW);
        else{
            PanelSpec *p=&model.panels[i-2];
            row(s,r,p->name,p->enabled?edge_name(p->edge):_("Disabled"),PN_OPEN,i-2);
        }
        if(i+1<count&&i+1<(s->app_page+1)*per)list_divider(s,r,8);
    }
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}
static void panel_detail(Shell *s){
    if(!panel_draft_active)return;
    PanelSpec *p=&panel_draft;
    int y=heading(s,p->name,1),w=s->w-48;
    int footer=s->body_h-PAGE_FOOTER-60,per=max(1,(footer-y)/72),count=9,pages=(count+per-1)/per;
    s->app_page=clamp(s->app_page,0,pages-1);
    for(int i=s->app_page*per;i<count&&i<(s->app_page+1)*per;i++,y+=72){
        KuRect r={24,y,w,64};char val[80];
        switch(i){
        case 0:row(s,r,_("Name"),p->name,PN_NAME_EDIT,0);break;
        case 1:check(s,r,_("Enabled"),p->enabled,PN_ENABLED,0);break;
        case 2:row(s,r,_("Position"),edge_name(p->edge),PN_EDGE,0);break;
        case 3:snprintf(val,sizeof val,_("Panel thickness: %d px"),p->thick);row(s,r,val,NULL,PN_THICK,0);break;
        case 4:row(s,r,_("Panel tap action"),panel_tap_name(p->tap),PN_TAP,0);break;
        case 5:snprintf(val,sizeof val,_("Close on hold: %d ms"),p->hold);row(s,r,val,NULL,PN_HOLD,0);break;
        case 6:row(s,r,_("Panel contents"),NULL,PN_EDIT_ITEMS,0);break;
        case 7:snprintf(val,sizeof val,"%d",panel_edit_order+1);row(s,r,_("Move panel earlier"),val,PN_ORDER,-1);break;
        case 8:snprintf(val,sizeof val,"%d",panel_edit_order+1);row(s,r,_("Move panel later"),val,PN_ORDER,1);break;
        }
    }
    int half=(w-8)/2;
    button(s,(KuRect){24,footer,half,52},_("Delete panel"),KU_SECONDARY_BUTTON,PN_DELETE,0);
    button(s,(KuRect){32+half,footer,w-half-8,52},_("Save panel"),KU_PRIMARY,PN_SAVE,0);
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}
/* The preview uses the real themed symbols and the runtime slot widths.
 * XEmbed children stay in their live dock; only a neutral tray symbol is shown. */
static void panel_preview_item(Shell *s,const PanelSpec *p,int id,KuRect r){
    if(id==PN_SPACER)return;
    if(id>=PN_WIDGET_FIRST&&id<PN_EXTERNAL_FIRST){WidgetData d=widget_data(s,id-PN_WIDGET_FIRST,true);widget_tile(s,r,&d,false,false);return;}
    if(id>=PN_EXTERNAL_FIRST){
        int live[PT_LIMIT],n=tray_catalog_ids(live);PtEntry *entry=NULL;
        for(int i=0;i<n;i++)if(!strcmp(tray.entries[live[i]].key,p->external[id-PN_EXTERNAL_FIRST])){entry=&tray.entries[live[i]];break;}
        if(entry&&entry->kind!=PT_XEMBED){tray_paint_icon(s,entry,r);return;}
    }
    const char *tags[]={"@go-home","@view-app-grid","@preferences-system-windows","@input-keyboard","@preferences-system-windows","@preferences-system","@view-top-panel","@system-shutdown","@view-refresh","","@view-grid"};
    int side=min(36,min(r.w,r.h)-8);
    if(side>0)themed_icon(s,(KuRect){r.x+(r.w-side)/2,r.y+(r.h-side)/2,side,side},id<PN_WIDGET_FIRST?tags[id]:"@view-grid",KU_GRID,KU_PAPER,KU_INK);
}
static void panel_constructor(Shell *s){
    if(!panel_draft_active)return;
    PanelSpec *p=&panel_draft;
    int y=heading(s,panel_catalog?_("Add / remove elements"):_("Panel contents"),1),w=s->w-48;
    int footer=s->body_h-PAGE_FOOTER-60,available=max(1,footer-y-(!panel_catalog?56:0));
    bool vertical=!panel_catalog&&p->edge>=2;
    int per=panel_catalog?max(1,available/72):max(1,p->count);
    int live[PT_LIMIT],live_count=tray_catalog_ids(live);
    int count=panel_catalog?PN_EXTERNAL_FIRST+live_count:p->count,pages=max(1,(count+per-1)/per);
    s->app_page=clamp(s->app_page,0,pages-1);
    if(!count)text(s,(KuRect){24,y,w,min(64,available)},KU_BODY,KU_MUTED,_("No elements"));
    int thick=min(p->thick,vertical?w:available),length=vertical?available:w,extents[PN_ITEMS]={0},used=0;
    if(!panel_catalog){pn_extents(p,length,thick,extents);ku_surface(&s->ui,vertical?(KuRect){(s->w-thick)/2,y,thick,length}:(KuRect){24,y,w,thick},0,KU_PAPER,KU_CONTROL,1);}
    for(int i=0;i<per&&s->app_page*per+i<count;i++){
        int index=s->app_page*per+i,id=panel_catalog?index:p->items[index];
        if(panel_catalog){
            if(id>=PN_EXTERNAL_FIRST){PtEntry *e=&tray.entries[live[id-PN_EXTERNAL_FIRST]];
                check(s,(KuRect){24,y+i*72,w,64},e->label,pn_external_find(p,e->key)>=0,PN_ITEM,PT_CATALOG_BASE+(int)e->serial);
            }else check(s,(KuRect){24,y+i*72,w,64},panel_item_name(id),pn_find(p,id)>=0,PN_ITEM,id);
        }else{
            int extent=extents[index];
            KuRect r=vertical?(KuRect){(s->w-thick)/2,y+used,thick,extent}:(KuRect){24+used,y,extent,thick};
            used+=extent;if(extent<=0)continue;
            bool selected=panel_edit_selected==index;
            ku_surface(&s->ui,r,0,KU_PAPER,selected?KU_INK:KU_CONTROL,selected?2:1);
            ku_clip(&s->ui,r);panel_preview_item(s,p,id,r);ku_unclip(&s->ui);
            target(s,r,PN_ITEM,index);
        }
    }
    int half=(w-8)/2;
    button(s,(KuRect){24,footer,half,52},panel_catalog?_("Layout"):_("Catalog"),KU_SECONDARY_BUTTON,PN_CATALOG,0);
    if(!panel_catalog&&panel_edit_selected>=0&&panel_edit_selected<p->count){
        int id=p->items[panel_edit_selected];char size[80];
        if(!p->weights[id])snprintf(size,sizeof size,"%.38s · %s",panel_spec_item_name(p,id),_("Automatic size"));
        else snprintf(size,sizeof size,_("Relative size: %d"),p->weights[id]);
        button(s,(KuRect){24,footer-56,w,48},size,KU_SECONDARY_BUTTON,PN_SIZE,0);
    }
    KuRect remove={32+half,footer,w-half-8,52};
    ku_button(&s->ui,remove,_("Remove"),KU_SECONDARY_BUTTON,!panel_catalog&&panel_edit_selected>=0?flags(s):KU_UNAVAILABLE);
    target_enabled(s,remove,PN_REMOVE_ITEM,0,!panel_catalog&&panel_edit_selected>=0);
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}

/* Status bar has its own order and never participates in PanelModel. */
static int status_order_selected=-1;
static bool status_order_catalog;
static const char *status_order_name(Shell *s,int id){
    const char *names[]={_("Battery"),_("Wi-Fi"),_("Frontlight"),_("Touchscreen disabled"),_("Clock"),_("Date"),_("Spacer"),_("System tray")};
    if(id==PSO_SSH)return "SSH";
    if(id==PSO_RDP)return "RDP";
    return id>=PSO_BASE&&id<PSO_PIN_END?tray_key_name(s->status_pins[id-PSO_BASE]):id>=0&&id<PSO_BASE?names[id]:"";
}
static void status_preview_symbol(Shell *s,int id,KuRect r){
    int side=min(36,min(r.w,r.h)-8);
    if(side<8)return;
    KuRect icon={r.x+(r.w-side)/2,r.y+(r.h-side)/2,side,side};
    if(id==PSO_CLOCK||id==PSO_DATE){
        time_t now=time(NULL);struct tm tm;localtime_r(&now,&tm);
        char label[32];strftime(label,sizeof label,id==PSO_CLOCK?"%H:%M":"%d/%m",&tm);
        ku_text(&s->ui,r,KU_META,KU_INK,label,true);return;
    }
    if(id==PSO_SPACER)return;
    if(id==PSO_BATTERY){
        int h=min(62,min(r.h-4,r.w*62/82)),width=ku_battery_status_width(h,false);
        if(h>8)ku_battery_power_scaled(&s->ui,(KuRect){r.x+(r.w-width)/2,r.y+(r.h-h)/2,width,h},s->battery,false,false,false,false,"");
        return;
    }
    if(id==PSO_WIFI){ku_wifi_status(&s->ui,icon,wifi_bars(wifi_link_dbm(s)),s->wifi_enabled==0?1:s->wifi_monitor?3:0);return;}
    if(id>=PSO_BASE&&id<PSO_PIN_END){
        int live[PT_LIMIT],n=tray_catalog_ids(live);
        for(int i=0;i<n;i++){PtEntry *entry=&tray.entries[live[i]];if(!strcmp(entry->key,s->status_pins[id-PSO_BASE])&&entry->kind!=PT_XEMBED){tray_paint_icon(s,entry,r);return;}}
    }
    const char *tag=id==PSO_LIGHT?"@kaarne-frontlight-on":id==PSO_TOUCH?"@kaarne-touchscreen-off":id==PSO_SSH?"@utilities-terminal":id==PSO_RDP?"@video-display":"@view-grid";
    themed_icon(s,icon,tag,KU_GRID,KU_PAPER,KU_INK);
}
static void status_order_view(Shell *s){
    int y=heading(s,status_order_catalog?_("Add / remove elements"):_("Status bar layout"),1);
    icon_button(s,(KuRect){s->w-104,8,80,80},KU_REFRESH,STATUS_ORDER_RESET,0);
    bool vertical=!status_order_catalog&&quick_edge(s)>=2;
    int footer=s->body_h-PAGE_FOOTER-60,available=max(1,footer-y),w=s->w-48;
    int per=status_order_catalog?max(1,available/64):vertical?max(1,(available-48)/48):max(1,w/48);
    int ids[PSO_COUNT],n=0,live[PT_LIMIT],live_count=tray_catalog_ids(live);
    for(int i=0;i<PSO_COUNT;i++){int id=s->status_order[i];if(id<PSO_BASE||id>=PSO_PIN_END||s->status_pins[id-PSO_BASE][0])ids[n++]=i;}
    int count=status_order_catalog?live_count:n,pages=max(1,(count+per-1)/per);
    s->app_page=clamp(s->app_page,0,pages-1);
    for(int i=0;i<per&&s->app_page*per+i<count;i++){
        int index=s->app_page*per+i;
        if(status_order_catalog){
            PtEntry *e=&tray.entries[live[index]];
            check(s,(KuRect){24,y+i*64,w,60},e->label,pso_pin_find(s->status_pins,e->key)>=0,STATUS_ORDER_PIN,(int)e->serial);
        }else{
            int slot=ids[index],thick=max(24,min(96,64+s->status_extra));
            int shown=min(per,count-s->app_page*per),cw=vertical?min(thick,w):w/max(1,shown);
            KuRect rect=vertical?(KuRect){(s->w-cw)/2,y+i*48,cw,48}:(KuRect){24+i*cw,y,i==shown-1?w-i*cw:cw,min(thick,available)};
            bool selected=slot==status_order_selected;
            ku_surface(&s->ui,rect,0,KU_PAPER,selected?KU_INK:KU_CONTROL,selected?2:1);
            ku_clip(&s->ui,rect);status_preview_symbol(s,s->status_order[slot],rect);ku_unclip(&s->ui);
            target(s,rect,STATUS_ORDER_PICK,slot);
        }
    }
    if(!status_order_catalog&&status_order_selected>=0)ku_text(&s->ui,(KuRect){24,footer-44,w,40},KU_BODY,KU_INK,status_order_name(s,s->status_order[status_order_selected]),true);
    int half=(w-8)/2;button(s,(KuRect){24,footer,half,52},status_order_catalog?_("Layout"):_("Catalog"),KU_SECONDARY_BUTTON,STATUS_ORDER_CATALOG,0);
    bool remove=!status_order_catalog&&status_order_selected>=0&&s->status_order[status_order_selected]>=PSO_BASE&&s->status_order[status_order_selected]<PSO_PIN_END;
    KuRect rr={32+half,footer,w-half-8,52};
    ku_button(&s->ui,rr,_("Remove"),KU_SECONDARY_BUTTON,remove?flags(s):KU_UNAVAILABLE);target_enabled(s,rr,STATUS_ORDER_REMOVE,0,remove);
    if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
}
