/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Root-only editor for an existing iwd profile. No key material is returned. */
#define _GNU_SOURCE
#include <gio/gio.h>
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
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid||st.st_nlink!=1||st.st_size<0||st.st_size>65536){close(fd);return NULL;}
    GString *s=g_string_new("");char buf[4096];ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0&&s->len+(size_t)n<=65536)g_string_append_len(s,buf,n);
    close(fd);if(n!=0||memchr(s->str,0,s->len)){g_string_free(s,TRUE);return NULL;}
    *len=s->len;return g_string_free(s,FALSE);
}
static bool save(const char *path,const char *data,gsize len){
    return g_file_set_contents_full(path,data,(gssize)len,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL);
}
/* Only these five validated, non-secret properties are exposed to the UI. */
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
    puts("iwd profile validation and preservation: OK");return 0;
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return self_test();
    if(argc==3&&!strcmp(argv[1],"--read")&&geteuid()==0){
        g_autofree char *path=profile(argv[2]);if(!path)return 1;
        gsize size=0;g_autofree char *data=read_profile(path,&size);
        g_autoptr(GKeyFile) key=g_key_file_new();
        if(!data||!g_key_file_load_from_data(key,data,size,G_KEY_FILE_KEEP_COMMENTS,NULL))return 1;
        g_autofree char *desc=description(key);if(!desc)return 1;
        fputs(desc,stdout);return fflush(stdout)==0?0:1;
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
