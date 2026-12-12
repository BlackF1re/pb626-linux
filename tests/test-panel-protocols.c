/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pb626-dbusmenu.h"
#include "pb626-panel-provider.h"
#include "pb626-sni.h"
#include <assert.h>
static GVariant *node(int id,const char *label,bool enabled,bool visible,bool submenu){
    GVariantBuilder props,kids;g_variant_builder_init(&props,G_VARIANT_TYPE_VARDICT);g_variant_builder_init(&kids,G_VARIANT_TYPE("av"));
    g_variant_builder_add(&props,"{sv}","label",g_variant_new_string(label));
    g_variant_builder_add(&props,"{sv}","enabled",g_variant_new_boolean(enabled));
    g_variant_builder_add(&props,"{sv}","visible",g_variant_new_boolean(visible));
    if(submenu)g_variant_builder_add(&props,"{sv}","children-display",g_variant_new_string("submenu"));
    return g_variant_new("(i@a{sv}@av)",id,g_variant_builder_end(&props),g_variant_builder_end(&kids));
}
static int clicked=-1,activated;
static bool finished,call_ok;
static void call_reply(GObject *obj,GAsyncResult *res,gpointer data){
    (void)data;GError *err=NULL;GVariant *v=g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj),res,&err);
    call_ok=v!=NULL;finished=true;if(v)g_variant_unref(v);
    if(err)g_error_free(err);
}
static void pump(PsHost *h){struct pollfd p={-1,0,0};ps_poll(h,&p,1,20);ps_dispatch(h);}
static gint64 wait_deadline(void){return g_get_monotonic_time()+5*G_TIME_SPAN_SECOND;}
static void wait_call(PsHost *h,bool ok){
    for(gint64 deadline=wait_deadline();!finished&&g_get_monotonic_time()<deadline;)pump(h);
    assert(finished&&call_ok==ok);finished=false;
}
static void provider_publish(GDBusConnection *c,const char *name,const char *value){
    g_dbus_connection_call(c,PW_BUS,PW_PATH,PW_IFACE,"Publish",
        g_variant_new("(sssssib)",name,"sensor","Temperature",value,"External",45,TRUE),G_VARIANT_TYPE_UNIT,
        G_DBUS_CALL_FLAGS_NO_AUTO_START,2000,NULL,call_reply,NULL);
}
static void activated_signal(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *signal,GVariant *args,gpointer data){
    (void)c;(void)sender;(void)path;(void)iface;(void)signal;(void)data;const char *id;g_variant_get(args,"(&s)",&id);assert(!strcmp(id,"sensor"));activated++;
}
static const char menu_xml[]="<node><interface name='com.canonical.dbusmenu'>"
    "<method name='AboutToShow'><arg type='i' direction='in'/><arg type='b' direction='out'/></method>"
    "<method name='GetLayout'><arg type='i' direction='in'/><arg type='i' direction='in'/><arg type='as' direction='in'/><arg type='u' direction='out'/><arg type='(ia{sv}av)' direction='out'/></method>"
    "<method name='Event'><arg type='i' direction='in'/><arg type='s' direction='in'/><arg type='v' direction='in'/><arg type='u' direction='in'/></method>"
    "</interface></node>";
