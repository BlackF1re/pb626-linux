/* Existing no-auto-start D-Bus transport; no network scans or HTTP. */
static int iwd_signal(const char *iface){
    GVariant *r=read_call(IWD,"/","org.freedesktop.DBus.ObjectManager","GetManagedObjects",NULL,G_VARIANT_TYPE("(a{oa{sa{sv}}})"));
    if(!r)return 0;
    GVariant *objects=g_variant_get_child_value(r,0),*ifaces;
    GVariantIter it;const char *path;int dbm=0;
    g_variant_iter_init(&it,objects);
    while(g_variant_iter_next(&it,"{&o@a{sa{sv}}}",&path,&ifaces)){
        GVariant *device=g_variant_lookup_value(ifaces,IWD ".Device",G_VARIANT_TYPE("a{sv}"));
        GVariant *station=g_variant_lookup_value(ifaces,IWD ".Station",G_VARIANT_TYPE("a{sv}"));
        const char *name,*network;
        if(device&&station&&g_variant_lookup(device,"Name","&s",&name)&&!strcmp(name,iface)&&
           g_variant_lookup(station,"ConnectedNetwork","&o",&network)&&strcmp(network,"/")){
            GVariant *levels=read_call(IWD,path,IWD ".Station","GetOrderedNetworks",NULL,G_VARIANT_TYPE("(a(on))"));
            if(levels){GVariant *list=g_variant_get_child_value(levels,0);GVariantIter li;const char *np;gint16 strength;
                g_variant_iter_init(&li,list);
                while(g_variant_iter_next(&li,"(&on)",&np,&strength))if(!strcmp(np,network)){
                    if(strength>=-12000&&strength<0)dbm=(strength-50)/100;
                    break;
                }
                g_variant_unref(list);g_variant_unref(levels);
            }
        }
        if(device)g_variant_unref(device);
        if(station)g_variant_unref(station);
        g_variant_unref(ifaces);
        if(dbm)break;
    }
    g_variant_unref(objects);g_variant_unref(r);return dbm;
}
