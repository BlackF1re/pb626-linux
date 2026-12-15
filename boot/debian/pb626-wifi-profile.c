/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Root-only editor for an existing iwd profile. No key material is returned. */
#define _GNU_SOURCE
#include <gio/gio.h>
#include <nftables/libnftables.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include <net/if.h>
#include <linux/ethtool.h>
#include <linux/sockios.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#define IWD "net.connman.iwd"
#define KNOWN IWD ".KnownNetwork"
static bool ip(const char *s){struct in_addr a;return inet_pton(AF_INET,s,&a)==1;}
static bool mac(const char *s){
    if(!strcmp(s,"default")||!strcmp(s,"stable")||!strcmp(s,"random"))return true;
    if(strlen(s)!=17)return false;
    for(int i=0;i<17;i++)if(i%3==2?s[i]!=':':!g_ascii_isxdigit(s[i]))return false;
    return !(g_ascii_xdigit_value(s[1])&1)&&strcmp(s,"00:00:00:00:00:00");
}
static char *basename_for(const char *name,const char *type){
    size_t n=strlen(name);
    if(!n||n>32||(!g_str_equal(type,"open")&&!g_str_equal(type,"psk")&&!g_str_equal(type,"8021x")))return NULL;
    bool direct=true;
    for(size_t i=0;i<n;i++)if(!g_ascii_isalnum(name[i])&&name[i]!=' '&&name[i]!='_'&&name[i]!='-')direct=false;
    if(direct)return g_strdup_printf("%s.%s",name,type);
    GString *s=g_string_new("=");
    for(size_t i=0;i<n;i++)g_string_append_printf(s,"%02x",(unsigned char)name[i]);
    g_string_append_printf(s,".%s",type);return g_string_free(s,FALSE);
}
static bool edit(GKeyFile *key,const char *method,const char *address,const char *gateway,const char *dns,const char *hardware){
    bool manual=!strcmp(method,"manual");
    if(!manual&&strcmp(method,"auto"))return false;
    if(!mac(hardware)||strlen(dns)>127)return false;
    g_auto(GStrv) parts=g_strsplit(address,"/",3),servers=g_strsplit(dns,",",9);
    int prefix=0;
    if(manual){
        if(g_strv_length(parts)!=2||!ip(parts[0])||!ip(gateway)||!*parts[1]||
           strlen(parts[1])>2||strspn(parts[1],"0123456789")!=strlen(parts[1]))return false;
        prefix=atoi(parts[1]);if(prefix>32)return false;
    }else if(*address||*gateway)return false;
    if(*dns){if(g_strv_length(servers)>8)return false;for(int i=0;servers[i];i++)if(!ip(servers[i]))return false;}
    /* Keep all other keys, including authentication and IPv6. */
    if(manual){
        struct in_addr mask={.s_addr=htonl(prefix?UINT32_MAX<<(32-prefix):0)};char buf[INET_ADDRSTRLEN];
        if(!inet_ntop(AF_INET,&mask,buf,sizeof buf))return false;
        g_key_file_set_string(key,"IPv4","Address",parts[0]);
        g_key_file_set_string(key,"IPv4","Netmask",buf);
        g_key_file_set_string(key,"IPv4","Gateway",gateway);
        g_key_file_remove_key(key,"IPv4","Broadcast",NULL);
    }else{
        const char *keys[]={"Address","Netmask","Gateway","Broadcast"};
        for(size_t i=0;i<G_N_ELEMENTS(keys);i++)g_key_file_remove_key(key,"IPv4",keys[i],NULL);
    }
    if(*dns){g_autofree char *joined=g_strjoinv(" ",servers);g_key_file_set_string(key,"IPv4","DNS",joined);}
    else g_key_file_remove_key(key,"IPv4","DNS",NULL);
    g_key_file_remove_key(key,"PB626","PermanentMAC",NULL);
    g_key_file_remove_key(key,"Settings","AddressOverride",NULL);
    g_key_file_remove_key(key,"Settings","AlwaysRandomizeAddress",NULL);
    if(!strcmp(hardware,"random"))g_key_file_set_boolean(key,"Settings","AlwaysRandomizeAddress",TRUE);
    else if(strcmp(hardware,"stable")&&strcmp(hardware,"default"))g_key_file_set_string(key,"Settings","AddressOverride",hardware);
    return true;
}
static GVariant *call(GDBusConnection *bus,const char *owner,const char *path,const char *iface,const char *method,GVariant *args,const GVariantType *type){
    return g_dbus_connection_call_sync(bus,owner,path,iface,method,args,type,G_DBUS_CALL_FLAGS_NO_AUTO_START,5000,NULL,NULL);
}
static char *profile(const char *path){
    if(!g_variant_is_object_path(path)||!g_str_has_prefix(path,"/net/connman/iwd/"))return NULL;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);if(!bus)return NULL;
    g_autoptr(GVariant) r=call(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",g_variant_new("(s)",IWD),G_VARIANT_TYPE("(s)"));
    if(!r)return NULL;
    const char *owner;g_variant_get(r,"(&s)",&owner);
    g_autoptr(GVariant) props=call(bus,owner,path,"org.freedesktop.DBus.Properties","GetAll",g_variant_new("(s)",KNOWN),G_VARIANT_TYPE("(a{sv})"));
    if(!props)return NULL;
    g_autoptr(GVariant) values=g_variant_get_child_value(props,0);
    const char *name,*type;
    if(!g_variant_lookup(values,"Name","&s",&name)||!g_variant_lookup(values,"Type","&s",&type))return NULL;
    g_autofree char *base=basename_for(name,type);
    return base?g_build_filename("/var/lib/iwd",base,NULL):NULL;
}
static bool service(const char *op,const char *name){
    const char *argv[]={"/usr/bin/systemctl",op,name,NULL};
    g_autoptr(GSubprocess) p=g_subprocess_newv(argv,G_SUBPROCESS_FLAGS_STDOUT_SILENCE|G_SUBPROCESS_FLAGS_STDERR_SILENCE,NULL);
    return p&&g_subprocess_wait_check(p,NULL,NULL);
}
static char *read_profile(const char *path,gsize *len){
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(fd<0)return NULL;
    struct stat st;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_nlink!=1||st.st_size<0||st.st_size>65536){close(fd);return NULL;}
    GString *s=g_string_new("");char buf[4096];ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0&&s->len+(size_t)n<=65536)g_string_append_len(s,buf,n);
    close(fd);if(n!=0||memchr(s->str,0,s->len)){g_string_free(s,TRUE);return NULL;}
    *len=s->len;return g_string_free(s,FALSE);
}
static bool save(const char *path,const char *data,gsize len){
    return g_file_set_contents_full(path,data,(gssize)len,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL);
}
/* Only these five validated, non-secret properties are exposed to the UI. */
static bool ssh_allowed(GKeyFile *key){
    return g_key_file_get_boolean(key,"PB626","AllowSSH",NULL);
}
static void ssh_permission(GKeyFile *key,bool allowed){
    if(allowed)g_key_file_set_boolean(key,"PB626","AllowSSH",TRUE);
    else g_key_file_remove_key(key,"PB626","AllowSSH",NULL);
}
/* Independent root-owned grants. A change of network credentials creates
 * a different grant key; never expose credential-derived keys to the UI.
 * Existing SSH grants in iwd profiles remain the migration fallback. */