static void fake_menu(GDBusConnection *c,const gchar *sender,const gchar *path,const gchar *iface,const gchar *method,GVariant *args,GDBusMethodInvocation *inv,gpointer data){
    (void)c;(void)sender;(void)path;(void)iface;(void)data;
    if(!strcmp(method,"AboutToShow")){g_dbus_method_invocation_return_value(inv,g_variant_new("(b)",FALSE));return;}
    if(!strcmp(method,"Event")){g_variant_get_child(args,0,"i",&clicked);g_dbus_method_invocation_return_value(inv,NULL);return;}
    gint32 parent;g_variant_get_child(args,0,"i",&parent);
    GVariantBuilder props,kids;g_variant_builder_init(&props,G_VARIANT_TYPE_VARDICT);g_variant_builder_init(&kids,G_VARIANT_TYPE("av"));
    g_variant_builder_add(&kids,"v",parent==0?node(1,"Submenu",true,true,true):node(2,"Click me",true,true,false));
    GVariant *layout=g_variant_new("(i@a{sv}@av)",parent,g_variant_builder_end(&props),g_variant_builder_end(&kids));
    g_dbus_method_invocation_return_value(inv,g_variant_new("(u@(ia{sv}av))",1u,layout));
}
static const GDBusInterfaceVTable fake_vtable={.method_call=fake_menu};
static void integration(void){
    static PtTray tray;static PsHost host;static PmMenu menu;
    ps_start(&host,&tray);
    for(gint64 deadline=wait_deadline();(!host.owned||!host.widgets.owned)&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(host.owned&&host.widgets.owned);
    GError *err=NULL;
    GDBusConnection *client=g_dbus_connection_new_for_address_sync(g_getenv("DBUS_SESSION_BUS_ADDRESS"),
        G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT|G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,NULL,NULL,&err);
    assert(client&&!err);
    const char *name="org.example.PanelIntegration";
    GVariant *result=g_dbus_connection_call_sync(client,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","RequestName",
        g_variant_new("(su)",name,0u),G_VARIANT_TYPE("(u)"),G_DBUS_CALL_FLAGS_NONE,1500,NULL,&err);
    assert(result&&!err);guint32 acquired;g_variant_get(result,"(u)",&acquired);assert(acquired==1);g_variant_unref(result);
    provider_publish(client,"org.example.NotOwned","23");wait_call(&host,false);
    provider_publish(client,name,"23");wait_call(&host,true);
    char key[PT_KEY];pt_key(key,'w',name,"sensor");PtEntry *item=pw_find(&host.widgets,key);
    assert(item&&item->mapped&&item->percent==45&&!strcmp(item->value,"23"));
    unsigned rev=item->revision;provider_publish(client,name,"23");wait_call(&host,true);assert(item->revision==rev);
    provider_publish(client,name,"24");wait_call(&host,true);assert(item->revision==rev+1&&!strcmp(item->value,"24"));
    /* Activation is unicast. Match its unique sender locally without waiting
     * for the bus to install a match rule for the well-known name. */
    guint sig=g_dbus_connection_signal_subscribe(client,g_dbus_connection_get_unique_name(host.widgets.bus),
        PW_IFACE,"Activated",PW_PATH,NULL,G_DBUS_SIGNAL_FLAGS_NO_MATCH_RULE,activated_signal,NULL,NULL);
    pw_activate(&host.widgets,item);
    for(gint64 deadline=wait_deadline();!activated&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(activated==1);
    GDBusNodeInfo *node_info=g_dbus_node_info_new_for_xml(menu_xml,&err);assert(node_info&&!err);
    guint obj=g_dbus_connection_register_object(client,"/TestMenu",node_info->interfaces[0],&fake_vtable,NULL,NULL,&err);assert(obj&&!err);
    PtEntry *sni=pt_alloc(&tray);assert(sni);sni->kind=PT_SNI;sni->mapped=true;
    g_strlcpy(sni->service,g_dbus_connection_get_unique_name(client),sizeof sni->service);strcpy(sni->menu,"/TestMenu");
    pm_open(&menu,&tray,host.bus,sni->serial);
    for(gint64 deadline=wait_deadline();menu.pending&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(!menu.failed&&menu.count==1&&menu.items[0].submenu);
    assert(!pm_pick(&menu,0,0));
    for(gint64 deadline=wait_deadline();menu.pending&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(!menu.failed&&menu.depth==1&&menu.count==1&&menu.items[0].id==2);
    assert(pm_pick(&menu,0,0));
    for(gint64 deadline=wait_deadline();clicked<0&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(clicked==2);
    assert(pm_back(&menu));
    for(gint64 deadline=wait_deadline();menu.pending&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(menu.count==1&&menu.depth==0);
    pm_close(&menu);g_dbus_connection_signal_unsubscribe(client,sig);g_dbus_connection_unregister_object(client,obj);g_dbus_node_info_unref(node_info);
    assert(g_dbus_connection_close_sync(client,NULL,&err)&&!err);g_object_unref(client);
    for(gint64 deadline=wait_deadline();pw_find(&host.widgets,key)&&g_get_monotonic_time()<deadline;)pump(&host);
    assert(!pw_find(&host.widgets,key));ps_stop(&host);
    puts("Real session-bus widget lifecycle and DBusMenu requests passed");
}
int main(void){
    PmMenu menu={0};GVariantBuilder props,kids;g_variant_builder_init(&props,G_VARIANT_TYPE_VARDICT);g_variant_builder_init(&kids,G_VARIANT_TYPE("av"));
    g_variant_builder_add(&kids,"v",node(1,"_Open",true,true,false));
    g_variant_builder_add(&kids,"v",node(2,"Sub__menu",false,true,true));
    g_variant_builder_add(&kids,"v",node(3,"Hidden",true,false,false));
    GVariant *root=g_variant_ref_sink(g_variant_new("(i@a{sv}@av)",0,g_variant_builder_end(&props),g_variant_builder_end(&kids)));
    assert(pm_decode(&menu,root)&&menu.count==2&&!strcmp(menu.items[0].label,"Open")&&menu.items[0].enabled);
    assert(menu.items[1].submenu&&!menu.items[1].enabled&&!strcmp(menu.items[1].label,"Sub_menu"));g_variant_unref(root);
    assert(pw_identity_valid("org.example.Sensor","weather")&&!pw_identity_valid(":1.23","weather")&&!pw_identity_valid("org.example.Sensor","bad/id"));
    assert(pw_text_valid("Temperature",PT_LABEL)&&!pw_text_valid("bad\nline",PT_LABEL));
    puts("DBusMenu decoding and widget protocol validation passed");integration();return 0;
}
