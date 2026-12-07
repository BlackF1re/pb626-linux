    if(s->status_mask&STATUS_BATTERY){
        char label[16];battery_label(s->battery_state,label);
        bool bolt=s->battery_state.online&&s->battery_bolt_visible;
        /* Fit the widest possible group on vertical panels, keeping the
         * battery body stable when external power appears or disappears. */
        int battery_scale=vertical?min(scale,thick*64/82):scale;
        int h=62*battery_scale/64,w=ku_battery_status_width(h,bolt);
        bool labeled=s->battery_label_visible||s->battery<0;
        int top=10*h/62,bottom=labeled?h:38*h/62;
        int extent=vertical?max(1,bottom-top):w,pos;
        if(pb_status_take(&cursor,extent,s->status_gap,16,&pos)){
            int x=vertical?(thick-w)/2:pos;
            int y=vertical?pos-top:(thick-(bottom-top))/2-top;
            ku_battery_power_scaled(&s->ui,(KuRect){x,y,w,h},s->battery,s->battery_state.online,
                s->battery>=0&&s->battery_state.status==BAT_FULL,bypass_state==1,s->battery_bolt_visible,labeled?label:"");
            refresh_battery_style(s,false,(KuRect){x,y+top,w,38*h/62-top});
        }
    }
    if(s->status_mask&STATUS_WIFI){
        int dbm=wifi_link_dbm(s);
        bool labeled=s->wifi_label_visible&&(dbm||(s->wifi_enabled!=0&&!s->wifi_monitor&&s->wifi!=0));
        char signal[24]="";int h=0,labelw=0;
        if(labeled){
            if(dbm)snprintf(signal,sizeof signal,"%d dBm",dbm);
            else snprintf(signal,sizeof signal,"—");
            if(dbm&&vertical&&ku_text_width(&s->ui,KU_META,signal)>thick)
                snprintf(signal,sizeof signal,"%d",dbm);
            h=max(8,24*scale/64);
            labelw=ku_text_width(&s->ui,KU_META,signal);
        }
        KuRect b=ku_wifi_status_bounds(icon,status_wifi_state(s));
        int extent=vertical?b.h+h:max(b.w,labelw),pos;
        if(pb_status_take(&cursor,extent,s->status_gap,16,&pos)){
            KuRect r=vertical?(KuRect){0,pos,thick,extent}:(KuRect){pos,0,extent,thick};
            int y=r.y+(r.h-b.h-h)/2;
            status_wifi(s,(KuRect){r.x+(r.w-b.w)/2-b.x,y-b.y,icon,icon});
            if(labeled)ku_text(&s->ui,(KuRect){r.x,y+b.h,r.w,h},KU_META,KU_ACTION,signal,true);
        }
    }
    if((s->status_mask&STATUS_LIGHT)&&s->light>0){
        KuRect b=status_themed_bounds(s,"@kaarne-frontlight-on",icon);int pos;
        if(pb_status_take(&cursor,vertical?b.h:b.w,s->status_gap,16,&pos))
            ku_icon(&s->ui,status_icon_rect(vertical,pos,thick,icon,b),KU_SUN,KU_ACTION);
    }
    if((s->status_mask&STATUS_TOUCH)&&touch_state()==0){
        KuRect b=status_themed_bounds(s,"@kaarne-touchscreen-off",icon);int pos;
        if(pb_status_take(&cursor,vertical?b.h:b.w,s->status_gap,16,&pos))
            themed_icon(s,status_icon_rect(vertical,pos,thick,icon,b),"@kaarne-touchscreen-off",KU_SETTINGS,KU_PAPER,KU_INK);
    }
    int text_end=min(span-16,max(16,cursor));