static char *remote_id(const char *base){
    return g_compute_checksum_for_string(G_CHECKSUM_SHA256,base,-1);
}
static bool remote_protocol(const char *p){return !strcmp(p,"ssh")||!strcmp(p,"rdp");}
static const char *grant_directory="/var/lib/pb626/remote-wifi";
static char *grant_path(const char *base,GKeyFile *key,const char *proto){
    g_autofree char *security=g_key_file_get_string(key,"Security","PreSharedKey",NULL);
    g_autofree char *pass=g_key_file_get_string(key,"Security","Passphrase",NULL);
    /* No credential data leaves this root-only helper. */
    g_autofree char *identity=g_strdup_printf("%s\n%s\n%s",base,security?security:"",pass?pass:"");
    g_autofree char *digest=g_compute_checksum_for_string(G_CHECKSUM_SHA256,identity,-1);
    g_autofree char *filename=g_strdup_printf("%s-%s",proto,digest);
    return g_build_filename(grant_directory,filename,NULL);
}
static bool remote_allowed(const char *base,GKeyFile *key,const char *proto){
    if(!strcmp(proto,"rdp")&&g_str_has_suffix(base,".open"))return false;
    g_autofree char *path=grant_path(base,key,proto);
    gsize len=0;g_autofree char *data=read_profile(path,&len);
    if(data)return len==2&&data[0]=='1'&&data[1]=='\n';
    /* Missing or malformed grant is fail closed, except old SSH profiles. */
    if(g_file_test(path,G_FILE_TEST_EXISTS))return false;
    return !strcmp(proto,"ssh")&&ssh_allowed(key);
}
/* All editors use this one credential-bound store. Legacy AllowSSH is read
 * only as a migration fallback; explicit sidecar zero overrides it. */
static bool remote_permission(const char *base,GKeyFile *key,const char *proto,bool allow){
    if(!strcmp(proto,"rdp")&&g_str_has_suffix(base,".open")&&allow)return false;
    if(g_mkdir_with_parents(grant_directory,0700))return false;
    g_autofree char *grant=grant_path(base,key,proto);
    return save(grant,allow?"1\n":"0\n",2);
}
static bool remote_pair(const char *base,GKeyFile *key,bool ssh,bool rdp){
    if(rdp&&g_str_has_suffix(base,".open"))return false;
    return remote_permission(base,key,"ssh",ssh)&&remote_permission(base,key,"rdp",rdp);
}
static char *remote_name(const char *base){
    const char *dot=strrchr(base,'.');
    if(!dot||(!g_str_equal(dot,".psk")&&!g_str_equal(dot,".open")&&!g_str_equal(dot,".8021x")))return NULL;
    size_t n=(size_t)(dot-base);
    if(!n)return NULL;
    char name[33]={0};
    if(base[0]=='='){
        if(n<3||n>65||!(n&1))return NULL;
        for(size_t i=1;i<n;i+=2){
            int hi=g_ascii_xdigit_value(base[i]),lo=g_ascii_xdigit_value(base[i+1]);
            if(hi<0||lo<0||!(hi*16+lo))return NULL;
            name[(i-1)/2]=(char)(hi*16+lo);
        }
    }else{
        if(n>32)return NULL;
        memcpy(name,base,n);
    }
    g_autofree char *canonical=basename_for(name,dot+1);
    if(!canonical||strcmp(canonical,base))return NULL;
    char *label=g_utf8_make_valid(name,-1);
    for(char *p=label;*p;p++)if((unsigned char)*p<32||*p==127)*p=' ';
    return label;
}
static int remote_networks(const char *proto,const char *id,const char *allow){
    if(geteuid()!=0||!remote_protocol(proto))return 2;
    if(id&&(strlen(id)!=64||strspn(id,"0123456789abcdef")!=64||
       (strcmp(allow,"0")&&strcmp(allow,"1"))))return 2;
    g_autoptr(GDir) dir=g_dir_open("/var/lib/iwd",0,NULL);
    if(!dir)return id?1:0;
    const char *base;
    while((base=g_dir_read_name(dir))){
        g_autofree char *name=remote_name(base);if(!name)continue;
        g_autofree char *token=remote_id(base);
        if(id&&strcmp(token,id))continue;
        g_autofree char *path=g_build_filename("/var/lib/iwd",base,NULL);
        gsize len=0;g_autofree char *data=read_profile(path,&len);
        g_autoptr(GKeyFile) key=g_key_file_new();
        if(!data||!g_key_file_load_from_data(key,data,len,G_KEY_FILE_NONE,NULL))continue;
        if(id){
            /* RDP with the screen PIN is not offered on unauthenticated WLANs. */
            if(!strcmp(proto,"rdp")&&g_str_has_suffix(base,".open")&&!strcmp(allow,"1"))return 2;
            return remote_permission(base,key,proto,!strcmp(allow,"1"))?0:1;
        }
        printf("%s\t%d\t%d\t%s\n",token,remote_allowed(base,key,proto),
            !strcmp(proto,"rdp")&&g_str_has_suffix(base,".open"),name);
    }
    return id?1:(fflush(stdout)==0?0:1);
}
static char *description(GKeyFile *key){
    g_autofree char *addr=g_key_file_get_string(key,"IPv4","Address",NULL),
        *mask=g_key_file_get_string(key,"IPv4","Netmask",NULL),
        *gateway=g_key_file_get_string(key,"IPv4","Gateway",NULL),
        *dns=g_key_file_get_string(key,"IPv4","DNS",NULL),
        *override=g_key_file_get_string(key,"Settings","AddressOverride",NULL);
    int prefix=24;
    if(addr&&*addr){
        if(!ip(addr)||!gateway||!ip(gateway))return NULL;
        if(mask&&*mask){
            struct in_addr m;if(inet_pton(AF_INET,mask,&m)!=1)return NULL;
            uint32_t bits=ntohl(m.s_addr);prefix=0;
            while(bits&UINT32_C(0x80000000)){prefix++;bits<<=1;}
            if(bits)return NULL;
        }
    }else if(gateway&&*gateway)return NULL;
    GString *servers=g_string_new("");
    if(dns&&*dns){
        g_auto(GStrv) list=g_strsplit_set(dns," \t",-1);int count=0;
        for(int i=0;list[i];i++)if(*list[i]){
            if(!ip(list[i])||++count>8){g_string_free(servers,TRUE);return NULL;}
            if(servers->len)g_string_append_c(servers,',');
            g_string_append(servers,list[i]);
        }
    }
    bool random=g_key_file_get_boolean(key,"Settings","AlwaysRandomizeAddress",NULL);
    const char *hardware=override&&*override?override:random?"random":"default";
    if(!mac(hardware)){g_string_free(servers,TRUE);return NULL;}
    g_autofree char *address=addr&&*addr?g_strdup_printf("%s/%d",addr,prefix):g_strdup("");
    char *result=g_strdup_printf("%s\n%s\n%s\n%s\n%s\n",*address?"manual":"auto",address,gateway?gateway:"",servers->str,hardware);
    g_string_free(servers,TRUE);return result;
}
/* Provision a new profile before association; never overwrite an existing
 * one. The controller holds its existing settings lock throughout. */
