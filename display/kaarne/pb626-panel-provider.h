/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native panel data API, independent from the StatusNotifier specification.
 * Providers own a well-known session bus name; no shell execution or plugins.
 */
#ifndef PB626_PANEL_PROVIDER_H
#define PB626_PANEL_PROVIDER_H
#include <gio/gio.h>
#include "pb626-tray.h"
#define PW_BUS "org.kaarne.PanelWidgets1"
#define PW_PATH "/org/kaarne/PanelWidgets1"
#define PW_IFACE "org.kaarne.PanelWidgets1"
typedef struct {PtTray *tray;GDBusConnection *bus;GDBusNodeInfo *node;guint owner,object,names;bool owned;} PwHost;
static const char pw_xml[]="<node><interface name='" PW_IFACE "'>"
    "<method name='Publish'><arg name='service' type='s' direction='in'/><arg name='id' type='s' direction='in'/>"
    "<arg name='title' type='s' direction='in'/><arg name='value' type='s' direction='in'/><arg name='detail' type='s' direction='in'/>"
    "<arg name='percent' type='i' direction='in'/><arg name='actionable' type='b' direction='in'/></method>"
    "<method name='Remove'><arg type='s' direction='in'/><arg type='s' direction='in'/></method>"
    "<signal name='Activated'><arg name='id' type='s'/></signal></interface></node>";
