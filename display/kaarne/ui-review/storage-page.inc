/* Only a direct operation, chosen from current mount state. Backend keeps
 * the original validated device + operation protocol and authorization. */
static bool storage_page(Shell *s,KsPage *p,bool busy){
    if(strcmp(p->id,"kaarne.storage")||p->count!=2)return false;
    int y=heading(s,p->label,1),w=s->w-48;
    if(!p->loaded){text(s,(KuRect){24,y,w,64},KU_BODY,KU_INK,busy?_("Loading…"):_("Unknown"));return true;}
    KsField *dev=&p->fields[0];
    int total=max(0,dev->option_count-1),per=max(1,(s->body_h-y-76)/80);
    int pages=max(1,(total+per-1)/per);
    s->app_page=clamp(s->app_page,0,pages-1);
    if(!total)text(s,(KuRect){24,y,w,64},KU_BODY,KU_MUTED,_("No removable storage"));
    for(int i=1+s->app_page*per;i<dev->option_count&&i<1+(s->app_page+1)*per;i++,y+=80){
        KsOption *o=&dev->options[i];int bw=min(220,max(96,w/3));
        ku_text(&s->ui,(KuRect){24,y,w-bw-12,32},KU_BODY,KU_INK,o->id,false);
        ku_text(&s->ui,(KuRect){24,y+32,w-bw-12,32},KU_META,KU_MUTED,o->label,false);
        if(o->storage)extension_button(s,(KuRect){24+w-bw,y,bw,64},o->mounted?_("Unmount safely"):_("Mount"),KU_SECONDARY_BUTTON,STORAGE_TOGGLE,i,!busy&&!o->disabled);
    }
    if(pages>1)pagination(s,s->body_h-68,s->app_page,pages);
    return true;
}