static GVariant *props(GDBusConnection *bus,const char *owner,const char *path,const char *iface){
    g_autoptr(GVariant) r=call(bus,owner,path,"org.freedesktop.DBus.Properties","GetAll",g_variant_new("(s)",iface),G_VARIANT_TYPE("(a{sv})"));
    return r?g_variant_get_child_value(r,0):NULL;
}
static bool interface_name(const char *s){
    return s&&*s&&strlen(s)<IFNAMSIZ&&strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==strlen(s);
}
static bool literal_mac(const char *s){return s&&strlen(s)==17&&mac(s);}
static bool current_mac(const char *iface,char out[18]){
    if(!interface_name(iface))return false;
    g_autofree char *path=g_build_filename("/sys/class/net",iface,"address",NULL),*text=NULL;
    if(!g_file_get_contents(path,&text,NULL,NULL)||!literal_mac(g_strstrip(text)))return false;
    g_strlcpy(out,text,18);return true;
}
static bool permanent_mac(const char *iface,char out[18]){
    if(!interface_name(iface))return false;
    /* ETHTOOL_GPERMADDR is authoritative even when a randomized address is
       currently active. Some drivers do not expose it: only use the sysfs
       address as fallback if the kernel marks it as permanent. */
    union { struct ethtool_perm_addr header; unsigned char bytes[sizeof(struct ethtool_perm_addr)+32]; } req={0};
    req.header.cmd=ETHTOOL_GPERMADDR;req.header.size=32;
    struct ifreq ifr={0};g_strlcpy(ifr.ifr_name,iface,sizeof ifr.ifr_name);
    ifr.ifr_data=(char *)&req;
    int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    bool ok=fd>=0&&ioctl(fd,SIOCETHTOOL,&ifr)==0&&req.header.size==6;
    if(fd>=0)close(fd);
    if(ok){
        const unsigned char *p=req.bytes+sizeof(struct ethtool_perm_addr);
        snprintf(out,18,"%02x:%02x:%02x:%02x:%02x:%02x",p[0],p[1],p[2],p[3],p[4],p[5]);
        return literal_mac(out);
    }
    g_autofree char *path=g_build_filename("/sys/class/net",iface,"addr_assign_type",NULL),*text=NULL;
    return g_file_get_contents(path,&text,NULL,NULL)&&!strcmp(g_strstrip(text),"0")&&current_mac(iface,out);
}
static bool network_randomization(void){
    g_autoptr(GKeyFile) k=g_key_file_new();
    if(!g_key_file_load_from_file(k,"/etc/iwd/main.conf",G_KEY_FILE_NONE,NULL))return false;
    g_autofree char *v=g_key_file_get_string(k,"General","AddressRandomization",NULL);
    return v&&!strcmp(v,"network");
}
static bool new_security(GKeyFile *key,const char *type,const char *secret){
    if(!strcmp(type,"open"))return !*secret;
    if(strcmp(type,"psk"))return false;
    size_t n=strlen(secret);
    if(n==64&&strspn(secret,"0123456789abcdefABCDEF")==64){
        g_key_file_set_string(key,"Security","PreSharedKey",secret);return true;
    }
    if(n<8||n>63||!g_utf8_validate(secret,-1,NULL))return false;
    for(size_t i=0;i<n;i++)if((unsigned char)secret[i]<32||(unsigned char)secret[i]==127)return false;
    g_key_file_set_string(key,"Security","Passphrase",secret);return true;
}
static bool create_profile(const char *path,const char *data,gsize len){
    g_autofree char *tmp=g_strdup("/var/lib/iwd/.pb626-profile-XXXXXX");
    int fd=g_mkstemp_full(tmp,O_RDWR|O_CLOEXEC,0600);if(fd<0)return false;
    bool ok=close(fd)==0&&save(tmp,data,len)&&renameat2(AT_FDCWD,tmp,AT_FDCWD,path,RENAME_NOREPLACE)==0;
    unlink(tmp);
    return ok;
}
static bool connected_to(GDBusConnection *bus,const char *owner,const char *path){
    g_autoptr(GVariant) p=props(bus,owner,path,IWD ".Network");gboolean connected=FALSE;
    return p&&g_variant_lookup(p,"Connected","b",&connected)&&connected;
}
static int connect_new(int argc,char **argv){
    /* --connect NETWORK METHOD ADDRESS GATEWAY DNS MAC AUTOCONNECT ALLOW_SSH ALLOW_RDP */
    if(argc!=11||geteuid()!=0||!g_variant_is_object_path(argv[2])||
       !g_str_has_prefix(argv[2],"/net/connman/iwd/")||
       (strcmp(argv[8],"0")&&strcmp(argv[8],"1"))||
       (strcmp(argv[9],"0")&&strcmp(argv[9],"1"))||
       (strcmp(argv[10],"0")&&strcmp(argv[10],"1")))return 2;
    if(service("is-active","pb626-usb-tether.service")||!service("is-active","iwd.service")||!network_randomization())return 1;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);if(!bus)return 1;
    g_autoptr(GVariant) owner_reply=call(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",g_variant_new("(s)",IWD),G_VARIANT_TYPE("(s)"));
    if(!owner_reply)return 1;
    const char *owner;g_variant_get(owner_reply,"(&s)",&owner);
    g_autoptr(GVariant) net=props(bus,owner,argv[2],IWD ".Network");
    const char *name=NULL,*type=NULL,*station=NULL,*known=NULL;
    if(!net||!g_variant_lookup(net,"Name","&s",&name)||!g_variant_lookup(net,"Type","&s",&type)||
       !g_variant_lookup(net,"Device","&o",&station)||
       (g_variant_lookup(net,"KnownNetwork","&o",&known)&&strcmp(known,"/")))return 1;
    if(strcmp(type,"open")&&strcmp(type,"psk"))return 2;
    if(!strcmp(type,"open")&&!strcmp(argv[10],"1"))return 2;
    g_autoptr(GVariant) device=props(bus,owner,station,IWD ".Device");
    const char *iface=NULL;
    if(!device||!g_variant_lookup(device,"Name","&s",&iface)||!interface_name(iface))return 1;
    char actual[18];const char *hardware=argv[7];
    if(!strcmp(hardware,"permanent")){
        if(!permanent_mac(iface,actual))return 1;
        hardware=actual;
    }
    if(strcmp(hardware,"stable")&&strcmp(hardware,"random")&&!literal_mac(hardware))return 2;
    g_autoptr(GKeyFile) key=g_key_file_new();
    if(!edit(key,argv[3],argv[4],argv[5],argv[6],hardware))return 2;
    if(!strcmp(argv[7],"permanent"))g_key_file_set_string(key,"PB626","PermanentMAC",hardware);
    char secret[257]={0};
    if(!fgets(secret,sizeof secret,stdin))return 2;
    size_t n=strcspn(secret,"\r\n");
    bool complete=secret[n]=='\n'&&secret[n+1]==0;secret[n]=0;
    bool valid=complete&&new_security(key,type,secret);
    explicit_bzero(secret,sizeof secret);if(!valid)return 2;
    /* Do not let a newly visible profile auto-associate before our explicit
       request; enable automatic connection only after confirmed success. */
    g_key_file_set_boolean(key,"Settings","AutoConnect",FALSE);
    g_autofree char *base=basename_for(name,type);if(!base)return 2;
    g_autofree char *path=g_build_filename("/var/lib/iwd",base,NULL);
    /* Clear stale grants for a forgotten/recreated profile before association. */
    if(g_file_test(path,G_FILE_TEST_EXISTS)||!remote_pair(base,key,false,false))return 1;
    gsize size=0;g_autofree char *data=g_key_file_to_data(key,&size,NULL);
    bool created=data&&create_profile(path,data,size);
    if(data)explicit_bzero(data,size);
    if(!created)return 1;
    /* iwd watches its state directory. Wait until this exact Network object
       points at the provisioned KnownNetwork before calling Connect. */
    g_autofree char *profile_path=NULL;
    gint64 until=g_get_monotonic_time()+5*G_USEC_PER_SEC;
    while(g_get_monotonic_time()<until){
        g_autoptr(GVariant) p=props(bus,owner,argv[2],IWD ".Network");
        const char *id=NULL;
        if(p&&g_variant_lookup(p,"KnownNetwork","&o",&id)&&strcmp(id,"/")){
            profile_path=g_strdup(id);break;
        }
        if(!p)break;
        g_usleep(200000);
    }
    if(!profile_path){return unlink(path)==0?1:3;}
    GError *err=NULL;
    g_autoptr(GVariant) result=g_dbus_connection_call_sync(bus,owner,argv[2],IWD ".Network","Connect",NULL,G_VARIANT_TYPE("()"),G_DBUS_CALL_FLAGS_NO_AUTO_START,90000,NULL,&err);
    if(!result){
        bool uncertain=err&&(!g_dbus_error_is_remote_error(err)||g_error_matches(err,G_DBUS_ERROR,G_DBUS_ERROR_NO_REPLY)||g_error_matches(err,G_DBUS_ERROR,G_DBUS_ERROR_TIMEOUT));
        g_clear_error(&err);
        if(uncertain||connected_to(bus,owner,argv[2]))return 3;
        return unlink(path)==0?1:3;
    }
    if(!connected_to(bus,owner,argv[2]))return 3;
    if(literal_mac(hardware)){
        char readback[18];
        if(!current_mac(iface,readback)||g_ascii_strcasecmp(readback,hardware)){
            /* No silent fallback to the real/other address. */
            g_autoptr(GVariant) stopped=call(bus,owner,station,IWD ".Station","Disconnect",NULL,G_VARIANT_TYPE("()"));
            if(!stopped)return 3;
            return unlink(path)==0?1:3;
        }
    }
    if(!strcmp(argv[8],"1")){
        g_autoptr(GVariant) set=call(bus,owner,profile_path,"org.freedesktop.DBus.Properties","Set",g_variant_new("(ssv)",KNOWN,"AutoConnect",g_variant_new_boolean(TRUE)),G_VARIANT_TYPE("()"));
        if(!set)return 3;
    }
    /* iwd may normalize the credential during association. Bind grants to
     * the actual saved credential, not to the provisioning buffer. */
    gsize current_size=0;g_autofree char *current=read_profile(path,&current_size);
    g_autoptr(GKeyFile) stored=g_key_file_new();
    if(!current||!g_key_file_load_from_data(stored,current,current_size,G_KEY_FILE_NONE,NULL)||
       !remote_pair(base,stored,!strcmp(argv[9],"1"),!strcmp(argv[10],"1")))return 3;
    return 0;
}
static int update_visible(int argc,char **argv){
    if(argc!=11||geteuid()!=0||!g_variant_is_object_path(argv[2])||
       !g_str_has_prefix(argv[2],"/net/connman/iwd/")||
       (strcmp(argv[8],"0")&&strcmp(argv[8],"1"))||
       (strcmp(argv[9],"0")&&strcmp(argv[9],"1"))||
       (strcmp(argv[10],"0")&&strcmp(argv[10],"1")))return 2;
    if(service("is-active","pb626-usb-tether.service")||!service("is-active","iwd.service")||!network_randomization())return 1;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);if(!bus)return 1;
    g_autoptr(GVariant) owner_reply=call(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",g_variant_new("(s)",IWD),G_VARIANT_TYPE("(s)"));
    if(!owner_reply)return 1;
    const char *owner;g_variant_get(owner_reply,"(&s)",&owner);
    g_autoptr(GVariant) net=props(bus,owner,argv[2],IWD ".Network");
    const char *known=NULL,*station=NULL;
    if(!net||!g_variant_lookup(net,"KnownNetwork","&o",&known)||!strcmp(known,"/")||
       !g_variant_lookup(net,"Device","&o",&station))return 1;
    g_autofree char *path=profile(known);if(!path)return 1;
    char actual[18];const char *hardware=argv[7];
    if(!strcmp(hardware,"permanent")){
        g_autoptr(GVariant) dev=props(bus,owner,station,IWD ".Device");const char *iface=NULL;
        if(!dev||!g_variant_lookup(dev,"Name","&s",&iface)||!permanent_mac(iface,actual))return 1;
        hardware=actual;
    }
    g_autoptr(GKeyFile) validation=g_key_file_new();
    if(!edit(validation,argv[3],argv[4],argv[5],argv[6],hardware))return 2;
    gsize size=0;g_autofree char *old=read_profile(path,&size);
    g_autoptr(GKeyFile) key=g_key_file_new();
    if(!old||!g_key_file_load_from_data(key,old,size,G_KEY_FILE_KEEP_COMMENTS|G_KEY_FILE_KEEP_TRANSLATIONS,NULL))return 1;
    g_autofree char *base=g_path_get_basename(path);
    if(g_str_has_suffix(base,".open")&&!strcmp(argv[10],"1"))return 2;
    g_autofree char *old_permanent=g_key_file_get_string(key,"PB626","PermanentMAC",NULL);
    g_autofree char *before=description(key);
    if(!before||!edit(key,argv[3],argv[4],argv[5],argv[6],hardware))return 2;
    g_autofree char *after=description(key);
    if(!after)return 2;
    bool automatic=!strcmp(argv[8],"1");
    bool allow_ssh=!strcmp(argv[9],"1"),allow_rdp=!strcmp(argv[10],"1"),permanent=!strcmp(argv[7],"permanent");
    bool same_mac_mode=permanent?(old_permanent&&!g_ascii_strcasecmp(old_permanent,hardware)):!old_permanent;
    if(!strcmp(before,after)&&same_mac_mode){
        g_autoptr(GVariant) set=call(bus,owner,known,"org.freedesktop.DBus.Properties","Set",g_variant_new("(ssv)",KNOWN,"AutoConnect",g_variant_new_boolean(automatic)),G_VARIANT_TYPE("()"));
        return set&&remote_pair(base,key,allow_ssh,allow_rdp)?0:1;
    }
    /* The existing editor stops iwd before changing persistent settings.
       Re-read after stopping so no credential update is lost. */
    if(!service("stop","iwd.service"))return 3;
    g_clear_pointer(&old,g_free);old=read_profile(path,&size);
    g_clear_pointer(&key,g_key_file_free);key=g_key_file_new();
    int rc=1;
    if(old&&g_key_file_load_from_data(key,old,size,G_KEY_FILE_KEEP_COMMENTS|G_KEY_FILE_KEEP_TRANSLATIONS,NULL)&&
       edit(key,argv[3],argv[4],argv[5],argv[6],hardware)){
        g_key_file_set_boolean(key,"Settings","AutoConnect",automatic);
        if(permanent)g_key_file_set_string(key,"PB626","PermanentMAC",hardware);
        gsize length=0;g_autofree char *data=g_key_file_to_data(key,&length,NULL);
        if(data&&save(path,data,length)){
            if(remote_pair(base,key,allow_ssh,allow_rdp)&&service("start","iwd.service"))return 0;
            rc=save(path,old,size)?1:3;
        }else rc=save(path,old,size)?1:3;
    }
    if(!service("start","iwd.service"))rc=3;
    return rc;
}
/* Dedicated input-only SSH gate. The kernel expires grants even if the
 * process stalls. No changes to forwarding or the separate tether table. */
