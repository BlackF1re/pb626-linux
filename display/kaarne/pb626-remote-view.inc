/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Remote access uses the same native buttons, switch, text and list geometry
 * as Wi-Fi and the other settings pages. No hard-coded icon artwork. */
enum { REMOTE_COPY=1330 };
static char pb_remote_copies[16][KS_VALUE];
static int pb_remote_copy_count;
static bool pb_remote_page(const KsPage *p){
    return p&&(!strcmp(p->id,"pb626.ssh")||!strcmp(p->id,"pb626.rdp")||
        !strncmp(p->id,"pb626.ssh-",10)||!strncmp(p->id,"pb626.rdp-",10));
}
static bool pb_remote_banned(const KsPage *p){return p&&(!strcmp(p->id,"pb626.ssh-banned")||!strcmp(p->id,"pb626.rdp-banned"));}
static const char *pb_remote_text(KsPage *p,int i){
    return p->loaded&&i>=0&&i<p->count&&p->fields[i].status?p->fields[i].status:"—";
}
static const char *pb_remote_label(const char *en,const char *ru){return !strcmp(_("Settings"),"Настройки")?ru:en;}
static void pb_remote_copy(Shell *s,KuRect r,const char *value,bool ready){
    bool enabled=ready&&*value&&strcmp(value,"—")&&strlen(value)<KS_VALUE&&pb_remote_copy_count<16;
    int n=pb_remote_copy_count;
    if(enabled)snprintf(pb_remote_copies[pb_remote_copy_count++],KS_VALUE,"%s",value);
    extension_button(s,r,pb_remote_label("Copy","Копировать"),KU_SECONDARY_BUTTON,REMOTE_COPY,n,enabled);
}
static bool pb_remote_view(Shell *s,KsPage *p,bool busy){
    if(!pb_remote_page(p))return false;
    pb_remote_copy_count=0;
    bool rdp=!strncmp(p->id,"pb626.rdp",9),ready=p->loaded&&!busy;
    const char *suffix=p->id+9;
    if(!strcmp(suffix,"-keys")||!strcmp(suffix,"-password"))return false; /* generic staged form owns its heading */
    int w=s->w-48,y=heading(s,p->label,1);
    int h=max(64,64*s->font_percent/100),gap=max(4,8*s->font_percent/100),step=h+gap;
    if(!p->loaded){text(s,(KuRect){24,y,w,h},KU_BODY,KU_MUTED,busy?_("Loading…"):_("Unknown"));return true;}
    if(!*suffix&&p->count==15){
        /* Main form: action/status, independent persistent switches, network
           policy, connection commands and the protocol's own subpages. */
        enum { R_STATE,R_AUTO,R_SLEEP,R_NETWORKS,R_ADDRESS,R_AUTH,R_SESSIONS,R_IDENTITY,R_LOG,R_CONTROL,R_LOCK,R_NETWORK,R_GLOBAL,R_STATUS,R_SETTINGS,R_SECURITY,R_USERS,R_KEYS,R_BAN,R_PASSWORD,R_INDICATOR,R_COUNT_LABEL };
        struct RemoteRow{int type;char str[KS_VALUE];} rows[32]={0};
        int n=0;
        rows[n++].type=R_GLOBAL;rows[n++].type=R_STATE;rows[n++].type=R_AUTO;rows[n++].type=R_SLEEP;rows[n++].type=R_LOCK;
        rows[n++].type=R_STATUS;rows[n++].type=R_NETWORK;
        int address_start=n;
        const char *addr=pb_remote_text(p,6);
        if(rdp){
            rows[n].type=R_ADDRESS;
            if(strcmp(addr,"—"))snprintf(rows[n].str,KS_VALUE,"mstsc /v:%s",addr);
            else snprintf(rows[n].str,KS_VALUE,"—");
            n++;
        }else{
            char users[KS_VALUE],host[KS_VALUE];snprintf(users,sizeof users,"%s",pb_remote_text(p,9));snprintf(host,sizeof host,"%s",addr);
            char *colon=strrchr(host,':');if(colon)*colon++=0;
            char *save=NULL,*user=strtok_r(users,",",&save);
            while(user&&n<12&&colon&&strcmp(user,"—")){
                rows[n].type=R_ADDRESS;
                snprintf(rows[n].str,KS_VALUE,"ssh -p %.8s %.64s@%.128s",colon,user,host);n++;user=strtok_r(NULL,",",&save);
            }
            if(n==address_start){rows[n].type=R_ADDRESS;snprintf(rows[n++].str,KS_VALUE,"%s",addr);}
        }
        rows[n++].type=R_SESSIONS;rows[n++].type=R_LOG;
        rows[n++].type=R_SETTINGS;rows[n++].type=R_NETWORKS;rows[n++].type=R_AUTH;
        if(rdp){rows[n++].type=R_PASSWORD;rows[n++].type=R_CONTROL;}
        else{rows[n++].type=R_SECURITY;rows[n++].type=R_KEYS;rows[n++].type=R_USERS;}
        rows[n++].type=R_BAN;rows[n++].type=R_IDENTITY;rows[n++].type=R_INDICATOR;rows[n++].type=R_COUNT_LABEL;
        int per=max(1,(s->body_h-y-8)/step);
        if(n>per)per=max(1,(s->body_h-y-PAGE_FOOTER-8)/step);
        int pages=max(1,(n+per-1)/per);s->app_page=clamp(s->app_page,0,pages-1);
        for(int j=s->app_page*per;j<min(n,(s->app_page+1)*per);j++,y+=step){
            KuRect r={24,y,w,h};int type=rows[j].type;
            if(type==R_GLOBAL||type==R_STATUS||type==R_SETTINGS){
                text(s,r,KU_SECONDARY,KU_MUTED,type==R_GLOBAL?pb_remote_label("Service","Служба"):type==R_STATUS?pb_remote_label("Connection status","Состояние подключения"):pb_remote_label("Settings","Настройки"));
            }else if(type==R_NETWORK){
                text(s,(KuRect){24,y,w/2-8,h},KU_BODY,KU_MUTED,p->fields[12].label);
                text(s,(KuRect){24+w/2,y,w-w/2,h},KU_BODY,KU_INK,pb_remote_text(p,12));
            }else if(type==R_STATE){
                bool requested=!strcmp(pb_remote_text(p,1),"1");
                int bw=min(w/2,max(200,ku_text_width(&s->ui,KU_BODY,p->fields[requested?3:2].label)+24));
                text(s,(KuRect){24,y,w-bw-8,h/2},KU_META,KU_MUTED,p->fields[0].label);
                text(s,(KuRect){24,y+h/2,w-bw-8,h-h/2},KU_BODY,KU_INK,pb_remote_text(p,0));
                extension_button(s,(KuRect){24+w-bw,y,bw,h},p->fields[requested?3:2].label,KU_SECONDARY_BUTTON,EXT_INVOKE,requested?3:2,ready&&(requested||!strcmp(pb_remote_text(p,10),"1")));
            }else if(type==R_AUTO||type==R_SLEEP||type==R_LOCK||type==R_INDICATOR||type==R_COUNT_LABEL){
                int i=type==R_AUTO?4:type==R_SLEEP?5:type==R_LOCK?11:type==R_INDICATOR?13:14;check_enabled(s,r,p->fields[i].label,p->fields[i].draft,EXT_SWITCH,i,ready&&(i!=14||p->fields[13].draft));
            }else if(type==R_ADDRESS){
                int bw=min(w/3,max(148,ku_text_width(&s->ui,KU_BODY,pb_remote_label("Copy","Копировать"))+24));
                text(s,(KuRect){24,y,w-bw-8,h/2},KU_META,KU_MUTED,rdp?pb_remote_label("Connection · reader","Подключение · reader"):p->fields[6].label);
                text(s,(KuRect){24,y+h/2,w-bw-8,h-h/2},KU_SECONDARY,KU_INK,rows[j].str);
                pb_remote_copy(s,(KuRect){24+w-bw,y,bw,h},rows[j].str,ready&&strcmp(addr,"—"));
            }else if(type==R_AUTH){
                bool pin_missing=rdp&&!strcmp(pb_remote_text(p,10),"0");
                if(pin_missing){
                    text(s,(KuRect){24,y,w/2,h},KU_BODY,KU_MUTED,p->fields[7].label);
                    extension_button(s,(KuRect){24+w/2,y,w-w/2,h},pb_remote_label("Set PIN","Настроить PIN"),KU_SECONDARY_BUTTON,LOCK_SETTINGS,0,ready);
                }else{
                    text(s,(KuRect){24,y,w/2-8,h},KU_BODY,KU_MUTED,p->fields[7].label);
                    text(s,(KuRect){24+w/2,y,w-w/2,h},KU_BODY,KU_INK,pb_remote_text(p,7));
                }
            }else{
                const char *tail=type==R_NETWORKS?"-networks":type==R_SESSIONS?"-sessions":type==R_IDENTITY?"-identity":type==R_CONTROL?"-control":type==R_SECURITY?"-security":type==R_KEYS?"-keys":type==R_USERS?"-users":type==R_BAN?"-ban":type==R_PASSWORD?"-password":"-log";
                char id[64];snprintf(id,sizeof id,"%s%s",p->id,tail);
                int idx=ks_find(s->extensions,id);
                if(idx>=0){
                    if(type==R_SESSIONS){
                        char label[KS_VALUE];snprintf(label,sizeof label,"%.200s (%s)",s->extensions->pages[idx]->label,pb_remote_text(p,8));
                        settings_row(s,r,label,s->extensions->pages[idx]->icon_tag,KU_SETTINGS,EXT_OPEN,idx);
                    }else provider_row(s,r,idx);
                }
            }
            if(j+1<min(n,(s->app_page+1)*per)&&type!=R_GLOBAL&&type!=R_STATUS&&type!=R_SETTINGS&&rows[j+1].type!=R_GLOBAL&&rows[j+1].type!=R_STATUS&&rows[j+1].type!=R_SETTINGS)list_divider(s,r,gap);
        }
        if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
        return true;
    }
    if(!strcmp(suffix,"-ban")){
        int total=p->count+1,per=max(1,(s->body_h-y-8)/step);
        if(total>per)per=max(1,(s->body_h-y-PAGE_FOOTER-8)/step);
        int pages=max(1,(total+per-1)/per);s->app_page=clamp(s->app_page,0,pages-1);
        for(int i=s->app_page*per;i<min(total,(s->app_page+1)*per);i++,y+=step){
            KuRect r={24,y,w,h};
            if(i==p->count){
                int idx=ks_find(s->extensions,rdp?"pb626.rdp-banned":"pb626.ssh-banned");
                if(idx>=0)provider_row(s,r,idx);
            }else{
                KsField *f=&p->fields[i];int left=w*2/5;
                if(f->type==KS_SWITCH)check_enabled(s,r,f->label,f->draft,EXT_SWITCH,i,ready);
                else{
                    text(s,(KuRect){24,y,left-8,h},KU_BODY,KU_INK,f->label);
                    if(f->type==KS_CHOICE){
                        KuRect control={24+left,y,w-left,h};
                        ku_dropdown(&s->ui,control,f->options[f->draft].label,false,ready?flags(s):KU_UNAVAILABLE);
                        target_enabled(s,control,EXT_CHOICE,i,ready);
                    }else if(f->type==KS_NUMBER){
                        KuRect minus={24+left,y,h,h},plus={24+w-h,y,h,h};
                        bool down=ready&&f->draft>f->min,up=ready&&f->draft<f->max;
                        ku_icon_button(&s->ui,minus,KU_MINUS,down?flags(s):KU_UNAVAILABLE);
                        ku_icon_button(&s->ui,plus,KU_PLUS,up?flags(s):KU_UNAVAILABLE);
                        target_enabled(s,minus,EXT_NUMBER,i*2,down);target_enabled(s,plus,EXT_NUMBER,i*2+1,up);
                        char val[16];snprintf(val,sizeof val,"%d",f->draft);
                        text(s,(KuRect){minus.x+h+8,y,max(0,plus.x-minus.x-h-16),h},KU_BODY,KU_INK,val);
                    }else text(s,(KuRect){24+left,y,w-left,h},KU_BODY,KU_INK,pb_remote_text(p,i));
                }
            }
            if(i+1<min(total,(s->app_page+1)*per))list_divider(s,r,gap);
        }
        if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
        return true;
    }
    if(pb_remote_banned(p)){
        KsCatalog *c=s->extensions;KsField *f=&p->fields[0];
        KuRect search={24,y,w,64};
        if(y+64>s->body_h)return true;
        ku_search_field(&s->ui,search,c->edit_field==-2?c->filter:*c->filter?c->filter:_("Search"),c->edit_field==-2?s->form_edit.cursor:0,c->edit_field==-2?KU_FOCUSED:flags(s));
        search.w-=search.h;target(s,search,EXT_FILTER,0);
        target(s,(KuRect){search.x+search.w,search.y,search.h,search.h},EXT_FILTER,-1);y+=72;
        int ids[KS_OPTIONS],n=0;
        for(int i=1;i<f->option_count;i++)if(!*c->filter||contains_fold(f->options[i].label,c->filter))ids[n++]=i;
        if(!n){text(s,(KuRect){24,y,w,h},KU_BODY,KU_MUTED,pb_remote_label("No banned addresses","Нет заблокированных адресов"));return true;}
        int per=max(1,(s->body_h-y-8)/step);
        if(n>per)per=max(1,(s->body_h-y-PAGE_FOOTER-8)/step);
        int pages=max(1,(n+per-1)/per);s->app_page=clamp(s->app_page,0,pages-1);
        for(int j=s->app_page*per;j<min(n,(s->app_page+1)*per)&&y+h<=s->body_h;j++,y+=step){
            int i=ids[j];KuRect r={24,y,w,h},close={24+w-h,y,h,h};
            text(s,(KuRect){24,y,w-h-8,h},KU_BODY,KU_INK,f->options[i].label);
            extension_button(s,close,"×",KU_SECONDARY_BUTTON,EXT_DIRECT_OPTION,i,ready);
            if(j+1<min(n,(s->app_page+1)*per))list_divider(s,r,gap);
        }
        if(pages>1&&y+PAGE_FOOTER<=s->body_h)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
        return true;
    }
    if(!strcmp(suffix,"-control")||!strcmp(suffix,"-security")){
        int per=max(1,(s->body_h-y-8)/step);
        if(p->count>per)per=max(1,(s->body_h-y-PAGE_FOOTER-8)/step);
        int pages=max(1,(p->count+per-1)/per);s->app_page=clamp(s->app_page,0,pages-1);
        for(int i=s->app_page*per;i<min(p->count,(s->app_page+1)*per);i++,y+=step){
            KsField *f=&p->fields[i];KuRect r={24,y,w,h};
            if(f->type==KS_SWITCH)check_enabled(s,r,f->label,f->draft,EXT_SWITCH,i,ready);
            else if(f->type==KS_CHOICE){
                int left=w*2/5;KuRect choice={24+left,y,w-left,h};
                text(s,(KuRect){24,y,left-8,h},KU_BODY,KU_INK,f->label);
                ku_dropdown(&s->ui,choice,f->options[f->draft].label,false,ready?flags(s):KU_UNAVAILABLE);
                target_enabled(s,choice,EXT_CHOICE,i,ready);
            }
            if(i+1<min(p->count,(s->app_page+1)*per))list_divider(s,r,gap);
        }
        if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
        return true;
    }
    if(!strcmp(suffix,"-identity")){
        int ih=max(152,152*s->font_percent/100),per=max(1,(s->body_h-y-PAGE_FOOTER-8)/ih);
        int pages=max(1,(p->count+per-1)/per);s->app_page=clamp(s->app_page,0,pages-1);
        for(int i=s->app_page*per;i<min(p->count,(s->app_page+1)*per);i++,y+=ih){
            const char *v=pb_remote_text(p,i);int bw=min(w/3,max(148,ku_text_width(&s->ui,KU_BODY,pb_remote_label("Copy","Копировать"))+24));
            text(s,(KuRect){24,y,w-bw-8,44},KU_BODY,KU_INK,p->fields[i].label);
            pb_remote_copy(s,(KuRect){24+w-bw,y,bw,44},v,ready);
            int line_h=max(24,24*s->font_percent/100),line_number=0;size_t off=0,len=strlen(v);
            while(off<len){
                size_t take=1;
                char line[KS_VALUE];
                while(off+take<len&&take<sizeof line-1){
                    memcpy(line,v+off,take+1);line[take+1]=0;
                    if(ku_text_width(&s->ui,KU_SECONDARY,line)>w)break;
                    take++;
                }
                memcpy(line,v+off,take);line[take]=0;
                int line_y=y+48+line_number++*line_h;
                if(line_y+line_h>y+ih-8)break;
                /* Full fingerprints remain available through Copy. */
                text(s,(KuRect){24,line_y,w,line_h},KU_SECONDARY,KU_INK,line);
                off+=take;
            }
            if(i+1<min(p->count,(s->app_page+1)*per))list_divider(s,(KuRect){24,y,w,ih-8},8);
        }
        if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
        return true;
    }
    if(!strcmp(suffix,"-networks")||!strcmp(suffix,"-users")||!strcmp(suffix,"-sessions")||!strcmp(suffix,"-log")){
        if(p->count!=1)return true;
        KsField *f=&p->fields[0];int n=max(0,f->option_count-1);
        bool nets=!strcmp(suffix,"-networks")||!strcmp(suffix,"-users"),sessions=!strcmp(suffix,"-sessions");
        if(!n){text(s,(KuRect){24,y,w,h},KU_BODY,KU_MUTED,nets?pb_remote_label("No saved networks","Нет сохранённых сетей"):sessions?pb_remote_label("No active connections","Нет активных подключений"):pb_remote_label("No events","Нет событий"));return true;}
        if(!nets&&!sessions){h=max(112,h);step=h+gap;}
        int per=max(1,(s->body_h-y-8)/step);
        if(n>per)per=max(1,(s->body_h-y-PAGE_FOOTER-8)/step);
        int pages=max(1,(n+per-1)/per);s->app_page=clamp(s->app_page,0,pages-1);
        for(int j=1+s->app_page*per;j<=min(n,(s->app_page+1)*per);j++,y+=step){
            KsOption *o=&f->options[j];KuRect r={24,y,w,h};
            if(nets)check_enabled(s,r,o->label,o->id[0]=='0',EXT_DIRECT_OPTION,j,ready&&!o->disabled);
            else if(sessions&&!strcmp(o->id,"s:all")){
                extension_button(s,r,o->label,KU_SECONDARY_BUTTON,EXT_DIRECT_OPTION,j,ready&&!o->disabled);
            }else if(sessions){
                int bw=min(w/2,max(184,ku_text_width(&s->ui,KU_BODY,pb_remote_label("Disconnect","Отключить"))+24));
                text(s,(KuRect){24,y,w-bw-8,h},KU_BODY,KU_INK,o->label);
                extension_button(s,(KuRect){24+w-bw,y,bw,h},pb_remote_label("Disconnect","Отключить"),KU_SECONDARY_BUTTON,EXT_DIRECT_OPTION,j,ready&&!o->disabled);
            }else{
                char lines[128][256]={{0}};int count=tab_wrap(&s->ui,o->label,w,lines),lh=max(24,24*s->font_percent/100);
                for(int k=0;k<count&&k*lh+lh<=h;k++)text(s,(KuRect){24,y+k*lh,w,lh},KU_SECONDARY,KU_INK,lines[k]);
            }
            if(j<min(n,(s->app_page+1)*per))list_divider(s,r,gap);
        }
        if(pages>1)pagination(s,s->body_h-PAGE_FOOTER,s->app_page,pages);
        return true;
    }
    return false;
}
