/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A deliberately narrow package transaction: exactly one visible application
 * package may be removed, with normal dpkg dependency checks. Never force,
 * autoremove or allow a caller to supply command-line options. */
#define _GNU_SOURCE
#include <glib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <grp.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>

#define QUERY "/usr/bin/dpkg-query"
#define DPKG "/usr/bin/dpkg"
#define FORMAT "--showformat=${binary:Package}\\t${Version}\\t${Installed-Size}\\t${db:Status-Status}\\t${Essential}\\t${Protected}\\t${Priority}\\n"

static bool safe_name(const char *s){
    if(!s||!*s||strlen(s)>100||!g_ascii_isalnum(*s))return false;
    const char *colon=strchr(s,':');
    if(colon&&(!colon[1]||strchr(colon+1,':')))return false;
    for(const char *p=s;*p;p++){
        if(p==colon)continue;
        if(g_ascii_islower(*p)||g_ascii_isdigit(*p)||*p=='-')continue;
        if((!colon||p<colon)&&(*p=='+'||*p=='.'))continue;
        return false;
    }
    return true;
}
static bool safe_version(const char *s){
    return s&&*s&&strlen(s)<100&&g_ascii_isdigit(*s)&&
        strspn(s,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.+~:-")==strlen(s);
}
static bool size_valid(const char *s){
    return s&&*s&&strlen(s)<12&&strspn(s,"0123456789")==strlen(s);
}
static bool protected_name(const char *name){
    size_t len=strcspn(name,":");
    if((len==10&&!strncmp(name,"lxterminal",len))||(len==8&&!strncmp(name,"x11-apps",len)))return true;
    static const char *const prefixes[]={"pb626","kaarne","linux-","libc","systemd","udev","apt","dpkg","doas","opendoas","sudo","openssh","iwd","dbus","xserver","python3","libpython","init","base-","mount","util-linux",NULL};
    for(int i=0;prefixes[i];i++)if(g_str_has_prefix(name,prefixes[i]))return true;
    return false;
}
static bool removable(char **r){
    return g_strv_length(r)==7&&safe_name(r[0])&&safe_version(r[1])&&size_valid(r[2])&&
        !strcmp(r[3],"installed")&&strcmp(r[4],"yes")&&strcmp(r[5],"yes")&&
        strcmp(r[6],"required")&&strcmp(r[6],"important")&&!protected_name(r[0]);
}
static char *query(const char *const *args){
    gchar *out=NULL;int status=0;GError *err=NULL;
    bool ok=g_spawn_sync(NULL,(gchar **)args,NULL,G_SPAWN_STDERR_TO_DEV_NULL,NULL,NULL,&out,NULL,&status,&err)&&g_spawn_check_wait_status(status,&err);
    g_clear_error(&err);
    if(!ok){g_free(out);return NULL;}
    return out;
}
static bool desktop_path(const char *s){
    if(!g_str_has_prefix(s,"/usr/share/applications/")||!g_str_has_suffix(s,".desktop"))return false;
    const char *name=s+strlen("/usr/share/applications/");
    return *name&&strchr(name,'/')==NULL&&strstr(name,"..")==NULL;
}
static char *desktop_name(const char *path){
    if(!desktop_path(path))return NULL;
    GKeyFile *k=g_key_file_new();char *name=NULL;
    if(g_key_file_load_from_file(k,path,G_KEY_FILE_NONE,NULL)){
        g_autofree char *type=g_key_file_get_string(k,"Desktop Entry","Type",NULL);
        if(type&&!strcmp(type,"Application")&&!g_key_file_get_boolean(k,"Desktop Entry","Hidden",NULL)&&
           !g_key_file_get_boolean(k,"Desktop Entry","NoDisplay",NULL))
            name=g_key_file_get_locale_string(k,"Desktop Entry","Name",NULL,NULL);
    }
    g_key_file_unref(k);return name;
}
static bool owns_desktop(const char *pkg){
    g_autofree char *out=query((const char *const[]){QUERY,"--listfiles","--",pkg,NULL});
    if(!out)return false;
    g_auto(GStrv) rows=g_strsplit(out,"\n",-1);
    for(int i=0;rows[i];i++)if(desktop_path(rows[i])){
        g_autofree char *name=desktop_name(rows[i]);if(name&&*name)return true;
    }
    return false;
}
static bool group_allowed(void){
    if(geteuid()==0)return true;
    struct group *g=getgrnam("pb626-package-admin");if(!g)return false;
    gid_t wanted=g->gr_gid;if(getegid()==wanted)return true;
    int n=getgroups(0,NULL);if(n<=0)return false;
    g_autofree gid_t *ids=g_new(gid_t,n);
    n=getgroups(n,ids);for(int i=0;i<n;i++)if(ids[i]==wanted)return true;
    return false;
}
static char *display_label(const char *name,const char *pkg,const char *version,const char *size){
    char *s=g_utf8_make_valid(name,-1);
    for(char *p=s;*p;p++)if((unsigned char)*p<32||*p==127)*p=' ';
    /* Exact package/version/size must remain visible even for long names. */
    if(strlen(s)>40){char *p=s+40;while(p>s&&((unsigned char)*p&0xc0)==0x80)p--;*p=0;}
    char *label=g_strdup_printf("%s [%s %s; %s KiB]",s,pkg,version,size);
    g_free(s);return label;
}
static bool inventory(void){
    g_autofree char *owners=query((const char *const[]){QUERY,"--search","/usr/share/applications/*.desktop",NULL});
    g_autofree char *installed=query((const char *const[]){QUERY,"--show",FORMAT,NULL});
    if(!installed)return false;
    GHashTable *names=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
    if(owners){
        g_auto(GStrv) rows=g_strsplit(owners,"\n",-1);
        for(int i=0;rows[i];i++){
            char *sep=strstr(rows[i],": ");if(!sep)continue;*sep=0;
            if(!safe_name(rows[i])||g_hash_table_contains(names,rows[i]))continue;
            char *name=desktop_name(sep+2);
            if(name&&*name)g_hash_table_insert(names,g_strdup(rows[i]),name);else g_free(name);
        }
    }
    bool authorized=group_allowed();
    bool ru=g_str_has_prefix(g_getenv("LANGUAGE")?g_getenv("LANGUAGE"):"","ru");
    printf("option\tpackage\tnone\t%s\n",g_str_has_prefix(g_getenv("LANGUAGE")?g_getenv("LANGUAGE"):"","ru")?"Выбрать приложение":"Select an application");
    g_auto(GStrv) rows=g_strsplit(installed,"\n",-1);int count=0;
    unsigned long long total=0;
    for(int i=0;rows[i];i++){
        g_auto(GStrv) r=g_strsplit(rows[i],"\t",-1);
        if(g_strv_length(r)!=7||strcmp(r[3],"installed")||!safe_name(r[0])||!safe_version(r[1])||!size_valid(r[2]))continue;
        const char *name=g_hash_table_lookup(names,r[0]);if(!name)continue;
        total+=g_ascii_strtoull(r[2],NULL,10);
        if(count>=1000)continue;
        g_autofree char *token=g_strdup_printf("%s|%s|%s",r[0],r[1],r[2]);
        g_autofree char *label=display_label(name,r[0],r[1],r[2]);
        bool allowed=authorized&&removable(r);
        if(!allowed){
            const char *reason=!authorized?(ru?"Нет прав администратора":"Administrator permission required"):(ru?"Системный пакет":"System package");
            char *marked=g_strdup_printf("%s — %s",reason,label);g_free(label);label=marked;
        }
        if(strlen(token)>=256||strlen(label)>=256)continue;
        printf("option\tpackage\t%s\t%s\n",token,label);count++;
        if(!allowed)printf("disabled\tpackage\t%s\n",token);
    }
    printf("value\tpackage\tnone\nvalue\ttotal\t%llu KiB\nvalue\tpermission\t%s\n",total,authorized?(ru?"Разрешено":"Authorized"):(ru?"Требуются права администратора":"Administrator permission required"));
    g_hash_table_unref(names);return true;
}
static bool parse_token(const char *token,char ***parts){
    if(!token||strlen(token)>=256)return false;
    char **r=g_strsplit(token,"|",-1);
    if(g_strv_length(r)!=3||!safe_name(r[0])||!safe_version(r[1])||!size_valid(r[2])||protected_name(r[0])){g_strfreev(r);return false;}
    *parts=r;return true;
}
static bool remove_package(const char *token){
    if(geteuid()!=0)return false;
    g_auto(GStrv) expected=NULL;
    if(!parse_token(token,&expected))return false;
    /* doas permits only this binary. Do not let caller-controlled DPKG_*
     * variables select a different database or override frontend locking. */
    if(clearenv())return false;
    if(setenv("PATH","/usr/sbin:/usr/bin:/sbin:/bin",1)||setenv("LC_ALL","C",1)||setenv("HOME","/root",1))return false;
    int fd=open("/var/lib/dpkg/lock-frontend",O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0640);
    if(fd<0)return false;
    struct stat st;struct flock lock={.l_type=F_WRLCK,.l_whence=SEEK_SET,.l_start=0,.l_len=0};
    bool ok=false;
    g_autofree char *out=NULL;
    g_auto(GStrv) r=NULL;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=0||fcntl(fd,F_SETLK,&lock)<0)goto done;
    out=query((const char *const[]){QUERY,"--show",FORMAT,"--",expected[0],NULL});
    if(!out)goto done;
    char *nl=strchr(out,'\n');if(!nl||nl[1])goto done;*nl=0;
    r=g_strsplit(out,"\t",-1);
    if(!removable(r)||strcmp(r[0],expected[0])||strcmp(r[1],expected[1])||strcmp(r[2],expected[2])||!owns_desktop(r[0]))goto done;
    if(setenv("DPKG_FRONTEND_LOCKED","1",1)||setenv("DEBIAN_FRONTEND","noninteractive",1))goto done;
    /* The frontend lock stays held by this parent while dpkg takes its own
     * database lock. Dependencies, Essential and Protected remain enforced.
     * No other package is automatically removed, even if it becomes orphaned. */
    int status=0;GError *err=NULL;
    const char *const args[]={DPKG,"--no-force-depends","--no-force-depends-version","--no-force-remove-essential","--no-force-remove-protected","--remove","--",expected[0],NULL};
    ok=g_spawn_sync(NULL,(gchar **)args,NULL,G_SPAWN_STDOUT_TO_DEV_NULL,NULL,NULL,NULL,NULL,&status,&err)&&g_spawn_check_wait_status(status,&err);
    g_clear_error(&err);
done:
    close(fd);return ok;
}
static int self_test(void){
    char **p=NULL;
    assert(parse_token("reader-app:armhf|1:2.3-1|2048",&p));g_strfreev(p);p=NULL;
    assert(!parse_token("systemd|1|100",&p));
    assert(!parse_token("pb626-runtime|1|100",&p));
    assert(!parse_token("--force-all|1|100",&p));
    assert(!parse_token("app|1\n2|100",&p));
    assert(!parse_token("app|1|100|extra",&p));
    char *good[]={"reader-app","1","100","installed","","","optional",NULL};
    char *essential[]={"reader-app","1","100","installed","yes","","optional",NULL};
    char *protected[]={"reader-app","1","100","installed","","yes","optional",NULL};
    char *important[]={"reader-app","1","100","installed","","","important",NULL};
    assert(removable(good)&&!removable(essential)&&!removable(protected)&&!removable(important));
    puts("Package transaction policy: OK");return 0;
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return self_test();
    if(argc==2&&!strcmp(argv[1],"inventory"))return inventory()?0:1;
    if(argc==3&&!strcmp(argv[1],"remove"))return remove_package(argv[2])?0:1;
    return 2;
}