static bool nft_batch(const char *rules){
    struct nft_ctx *ctx=nft_ctx_new(NFT_CTX_DEFAULT);
    if(!ctx)return false;
    bool ok=nft_run_cmd_from_buffer(ctx,rules)==0;
    nft_ctx_free(ctx);
    return ok;
}
static const char ssh_guard_rules[]=
    "add table inet pb626_ssh\n"
    "delete table inet pb626_ssh\n"
    "table inet pb626_ssh {\n"
    " set allowed { type ifname; flags timeout; timeout 3s; }\n"
    " set allowed_rdp { type ifname; flags timeout; timeout 3s; }\n"
    " chain input { type filter hook input priority -10; policy accept;\n"
    "  iifname \"lo\" accept\n"
    "  iifname @allowed tcp dport 22 accept\n"
    "  tcp dport 22 drop\n"
    "  iifname @allowed_rdp tcp dport 3389 accept\n"
    "  tcp dport 3389 drop\n"
    " }\n"
    "}\n";
static GVariant *snapshot_props(GVariant *objects,const char *path,const char *iface){
    GVariantIter iter;g_variant_iter_init(&iter,objects);
    const char *id;GVariant *ifaces;
    while(g_variant_iter_next(&iter,"{&o@a{sa{sv}}}",&id,&ifaces)){
        g_autoptr(GVariant) row=ifaces;
        if(!strcmp(id,path))return g_variant_lookup_value(row,iface,G_VARIANT_TYPE("a{sv}"));
    }
    return NULL;
}
/* Share parsed profiles only within one authoritative iwd snapshot.
 * Never renew a lease from a previous lookup. */
