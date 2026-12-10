/* Included immediately before action(), after navigation and geometry helpers. */
static bool panel_editor_action(Shell *s,int a,int arg){
    if(a<PN_OPEN||a>PN_ORDER)return false;
    if(a==PN_OPEN||a==PN_NEW){
        if(s->view!=PANELS||navigation_busy(s))return true;
        PanelModel model;panel_migrate(s,&model);
        if(a==PN_NEW){
            if(model.count>=PN_LIMIT){snprintf(s->message,sizeof s->message,"%s",_("Panel limit reached"));goto done;}
            panel_edit_index=model.count;panel_draft=(PanelSpec){.enabled=1,.edge=0,.thick=64,.hold=750};
            snprintf(panel_draft.name,sizeof panel_draft.name,_("Panel %d"),model.count+1);
        }else{
            if(arg<0||arg>=model.count)return true;
            panel_edit_index=arg;panel_draft=model.panels[arg];
        }
        panel_edit_order=panel_edit_index;panel_draft_active=true;panel_catalog=false;panel_edit_selected=-1;
        go(s,PANEL_DETAIL);s->app_page=0;goto done;
    }
    if(!panel_draft_active||(s->view!=PANEL_DETAIL&&s->view!=PANEL_CONSTRUCTOR))return true;
    PanelSpec *p=&panel_draft;
    switch(a){
    case PN_NAME_EDIT:
        rename_kind=3;snprintf(s->form_name,sizeof s->form_name,"%.*s",PN_NAME-1,p->name);go(s,RENAME);break;
    case PN_ENABLED:p->enabled=!p->enabled;break;
    case PN_EDGE:p->edge=(p->edge+1)%4;break;
    case PN_THICK:p->thick=p->thick>=144?24:min(144,p->thick+8);break;
    case PN_TAP:p->tap=(p->tap+1)%PN_TAP_COUNT;break;
    case PN_HOLD:p->hold=p->hold>=5000?300:min(5000,p->hold+250);break;
    case PN_EDIT_ITEMS:panel_catalog=false;panel_edit_selected=-1;go(s,PANEL_CONSTRUCTOR);s->app_page=0;break;
    case PN_CATALOG:panel_catalog=!panel_catalog;panel_edit_selected=-1;s->app_page=0;break;
    case PN_ITEM:
        if(panel_catalog){
            bool ok=false;
            if(arg>=PT_CATALOG_BASE){PtEntry *e=pt_serial(&tray,(unsigned)(arg-PT_CATALOG_BASE));if(e)ok=pn_external_toggle(p,e->key);else break;}
            else if(arg>=0&&arg<PN_EXTERNAL_FIRST)ok=pn_toggle(p,arg);
            if(!ok)snprintf(s->message,sizeof s->message,"%s",_("Panel is full"));
        }else if(arg>=0&&arg<p->count){
            if(panel_edit_selected<0)panel_edit_selected=arg;
            else{
                int from=panel_edit_selected,id=p->items[from];
                if(from<arg)memmove(p->items+from,p->items+from+1,(size_t)(arg-from)*sizeof p->items[0]);
                else if(from>arg)memmove(p->items+arg+1,p->items+arg,(size_t)(from-arg)*sizeof p->items[0]);
                p->items[arg]=id;panel_edit_selected=-1;
            }
        }break;
    case PN_SIZE:if(!panel_catalog&&panel_edit_selected>=0&&panel_edit_selected<p->count){int id=p->items[panel_edit_selected];p->weights[id]=(p->weights[id]+1)%5;}break;
    case PN_REMOVE_ITEM:
        if(panel_edit_selected>=0&&panel_edit_selected<p->count){
            pn_toggle(p,p->items[panel_edit_selected]);panel_edit_selected=-1;
        }break;
    case PN_ORDER:{PanelModel m;panel_migrate(s,&m);int count=m.count+(panel_edit_index==m.count);panel_edit_order=clamp(panel_edit_order+arg,0,count-1);break;}
    case PN_SAVE:case PN_DELETE:{
        PanelModel next;panel_migrate(s,&next);
        if(panel_edit_index<0||panel_edit_index>next.count||!pn_spec_valid(p))break;
        int index=panel_edit_index;
        if(a==PN_DELETE){
            if(index==next.count){panel_draft_active=false;back_to(s,PANELS);break;}
            memmove(next.panels+index,next.panels+index+1,(size_t)(next.count-index-1)*sizeof next.panels[0]);next.count--;
        }else{
            if(index==next.count){if(next.count>=PN_LIMIT)break;next.count++;}
            next.panels[index]=*p;
            int to=clamp(panel_edit_order,0,next.count-1);
            PanelSpec moved=next.panels[index];
            if(to<index)memmove(next.panels+to+1,next.panels+to,(size_t)(index-to)*sizeof moved);
            else if(to>index)memmove(next.panels+index,next.panels+index+1,(size_t)(to-index)*sizeof moved);
            next.panels[to]=moved;
        }
        PanelModel prior=s->panel_model;bool active=s->panel_model_active;int status=s->status_visible,nav=s->panel_visible,keys=s->panel_keys,pos=s->panel_position;
        s->panel_model=next;s->panel_model_active=true;
        /* Never leave a device without the status escape path when no
         * complete navigation cluster is visible. */
        universal_legacy_summary(s);
        if(!config_save(s)){s->panel_model=prior;s->panel_model_active=active;s->status_visible=status;s->panel_visible=nav;s->panel_keys=keys;s->panel_position=pos;break;}
        geometry(s);panels(s);
        panel_draft_active=false;back_to(s,PANELS);
        break;}
    default:break;
    }
done:
    s->dirty=1;s->damage=(KuRect){0};return true;
}

