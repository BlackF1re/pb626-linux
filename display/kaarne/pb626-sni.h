/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_SNI_H
#define PB626_SNI_H
#include <gio/gio.h>
#include <poll.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include "pb626-tray.h"
#include "pb626-panel-provider.h"
#define PS_WATCHER "org.kde.StatusNotifierWatcher"
#define PS_PATH "/StatusNotifierWatcher"
#define PS_ITEM "org.kde.StatusNotifierItem"
typedef struct {
    PtTray *tray;GDBusConnection *bus;GDBusNodeInfo *node;PwHost widgets;
    guint owner,object,names,signals,properties;bool owned,stopping;
} PsHost;
typedef struct {PsHost *host;unsigned serial;} PsRequest;
static const char ps_xml[]=
    "<node><interface name='org.kde.StatusNotifierWatcher'>"
    "<method name='RegisterStatusNotifierItem'><arg type='s' direction='in'/></method>"
    "<method name='RegisterStatusNotifierHost'><arg type='s' direction='in'/></method>"
    "<property name='RegisteredStatusNotifierItems' type='as' access='read'/>"
    "<property name='IsStatusNotifierHostRegistered' type='b' access='read'/>"
    "<property name='ProtocolVersion' type='i' access='read'/>"
    "<signal name='StatusNotifierItemRegistered'><arg type='s'/></signal>"
    "<signal name='StatusNotifierItemUnregistered'><arg type='s'/></signal>"
    "<signal name='StatusNotifierHostRegistered'/>"
    "<signal name='StatusNotifierHostUnregistered'/>"
    "</interface></node>";