static GHashTable *snapshot_profiles;
static char *snapshot_grant(GVariant *objects,const char *network,const char *station,const char *proto,const char *iface,bool any){
    g_autoptr(GVariant) net=snapshot_props(objects,network,IWD ".Network");
    const char *known=NULL,*device=NULL;gboolean connected=FALSE;
    if(!net||!g_variant_lookup(net,"Device","&o",&device)||strcmp(station,device)||
       !g_variant_lookup(net,"Connected","b",&connected)||!connected)return NULL;
    g_autoptr(GVariant) k=g_variant_lookup(net,"KnownNetwork","&o",&known)?snapshot_props(objects,known,KNOWN):NULL;
    const char *name=NULL,*type=NULL;
    GVariant *identity=k?k:net;
    if(!g_variant_lookup(identity,"Name","&s",&name)||!g_variant_lookup(identity,"Type","&s",&type))return NULL;
    g_autofree char *base=basename_for(name,type);if(!base)return NULL;
    g_autofree char *id=remote_id(base);
    if(any)return g_steal_pointer(&id);
    /* Explicit root-owned boot-local exception for this association only. */
    g_autofree char *override=g_strdup_printf("/run/pb626-remote/%s.override",proto);
    g_autofree char *expected=g_strdup_printf("%s %s\n",iface,id),*actual=NULL;
    if(g_file_get_contents(override,&actual,NULL,NULL)&&!strcmp(actual,expected))return g_steal_pointer(&id);
    if(!k)return NULL;
    g_autoptr(GKeyFile) key=NULL;
    if(snapshot_profiles){
        GKeyFile *cached=g_hash_table_lookup(snapshot_profiles,base);
        if(cached)key=g_key_file_ref(cached);
    }
    if(!key){
        g_autofree char *path=g_build_filename("/var/lib/iwd",base,NULL);
        gsize len=0;g_autofree char *data=read_profile(path,&len);
        key=g_key_file_new();
        if(!data||!g_key_file_load_from_data(key,data,len,G_KEY_FILE_NONE,NULL))return NULL;
        if(snapshot_profiles)g_hash_table_insert(snapshot_profiles,g_strdup(base),g_key_file_ref(key));
    }
    return remote_allowed(base,key,proto)?remote_id(base):NULL;
}
static char *remote_elements_mode(GVariant *objects,const char *proto,bool current,bool any){
    GString *rules=g_string_new("");
    if(objects){
        GVariantIter iter;g_variant_iter_init(&iter,objects);
        const char *path;GVariant *ifaces;
        while(g_variant_iter_next(&iter,"{&o@a{sa{sv}}}",&path,&ifaces)){
            g_autoptr(GVariant) row=ifaces;
            g_autoptr(GVariant) station=g_variant_lookup_value(row,IWD ".Station",G_VARIANT_TYPE("a{sv}"));
            g_autoptr(GVariant) dev=g_variant_lookup_value(row,IWD ".Device",G_VARIANT_TYPE("a{sv}"));
            const char *state=NULL,*network=NULL,*iface=NULL;
            if(!station||!dev||!g_variant_lookup(station,"State","&s",&state)||strcmp(state,"connected")||
               !g_variant_lookup(station,"ConnectedNetwork","&o",&network)||
               !g_variant_lookup(dev,"Name","&s",&iface)||!interface_name(iface)||!strcmp(iface,"lo")||
               !if_nametoindex(iface))continue;
            g_autofree char *id=snapshot_grant(objects,network,path,proto,iface,any);if(!id)continue;
            if(current)g_string_append_printf(rules,"%s %s\n",iface,id);
            else g_string_append_printf(rules,"add element inet pb626_ssh %s { \"%s\" }\n",!strcmp(proto,"rdp")?"allowed_rdp":"allowed",iface);
        }
    }
    return g_string_free(rules,FALSE);
}
static char *remote_elements(GVariant *objects,const char *proto,bool current){return remote_elements_mode(objects,proto,current,false);}
static char *ssh_elements(GVariant *objects){return remote_elements(objects,"ssh",false);}
static int remote_current(const char *proto,bool any){
    if(geteuid()!=0||!remote_protocol(proto))return 2;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);if(!bus)return 1;
    g_autoptr(GVariant) reply=g_dbus_connection_call_sync(bus,IWD,"/","org.freedesktop.DBus.ObjectManager","GetManagedObjects",NULL,
        G_VARIANT_TYPE("(a{oa{sa{sv}}})"),G_DBUS_CALL_FLAGS_NO_AUTO_START,1000,NULL,NULL);
    g_autoptr(GVariant) objects=reply?g_variant_get_child_value(reply,0):NULL;
    g_autofree char *rows=remote_elements_mode(objects,proto,true,any);
    if(!*rows)return 1;
    fputs(rows,stdout);return fflush(stdout)==0?0:1;
}
typedef struct {GDBusConnection *bus;GMainLoop *loop;bool had_allow;guint pending;char *association;} SshMonitor;
static gboolean ssh_refresh(gpointer data){
    SshMonitor *m=data;
    g_autoptr(GVariant) reply=g_dbus_connection_call_sync(m->bus,IWD,"/","org.freedesktop.DBus.ObjectManager","GetManagedObjects",NULL,
        G_VARIANT_TYPE("(a{oa{sa{sv}}})"),G_DBUS_CALL_FLAGS_NO_AUTO_START,1000,NULL,NULL);
    g_autoptr(GVariant) objects=reply?g_variant_get_child_value(reply,0):NULL;
    g_autofree char *now=remote_elements_mode(objects,"ssh",true,true);
    for(int i=0;i<2;i++){
        const char *proto=i?"rdp":"ssh";
        g_autofree char *path=g_strdup_printf("/run/pb626-remote/%s.override",proto);
        g_autofree char *saved=NULL;
        if(g_file_get_contents(path,&saved,NULL,NULL)){
            if(strcmp(saved,now))unlink(path);
        }
    }
    snapshot_profiles=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,(GDestroyNotify)g_key_file_unref);
    g_autofree char *elements=ssh_elements(objects);
    g_autofree char *rdp=remote_elements(objects,"rdp",false);
    g_clear_pointer(&snapshot_profiles,g_hash_table_unref);
    if(*elements||*rdp||m->had_allow){
        g_autofree char *rules=g_strconcat("flush set inet pb626_ssh allowed\nflush set inet pb626_ssh allowed_rdp\n",elements,rdp,NULL);
        if(!nft_batch(rules)){
            g_main_loop_quit(m->loop);return G_SOURCE_REMOVE;
        }
        m->had_allow=*elements!=0||*rdp!=0;
    }
    if(m->association && strcmp(m->association,now)){
        const char *args[]={"/usr/bin/systemctl","--no-block","start","pb626-remote-reconcile.service",NULL};
        g_autoptr(GSubprocess) job=g_subprocess_newv(args,G_SUBPROCESS_FLAGS_STDOUT_SILENCE,NULL);
        if(!job)g_warning("Unable to schedule remote reconciliation");
    }
    g_free(m->association);m->association=g_steal_pointer(&now);
    return G_SOURCE_CONTINUE;
}
static gboolean ssh_event_refresh(gpointer data){
    SshMonitor *m=data;m->pending=0;(void)ssh_refresh(data);return G_SOURCE_REMOVE;
}
static void ssh_event(GDBusConnection *bus,const gchar *sender,const gchar *path,const gchar *iface,const gchar *signal,GVariant *params,gpointer data){
    (void)bus;(void)sender;(void)path;(void)signal;
    if(!strcmp(iface,"org.freedesktop.DBus.Properties")){
        const char *changed=NULL;g_variant_get_child(params,0,"&s",&changed);
        if(strcmp(changed,IWD ".Station")&&strcmp(changed,IWD ".Network")&&strcmp(changed,IWD ".Device"))return;
    }
    SshMonitor *m=data;if(!m->pending)m->pending=g_idle_add(ssh_event_refresh,m);
}
static int ssh_monitor(void){
    if(geteuid()!=0)return 2;
    g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);if(!bus)return 1;
    g_autoptr(GMainLoop) loop=g_main_loop_new(NULL,FALSE);
    SshMonitor m={.bus=bus,.loop=loop,.had_allow=true};
    guint props_sub=g_dbus_connection_signal_subscribe(bus,IWD,"org.freedesktop.DBus.Properties","PropertiesChanged",NULL,NULL,G_DBUS_SIGNAL_FLAGS_NONE,ssh_event,&m,NULL);
    guint obj_sub=g_dbus_connection_signal_subscribe(bus,IWD,"org.freedesktop.DBus.ObjectManager",NULL,NULL,NULL,G_DBUS_SIGNAL_FLAGS_NONE,ssh_event,&m,NULL);
    guint owner_sub=g_dbus_connection_signal_subscribe(bus,"org.freedesktop.DBus","org.freedesktop.DBus","NameOwnerChanged","/org/freedesktop/DBus",IWD,G_DBUS_SIGNAL_FLAGS_NONE,ssh_event,&m,NULL);
    guint timer=g_timeout_add(1000,ssh_refresh,&m);
    if(ssh_refresh(&m))g_main_loop_run(loop);
    if(m.pending)g_source_remove(m.pending);
    g_free(m.association);
    (void)timer; /* Process exits immediately; guard remains installed. */
    g_dbus_connection_signal_unsubscribe(bus,props_sub);
    g_dbus_connection_signal_unsubscribe(bus,obj_sub);
    g_dbus_connection_signal_unsubscribe(bus,owner_sub);
    return 1;
}
static int self_test(void){
    g_autofree char *name=basename_for("a/b","psk");assert(!strcmp(name,"=612f62.psk"));
    assert(!basename_for("abc","../../bad"));assert(!mac("01:00:00:00:00:00"));
    g_autoptr(GKeyFile) k=g_key_file_new();
    assert(g_key_file_load_from_data(k,"[Security]\nPassphrase=keep-me\n[IPv6]\nDNS=::1\n",-1,G_KEY_FILE_KEEP_COMMENTS,NULL));
    assert(!edit(k,"manual","1.2.3.4/99","1.2.3.1","","default"));
    assert(edit(k,"manual","192.0.2.2/24","192.0.2.1","192.0.2.53,192.0.2.54","random"));
    g_autofree char *mask=g_key_file_get_string(k,"IPv4","Netmask",NULL);
    assert(!strcmp(mask,"255.255.255.0"));
    g_autofree char *desc=description(k);assert(desc&&!strcmp(desc,"manual\n192.0.2.2/24\n192.0.2.1\n192.0.2.53,192.0.2.54\nrandom\n"));assert(!strstr(desc,"keep-me"));
    assert(edit(k,"auto","","","","stable"));
    assert(!g_key_file_has_key(k,"IPv4","Address",NULL));
    g_autofree char *secret=g_key_file_get_string(k,"Security","Passphrase",NULL),*v6=g_key_file_get_string(k,"IPv6","DNS",NULL);
    assert(!strcmp(secret,"keep-me")&&!strcmp(v6,"::1"));
    g_autoptr(GKeyFile) fresh=g_key_file_new();
    assert(!new_security(fresh,"psk","short"));
    assert(new_security(fresh,"psk","a valid password"));
    assert(!new_security(fresh,"psk","injected\nvalue"));
    assert(!new_security(fresh,"open","password")&&new_security(fresh,"open",""));
    assert(literal_mac("02:aa:bb:cc:dd:01")&&!literal_mac("stable"));
    assert(interface_name("wlan0")&&!interface_name("../wlan0"));
    assert(!ssh_allowed(fresh));ssh_permission(fresh,true);assert(ssh_allowed(fresh));
    assert(edit(fresh,"auto","","","","random")&&ssh_allowed(fresh));
    ssh_permission(fresh,false);assert(!ssh_allowed(fresh));
    /* Exercise the actual grant reader/writer against a disposable store.
     * Never touch the real Wi-Fi profiles or the host's grant directory. */
    g_autofree char *tmp=g_dir_make_tmp("pb626-remote-grants-XXXXXX",NULL);assert(tmp);
    grant_directory=tmp;
    ssh_permission(k,true);
    assert(remote_allowed("Test.psk",k,"ssh")&&!remote_allowed("Test.psk",k,"rdp"));
    assert(remote_pair("Test.psk",k,false,true));
    assert(!remote_allowed("Test.psk",k,"ssh")&&remote_allowed("Test.psk",k,"rdp"));
    assert(remote_permission("Test.psk",k,"ssh",true));
    assert(remote_allowed("Test.psk",k,"ssh")&&remote_allowed("Test.psk",k,"rdp"));
    assert(remote_permission("Test.psk",k,"rdp",false));
    assert(remote_allowed("Test.psk",k,"ssh")&&!remote_allowed("Test.psk",k,"rdp"));
    assert(!remote_pair("Open.open",k,true,true)&&!remote_allowed("Open.open",k,"rdp"));
    assert(remote_pair("Open.open",k,true,false)&&remote_allowed("Open.open",k,"ssh"));
    ssh_permission(k,false);
    g_key_file_set_string(k,"Security","Passphrase","different-password");
    assert(!remote_allowed("Test.psk",k,"ssh")&&!remote_allowed("Test.psk",k,"rdp"));
    g_autoptr(GDir) grants=g_dir_open(tmp,0,NULL);assert(grants);
    const char *entry;while((entry=g_dir_read_name(grants))){
        g_autofree char *file=g_build_filename(tmp,entry,NULL);assert(unlink(file)==0);
    }
    g_clear_pointer(&grants,g_dir_close);assert(rmdir(tmp)==0);
    grant_directory="/var/lib/pb626/remote-wifi";
    g_autofree char *empty=ssh_elements(NULL);assert(!*empty);
    assert(strstr(ssh_guard_rules,"timeout 3s")&&strstr(ssh_guard_rules,"tcp dport 22 drop"));
    puts("iwd profile validation, provisioning, preservation and SSH policy: OK");return 0;
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return self_test();
    if(argc>=2&&!strcmp(argv[1],"--connect"))return connect_new(argc,argv);
    if(argc>=2&&!strcmp(argv[1],"--update-visible"))return update_visible(argc,argv);
    if(argc==2&&!strcmp(argv[1],"--ssh-guard"))return geteuid()==0&&nft_batch(ssh_guard_rules)?0:1;
    if(argc==2&&!strcmp(argv[1],"--ssh-monitor"))return ssh_monitor();
    if(argc==3&&!strcmp(argv[1],"--remote-list"))return remote_networks(argv[2],NULL,NULL);
    if(argc==5&&!strcmp(argv[1],"--remote-set"))return remote_networks(argv[2],argv[3],argv[4]);
    if(argc==3&&!strcmp(argv[1],"--remote-current"))return remote_current(argv[2],false);
    if(argc==3&&!strcmp(argv[1],"--remote-current-any"))return remote_current(argv[2],true);
    if(argc==5&&!strcmp(argv[1],"--known-remote")&&geteuid()==0){
        if((strcmp(argv[3],"0")&&strcmp(argv[3],"1"))||(strcmp(argv[4],"0")&&strcmp(argv[4],"1")))return 2;
        g_autofree char *path=profile(argv[2]);if(!path)return 1;
        g_autofree char *base=g_path_get_basename(path);
        gsize size=0;g_autofree char *data=read_profile(path,&size);
        g_autoptr(GKeyFile) key=g_key_file_new();
        if(!data||!g_key_file_load_from_data(key,data,size,G_KEY_FILE_NONE,NULL))return 1;
        return remote_pair(base,key,!strcmp(argv[3],"1"),!strcmp(argv[4],"1"))?0:1;
    }
    if(argc==3&&(!strcmp(argv[1],"--read")||!strcmp(argv[1],"--read-network"))&&geteuid()==0){
        g_autofree char *path=profile(argv[2]);if(!path)return 1;
        gsize size=0;g_autofree char *data=read_profile(path,&size);
        g_autoptr(GKeyFile) key=g_key_file_new();
        if(!data||!g_key_file_load_from_data(key,data,size,G_KEY_FILE_KEEP_COMMENTS,NULL))return 1;
        g_autofree char *desc=description(key);if(!desc)return 1;
        if(!strcmp(argv[1],"--read-network")){
            /* The original five-line profile API remains unchanged. */
            g_auto(GStrv) fields=g_strsplit(desc,"\n",-1);
            g_autofree char *permanent=g_key_file_get_string(key,"PB626","PermanentMAC",NULL);
            const char *hardware=permanent&&literal_mac(fields[4])&&!g_ascii_strcasecmp(permanent,fields[4])?"permanent":fields[4];
            g_autofree char *base=g_path_get_basename(path);
            printf("%s\n%s\n%s\n%s\n%s\n%d\n%d\n%d\n",fields[0],fields[1],fields[2],fields[3],hardware,remote_allowed(base,key,"ssh"),remote_allowed(base,key,"rdp"),!g_str_has_suffix(base,".open"));
        }else fputs(desc,stdout);
        return fflush(stdout)==0?0:1;
    }
    if(argc!=7||geteuid()!=0)return 2;
    g_autoptr(GKeyFile) validation=g_key_file_new();
    if(!edit(validation,argv[2],argv[3],argv[4],argv[5],argv[6]))return 2;
    g_autofree char *path=profile(argv[1]);if(!path)return 1;
    /* Do not interrupt a tethering session or let iwd race the file rewrite. */
    if(service("is-active","pb626-usb-tether.service")||!service("is-active","iwd.service"))return 1;
    if(!service("stop","iwd.service"))return 3;
    gsize size=0;g_autofree char *old=read_profile(path,&size);
    g_autoptr(GKeyFile) key=g_key_file_new();
    int rc=1;
    if(old&&g_key_file_load_from_data(key,old,size,G_KEY_FILE_KEEP_COMMENTS|G_KEY_FILE_KEEP_TRANSLATIONS,NULL)&&
       edit(key,argv[2],argv[3],argv[4],argv[5],argv[6])){
        gsize length;g_autofree char *next=g_key_file_to_data(key,&length,NULL);
        if(next&&save(path,next,length)){
            if(service("start","iwd.service"))return 0;
            rc=save(path,old,size)?1:3;
        }else rc=save(path,old,size)?1:3;
    }
    if(!service("start","iwd.service"))rc=3;
    return rc;
}