static void status_order_action(Shell *s,int a,int arg){
    if(s->view!=STATUS_ORDER_VIEW)return;
    int prior[PSO_COUNT];memcpy(prior,s->status_order,sizeof prior);bool custom=s->status_order_custom;
    char pins[PSO_PIN_END-PSO_BASE][PN_KEY];memcpy(pins,s->status_pins,sizeof pins);
    bool changed=false;
    if(a==STATUS_ORDER_CATALOG){status_order_catalog=!status_order_catalog;status_order_selected=-1;s->app_page=0;}
    else if(a==STATUS_ORDER_RESET){pso_defaults(s->status_order);memset(s->status_pins,0,sizeof s->status_pins);s->status_order_custom=false;status_order_selected=-1;changed=true;}
    else if(a==STATUS_ORDER_PIN){
        PtEntry *e=pt_serial(&tray,(unsigned)arg);
        if(e&&pn_key_valid(e->key)){
            int i=pso_pin_find(s->status_pins,e->key);
            if(i>=0){s->status_pins[i][0]=0;changed=true;}
            else for(i=0;i<PSO_PIN_END-PSO_BASE;i++)if(!s->status_pins[i][0]){
                memcpy(s->status_pins[i],e->key,strlen(e->key)+1);changed=true;break;
            }
            if(!changed)snprintf(s->message,sizeof s->message,"%s",_("Panel is full"));
        }
    }else if(a==STATUS_ORDER_REMOVE&&status_order_selected>=0){
        int id=s->status_order[status_order_selected];if(id>=PSO_BASE&&id<PSO_PIN_END){s->status_pins[id-PSO_BASE][0]=0;changed=true;}status_order_selected=-1;
    }else if(a==STATUS_ORDER_PICK&&arg>=0&&arg<PSO_COUNT){
        if(status_order_selected<0)status_order_selected=arg;
        else{
            int from=status_order_selected,id=s->status_order[from];
            if(from<arg)memmove(s->status_order+from,s->status_order+from+1,(size_t)(arg-from)*sizeof(int));
            else if(from>arg)memmove(s->status_order+arg+1,s->status_order+arg,(size_t)(from-arg)*sizeof(int));
            s->status_order[arg]=id;status_order_selected=-1;changed=true;
        }
    }
    if(changed){
        if(a!=STATUS_ORDER_RESET)s->status_order_custom=true;
        if(!config_save(s)){memcpy(s->status_order,prior,sizeof prior);memcpy(s->status_pins,pins,sizeof pins);s->status_order_custom=custom;}
        else{status_valid=false;draw_panels(s,1,1);}
    }
    s->dirty=1;s->damage=(KuRect){0};
}