static inline GVariant *ps_items(PsHost *h){
    GVariantBuilder b;g_variant_builder_init(&b,G_VARIANT_TYPE("as"));
    for(int i=0;i<PT_LIMIT;i++){PtEntry *e=&h->tray->entries[i];if(e->serial&&e->kind==PT_SNI)g_variant_builder_add(&b,"s",e->registered);}
    return g_variant_builder_end(&b);
}
static inline void ps_notify(PsHost *h,const char *signal,const char *value){
    if(!h->owned||!h->bus)return;
    g_dbus_connection_emit_signal(h->bus,NULL,PS_PATH,PS_WATCHER,signal,value?g_variant_new("(s)",value):NULL,NULL);
    GVariantBuilder b;g_variant_builder_init(&b,G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&b,"{sv}","RegisteredStatusNotifierItems",ps_items(h));
    g_variant_builder_add(&b,"{sv}","IsStatusNotifierHostRegistered",g_variant_new_boolean(true));
    g_dbus_connection_emit_signal(h->bus,NULL,PS_PATH,"org.freedesktop.DBus.Properties","PropertiesChanged",
        g_variant_new("(s@a{sv}@as)",PS_WATCHER,g_variant_builder_end(&b),g_variant_new_strv(NULL,0)),NULL);
}
static inline void ps_remove(PsHost *h,PtEntry *e){
    char name[512];g_strlcpy(name,e->registered,sizeof name);pt_remove(h->tray,e,false);
    ps_notify(h,"StatusNotifierItemUnregistered",name);
}
static inline bool ps_pixels(GVariant *p,unsigned char out[PT_ICON*PT_ICON]){
    if(!p||!g_variant_is_of_type(p,G_VARIANT_TYPE("a(iiay)")))return false;
    GVariantIter it;g_variant_iter_init(&it,p);GVariant *a=NULL,*best=NULL;gint32 w,ht,bw=0,bh=0;int score=INT_MAX;
    while(g_variant_iter_next(&it,"(ii@ay)",&w,&ht,&a)){
        gsize n=0;g_variant_get_fixed_array(a,&n,1);
        if(w>0&&ht>0&&w<=256&&ht<=256&&n==(gsize)w*ht*4){
            int m=w>ht?w:ht,sc=abs(m-PT_ICON);
            if(sc<score){if(best)g_variant_unref(best);best=g_variant_ref(a);bw=w;bh=ht;score=sc;}
        }g_variant_unref(a);
    }
    if(!best)return false;
    gsize n;const guint8 *d=g_variant_get_fixed_array(best,&n,1);
    memset(out,0,PT_ICON*PT_ICON);int m=bw>bh?bw:bh,ow=bw*PT_ICON/m,oh=bh*PT_ICON/m;
    if(ow<1)ow=1;
    if(oh<1)oh=1;
    for(int y=0;y<oh;y++)for(int x=0;x<ow;x++){
        const guint8 *v=d+4*((y*bh/oh)*bw+x*bw/ow);
        unsigned gray=(77u*v[1]+150u*v[2]+29u*v[3])>>8;
        out[(y+(PT_ICON-oh)/2)*PT_ICON+x+(PT_ICON-ow)/2]=(unsigned char)((v[0]&240u)|(gray>>4));
    }
    g_variant_unref(best);return true;
}
static inline void ps_refresh(PsHost *,PtEntry *);
static void ps_reply(GObject *obj,GAsyncResult *res,gpointer data){
    PsRequest *q=data;PsHost *h=q->host;PtEntry *e=pt_serial(h->tray,q->serial);
    GError *err=NULL;GVariant *reply=g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj),res,&err);
    if(e&&e->kind==PT_SNI&&!h->stopping){
        e->pending=false;
        if(reply){
            PtEntry before=*e;
            GVariant *d=g_variant_get_child_value(reply,0);const char *id=NULL,*title=NULL,*status=NULL,*icon=NULL,*menu=NULL;gboolean im=FALSE;
            g_variant_lookup(d,"Id","&s",&id);g_variant_lookup(d,"Title","&s",&title);
            g_variant_lookup(d,"Status","&s",&status);g_variant_lookup(d,"IconName","&s",&icon);
            g_variant_lookup(d,"Menu","&o",&menu);g_variant_lookup(d,"ItemIsMenu","b",&im);
            if(id&&*id)pt_key(e->key,'s',id,e->path);
            g_strlcpy(e->label,title&&*title?title:id&&*id?id:e->registered,sizeof e->label);
            e->mapped=!status||strcmp(status,"Passive");e->item_is_menu=im;
            g_strlcpy(e->menu,menu?menu:"",sizeof e->menu);e->icon[0]=0;
            if(status&&!strcmp(status,"NeedsAttention")){const char *a=NULL;if(g_variant_lookup(d,"AttentionIconName","&s",&a)&&a&&*a)icon=a;}
            if(icon&&strlen(icon)<sizeof e->icon-2&&strspn(icon,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==strlen(icon)){
                e->icon[0]='@';g_strlcpy(e->icon+1,icon,sizeof e->icon-1);
            }
            GVariant *pix=g_variant_lookup_value(d,status&&!strcmp(status,"NeedsAttention")?"AttentionIconPixmap":"IconPixmap",NULL);
            e->has_pixels=ps_pixels(pix,e->pixels);if(pix)g_variant_unref(pix);
            if(!e->has_pixels){pix=g_variant_lookup_value(d,"IconPixmap",NULL);e->has_pixels=ps_pixels(pix,e->pixels);if(pix)g_variant_unref(pix);}
            if(strcmp(before.key,e->key)||strcmp(before.label,e->label)||strcmp(before.icon,e->icon)||strcmp(before.menu,e->menu)||before.mapped!=e->mapped||before.item_is_menu!=e->item_is_menu||before.has_pixels!=e->has_pixels||(e->has_pixels&&memcmp(before.pixels,e->pixels,sizeof e->pixels))){e->revision++;h->tray->changed=true;}
            g_variant_unref(d);
        }
        if(e->again){e->again=false;ps_refresh(h,e);}
    }
    if(reply)g_variant_unref(reply);
    g_clear_error(&err);g_free(q);
}
static inline void ps_refresh(PsHost *h,PtEntry *e){
    if(!h->owned||h->stopping||!h->bus)return;
    if(e->pending){e->again=true;return;}e->pending=true;
    PsRequest *q=g_new(PsRequest,1);q->host=h;q->serial=e->serial;
    g_dbus_connection_call(h->bus,e->service,e->path,"org.freedesktop.DBus.Properties","GetAll",
        g_variant_new("(s)",PS_ITEM),G_VARIANT_TYPE("(a{sv})"),G_DBUS_CALL_FLAGS_NO_AUTO_START,1500,NULL,ps_reply,q);
}
static GVariant *ps_property(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *prop,GError **err,gpointer data){
    (void)c;(void)sender;(void)path;(void)iface;(void)err;PsHost *h=data;
    if(!strcmp(prop,"RegisteredStatusNotifierItems"))return ps_items(h);
    if(!strcmp(prop,"IsStatusNotifierHostRegistered"))return g_variant_new_boolean(h->owned);
    if(!strcmp(prop,"ProtocolVersion"))return g_variant_new_int32(0);
    return NULL;
}
static void ps_method(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *method,GVariant *args,GDBusMethodInvocation *inv,gpointer data){
    (void)c;(void)path;(void)iface;PsHost *h=data;const char *v;g_variant_get(args,"(&s)",&v);
    if(!h->owned){g_dbus_method_invocation_return_error(inv,G_IO_ERROR,G_IO_ERROR_FAILED,"Watcher not active");return;}
    if(!strcmp(method,"RegisterStatusNotifierHost")){g_dbus_method_invocation_return_value(inv,NULL);return;}
    const char *service=sender,*item="/StatusNotifierItem";char registered[512];
    if(v[0]=='/'){item=v;if(!g_variant_is_object_path(item))goto invalid;}
    else{
        if(!g_dbus_is_name(v)||strlen(v)>=256)goto invalid;
        GVariant *owner=g_dbus_connection_call_sync(h->bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",g_variant_new("(s)",v),G_VARIANT_TYPE("(s)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,500,NULL,NULL);
        if(!owner)goto invalid;
        const char *actual;g_variant_get(owner,"(&s)",&actual);bool ok=!strcmp(actual,sender);g_variant_unref(owner);if(!ok)goto invalid;
    }
    if(strlen(service)>=256||strlen(item)>=256)goto invalid;
    g_strlcpy(registered,v[0]=='/'?service:v,sizeof registered);g_strlcat(registered,item,sizeof registered);
    for(int i=0;i<PT_LIMIT;i++){PtEntry *e=&h->tray->entries[i];if(e->serial&&e->kind==PT_SNI&&!strcmp(e->service,service)&&!strcmp(e->path,item)){g_dbus_method_invocation_return_value(inv,NULL);return;}}
    PtEntry *e=pt_alloc(h->tray);
    if(!e){g_dbus_method_invocation_return_error(inv,G_IO_ERROR,G_IO_ERROR_NO_SPACE,"Tray capacity reached");return;}
    e->kind=PT_SNI;g_strlcpy(e->service,service,sizeof e->service);g_strlcpy(e->path,item,sizeof e->path);
    g_strlcpy(e->registered,registered,sizeof e->registered);g_strlcpy(e->label,registered,sizeof e->label);pt_key(e->key,'s',registered,item);
    ps_notify(h,"StatusNotifierItemRegistered",registered);ps_refresh(h,e);
    g_dbus_method_invocation_return_value(inv,NULL);return;
invalid:g_dbus_method_invocation_return_error(inv,G_IO_ERROR,G_IO_ERROR_INVALID_ARGUMENT,"Invalid item or service owner");
}
static const GDBusInterfaceVTable ps_vtable={.method_call=ps_method,.get_property=ps_property};
static void ps_signal(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *signal,GVariant *args,gpointer data){
    (void)c;PsHost *h=data;
    if(!strcmp(signal,"NameOwnerChanged")&&!strcmp(iface,"org.freedesktop.DBus")){
        const char *name,*old,*now;g_variant_get(args,"(&s&s&s)",&name,&old,&now);
        if(*old&&strcmp(old,now))for(int i=0;i<PT_LIMIT;i++){PtEntry *e=&h->tray->entries[i];if(e->serial&&e->kind==PT_SNI&&(!strcmp(e->service,name)||(!strncmp(e->registered,name,strlen(name))&&e->registered[strlen(name)]=='/')))ps_remove(h,e);}
        return;
    }
    if(!sender||!path)return;
    if(!strcmp(iface,"org.freedesktop.DBus.Properties")){const char *changed;g_variant_get_child(args,0,"&s",&changed);if(strcmp(changed,PS_ITEM))return;}
    for(int i=0;i<PT_LIMIT;i++){PtEntry *e=&h->tray->entries[i];if(e->serial&&e->kind==PT_SNI&&!strcmp(e->service,sender)&&!strcmp(e->path,path))ps_refresh(h,e);}
}
static void ps_bus(GDBusConnection *c,const gchar *name,gpointer data){
    (void)name;PsHost *h=data;if(h->stopping)return;
    h->bus=g_object_ref(c);pw_start(&h->widgets,h->tray,c);
    h->object=g_dbus_connection_register_object(c,PS_PATH,h->node->interfaces[0],&ps_vtable,h,NULL,NULL);
    h->names=g_dbus_connection_signal_subscribe(c,"org.freedesktop.DBus","org.freedesktop.DBus","NameOwnerChanged","/org/freedesktop/DBus",NULL,0,ps_signal,h,NULL);
    h->signals=g_dbus_connection_signal_subscribe(c,NULL,PS_ITEM,NULL,NULL,NULL,0,ps_signal,h,NULL);
    h->properties=g_dbus_connection_signal_subscribe(c,NULL,"org.freedesktop.DBus.Properties","PropertiesChanged",NULL,PS_ITEM,0,ps_signal,h,NULL);
}
static void ps_acquired(GDBusConnection *c,const gchar *name,gpointer data){
    (void)c;(void)name;PsHost *h=data;h->owned=h->object!=0;ps_notify(h,"StatusNotifierHostRegistered",NULL);
}
static void ps_lost(GDBusConnection *c,const gchar *name,gpointer data){
    (void)c;(void)name;PsHost *h=data;h->owned=false;
    for(int i=0;i<PT_LIMIT;i++){PtEntry *e=&h->tray->entries[i];if(e->serial&&e->kind==PT_SNI)pt_remove(h->tray,e,false);}
}
static inline void ps_start(PsHost *h,PtTray *t){
    h->tray=t;if(!g_getenv("DBUS_SESSION_BUS_ADDRESS"))return;
    h->node=g_dbus_node_info_new_for_xml(ps_xml,NULL);if(!h->node)return;
    h->owner=g_bus_own_name(G_BUS_TYPE_SESSION,PS_WATCHER,G_BUS_NAME_OWNER_FLAGS_NONE,ps_bus,ps_acquired,ps_lost,h,NULL);
}
static inline void ps_activate(PsHost *h,PtEntry *e,unsigned button,int x,int y){
    if(!h->owned||!e||e->kind!=PT_SNI||!e->mapped)return;
    const char *method=button==3||e->item_is_menu?"ContextMenu":button==2?"SecondaryActivate":"Activate";
    g_dbus_connection_call(h->bus,e->service,e->path,PS_ITEM,method,g_variant_new("(ii)",x,y),NULL,G_DBUS_CALL_FLAGS_NO_AUTO_START,1500,NULL,NULL,NULL);
}
static inline void ps_dispatch(PsHost *h){
    if(h->owner)for(int i=0;i<8&&g_main_context_pending(NULL);i++)g_main_context_iteration(NULL,FALSE);
}
static inline int ps_poll(PsHost *h,struct pollfd *p,nfds_t n,int timeout){
    if(!h->owner||n>32)return poll(p,n,timeout);
    GMainContext *ctx=g_main_context_default();if(!g_main_context_acquire(ctx))return poll(p,n,timeout);
    gint priority,wait;g_main_context_prepare(ctx,&priority);
    GPollFD gp[64];int count=g_main_context_query(ctx,priority,&wait,gp,64);
    if(count>64){g_main_context_release(ctx);return poll(p,n,timeout<0||timeout>100?100:timeout);}
    struct pollfd all[96];memcpy(all,p,n*sizeof *p);
    for(int i=0;i<count;i++)all[n+i]=(struct pollfd){gp[i].fd,(short)gp[i].events,0};
    if(wait>=0&&(timeout<0||wait<timeout))timeout=wait;
    int rc=poll(all,n+(nfds_t)count,timeout),saved=errno;
    if(rc>=0){for(nfds_t i=0;i<n;i++)p[i].revents=all[i].revents;for(int i=0;i<count;i++)gp[i].revents=(gushort)all[n+i].revents;
        if(g_main_context_check(ctx,priority,gp,count))g_main_context_dispatch(ctx);}
    g_main_context_release(ctx);errno=saved;return rc;
}
static inline void ps_stop(PsHost *h){
    h->stopping=true;h->owned=false;pw_stop(&h->widgets);
    if(h->owner)g_bus_unown_name(h->owner);
    if(h->bus){
        if(h->names)g_dbus_connection_signal_unsubscribe(h->bus,h->names);
        if(h->signals)g_dbus_connection_signal_unsubscribe(h->bus,h->signals);
        if(h->properties)g_dbus_connection_signal_unsubscribe(h->bus,h->properties);
        if(h->object)g_dbus_connection_unregister_object(h->bus,h->object);
        g_object_unref(h->bus);h->bus=NULL;
    }
    if(h->node)g_dbus_node_info_unref(h->node);
}
#endif
