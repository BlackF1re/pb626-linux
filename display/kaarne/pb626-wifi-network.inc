/* SPDX-License-Identifier: GPL-2.0-or-later */
/* PB626 visible network details and actions. Included in settings-network.c
 * so that all iwd requests share the same pinned-owner utilities. */
static const char *pb_net_label(const char *en,const char *ru){
    const char *const *langs=g_get_language_names();
    return langs&&langs[0]&&g_str_has_prefix(langs[0],"ru")?ru:en;
}
static bool pb_network_path(const char *s){
    return plain(s)&&g_variant_is_object_path(s)&&g_str_has_prefix(s,"/net/connman/iwd/");
}
static void pb_network_link(GDBusConnection *bus,const char *owner,const char *station,char rate[64],char freq[64]){
    g_autoptr(GVariant) device=nm_props(bus,owner,station,IWD ".Device");
    const char *iface=NULL;
    if(!device||!g_variant_lookup(device,"Name","&s",&iface)||!*iface||strlen(iface)>15||
       strspn(iface,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=strlen(iface))return;
    g_autofree char *out=RUN("/usr/sbin/iw","dev",iface,"link");if(!out)return;
    g_auto(GStrv) lines=g_strsplit(out,"\n",-1);
    for(int i=0;lines[i];i++){
        char *line=g_strstrip(lines[i]);int mhz;
        double mbps;
        if(sscanf(line,"freq: %d",&mhz)==1&&mhz>=2000&&mhz<=8000)snprintf(freq,64,"%d MHz",mhz);
        if(g_str_has_prefix(line,"tx bitrate: ")){
            char *end=NULL;mbps=g_ascii_strtod(line+12,&end);
            if(end!=line+12&&mbps>0&&mbps<100000)snprintf(rate,64,"%.1f Mbit/s",mbps);
        }
    }
}
static int pb_network_signal(GDBusConnection *bus,const char *owner,const char *station,const char *id){
    g_autoptr(GVariant) reply=nm_call(bus,owner,station,IWD ".Station","GetOrderedNetworks",NULL,G_VARIANT_TYPE("(a(on))"),4000);
    if(!reply)return -10001;
    g_autoptr(GVariant) rows=g_variant_get_child_value(reply,0);
    GVariantIter iter;g_variant_iter_init(&iter,rows);
    const char *path;gint16 strength;
    while(g_variant_iter_next(&iter,"(&on)",&path,&strength))
        if(!strcmp(path,id)&&strength>=-10000&&strength<=0)return strength;
    return -10001;
}
bool pb_network_read(const char *id){
    if(!pb_network_path(id))return false;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);
    g_autofree char *owner=iwd_owner(bus);if(!owner)return false;
    g_autoptr(GVariant) net=nm_props(bus,owner,id,IWD ".Network");
    const char *name=NULL,*type=NULL,*station=NULL,*known_path=NULL;
    gboolean connected=FALSE;
    if(!net||!g_variant_lookup(net,"Name","&s",&name)||!g_variant_lookup(net,"Type","&s",&type)||
       !g_variant_lookup(net,"Device","&o",&station))return false;
    g_variant_lookup(net,"Connected","b",&connected);
    bool known=g_variant_lookup(net,"KnownNetwork","&o",&known_path)&&strcmp(known_path,"/");
    bool supported=!strcmp(type,"open")||!strcmp(type,"psk");
    const char *state=connected?"connected":known?"saved":!supported?"unsupported":!strcmp(type,"psk")?"new-psk":"new-open";
    const char *status=connected?pb_net_label("Connected","Подключено"):known?pb_net_label("Saved","Сохранена"):pb_net_label("Not connected","Не подключено");
    char rate[64]="—",freq[64]="—",signal[64]="—";
    if(connected)pb_network_link(bus,owner,station,rate,freq);
    int strength=pb_network_signal(bus,owner,station,id);
    if(strength>=-10000)snprintf(signal,sizeof signal,"%d dBm",strength/100);
    gboolean automatic=TRUE;bool editable=!known&&supported;
    g_autofree char *details=NULL;
    if(known){
        g_autoptr(GVariant) k=nm_props(bus,owner,known_path,KNOWN);
        if(k)g_variant_lookup(k,"AutoConnect","b",&automatic);
        if(platform_has("wifi-network-read"))details=RUN(platform(),"wifi-network-read",known_path);
    }
    g_auto(GStrv) parts=details?g_strsplit(details,"\n",-1):NULL;
    if(known)editable=parts&&g_strv_length(parts)>=7&&
        (!strcmp(parts[0],"auto")||!strcmp(parts[0],"manual"))&&
        (!*parts[1]||cidr(parts[1]))&&(!*parts[2]||ipv4(parts[2]))&&dns_list(parts[3])&&(mac_value(parts[4])||!strcmp(parts[4],"permanent"))&&
        (!strcmp(parts[5],"0")||!strcmp(parts[5],"1"))&&(!strcmp(parts[6],"0")||!strcmp(parts[6],"1"));
    const char *hardware=known&&editable?parts[4]:"stable";
    if(!strcmp(hardware,"default"))hardware="stable";
    option("network",id,name);value("network",id);value("title",name);
    value("state",state);value("status",status);value("rate",rate);value("frequency",freq);
    value("security",!strcmp(type,"open")?pb_net_label("Open","Открытая"):!strcmp(type,"psk")?"WPA-Personal":!strcmp(type,"8021x")?"802.1X":type);
    value("signal",signal);
    value("method",known&&editable?parts[0]:"auto");
    value("address",known&&editable?parts[1]:"");
    value("gateway",known&&editable?parts[2]:"");
    value("dns",known&&editable?parts[3]:"");
    if(!pb_mac_profile_options(hardware))return false;
    value("autoconnect",automatic?"1":"0");value("advanced","0");
    value("operation","none");value("editable",editable?"1":"0");
    value("ssh",known&&editable&&!strcmp(parts[5],"1")?"1":"0");
    value("rdp",known&&editable&&!strcmp(parts[6],"1")?"1":"0");
    value("rdp-eligible",strcmp(type,"open")?"1":"0");
    return true;
}
bool pb_network_write(int n,char **v){
    if(!EXACT("network","password","method","address","gateway","dns","mac-mode","mac","autoconnect","advanced","operation","ssh","rdp")||
       strcmp(v[3],"-")||!pb_network_path(v[1])||(strcmp(v[17],"0")&&strcmp(v[17],"1"))||(strcmp(v[23],"0")&&strcmp(v[23],"1"))||(strcmp(v[25],"0")&&strcmp(v[25],"1")))return false;
    const char *id=v[1],*method=v[5],*addr=v[7],*gateway=v[9],*dns=v[11],*mode=v[13],*hardware=mode,*op=v[21];
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);
    g_autofree char *owner=iwd_owner(bus);if(!owner)return false;
    g_autoptr(GVariant) net=nm_props(bus,owner,id,IWD ".Network");
    const char *station=NULL,*known_path=NULL;
    gboolean connected=FALSE;
    if(!net||!g_variant_lookup(net,"Device","&o",&station))return false;
    g_variant_lookup(net,"Connected","b",&connected);
    bool known=g_variant_lookup(net,"KnownNetwork","&o",&known_path)&&strcmp(known_path,"/");
    if(!strcmp(op,"disconnect")){
        if(!connected)return false;
        return DO(KAARNE_WIFI_HELPER,"disconnect",station);
    }
    if(!strcmp(op,"forget")){
        if(!known)return false;
        g_autoptr(GVariant) reply=nm_call(bus,owner,known_path,KNOWN,"Forget",NULL,G_VARIANT_TYPE("()"),10000);
        return reply!=NULL;
    }
    if(known&&!strcmp(op,"connect")){
        execl(KAARNE_WIFI_HELPER,KAARNE_WIFI_HELPER,"connect",station,id,(char *)NULL);return false;
    }
    if((known&&strcmp(op,"save"))||(!known&&strcmp(op,"connect")))return false;
    if(strcmp(method,"auto")&&strcmp(method,"manual"))return false;
    if(!strcmp(method,"manual")&&(!cidr(addr)||!ipv4(gateway)))return false;
    if(!dns_list(dns))return false;
    if(!strcmp(mode,"saved")){
        if(strlen(v[15])!=17||!mac_value(v[15]))return false;
        hardware=v[15];
    }else if(strcmp(mode,"stable")&&strcmp(mode,"random")&&strcmp(mode,"permanent"))return false;
    const char *command=known?"wifi-update":"wifi-connect";
    if(!platform_has(command))return false;
    /* Keep the passphrase in the inherited pipe, never argv or the logs. */
    execl(platform(),platform(),command,id,method,!strcmp(method,"manual")?addr:"",!strcmp(method,"manual")?gateway:"",dns,hardware,v[17],v[23],v[25],(char *)NULL);
    return false;
}