static inline bool pw_text_valid(const char *s,size_t max){
    if(strlen(s)>=max||!g_utf8_validate(s,-1,NULL))return false;
    for(const unsigned char *p=(const unsigned char *)s;*p;p++)if(*p<32||*p==127)return false;
    return true;
}
static inline bool pw_identity_valid(const char *service,const char *id){
    return service[0]!=':'&&g_dbus_is_name(service)&&strlen(service)<256&&*id&&strlen(id)<PT_LABEL&&
        strspn(id,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==strlen(id);
}
static inline bool pw_owns(PwHost *h,const char *service,const char *sender){
    GVariant *v=g_dbus_connection_call_sync(h->bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",
        g_variant_new("(s)",service),G_VARIANT_TYPE("(s)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,500,NULL,NULL);
    if(!v)return false;
    const char *owner;g_variant_get(v,"(&s)",&owner);bool ok=!strcmp(owner,sender);g_variant_unref(v);return ok;
}
static inline PtEntry *pw_find(PwHost *h,const char *key){
    for(int i=0;i<PT_LIMIT;i++){PtEntry *e=&h->tray->entries[i];if(e->serial&&e->kind==PT_WIDGET&&!strcmp(e->key,key))return e;}
    return NULL;
}
static void pw_method(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *method,GVariant *args,GDBusMethodInvocation *inv,gpointer data){
    (void)c;(void)path;(void)iface;PwHost *h=data;
    const char *service,*id,*title="",*value="",*detail="";gint32 percent=-1;gboolean actionable=FALSE;
    bool remove=!strcmp(method,"Remove");
    if(remove)g_variant_get(args,"(&s&s)",&service,&id);
    else g_variant_get(args,"(&s&s&s&s&sib)",&service,&id,&title,&value,&detail,&percent,&actionable);
    if(!h->owned||!pw_identity_valid(service,id)||strlen(sender)>=256||!pw_owns(h,service,sender)||
        !pw_text_valid(title,PT_LABEL)||!pw_text_valid(value,PT_LABEL)||!pw_text_valid(detail,PT_LABEL)||percent<-1||percent>100){
        g_dbus_method_invocation_return_error(inv,G_IO_ERROR,G_IO_ERROR_INVALID_ARGUMENT,"Invalid widget identity, owner or data");return;
    }
    char key[PT_KEY];pt_key(key,'w',service,id);PtEntry *e=pw_find(h,key);
    if(remove){if(e&&!strcmp(e->service,sender))pt_remove(h->tray,e,false);g_dbus_method_invocation_return_value(inv,NULL);return;}
    if(e&&strcmp(e->service,sender)){g_dbus_method_invocation_return_error(inv,G_IO_ERROR,G_IO_ERROR_PERMISSION_DENIED,"Widget already owned");return;}
    if(!e){
        e=pt_alloc(h->tray);
        if(!e){g_dbus_method_invocation_return_error(inv,G_IO_ERROR,G_IO_ERROR_NO_SPACE,"Widget registry full");return;}
        e->kind=PT_WIDGET;g_strlcpy(e->key,key,sizeof e->key);g_strlcpy(e->service,sender,sizeof e->service);
        g_strlcpy(e->registered,service,sizeof e->registered);g_strlcpy(e->path,id,sizeof e->path);
    }
    if(!e->mapped||strcmp(e->label,title)||strcmp(e->value,value)||strcmp(e->detail,detail)||e->percent!=percent||e->actionable!=(bool)actionable){
        e->mapped=true;g_strlcpy(e->label,title,sizeof e->label);g_strlcpy(e->value,value,sizeof e->value);g_strlcpy(e->detail,detail,sizeof e->detail);
        e->percent=percent;e->actionable=actionable;e->revision++;h->tray->changed=true;
    }
    g_dbus_method_invocation_return_value(inv,NULL);
}
static const GDBusInterfaceVTable pw_vtable={.method_call=pw_method};
static void pw_names(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *signal,GVariant *args,gpointer data){
    (void)c;(void)sender;(void)path;(void)iface;(void)signal;PwHost *h=data;
    const char *name,*old,*now;g_variant_get(args,"(&s&s&s)",&name,&old,&now);
    if(*old&&strcmp(old,now))for(int i=0;i<PT_LIMIT;i++){
        PtEntry *e=&h->tray->entries[i];
        if(e->serial&&e->kind==PT_WIDGET&&(!strcmp(name,e->service)||!strcmp(name,e->registered)))pt_remove(h->tray,e,false);
    }
}
static void pw_acquired(GDBusConnection *c,const gchar *name,gpointer data){(void)c;(void)name;PwHost *h=data;h->owned=h->object!=0;}
static void pw_lost(GDBusConnection *c,const gchar *name,gpointer data){
    (void)c;(void)name;PwHost *h=data;h->owned=false;
    for(int i=0;i<PT_LIMIT;i++)if(h->tray->entries[i].serial&&h->tray->entries[i].kind==PT_WIDGET)pt_remove(h->tray,&h->tray->entries[i],false);
}
static inline void pw_start(PwHost *h,PtTray *tray,GDBusConnection *c){
    if(h->bus)return;
    h->tray=tray;h->node=g_dbus_node_info_new_for_xml(pw_xml,NULL);if(!h->node)return;
    h->bus=g_object_ref(c);h->object=g_dbus_connection_register_object(c,PW_PATH,h->node->interfaces[0],&pw_vtable,h,NULL,NULL);
    h->names=g_dbus_connection_signal_subscribe(c,"org.freedesktop.DBus","org.freedesktop.DBus","NameOwnerChanged","/org/freedesktop/DBus",NULL,0,pw_names,h,NULL);
    h->owner=g_bus_own_name_on_connection(c,PW_BUS,G_BUS_NAME_OWNER_FLAGS_NONE,pw_acquired,pw_lost,h,NULL);
}
static inline void pw_stop(PwHost *h){
    h->owned=false;if(h->owner)g_bus_unown_name(h->owner);
    if(h->bus){
        if(h->object)g_dbus_connection_unregister_object(h->bus,h->object);
        if(h->names)g_dbus_connection_signal_unsubscribe(h->bus,h->names);
        g_object_unref(h->bus);h->bus=NULL;
    }
    if(h->node){g_dbus_node_info_unref(h->node);h->node=NULL;}
}
static inline void pw_activate(PwHost *h,PtEntry *e){
    if(h->owned&&e&&e->kind==PT_WIDGET&&e->mapped&&e->actionable)
        g_dbus_connection_emit_signal(h->bus,e->service,PW_PATH,PW_IFACE,"Activated",g_variant_new("(s)",e->path),NULL);
}
#endif
