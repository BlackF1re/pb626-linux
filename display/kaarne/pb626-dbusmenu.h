/* SPDX-License-Identifier: GPL-2.0-or-later
 * Bounded asynchronous DBusMenu client. One level per request, no foreign UI.
 */
#ifndef PB626_DBUSMENU_H
#define PB626_DBUSMENU_H
#include <gio/gio.h>
#include "pb626-tray.h"
#define PM_IFACE "com.canonical.dbusmenu"
enum { PM_LIMIT=64, PM_DEPTH=8 };
typedef struct {int id;bool enabled,submenu,separator;int toggle;char label[128];} PmItem;
typedef struct {PtTray *tray;GDBusConnection *bus;unsigned serial,generation;int parent,depth,parents[PM_DEPTH],count;bool pending,failed,changed;PmItem items[PM_LIMIT];} PmMenu;
typedef struct {PmMenu *menu;unsigned generation;} PmRequest;
static inline bool pm_decode(PmMenu *m,GVariant *layout){
    if(!layout||!g_variant_is_of_type(layout,G_VARIANT_TYPE("(ia{sv}av)")))return false;
    GVariant *children=g_variant_get_child_value(layout,2);m->count=0;
    for(gsize i=0;i<g_variant_n_children(children)&&m->count<PM_LIMIT;i++){
        GVariant *v=g_variant_get_child_value(children,i),*child=g_variant_get_variant(v);g_variant_unref(v);
        if(!g_variant_is_of_type(child,G_VARIANT_TYPE("(ia{sv}av)"))){g_variant_unref(child);continue;}
        PmItem next={.enabled=true,.toggle=-1};GVariant *props=g_variant_get_child_value(child,1),*kids=g_variant_get_child_value(child,2);
        g_variant_get_child(child,0,"i",&next.id);
        gboolean visible=TRUE,enabled=TRUE;const char *label="",*type="",*display="",*toggle="";
        g_variant_lookup(props,"visible","b",&visible);g_variant_lookup(props,"enabled","b",&enabled);g_variant_lookup(props,"label","&s",&label);
        g_variant_lookup(props,"type","&s",&type);g_variant_lookup(props,"children-display","&s",&display);g_variant_lookup(props,"toggle-type","&s",&toggle);
        next.enabled=enabled;next.separator=!strcmp(type,"separator");next.submenu=!strcmp(display,"submenu")||g_variant_n_children(kids)>0;
        if(*toggle){gint32 value=0;g_variant_lookup(props,"toggle-state","i",&value);next.toggle=value==1?1:0;}
        /* Strip mnemonic underscores, retaining escaped literal underscores. */
        char clean[128];size_t n=0;for(const char *q=label;*q&&n<sizeof clean-1;q++){
            if(*q=='_'){if(q[1]!='_')continue;q++;}
            if((unsigned char)*q<32)continue;
            clean[n++]=*q;
        }
        clean[n]=0;const char *end=NULL;if(!g_utf8_validate(clean,-1,&end))clean[end-clean]=0;
        g_strlcpy(next.label,clean,sizeof next.label);
        if(visible&&(next.separator||next.label[0]||next.submenu))m->items[m->count++]=next;
        g_variant_unref(kids);g_variant_unref(props);g_variant_unref(child);
    }
    g_variant_unref(children);return true;
}
static inline PtEntry *pm_entry(PmMenu *m){
    PtEntry *e=pt_serial(m->tray,m->serial);
    return e&&e->kind==PT_SNI&&e->menu[0]=='/'&&strcmp(e->menu,"/NO_DBUSMENU")?e:NULL;
}
static void pm_layout_reply(GObject *obj,GAsyncResult *res,gpointer data){
    PmRequest *q=data;PmMenu *m=q->menu;GVariant *v=g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj),res,NULL);
    if(q->generation==m->generation){
        m->pending=false;m->failed=true;m->count=0;
        if(v&&pm_entry(m)){GVariant *layout=g_variant_get_child_value(v,1);m->failed=!pm_decode(m,layout);g_variant_unref(layout);}
        m->changed=true;
    }
    if(v)g_variant_unref(v);
    g_free(q);
}
static inline void pm_get_layout(PmMenu *m){
    PtEntry *e=pm_entry(m);if(!e||!m->bus){m->pending=false;m->failed=true;m->changed=true;return;}
    PmRequest *q=g_new(PmRequest,1);*q=(PmRequest){m,m->generation};
    const char *props[]={"label","enabled","visible","type","children-display","toggle-type","toggle-state",NULL};
    g_dbus_connection_call(m->bus,e->service,e->menu,PM_IFACE,"GetLayout",
        g_variant_new("(ii@as)",m->parent,1,g_variant_new_strv(props,-1)),G_VARIANT_TYPE("(u(ia{sv}av))"),
        G_DBUS_CALL_FLAGS_NO_AUTO_START,1500,NULL,pm_layout_reply,q);
}
static void pm_about_reply(GObject *obj,GAsyncResult *res,gpointer data){
    PmRequest *q=data;GVariant *v=g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj),res,NULL);
    if(v)g_variant_unref(v);
    if(q->generation==q->menu->generation)pm_get_layout(q->menu);
    g_free(q);
}
static inline void pm_request(PmMenu *m,int parent){
    m->generation++;m->parent=parent;m->pending=true;m->failed=false;m->count=0;m->changed=true;
    PtEntry *e=pm_entry(m);if(!e||!m->bus){m->pending=false;m->failed=true;return;}
    PmRequest *q=g_new(PmRequest,1);*q=(PmRequest){m,m->generation};
    g_dbus_connection_call(m->bus,e->service,e->menu,PM_IFACE,"AboutToShow",g_variant_new("(i)",parent),G_VARIANT_TYPE("(b)"),
        G_DBUS_CALL_FLAGS_NO_AUTO_START,750,NULL,pm_about_reply,q);
}
static inline void pm_open(PmMenu *m,PtTray *t,GDBusConnection *bus,unsigned serial){
    m->tray=t;m->bus=bus;m->serial=serial;m->depth=0;pm_request(m,0);
}
static inline void pm_close(PmMenu *m){m->generation++;m->serial=0;m->pending=false;m->count=0;m->changed=false;}
/* true means a leaf event has been sent and caller may close the menu */
static inline bool pm_pick(PmMenu *m,int index,unsigned timestamp){
    PtEntry *e=pm_entry(m);if(m->pending||!e||index<0||index>=m->count)return false;
    PmItem *item=&m->items[index];if(!item->enabled||item->separator)return false;
    if(item->submenu){if(m->depth<PM_DEPTH){m->parents[m->depth++]=m->parent;pm_request(m,item->id);}return false;}
    g_dbus_connection_call(m->bus,e->service,e->menu,PM_IFACE,"Event",
        g_variant_new("(isvu)",item->id,"clicked",g_variant_new_int32(0),timestamp),NULL,G_DBUS_CALL_FLAGS_NO_AUTO_START,1500,NULL,NULL,NULL);
    return true;
}
static inline bool pm_pick_id(PmMenu *m,int id,unsigned timestamp){for(int i=0;i<m->count;i++)if(m->items[i].id==id)return pm_pick(m,i,timestamp);return false;}
static inline bool pm_back(PmMenu *m){if(!m->depth)return false;pm_request(m,m->parents[--m->depth]);return true;}
#endif
