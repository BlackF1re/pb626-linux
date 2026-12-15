/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <fontconfig/fontconfig.h>
#include <X11/Xlib.h>
#include <sys/utsname.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <glob.h>
#include <time.h>
#include "buttons.h"
#include "settings-provider.h"
#include "settings-network.h"
#include "pb626-battery-sample.h"

bool plain(const char *s){
    if(!s||strlen(s)>=256||!g_utf8_validate(s,-1,NULL))return false;
    for(;*s;s++)if((unsigned char)*s<32||(unsigned char)*s==127)return false;
    return true;
}
static char *clean(const char *s){
    char *v=g_utf8_make_valid(s?s:"",-1);
    for(char *p=v;*p;p++)if((unsigned char)*p<32||*p==127)*p=' ';
    if(strlen(v)>250){char *p=v+250;while(p>v&&(*p&0xc0)==0x80)p--;*p=0;}
    return v;
}
void value(const char *id,const char *v){g_autofree char *s=clean(v);printf("value\t%s\t%s\n",id,s);}
static void number(const char *id,int n){printf("value\t%s\t%d\n",id,n);}
void option(const char *field,const char *id,const char *label){
    if(!plain(id)||!*id)return;
    g_autofree char *s=clean(label);printf("option\t%s\t%s\t%s\n",field,id,*s?s:id);
}
static bool uncertain;
char *runv(const char *const *args,const char *input){
    GError *err=NULL;
    GSubprocessFlags flags=G_SUBPROCESS_FLAGS_STDOUT_PIPE|G_SUBPROCESS_FLAGS_STDERR_SILENCE;
    if(input)flags|=G_SUBPROCESS_FLAGS_STDIN_PIPE;
    GSubprocess *p=g_subprocess_newv(args,flags,&err);
    if(!p){g_clear_error(&err);return NULL;}
    char *out=NULL;bool done=g_subprocess_communicate_utf8(p,input,NULL,&out,NULL,&err);
    bool ok=done&&g_subprocess_get_successful(p);
    const char *adapter=getenv("KAARNE_PLATFORM");
    if(adapter&&!strcmp(args[0],adapter)&&(!done||!g_subprocess_get_if_exited(p)||g_subprocess_get_exit_status(p)==3))uncertain=true;
    g_clear_error(&err);g_object_unref(p);
    if(!ok){g_free(out);return NULL;}
    return out;
}
bool execv_ok(const char *const *args,const char *input){g_autofree char *out=runv(args,input);return out!=NULL;}
#define RUN(...) runv((const char *const[]){__VA_ARGS__,NULL},NULL)
#define DO(...) execv_ok((const char *const[]){__VA_ARGS__,NULL},NULL)
static char *file(const char *path){
    char *data=NULL;gsize len=0;
    if(!g_file_get_contents(path,&data,&len,NULL)||len>1048576){g_free(data);return g_strdup("");}
    return g_strstrip(data);
}
static char *cfg(const char *name){return g_build_filename(g_get_user_config_dir(),"kaarne",name,NULL);}
static char *pref(const char *name){g_autofree char *p=cfg(name);return file(p);}
static bool save(const char *name,const char *data){
    g_autofree char *dir=cfg("");if(g_mkdir_with_parents(dir,0700)<0)return false;
    g_autofree char *p=cfg(name);
    return g_file_set_contents_full(p,data,-1,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL);
}
static bool clear_pref(const char *name){g_autofree char *p=cfg(name);return unlink(p)==0||errno==ENOENT;}
bool exact(int n,char **v,const char *const *fields){
    int count=0;while(fields[count])count++;
    if(n!=2*count)return false;
    for(int i=0;i<count;i++)if(strcmp(v[2*i],fields[i])||!plain(v[2*i+1]))return false;
    return true;
}
#define EXACT(...) exact(n,v,(const char *const[]){__VA_ARGS__,NULL})
static bool integer(const char *s,int lo,int hi,int *out){
    if(!s||!*s||strspn(s,"0123456789")!=strlen(s))return false;
    errno=0;char *end;long z=strtol(s,&end,10);
    if(errno||*end||z<lo||z>hi)return false;
    *out=(int)z;return true;
}
static bool listed(const char *list,const char *word){
    if(!list||!word||!*word)return false;
    const char *separators=" \t\r\n";size_t len=strlen(word);
    for(const char *p=list;*p;){
        p+=strspn(p,separators);
        size_t n=strcspn(p,separators);
        if(n==len&&!memcmp(p,word,n))return true;
        p+=n;
    }
    return false;
}
const char *platform(void){const char *p=getenv("KAARNE_PLATFORM");return p&&p[0]=='/'?p:NULL;}
bool platform_has(const char *op){return platform()&&listed(getenv("KAARNE_PLATFORM_OPERATIONS"),op);}
static bool system_set(const char *op,const char *val){
    if(platform_has(op))return DO(platform(),op,val);
    if(!strcmp(op,"hostname"))return DO("hostnamectl","hostname",val);
    if(!strcmp(op,"timezone"))return DO("timedatectl","set-timezone",val);
    if(!strcmp(op,"ntp"))return DO("timedatectl","set-ntp",val);
    return false;
}
static char *property(const char *data,const char *key,char separator){
    if(!data)return g_strdup("");
    size_t len=strlen(key);
    for(const char *line=data;*line;){
        const char *end=line+strcspn(line,"\n");
        const char *p=memchr(line,separator,(size_t)(end-line));
        if(p){
            const char *start=line,*last=p;
            while(start<last&&g_ascii_isspace(*start))start++;
            while(last>start&&g_ascii_isspace(last[-1]))last--;
            if((size_t)(last-start)==len&&!memcmp(start,key,len)){
                start=p+1;last=end;
                while(start<last&&g_ascii_isspace(*start))start++;
                while(last>start&&g_ascii_isspace(last[-1]))last--;
                return g_strndup(start,(size_t)(last-start));
            }
        }
        line=*end?end+1:end;
    }
    return g_strdup("");
}
static bool xkb_names(const char *layouts,const char *variants){
    if(!*layouts||strspn(layouts,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-,")!=strlen(layouts)||
       strspn(variants,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-,")!=strlen(variants))return false;
    g_auto(GStrv) l=g_strsplit(layouts,",",-1);
    g_auto(GStrv) v=g_strsplit(variants,",",-1);
    unsigned n=g_strv_length(l),m=g_strv_length(v);
    if(n<1||n>4||m>n)return false;
    for(unsigned i=0;i<n;i++){if(!*l[i])return false;for(unsigned j=0;j<i;j++)if(!strcmp(l[i],l[j])&&!strcmp(i<m?v[i]:"",j<m?v[j]:""))return false;}
    return true;
}
static bool apply_xkb(const char *layouts,const char *variants){
    return xkb_names(layouts,variants)&&DO("setxkbmap","-layout",layouts,"-variant",variants);
}
static bool restore_xkb(void){
    g_autofree char *saved=pref("xkb-layouts.conf");
    if(*saved){
        char *v=strchr(saved,'\n');if(!v)return apply_xkb(saved,"");
        *v++=0;return apply_xkb(saved,v);
    }
    return true;
}
static void layout_options(void){
    g_autofree char *data=file("/usr/share/X11/xkb/rules/evdev.lst");
    g_auto(GStrv) lines=g_strsplit(data,"\n",-1);
    bool section=false;unsigned count=0;
    for(unsigned i=0;lines[i]&&count<KS_OPTIONS;i++){
        char *p=g_strstrip(lines[i]);
        if(*p=='!'){section=!strcmp(g_strstrip(p+1),"layout");continue;}
        if(!section||!*p)continue;
        char *end=p+strcspn(p," \t");if(!*end)continue;
        *end++=0;end=g_strstrip(end);
        if(strspn(p,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(p))continue;
        option("layouts",p,end);count++;
    }
}
static void gesture_options(void){
    GList *apps=g_app_info_get_all();GHashTable *seen=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    unsigned count=0;
    for(GList *p=apps;p&&count<KS_OPTIONS;p=p->next){
        if(!G_IS_DESKTOP_APP_INFO(p->data)||!g_app_info_should_show(p->data))continue;
        const char *id=g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(p->data));
        if(!id||!*id||!plain(id)||strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=strlen(id))continue;
        if(!g_hash_table_add(seen,g_ascii_strdown(id,-1)))continue;
        option("exceptions",id,g_app_info_get_display_name(p->data));count++;
    }
    g_hash_table_unref(seen);g_list_free_full(apps,g_object_unref);
}
static bool keyboard_read(void){
    int a[]={450,320,32,1,6,100};g_autofree char *p=pref("keyboard.conf");
    (void)sscanf(p,"%d %d %d %d %d %d",&a[0],&a[1],&a[2],&a[3],&a[4],&a[5]);
    int lo[]={200,150,22,0,2,50},hi[]={1200,700,42,1,14,500};
    const char *names[]={"hold","double","height","numbers","gap","repeat"};
    for(int i=0;i<6;i++)number(names[i],CLAMP(a[i],lo[i],hi[i]));
    g_autofree char *out=RUN("setxkbmap","-query");if(!out)return false;
    g_autofree char *l=property(out,"layout",':'),*v=property(out,"variant",':');
    layout_options();value("layouts",*l?l:"us");value("variants",v);return true;
}
static bool keyboard_write(int n,char **v){
    if(!EXACT("hold","double","height","numbers","gap","repeat","layouts","variants"))return false;
    int a[6],lo[]={200,150,22,0,2,50},hi[]={1200,700,42,1,14,500};
    for(int i=0;i<6;i++)if(!integer(v[2*i+1],lo[i],hi[i],&a[i]))return false;
    /* Snapshot the live map and both preferences before the first mutation. */
    g_autofree char *query=RUN("setxkbmap","-query");
    if(!query)return false;
    g_autofree char *old_layout=property(query,"layout",':'),*old_variant=property(query,"variant",':');
    if(!xkb_names(old_layout,old_variant))return false;
    const char *names[]={"xkb-layouts.conf","keyboard.conf"};
    char *saved[2]={NULL,NULL};
    bool snapshot=true;
    for(int i=0;i<2;i++){
        g_autofree char *path=cfg(names[i]);GError *err=NULL;
        if(!g_file_get_contents(path,&saved[i],NULL,&err)){
            if(!g_error_matches(err,G_FILE_ERROR,G_FILE_ERROR_NOENT))snapshot=false;
            g_clear_error(&err);
        }
    }
    bool ok=false;
    if(snapshot&&xkb_names(v[13],v[15])){
        g_autofree char *layout=g_strdup_printf("%s\n%s\n",v[13],v[15]);
        g_autofree char *keys=g_strdup_printf("%d %d %d %d %d %d\n",a[0],a[1],a[2],a[3],a[4],a[5]);
        ok=apply_xkb(v[13],v[15])&&save(names[0],layout)&&save(names[1],keys)&&DO("kaarne-keyboard","--reload");
        if(!ok){
            bool restored=apply_xkb(old_layout,old_variant);
            for(int i=0;i<2;i++)if(!(saved[i]?save(names[i],saved[i]):clear_pref(names[i])))restored=false;
            if(!DO("kaarne-keyboard","--reload"))restored=false;
            if(!restored){uncertain=true;fprintf(stderr,"kaarne: keyboard rollback incomplete; re-read actual state\n");}
        }
    }
    g_free(saved[0]);g_free(saved[1]);return ok;
}
static bool clock_read(void){
    g_autofree char *out=RUN("timedatectl","show","-p","Timezone","-p","NTP","-p","NTPSynchronized");
    g_autofree char *zones=RUN("timedatectl","list-timezones");
    if(!out||!zones)return false;
    g_autofree char *zone=property(out,"Timezone",'='),*ntp=property(out,"NTP",'='),*sync=property(out,"NTPSynchronized",'=');
    g_auto(GStrv) lines=g_strsplit(zones,"\n",-1);bool found=false;
    for(int i=0;lines[i]&&i<1000;i++)if(*lines[i]){option("zone",lines[i],lines[i]);if(!strcmp(lines[i],zone))found=true;}
    if(!found&&*zone)option("zone",zone,zone);
    value("zone",zone);number("ntp",!strcmp(ntp,"yes"));
    const char *lang=g_getenv("LANGUAGE");if(!lang||!*lang)lang=g_getenv("LANG");bool ru=lang&&!strncmp(lang,"ru",2);
    value("sync",!strcmp(sync,"yes")?(ru?"Синхронизировано":"Synchronized"):!strcmp(ntp,"yes")?(ru?"Ожидание ответа NTP":"Waiting for NTP response"):(ru?"Синхронизация отключена":"Synchronization disabled"));return *zone!=0;
}
static bool clock_write(int n,char **v){
    if(!EXACT("zone","ntp")||(strcmp(v[3],"0")&&strcmp(v[3],"1")))return false;
    g_autofree char *zones=RUN("timedatectl","list-timezones"),*out=RUN("timedatectl","show","-p","Timezone","-p","NTP");
    if(!zones||!out||!listed(zones,v[1]))return false;
    g_autofree char *zone=property(out,"Timezone",'='),*ntp=property(out,"NTP",'=');
    bool zone_changed=strcmp(zone,v[1])!=0,ntp_changed=(!strcmp(ntp,"yes")!=!strcmp(v[3],"1"));
    bool ok=(!zone_changed||system_set("timezone",v[1]))&&(!ntp_changed||system_set("ntp",!strcmp(v[3],"1")?"true":"false"));
    g_autofree char *after=RUN("timedatectl","show","-p","Timezone","-p","NTP");
    g_autofree char *actual_zone=property(after,"Timezone",'='),*actual_ntp=property(after,"NTP",'=');
    if(ok&&after&&!strcmp(actual_zone,v[1])&&(!strcmp(actual_ntp,"yes")==!strcmp(v[3],"1")))return true;
    if(zone_changed&&!system_set("timezone",zone))uncertain=true;
    if(ntp_changed&&!system_set("ntp",!strcmp(ntp,"yes")?"true":"false"))uncertain=true;
    g_autofree char *check=RUN("timedatectl","show","-p","Timezone","-p","NTP");
    g_autofree char *check_zone=property(check,"Timezone",'='),*check_ntp=property(check,"NTP",'=');
    if(!check||strcmp(check_zone,zone)||strcmp(check_ntp,ntp))uncertain=true;
    return false;
}
static bool identity_read(void){
    struct utsname u;if(uname(&u))return false;value("hostname",u.nodename);
    glob_t g={0};GString *s=g_string_new("");
    if(!glob("/sys/class/net/*/address",0,NULL,&g))for(size_t i=0;i<g.gl_pathc;i++){
        if(strstr(g.gl_pathv[i],"/lo/"))continue;
        g_autofree char *v=file(g.gl_pathv[i]);if(*v){if(s->len)g_string_append(s," / ");g_string_append(s,v);}
    }
    globfree(&g);value("address",s->str);g_string_free(s,TRUE);return true;
}
static bool cpu(bool write,const char *requested){
    glob_t g={0};if(glob("/sys/devices/system/cpu/cpufreq/policy*/scaling_available_governors",0,NULL,&g)){globfree(&g);return false;}
    /* One capability snapshot per policy, not one sysfs read per candidate. */
    g_auto(GStrv) available=g_new0(char *,g.gl_pathc+1);
    for(size_t i=0;i<g.gl_pathc;i++)available[i]=file(g.gl_pathv[i]);
    g_auto(GStrv) all=g_strsplit_set(available[0]," \n\t",-1);
    bool success=false;char *current=NULL;
    for(int j=0;all[j];j++){
        if(!*all[j])continue;
        bool common=true;
        for(size_t i=1;i<g.gl_pathc&&common;i++)common=listed(available[i],all[j]);
        if(common){
            if(!write)option("governor",all[j],all[j]);
            if(write&&!strcmp(all[j],requested))success=true;
        }
    }
    if(!write){g_autofree char *dir=g_path_get_dirname(g.gl_pathv[0]);g_autofree char *p=g_build_filename(dir,"scaling_governor",NULL);current=file(p);value("governor",current);success=*current!=0;}
    else if(success){
        if(platform_has("governor"))success=system_set("governor",requested);
        else{
            g_auto(GStrv) paths=g_new0(char *,g.gl_pathc+1),old=g_new0(char *,g.gl_pathc+1);
            for(size_t i=0;i<g.gl_pathc;i++){
                g_autofree char *d=g_path_get_dirname(g.gl_pathv[i]);paths[i]=g_build_filename(d,"scaling_governor",NULL);
                old[i]=file(paths[i]);if(!*old[i]||access(paths[i],W_OK))success=false;
            }
            size_t touched=0;
            for(size_t i=0;success&&i<g.gl_pathc;i++){
                touched=i+1;
                FILE *f=fopen(paths[i],"w");if(!f){success=false;break;}
                bool ok=fprintf(f,"%s\n",requested)>0;if(fclose(f))ok=false;
                g_autofree char *actual=file(paths[i]);success=ok&&!strcmp(actual,requested);
            }
            if(!success)for(size_t i=0;i<touched;i++){
                FILE *f=fopen(paths[i],"w");
                if(!f){uncertain=true;continue;}
                bool ok=fprintf(f,"%s\n",old[i])>0;if(fclose(f))ok=false;
                g_autofree char *actual=file(paths[i]);if(!ok||strcmp(actual,old[i]))uncertain=true;
            }
        }
    }
    g_free(current);globfree(&g);return success;
}
static bool dpi_valid(const char *dpi){
    return listed("72 84 96 108 120 132 144 156 168 180 192 216 240 264 288 320",dpi);
}

static const char *dpi_value(const char *dpi){
    /* Use logical DPI for text, including profiles saved as "auto". */
    return dpi_valid(dpi) ? dpi : "96";
}

static bool dpi_apply(const char *dpi){
    g_autofree char *resource=g_strdup_printf("Xft.dpi: %s\n",dpi);
    return execv_ok((const char *const[]){"xrdb","-nocpp","-merge",NULL},resource);
}
static void themes_in(GHashTable *t,const char *root){
    GDir *d=g_dir_open(root,0,NULL);if(!d)return;const char *name;
    while((name=g_dir_read_name(d))){
        g_autofree char *p=g_build_filename(root,name,"index.theme",NULL);
        if(plain(name)&&*name&&g_file_test(p,G_FILE_TEST_IS_REGULAR))g_hash_table_add(t,g_strdup(name));
    }
    g_dir_close(d);
}
static GHashTable *themes(void){
    GHashTable *t=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,NULL);
    g_autofree char *u=g_build_filename(g_get_user_data_dir(),"icons",NULL),*h=g_build_filename(g_get_home_dir(),".icons",NULL);
    themes_in(t,u);themes_in(t,h);
    const char *const *dirs=g_get_system_data_dirs();
    for(int i=0;dirs[i];i++){g_autofree char *p=g_build_filename(dirs[i],"icons",NULL);themes_in(t,p);}
    return t;
}
static bool icon_read(void){
    GHashTable *t=themes();option("theme","default","System default");
    GList *keys=g_hash_table_get_keys(t);keys=g_list_sort(keys,(GCompareFunc)g_strcmp0);
    for(GList *l=keys;l;l=l->next)if(strcmp(l->data,"default"))option("theme",l->data,l->data);
    g_autofree char *saved=pref("icon-theme");const char *override=getenv("KAARNE_ICON_THEME");
    const char *name=override&&*override?override:saved;
    if(*name&&strcmp(name,"default")&&!g_hash_table_contains(t,name))option("theme",name,name);
    if(override&&*override){printf("disabled\ttheme\tdefault\n");for(GList *l=keys;l;l=l->next)if(strcmp(l->data,"default"))printf("disabled\ttheme\t%s\n",(char *)l->data);}
    value("theme",*name?name:"default");g_list_free(keys);g_hash_table_unref(t);return true;
}
static bool icon_write(const char *name){
    if(getenv("KAARNE_ICON_THEME"))return false;
    GHashTable *t=themes();bool ok=!strcmp(name,"default")||g_hash_table_contains(t,name);g_hash_table_unref(t);
    if(!ok)return false;
    g_autofree char *v=g_strdup_printf("%s\n",!strcmp(name,"default")?"":name);return save("icon-theme",v);
}
static GHashTable *font_families(void){
    GHashTable *families=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
    FcPattern *pat=FcPatternCreate();
    FcObjectSet *os=FcObjectSetBuild(FC_FAMILY,FC_FILE,NULL);
    FcFontSet *set=pat&&os?FcFontList(NULL,pat,os):NULL;
    if(set)for(int i=0;i<set->nfont;i++){
        FcChar8 *f=NULL,*path=NULL;
        if(FcPatternGetString(set->fonts[i],FC_FAMILY,0,&f)==FcResultMatch&&
           FcPatternGetString(set->fonts[i],FC_FILE,0,&path)==FcResultMatch&&
           plain((char *)f)&&strlen((char *)f)<128&&!g_hash_table_contains(families,f))
            g_hash_table_insert(families,g_strdup((char *)f),g_strdup((char *)path));
    }
    if(set)FcFontSetDestroy(set);
    if(os)FcObjectSetDestroy(os);
    if(pat)FcPatternDestroy(pat);
    return families;
}
static bool font_alias(const char *path,const char *family){
    if(!family)return unlink(path)==0||errno==ENOENT;
    g_autofree char *escaped=g_markup_escape_text(family,-1);
    g_autofree char *xml=g_strdup_printf("<?xml version=\"1.0\"?><!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\"><fontconfig><match target=\"pattern\"><test name=\"family\" qual=\"any\"><string>sans-serif</string></test><edit name=\"family\" mode=\"prepend_first\" binding=\"strong\"><string>%s</string></edit></match></fontconfig>\n",escaped);
    return g_file_set_contents_full(path,xml,-1,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL);
}
static bool font_update(const char *family,const char *config){
    g_autofree char *dir=g_build_filename(g_get_user_config_dir(),"fontconfig","conf.d",NULL);
    g_autofree char *path=g_build_filename(dir,"99-kaarne-ui.conf",NULL);
    if(family&&g_mkdir_with_parents(dir,0700)<0)return false;
    struct stat st;
    bool had_alias=lstat(path,&st)==0;
    if(!had_alias&&errno!=ENOENT)return false;

    g_autofree char *backup_dir=NULL,*backup=NULL;
    if(had_alias){
        // Keep the original inode so rollback needs no write of the old XML.
        backup_dir=g_build_filename(dir,".kaarne-font-XXXXXX",NULL);
        if(!mkdtemp(backup_dir))return false;
        backup=g_build_filename(backup_dir,"alias",NULL);
        if(link(path,backup)<0){rmdir(backup_dir);return false;}
    }

    bool changed=font_alias(path,family);
    bool ok=changed&&(config?save("ui-font",config):clear_pref("ui-font"));
    if(changed&&!ok){
        bool restored=had_alias?rename(backup,path)==0:font_alias(path,NULL);
        if(!restored){
            uncertain=true;
            fprintf(stderr,"Could not restore Fontconfig alias%s%s\n",backup?"; backup: ":"",backup?backup:"");
            return false;
        }
    }
    if(backup){unlink(backup);rmdir(backup_dir);}
    return ok;
}
static bool font_import(const char *target,const char *data,gsize len,const char *family,const char *config){
    struct stat st;
    bool existed=lstat(target,&st)==0;
    if(existed){
        g_autofree char *previous=NULL;
        gsize size=0;
        if(!S_ISREG(st.st_mode)||st.st_size!=(off_t)len||
           !g_file_get_contents(target,&previous,&size,NULL)||size!=len||memcmp(previous,data,len))return false;
    }else if(errno!=ENOENT||
             !g_file_set_contents_full(target,data,(gssize)len,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL))return false;

    if(font_update(family,config))return true;
    if(!existed&&!uncertain&&unlink(target)<0&&errno!=ENOENT){
        uncertain=true;
        fprintf(stderr,"Could not remove failed font import: %s\n",target);
    }
    return false;
}
static bool font_read(void){
    GHashTable *t=font_families();
    GList *keys=g_hash_table_get_keys(t);keys=g_list_sort(keys,(GCompareFunc)g_strcmp0);
    g_autofree char *p=pref("ui-font");char *end=strchr(p,'\n');if(end)*end=0;
    option("family","none","—");
    for(GList *l=keys;l;l=l->next)option("family",l->data,l->data);
    value("family",g_hash_table_contains(t,p)?p:"none");
    value("current",*p?p:"System default");value("path","");value("operation","none");
    g_list_free(keys);g_hash_table_unref(t);return true;
}
static bool font_write_locked(const char *path,const char *op,const char *selected){
    if(!strcmp(op,"reset"))return font_update(NULL,NULL);
    if(!strcmp(op,"select")){
        GHashTable *t=font_families();const char *f=g_hash_table_lookup(t,selected);
        bool ok=false;if(f){g_autofree char *conf=g_strdup_printf("%s\n%s\n",selected,f);ok=font_update(selected,conf);}
        g_hash_table_unref(t);return ok;
    }
    if(strcmp(op,"import")||path[0]!='/'||(!g_str_has_suffix(path,".ttf")&&!g_str_has_suffix(path,".otf")))return false;
    struct stat st;if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>16*1024*1024)return false;
    int count=0;FcPattern *pattern=FcFreeTypeQuery((const FcChar8 *)path,0,NULL,&count);if(!pattern)return false;
    FcChar8 *family=NULL;bool ok=FcPatternGetString(pattern,FC_FAMILY,0,&family)==FcResultMatch&&plain((const char *)family)&&strlen((const char *)family)<128;
    if(ok){
        g_autofree char *data=NULL;gsize len=0;ok=g_file_get_contents(path,&data,&len,NULL)&&len>0&&len<=16*1024*1024;
        if(ok){
            g_autofree char *digest=g_compute_checksum_for_data(G_CHECKSUM_SHA256,(const guchar *)data,len);
            g_autofree char *dir=g_build_filename(g_get_user_data_dir(),"fonts","kaarne-ui",NULL);
            g_autofree char *name=g_strconcat(digest,g_str_has_suffix(path,".ttf")?".ttf":".otf",NULL);
            g_autofree char *target=g_build_filename(dir,name,NULL);
            g_autofree char *conf=g_strdup_printf("%s\n%s\n",(char *)family,target);
            ok=g_mkdir_with_parents(dir,0700)==0&&font_import(target,data,len,(char *)family,conf);
        }
    }
    FcPatternDestroy(pattern);return ok;
}
static bool font_write(const char *path,const char *op,const char *selected){
    g_autofree char *dir=cfg("");
    if(g_mkdir_with_parents(dir,0700)<0)return false;
    int fd=open(dir,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(fd<0)return false;
    bool ok=flock(fd,LOCK_EX)==0&&font_write_locked(path,op,selected);
    close(fd);
    return ok;
}
static bool about(void){
    struct utsname u;if(uname(&u))return false;
    g_autofree char *r=file("/etc/os-release"),*name=property(r,"PRETTY_NAME",'=');
    g_autofree char *unquoted=g_shell_unquote(name,NULL);
    g_autofree char *commit=file("/etc/pb626-build-commit");
    g_autofree char *runtime=file("/usr/lib/pb626/runtime-version");
    bool has_commit=strlen(commit)==40&&strspn(commit,"0123456789abcdef")==40;
    if(has_commit)commit[12]=0;
    value("version","0.2.1");value("os",unquoted?unquoted:name);value("build",has_commit?commit:"—");
    value("runtime-version",*runtime?runtime:"—");
    value("kernel",u.release);value("session","X11");return true;
}
static void system_options(const char *field,bool settings){
    const char *path=getenv("KAARNE_BUTTON_CATALOG");if(!path||path[0]!='/')return;
    g_autofree char *data=file(path);g_auto(GStrv) lines=g_strsplit(data,"\n",-1);
    const char *lang=getenv("LANGUAGE");if(!lang||!*lang)lang=getenv("LANG");
    for(int i=0;lines[i];i++){
        g_auto(GStrv) row=g_strsplit(lines[i],"\t",-1);unsigned z=g_strv_length(row);
        if(z<4||strcmp(row[0],"action")||!ka_system_button_action(row[1]))continue;
        if(settings&&(z!=5||(strcmp(row[4],"settings")&&strcmp(row[4],"confirm"))))continue;
        if(!strcmp(row[1],"sys-touch-power")&&(!getenv("KAARNE_TOUCH_POWER_STATE")||getenv("KAARNE_POINTER_FALLBACK")))continue;
        option(field,row[1],row[lang&&!strncmp(lang,"ru",2)?3:2]);
    }
}
static bool allowed_system(const char *id,bool settings){
    const char *path=getenv("KAARNE_BUTTON_CATALOG");if(!path||path[0]!='/'||!ka_system_button_action(id))return false;
    g_autofree char *data=file(path);g_auto(GStrv) lines=g_strsplit(data,"\n",-1);
    for(int i=0;lines[i];i++){
        g_auto(GStrv) row=g_strsplit(lines[i],"\t",-1);unsigned z=g_strv_length(row);
        if(z>=4&&!strcmp(row[0],"action")&&!strcmp(row[1],id)&&
            (!settings||(z==5&&(!strcmp(row[4],"settings")||!strcmp(row[4],"confirm")))))return true;
    }
    return false;
}
static const char *const actions[]={"none","Left","Right","Up","Down","Page_Up","Page_Down","Home","End","Escape","Return","BackSpace","Tab","space","Menu","F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","keyboard","refresh","light-toggle","recent-apps","desktop-home","applications","sleep","poweroff",NULL};
static void power_options(const char *field){
    const char *a[]={"light","sleep","poweroff","none","touch-toggle",NULL};
    for(int i=0;a[i];i++)if(strcmp(a[i],"touch-toggle")||getenv("KAARNE_TOUCH_POWER_STATE"))option(field,a[i],a[i]);
}
static bool power_valid(const char *s){return listed("lock light sleep poweroff none touch-toggle",s);}
static void read_bindings(KaButtons *b){
    ka_buttons_defaults(b);
    g_autofree char *path=cfg("button-bindings.conf");FILE *f=fopen(path,"r");if(f){ka_buttons_load_v2(b,f);fclose(f);}
}
static bool buttons_read(bool power_only){
    if(power_only){
        g_autofree char *p=pref("power-button.conf");char a[16]="sleep",b[16]="light";int ms=350;
        if(sscanf(p,"%15s %15s %d",a,b,&ms)!=3||!power_valid(a)||!power_valid(b)){strcpy(a,"sleep");strcpy(b,"light");ms=350;}
        if(!strcmp(a,"lock"))strcpy(a,"sleep");
        if(!strcmp(b,"lock"))strcpy(b,"sleep");
        power_options("single");power_options("double");
        if(!strcmp(a,"touch-toggle")&&!getenv("KAARNE_TOUCH_POWER_STATE"))option("single",a,a);
        if(!strcmp(b,"touch-toggle")&&!getenv("KAARNE_TOUCH_POWER_STATE"))option("double",b,b);
        value("single",a);value("double",b);number("interval",CLAMP(ms,200,750));return true;
    }
    KaButtons b;read_bindings(&b);
    KaButtonCatalog c;if(!ka_button_catalog(&c,getenv("KAARNE_BUTTON_CATALOG"),false))return false;
    for(int i=0;i<KA_MAX_KEYS;i++)if(c.active&(UINT32_C(1)<<i))for(int j=0;j<KA_GESTURES;j++){
        char id[16];snprintf(id,sizeof id,"k%d_%d",i,j);
        if(!strcmp(b.action[i][j],"lock"))strcpy(b.action[i][j],"none");
        bool found=false;for(int k=0;actions[k];k++){option(id,actions[k],actions[k]);if(!strcmp(actions[k],b.action[i][j]))found=true;}
        system_options(id,false);if(allowed_system(b.action[i][j],false)&&(strcmp(b.action[i][j],"sys-touch-power")||(getenv("KAARNE_TOUCH_POWER_STATE")&&!getenv("KAARNE_POINTER_FALLBACK"))))found=true;
        if(!found)option(id,b.action[i][j],b.action[i][j]);
        value(id,b.action[i][j]);
    }
    number("hold",(int)b.hold);number("double",(int)b.twice);return true;
}
static bool buttons_write(int n,char **v,bool power_only){
    if(power_only){
        int interval;if(!EXACT("single","double","interval")||!power_valid(v[1])||!power_valid(v[3])||!integer(v[5],200,750,&interval))return false;
        g_autofree char *s=g_strdup_printf("%s %s %d\n",v[1],v[3],interval);return save("power-button.conf",s);
    }
    KaButtonCatalog c;if(!ka_button_catalog(&c,getenv("KAARNE_BUTTON_CATALOG"),false))return false;
    int keys=0;for(int i=0;i<KA_MAX_KEYS;i++)if(c.active&(UINT32_C(1)<<i))keys++;
    int hold,twice,tail=2*keys*KA_GESTURES;
    if(n!=tail+4||strcmp(v[tail],"hold")||strcmp(v[tail+2],"double")||!integer(v[tail+1],300,2000,&hold)||!integer(v[tail+3],200,750,&twice))return false;
    KaButtons b;read_bindings(&b);int k=0;
    for(int i=0;i<KA_MAX_KEYS;i++)if(c.active&(UINT32_C(1)<<i))for(int j=0;j<KA_GESTURES;j++){
        char id[16];snprintf(id,sizeof id,"k%d_%d",i,j);
        if(strcmp(id,v[k])||!ka_button_valid(v[k+1])||(ka_system_button_action(v[k+1])&&!allowed_system(v[k+1],false)&&strcmp(b.action[i][j],v[k+1])))return false;
        strcpy(b.action[i][j],v[k+1]);k+=2;
    }
    GString *out=g_string_new("");g_string_append_printf(out,"v2 %d %d\n",hold,twice);
    for(int i=0;i<KA_MAX_KEYS;i++)g_string_append_printf(out,"%d %s %s %s\n",i,b.action[i][0],b.action[i][1],b.action[i][2]);
    bool ok=save("button-bindings.conf",out->str);g_string_free(out,TRUE);return ok;
}
/* lsblk --raw separates columns with one space, retaining empty columns
 * and hex-escaping unsafe bytes in names and mountpoints. Read the last
 * column before trimming the display label; it belongs to the same sample. */
static const char *storage_mountpoint(const char *line,unsigned columns){
    if(!line)return NULL;
    while(columns--){
        line=strchr(line,' ');
        if(!line)return NULL;
        line++;
    }
    return line;
}
static void storage_meta(const char *device,bool known,bool mounted){
    if(!known){printf("disabled\tdevice\t%s\n",device);return;}
    printf("storage-meta\tdevice\t%s\t%d\n",device,mounted);
}
static void storage_unescape(char *line){
    char *out=line;
    while(*line){
        if(line[0]=='\\'&&line[1]=='x'&&g_ascii_isxdigit(line[2])&&g_ascii_isxdigit(line[3])){
            int byte=g_ascii_xdigit_value(line[2])*16+g_ascii_xdigit_value(line[3]);
            if(byte){*out++=(char)byte;line+=4;continue;}
        }
        *out++=*line++;
    }
    *out=0;
}
static bool storage_read(void){
    option("device","none","Select a device");
    const char *provider=getenv("KAARNE_STORAGE_COMMAND");
    if(provider&&provider[0]=='/'){
        /* The root filesystem is informational only, never passed to the
         * removable-device mount/unmount API. */
        struct statvfs fs;
        if(!statvfs("/",&fs)){
            char label[128];unsigned long long total=(unsigned long long)fs.f_blocks*fs.f_frsize/1048576;
            unsigned long long available=(unsigned long long)fs.f_bavail*fs.f_frsize/1048576;
            snprintf(label,sizeof label,"%llu MiB / %llu MiB · /",available,total);
            option("device","internal",label);puts("disabled\tdevice\tinternal");
        }
        /* The adapter supplies validated device paths and reports whether a
         * FAT card was already dirty before mounting. */
        g_autofree char *out=RUN(provider,"list");
        if(!out)return false;
        const char *lang=g_getenv("LANGUAGE");
        if(!lang||!*lang)lang=g_getenv("LANG");
        const char *warning=lang&&g_str_has_prefix(lang,"ru")?"Требуется проверка файловой системы":"Filesystem check needed";
        GRegex *re=g_regex_new("\"path\"\\s*:\\s*\"(/dev/[A-Za-z0-9_.-]+)\"",0,0,NULL);
        if(!re)return false;
        GMatchInfo *mi=NULL;g_regex_match(re,out,0,&mi);
        for(int i=0;i<64&&g_match_info_matches(mi);i++){
            g_autofree char *path=g_match_info_fetch(mi,1);
            g_autofree char *label=RUN("lsblk","-drn","-o","NAME,SIZE,FSTYPE,MOUNTPOINT",path);
            const char *mount=NULL;
            if(label){
                char *end=strchr(label,'\n');
                if(end&&!end[1])*end=0;
                if(!strchr(label,'\n'))mount=storage_mountpoint(label,3);
            }
            bool known=mount!=NULL,mounted=known&&*mount;
            if(known)storage_unescape(label);
            const char *description=known&&*label?g_strstrip(label):path;
            g_autofree char *flagged=NULL;
            gint end;
            if(g_match_info_fetch_pos(mi,0,NULL,&end)){
                const char *fields=out+end,*close=strchr(fields,'}');
                if(close&&g_strstr_len(fields,close-fields,"\"needs-check\":true"))
                    flagged=g_strdup_printf("%s · %s",warning,description);
            }
            option("device",path,flagged?flagged:description);
            storage_meta(path,known,mounted);
            g_match_info_next(mi,NULL);
        }
        g_match_info_free(mi);g_regex_unref(re);
    }else{
        g_autofree char *out=RUN("lsblk","-rpn","-o","NAME,TYPE,RM,HOTPLUG,SIZE,FSTYPE,MOUNTPOINT");
        if(!out)return false;
        g_auto(GStrv) lines=g_strsplit(out,"\n",-1);
        for(int i=0;lines[i]&&i<512;i++){
            char dev[128],type[16],rm[8],hot[8];
            if(sscanf(lines[i],"%127s %15s %7s %7s",dev,type,rm,hot)!=4||strncmp(dev,"/dev/",5))continue;
            option("device",dev,lines[i]);
            if((strcmp(type,"part")&&strcmp(type,"disk"))||(strcmp(rm,"1")&&strcmp(hot,"1")))printf("disabled\tdevice\t%s\n",dev);
            else{
                const char *mount=storage_mountpoint(lines[i],6);
                storage_meta(dev,mount!=NULL,mount&&*mount);
            }
        }
    }
    value("device","none");
    const char *adapter=getenv("KAARNE_PLATFORM");
    g_autofree char *automount=adapter&&*adapter?RUN(adapter,"sd-automount-read"):NULL;
    value("automount",automount&&!strcmp(g_strstrip(automount),"0")?"0":"1");return true;
}
static bool storage_write(const char *path,const char *op){
    if(strcmp(op,"mount")&&strcmp(op,"unmount"))return false;
    if(strncmp(path,"/dev/",5)||!path[5]||strspn(path+5,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=strlen(path+5))return false;
    const char *provider=getenv("KAARNE_STORAGE_COMMAND");
    if(provider&&provider[0]=='/')return DO(provider,op,path);
    g_autofree char *out=RUN("lsblk","-dn","-o","TYPE,RM,HOTPLUG",path);
    char type[16],rm[8],hot[8];
    if(!out||sscanf(out,"%15s %7s %7s",type,rm,hot)!=3||(strcmp(type,"part")&&strcmp(type,"disk"))||(strcmp(rm,"1")&&strcmp(hot,"1")))return false;
    return DO("udisksctl",op,"-b",path,"--no-user-interaction");
}
static GdkPixbuf *load_image(const char *path){
    int w=0,h=0;if(!gdk_pixbuf_get_file_info(path,&w,&h)||w<=0||h<=0||(long long)w*h>12000000)return NULL;
    return gdk_pixbuf_new_from_file(path,NULL);
}
static GdkPixbuf *crop_image(GdkPixbuf *src,int w,int h,int zoom,int x,int y){
    int sw=gdk_pixbuf_get_width(src),sh=gdk_pixbuf_get_height(src);
    double ratio=(double)w/h;int cw=MIN(sw,(int)(sh*ratio)),ch=MIN(sh,(int)(sw/ratio));
    cw=MAX(1,cw*100/zoom);ch=MAX(1,ch*100/zoom);
    int left=CLAMP(sw*x/100-cw/2,0,sw-cw),top=CLAMP(sh*y/100-ch/2,0,sh-ch);
    GdkPixbuf *sub=gdk_pixbuf_new_subpixbuf(src,left,top,cw,ch);
    if(!sub)return NULL;
    GdkPixbuf *out=gdk_pixbuf_scale_simple(sub,w,h,GDK_INTERP_BILINEAR);g_object_unref(sub);return out;
}
static unsigned char gray(const unsigned char *p,int channels){
    int v=(299*p[0]+587*p[1]+114*p[2]+500)/1000;
    return (unsigned char)(channels==4?(v*p[3]+255*(255-p[3])+127)/255:v);
}
static bool frame(int w,int h){
    if(w<=0||h<=0||w>4096||h>4096||(long long)w*h>16000000)return false;
    g_autofree char *path=cfg("poweroff.png");GdkPixbuf *src=NULL,*img=NULL;
    if(g_file_test(path,G_FILE_TEST_EXISTS)){src=load_image(path);if(!src)return false;img=crop_image(src,w,h,100,50,50);g_object_unref(src);if(!img)return false;}
    printf("P5\n%d %d\n255\n",w,h);g_autofree unsigned char *line=g_malloc((gsize)w);
    int stride=img?gdk_pixbuf_get_rowstride(img):0,channels=img?gdk_pixbuf_get_n_channels(img):0;unsigned char *pixels=img?gdk_pixbuf_get_pixels(img):NULL;
    for(int y=0;y<h;y++){for(int x=0;x<w;x++)line[x]=pixels?gray(pixels+y*stride+x*channels,channels):255;if(fwrite(line,1,(size_t)w,stdout)!=(size_t)w){if(img)g_object_unref(img);return false;}}
    if(img)g_object_unref(img);
    return fflush(stdout)==0;
}
static bool image_write(int n,char **v){
    if(!EXACT("path","rotation","zoom","x","y","operation"))return false;
    if(!strcmp(v[11],"clear"))return clear_pref("poweroff.png");
    int rot,zoom,x,y;if(strcmp(v[11],"save")||v[1][0]!='/'||!integer(v[3],0,270,&rot)||rot%90||
       !integer(v[5],100,400,&zoom)||!integer(v[7],0,100,&x)||!integer(v[9],0,100,&y))return false;
    Display *d=XOpenDisplay(NULL);if(!d)return false;
    int w=DisplayWidth(d,DefaultScreen(d)),h=DisplayHeight(d,DefaultScreen(d));XCloseDisplay(d);
    if(w<1||h<1||w>4096||h>4096||(long long)w*h>12000000)return false;
    GdkPixbuf *src=load_image(v[1]);if(!src)return false;
    GdkPixbuf *oriented=gdk_pixbuf_apply_embedded_orientation(src);g_object_unref(src);if(!oriented)return false;
    GdkPixbuf *rotated=gdk_pixbuf_rotate_simple(oriented,(GdkPixbufRotation)rot);g_object_unref(oriented);if(!rotated)return false;
    GdkPixbuf *img=crop_image(rotated,w,h,zoom,x,y);g_object_unref(rotated);if(!img)return false;
    char *buf=NULL;gsize len=0;bool ok=gdk_pixbuf_save_to_buffer(img,&buf,&len,"png",NULL,NULL);g_object_unref(img);
    if(ok){g_autofree char *dir=cfg(""),*path=cfg("poweroff.png");ok=g_mkdir_with_parents(dir,0700)==0&&g_file_set_contents_full(path,buf,(gssize)len,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL);}
    g_free(buf);return ok;
}

/* PB626's fixed settings operations. This source is the distribution's
 * adapted settings-backend.c, not an external settings provider. */
#define PB_DOAS "/usr/bin/doas"
#define PB_CONTROL "/usr/libexec/pb626/button-actions/control"
#define PB_PACKAGES "/usr/libexec/pb626/package-control"
#define PB_READ(...) RUN(PB_DOAS,"-n",PB_CONTROL,"operation",__VA_ARGS__)
static bool pb_name(const char *s){
    return s&&*s&&strlen(s)<64&&strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==strlen(s);
}
static char *pb_attr(const char *path){
    char *s=file(path);
    if(!*s){g_free(s);return g_strdup("-");}
    return s;
}
static bool pb_uplink(void){
    g_autofree char *out=RUN("/usr/sbin/ip","-4","route","get","1.1.1.1");
    if(!out)return false;
    g_auto(GStrv) words=g_strsplit_set(out," \t\r\n",-1);
    for(int i=0;words[i]&&words[i+1];i++)if(!strcmp(words[i],"dev")&&pb_name(words[i+1])){
        g_autofree char *phy=g_build_filename("/sys/class/net",words[i+1],"phy80211",NULL);
        g_autofree char *wireless=g_build_filename("/sys/class/net",words[i+1],"wireless",NULL);
        return g_file_test(phy,G_FILE_TEST_EXISTS)||g_file_test(wireless,G_FILE_TEST_IS_DIR);
    }
    return false;
}
/* configfs may be readable without elevation. Reuse the OS's read-only
 * gadget query; only ask the authorized controller if access is restricted. */
static char *pb_usb_mode(void){
    char *mode=RUN("/usr/libexec/pb626-usb","mode");
    return mode?mode:PB_READ("usb-mode-status");
}
static bool pb_usb_read(void){
    g_autofree char *mode=pb_usb_mode();
    const char *actual=mode&&listed("Charge Console MTP Tethering HID",g_strstrip(mode))?mode:"Unknown";
    value("mode",actual);
    g_autofree char *def=PB_READ("usb-default-read");
    value("default-mode",def&&listed("Charge Console MTP Tethering HID",g_strstrip(def))?def:"Console");
    value("tablet","Not implemented / Не реализован");
    value("console-parameters","COM / /dev/ttyACM* · 115200 8N1 · flow control off");
    value("tether-parameters",!strcmp(actual,"Tethering")?"RNDIS · 192.168.77.1/24 · DHCP":"—");
    /* The responder binds a snapshot of its exports when it starts; do not
     * infer a second export solely from the present card mount state. */
    gchar *conf=NULL;gsize length=0;
    bool known=!strcmp(actual,"MTP")&&g_file_get_contents("/run/pb626-usb-mtp/umtprd.conf",&conf,&length,NULL)&&length<16384;
    value("mtp-home",known&&strstr(conf,"storage \"/internal\"")?"/home/reader":"—");
    bool exported=known&&strstr(conf,"storage \"/sdcard\"");
    g_autofree char *mounted=known&&!exported?RUN("/usr/bin/mountpoint","-q","/media/sdcard"):NULL;
    value("mtp-card",exported?"/media/sdcard":mounted?"Charge → MTP / Зарядка → MTP":"—");
    g_free(conf);
    puts("disabled\tmode\tUnknown");
    if(strcmp(actual,"Tethering")&&!pb_uplink())puts("disabled\tmode\tTethering");
    return true;
}
static bool pb_adapter_info(const char *name,char mode[16],char frequency[64]){
    if(!pb_name(name)||strlen(name)>15)return false;
    g_autofree char *phy=g_build_filename("/sys/class/net",name,"phy80211",NULL);
    if(!g_file_test(phy,G_FILE_TEST_EXISTS))return false;
    g_autofree char *info=RUN("/usr/sbin/iw","dev",name,"info");
    if(!info)return false;
    g_auto(GStrv) rows=g_strsplit(info,"\n",-1);
    mode[0]=0;g_strlcpy(frequency,"—",64);
    for(int i=0;rows[i];i++){
        char *s=g_strstrip(rows[i]);int channel,mhz;
        if(g_str_has_prefix(s,"type "))g_strlcpy(mode,g_strstrip(s+5),16);
        if(sscanf(s,"channel %d (%d MHz",&channel,&mhz)==2&&channel>0&&mhz>=2000&&mhz<=8000)
            snprintf(frequency,64,"%d MHz",mhz);
    }
    return !strcmp(mode,"managed")||!strcmp(mode,"monitor");
}
static bool pb_adapter_read(const char *requested){
    GDir *dir=g_dir_open("/sys/class/net",0,NULL);
    if(!dir)return false;
    char first[16]="",selected[16]="",first_mode[16]="",selected_mode[16]="",first_freq[64]="",selected_freq[64]="";
    const char *name;int count=0;
    while((name=g_dir_read_name(dir))&&count<KS_OPTIONS-1){
        char mode[16],freq[64];
        if(!pb_adapter_info(name,mode,freq))continue;
        option("adapter",name,name);count++;
        if(!*first){g_strlcpy(first,name,sizeof first);g_strlcpy(first_mode,mode,sizeof first_mode);g_strlcpy(first_freq,freq,sizeof first_freq);}
        if(requested&&!strcmp(requested,name)){g_strlcpy(selected,name,sizeof selected);g_strlcpy(selected_mode,mode,sizeof selected_mode);g_strlcpy(selected_freq,freq,sizeof selected_freq);}
    }
    g_dir_close(dir);
    if(!*first){
        option("adapter","none","Unavailable / Недоступно");
        value("adapter","none");value("status","Unavailable / Недоступно");
        value("monitor","0");value("frequency","—");return true;
    }
    const char *id=*selected?selected:first,*mode=*selected?selected_mode:first_mode,*freq=*selected?selected_freq:first_freq;
    bool monitor=!strcmp(mode,"monitor");
    g_autofree char *link=monitor?NULL:RUN("/usr/sbin/iw","dev",id,"link");
    const char *status=monitor?"Monitor / Мониторинг":!link?"Unknown / Неизвестно":
        g_str_has_prefix(link,"Connected to ")?"Connected / Подключено":"Not connected / Не подключено";
    value("adapter",id);value("status",status);value("monitor",monitor?"1":"0");value("frequency",freq);return true;
}
static bool battery_thresholds(int *warning,int *critical,int *warn_on,int *shutdown_on){
    g_autofree char *out=PB_READ("battery-status");
    char extra;
    *warn_on=*shutdown_on=1;
    int n=out?sscanf(out,"%d %d %d %d %c",warning,critical,warn_on,shutdown_on,&extra):0;
    return (n==2||n==4)&&*warning>=5&&*warning<=30&&*critical>=2&&*critical<=10&&
           *critical<*warning&&(*warn_on==0||*warn_on==1)&&(*shutdown_on==0||*shutdown_on==1);
}
static bool pb_battery_read(void){
    int warning,critical,warn_on,shutdown_on;
    if(!battery_thresholds(&warning,&critical,&warn_on,&shutdown_on))return false;
    const char *lang=g_getenv("LANGUAGE");if(!lang||!*lang)lang=g_getenv("LANG");
    number("warn-enabled",warn_on);number("warning",warning);
    number("shutdown-enabled",shutdown_on);number("critical",critical);
    value("risk",lang&&!strncmp(lang,"ru",2)?"Возможна потеря данных":"Unsaved data may be lost");
    return true;
}
static bool pb_eink_read(void){
    g_autofree char *config=PB_READ("desktop-status");if(!config)return false;
    const char *keys[]={"PB626_EPD_GRAY_PROFILE","PB626_XORG_DEPTH","PB626_EPD_FAST_MODE","PB626_EPD_TONE","PB626_EPD_GAMMA"};
    const char *fields[]={"gray","depth","fast","tone","gamma"},*defaults[]={"balanced","16","du","srgb","1.0"};
    for(int i=0;i<5;i++){g_autofree char *v=property(config,keys[i],'=');value(fields[i],*v?v:defaults[i]);}
    g_autofree char *preview=property(config,"PB626_EPD_APPROX_PREVIEW",'='),*mixed=property(config,"PB626_EPD_MIXED",'=');
    value("render",!strcmp(mixed,"1")?"mixed":!strcmp(preview,"1")?"preview":"exact");return true;
}
static const char *pb_led_mode(const char *trigger,const char *brightness){
    if(strstr(trigger,"[heartbeat]"))return "heartbeat";
    /* Do not present an unrelated active trigger as a steady LED mode. */
    if(*trigger&&!strstr(trigger,"[none]"))return NULL;
    if(!*brightness||strspn(brightness,"0123456789")!=strlen(brightness))return NULL;
    return strspn(brightness,"0")==strlen(brightness)?"off":"on";
}
static bool pb_led_read(void){
    g_autofree char *trigger=file("/sys/class/leds/led/trigger");
    g_autofree char *brightness=file("/sys/class/leds/led/brightness");
    const char *mode=pb_led_mode(trigger,brightness);
    if(!mode)return false;
    value("mode",mode);return true;
}
static const char *remote_proto(const char *page){
    if(!strcmp(page,"pb626.ssh")||g_str_has_prefix(page,"pb626.ssh-"))return "ssh";
    if(!strcmp(page,"pb626.rdp")||g_str_has_prefix(page,"pb626.rdp-"))return "rdp";
    return NULL;
}
static const char *remote_label(const char *en,const char *ru){
    const char *const *langs=g_get_language_names();
    return langs&&langs[0]&&g_str_has_prefix(langs[0],"ru")?ru:en;
}
static bool ssh_account_name(const char *s){
    return s&&*s&&strlen(s)<=64&&strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==strlen(s);
}
static bool ssh_keys_read(const char *selected){
    g_autofree char *out=PB_READ("remote-ssh-keys",selected);if(!out)return false;
    g_auto(GStrv) lines=g_strsplit(out,"\n",-1);
    option("account","none",remote_label("Select account","Выбрать учётную запись"));
    option("key","none","—");
    bool valid=false;int count=0;
    for(int i=0;lines[i];i++){
        g_auto(GStrv) p=g_strsplit(lines[i],"\t",3);guint n=g_strv_length(p);
        if(n==2&&!strcmp(p[0],"account")&&ssh_account_name(p[1]))option("account",p[1],p[1]);
        else if(n==2&&!strcmp(p[0],"selected")&&ssh_account_name(p[1])){value("account",p[1]);valid=strcmp(p[1],"none")!=0;}
        else if(n==3&&!strcmp(p[0],"key")&&strlen(p[1])==64&&strspn(p[1],"0123456789abcdef")==64){option("key",p[1],p[2]);count++;}
    }
    value("operation","none");value("key","none");value("public","");
    value("export",remote_label("Internal storage / SSH-exports","Внутреннее хранилище / SSH-exports"));
    if(!valid)printf("disabled\toperation\tadd\ndisabled\toperation\tgenerate\n");
    if(!valid||!count)printf("disabled\toperation\tremove\n");
    return true;
}
static bool ssh_extra_read(const char *page){
    bool users=!strcmp(page,"pb626.ssh-users");
    g_autofree char *out=users?PB_READ("remote-ssh-users"):PB_READ("remote-ssh-policy-read");if(!out)return false;
    g_auto(GStrv) lines=g_strsplit(out,"\n",-1);
    if(users)option("entry","none","—");
    int seen=0;
    for(int i=0;lines[i];i++){
        g_auto(GStrv) p=g_strsplit(lines[i],"\t",2);if(g_strv_length(p)!=2)continue;
        if(users&&ssh_account_name(p[0])&&listed("0 1",p[1])){
            g_autofree char *id=g_strdup_printf("%c:%s",p[1][0]=='1'?'0':'1',p[0]);option("entry",id,p[0]);
        }else if(!users&&(((!strcmp(p[0],"root")||!strcmp(p[0],"password"))&&listed("0 1",p[1]))||(!strcmp(p[0],"idle")&&listed("off 15 30 60",p[1])))){value(p[0],p[1]);seen++;}
    }
    if(users){value("entry","none");return true;}
    return seen==3;
}
static bool remote_ip_literal(const char *s){
    return s&&*s&&strlen(s)<=45&&strspn(s,"0123456789abcdefABCDEF:.")==strlen(s);
}
static bool remote_ban_read(const char *proto,bool list){
    g_autofree char *out=list?PB_READ("remote-ban-list",proto):PB_READ("remote-ban-read",proto);if(!out)return false;
    g_auto(GStrv) lines=g_strsplit(out,"\n",-1);int seen=0;
    if(list)option("entry","none","—");
    for(int i=0;lines[i];i++){
        if(list){if(remote_ip_literal(lines[i]))option("entry",lines[i],lines[i]);continue;}
        g_auto(GStrv) p=g_strsplit(lines[i],"\t",2);int n;
        if(g_strv_length(p)!=2)continue;
        if((!strcmp(p[0],"enabled")&&listed("0 1",p[1]))||(!strcmp(p[0],"attempts")&&integer(p[1],1,20,&n))||(!strcmp(p[0],"cooldown")&&listed("900 1800 3600 14400 86400 604800 -1",p[1]))){value(p[0],p[1]);seen++;}
        else if(!strcmp(p[0],"status")&&listed("off active error",p[1])){
            value("status",!strcmp(p[1],"active")?remote_label("Active","Активна"):!strcmp(p[1],"error")?remote_label("Error","Ошибка"):remote_label("Disabled","Выключена"));seen++;
        }
    }
    if(list){value("entry","none");return true;}
    return seen==4;
}
static bool remote_read(const char *page){
    if(!strcmp(page,"pb626.rdp-password")){
        g_autofree char *out=PB_READ("remote-rdp-password-read");
        if(!out||!listed("pin custom",g_strstrip(out)))return false;
        value("mode",out);return true;
    }
    if(!strcmp(page,"pb626.ssh-security")||!strcmp(page,"pb626.ssh-users"))return ssh_extra_read(page);
    const char *proto=remote_proto(page);if(!proto)return false;
    const char *suffix=page+strlen("pb626.")+strlen(proto);
    if(!strcmp(suffix,"-ban")||!strcmp(suffix,"-banned"))return remote_ban_read(proto,!strcmp(suffix,"-banned"));
    const char *verb=!*suffix?"remote-state":!strcmp(suffix,"-networks")?"remote-networks":
        !strcmp(suffix,"-identity")?"remote-identity":!strcmp(suffix,"-sessions")?"remote-sessions":
        !strcmp(suffix,"-log")?"remote-log":!strcmp(suffix,"-control")?"remote-control-read":NULL;
    if(!verb)return false;
    g_autofree char *out=PB_READ(verb,proto);if(!out)return false;
    g_auto(GStrv) lines=g_strsplit(out,"\n",-1);
    if(!*suffix){
        int seen=0;
        for(int i=0;lines[i];i++){
            g_auto(GStrv) p=g_strsplit(lines[i],"\t",2);if(g_strv_length(p)!=2)continue;
            const char *k=p[0],*v=p[1];
            if(!strcmp(k,"auto")||!strcmp(k,"sleep")||!strcmp(k,"wanted")||!strcmp(k,"lock")||!strcmp(k,"indicator")||!strcmp(k,"count-label")){
                if(strcmp(v,"0")&&strcmp(v,"1"))return false;
                value(k,v);seen++;
            }else if(!strcmp(k,"status")){
                const char *label=!strcmp(v,"active")?remote_label("Active","Активна"):
                    !strcmp(v,"off")?remote_label("Stopped","Остановлена"):
                    !strcmp(v,"waiting")?remote_label("Waiting for allowed Wi-Fi","Ожидание разрешённой сети"):
                    !strcmp(v,"no-pin")?remote_label("Set a lock PIN","Не настроен PIN"):
                    !strcmp(v,"blocked")?remote_label("Login blocked","Вход заблокирован"):
                    !strcmp(v,"locked")?remote_label("Paused while locked","Приостановлена при блокировке"):
                    !strcmp(v,"failed")?remote_label("Error","Ошибка"):remote_label("Starting","Запуск");
                value(k,label);seen++;
            }else if(!strcmp(k,"auth")){
                bool pin=!strcmp(v,"pin"),system=!strcmp(v,"system"),password=!strcmp(v,"password");
                value("auth",pin?remote_label("Screen lock PIN","PIN блокировки"):password?remote_label("Separate password","Отдельный пароль"):system?remote_label("System account","Системная учётная запись"):remote_label("Set a lock PIN","Настроить PIN блокировки"));
                value("can-start",pin||system||password?"1":"0");seen++;
            }else if(!strcmp(k,"count")||!strcmp(k,"address")||!strcmp(k,"users")||!strcmp(k,"network")){
                value(k,*v?v:"—");seen++;
            }
        }
        return seen==12;
    }
    if(!strcmp(suffix,"-identity")){
        const char *ids[3];int count;
        if(!strcmp(proto,"ssh")){ids[0]="ed25519";ids[1]="ecdsa";ids[2]="rsa";count=3;}
        else{ids[0]="fingerprint";ids[1]="expiry";count=2;}
        for(int j=0;j<count;j++){
            const char *v="—";
            for(int i=0;lines[i];i++){
                size_t n=strlen(ids[j]);if(!strncmp(lines[i],ids[j],n)&&lines[i][n]=='\t'){v=lines[i]+n+1;break;}
            }
            value(ids[j],v);
        }
        return true;
    }
    if(!strcmp(suffix,"-control")){
        int seen=0;
        for(int i=0;lines[i];i++){
            g_auto(GStrv) p=g_strsplit(lines[i],"\t",2);
            if(g_strv_length(p)!=2)continue;
            if((!strcmp(p[0],"view")||!strcmp(p[0],"clipboard")||!strcmp(p[0],"cursor"))&&(!strcmp(p[1],"0")||!strcmp(p[1],"1"))){value(p[0],p[1]);seen++;}
            else if(!strcmp(p[0],"quality")&&(!strcmp(p[1],"eco")||!strcmp(p[1],"balanced")||!strcmp(p[1],"responsive"))){value(p[0],p[1]);seen++;}
            else if(!strcmp(p[0],"idle")&&listed("off 15 30 60",p[1])){value(p[0],p[1]);seen++;}
        }
        return seen==5;
    }
    option("entry","none","—");
    int count=0;
    for(int i=0;lines[i]&&count<256;i++){
        if(!*lines[i])continue;
        if(!strcmp(suffix,"-networks")){
            g_auto(GStrv) p=g_strsplit(lines[i],"\t",4);
            if(g_strv_length(p)!=4||strlen(p[0])!=64||strspn(p[0],"0123456789abcdef")!=64||
                (strcmp(p[1],"0")&&strcmp(p[1],"1"))||(strcmp(p[2],"0")&&strcmp(p[2],"1")))continue;
            g_autofree char *id=g_strdup_printf("%c:%s",p[1][0]=='1'?'0':'1',p[0]);
            g_autofree char *label=p[2][0]=='1'?g_strdup_printf("%s (%s)",p[3],remote_label("Open","Открытая")):g_strdup(p[3]);
            option("entry",id,label);
            if(p[2][0]=='1')printf("disabled\tentry\t%s\n",id);
        }else if(!strcmp(suffix,"-sessions")){
            g_auto(GStrv) p=g_strsplit(lines[i],"\t",3);
            if(g_strv_length(p)!=3||!*p[0]||strlen(p[0])>64||strspn(p[0],"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=strlen(p[0]))continue;
            g_autofree char *id=g_strdup_printf("s:%s",p[0]);
            /* RDP has at most one accepted desktop client. Ignore duplicate
               transport entries; no arbitrary PID or address reaches root. */
            if(!strcmp(proto,"rdp")&&count)continue;
            g_autofree char *label=g_strdup_printf("%s — %s",p[1],p[2]);
            option("entry",id,label);
        }else if(!strcmp(suffix,"-log")){
            char id[32];snprintf(id,sizeof id,"log-%d",count);
            option("entry",id,lines[i]);printf("disabled\tentry\t%s\n",id);
        }else return false;
        count++;
    }
    if(count&&!strcmp(suffix,"-sessions"))option("entry","s:all",remote_label("Disconnect all","Отключить всех"));
    value("entry","none");return true;
}
/* Thermal and hwmon indices are not stable; identify the SoC sensor
 * by its kernel-exported type/name, never by hwmon0 or thermal_zone0. */
static bool pb_temperature_valid(const char *s){
    if(*s=='-')s++;
    return *s&&strspn(s,"0123456789")==strlen(s);
}
static char *pb_cpu_temperature(const char *root){
    const char *classes[]={"thermal","hwmon"},*prefix[]={"thermal_zone","hwmon"};
    const char *identity[]={"type","name"},*attribute[]={"temp","temp1_input"};
    for(int i=0;i<2;i++){
        g_autofree char *base=g_build_filename(root,"class",classes[i],NULL);
        GDir *dir=g_dir_open(base,0,NULL);if(!dir)continue;
        const char *name;
        while((name=g_dir_read_name(dir))){
            if(!g_str_has_prefix(name,prefix[i]))continue;
            g_autofree char *path=g_build_filename(base,name,identity[i],NULL),*type=file(path);
            if(strcmp(type,"cpu-thermal")&&strcmp(type,"cpu_thermal"))continue;
            g_autofree char *sensor=g_build_filename(base,name,attribute[i],NULL);
            char *temp=file(sensor);
            if(pb_temperature_valid(temp)){g_dir_close(dir);return temp;}
            g_free(temp);
        }
        g_dir_close(dir);
    }
    return g_strdup("-");
}
static bool pb_soc_sample(PbBatterySample *sample);
static bool pb_diagnostics_read(void){
    struct utsname u;if(uname(&u))return false;value("kernel",u.release);
    GDir *dir=g_dir_open("/sys/class/power_supply",0,NULL);const char *name;
    g_autofree char *battery=NULL;
    if(dir){
        while((name=g_dir_read_name(dir))){
            g_autofree char *type=g_build_filename("/sys/class/power_supply",name,"type",NULL),*v=file(type);
            if(!strcmp(v,"Battery")){battery=g_build_filename("/sys/class/power_supply",name,NULL);break;}
        }
        g_dir_close(dir);
    }
    const char *attrs[]={"capacity","status","voltage_now"},*fields[]={"battery_raw","battery_state","battery_voltage"};
    for(int i=0;i<3;i++){
        g_autofree char *path=battery?g_build_filename(battery,attrs[i],NULL):NULL;
        g_autofree char *v=path?pb_attr(path):g_strdup("-");value(fields[i],v);
    }
    PbBatterySample sample;
    if (battery && pb_soc_sample(&sample)) number("battery", pb626_sample_percent(sample.soc));
    else if (battery && !g_file_test("/run/pb626-battery-sample", G_FILE_TEST_EXISTS)) {
        g_autofree char *path = g_build_filename(battery, "capacity", NULL), *raw = pb_attr(path);
        value("battery", raw);
    } else value("battery", "-");
    g_autofree char *temp=pb_cpu_temperature("/sys");
    value("temperature",temp);
    g_autofree char *date=pb_attr("/sys/class/rtc/rtc0/date"),*time=pb_attr("/sys/class/rtc/rtc0/time"),*rtc=g_strdup_printf("%s %s",date,time);
    value("rtc",rtc);
    g_autofree char *mem=file("/proc/meminfo"),*avail=property(mem,"MemAvailable",':');
    char *space=strchr(avail,' ');if(space)*space=0;value("memory",*avail?avail:"-");
    struct statvfs fs;
    if(!statvfs("/",&fs)){g_autofree char *v=g_strdup_printf("%llu",(unsigned long long)fs.f_bavail*fs.f_frsize/1024);value("disk",v);}else value("disk","-");
    g_autofree char *failed=RUN("/usr/bin/systemctl","--no-legend","--plain","--failed","list-units");
    if(failed){g_auto(GStrv) rows=g_strsplit(failed,"\n",-1);int n=0;for(int i=0;rows[i];i++)if(*g_strstrip(rows[i]))n++;number("failed",n);}else value("failed","-");
    g_autofree char *usb=pb_usb_mode();value("usb",usb?g_strstrip(usb):"-");return true;
}
/* argv construction is pure, so the mapping is testable without root or hardware.
 * The root controller independently validates operation names and parameters. */
static bool pb_read_int64(const char *path,long long *out){
    g_autofree char *s=file(path);if(!*s)return false;
    char *end;errno=0;long long n=strtoll(s,&end,10);
    if(errno||*end||end==s)return false;
    *out=n;return true;
}
#define PB_BAT "/sys/class/power_supply/axp20x-battery/"
#define PB_VBUS "/sys/class/power_supply/axp20x-usb/online"

static bool pb_soc_sample(PbBatterySample *sample)
{
    g_autofree char *text = file("/run/pb626-battery-sample");
    struct timespec now, awake;
    return pb626_sample_parse(text, sample) &&
           !clock_gettime(CLOCK_MONOTONIC, &awake) && !clock_gettime(CLOCK_BOOTTIME, &now) &&
           pb626_sample_fresh(sample, now.tv_sec, awake.tv_sec, true);
}
static bool pb_battery_stable(const PbBatterySample *sample)
{
    struct timespec now, awake;
    return !clock_gettime(CLOCK_MONOTONIC, &awake) && !clock_gettime(CLOCK_BOOTTIME, &now) &&
           pb626_sample_fresh(sample, now.tv_sec, awake.tv_sec, false) &&
           sample->window >= 45;
}

static void pb_battery_duration(const char *field, const PbBatterySample *sample,
                                int difference, int current, bool ru)
{
    long long minutes = 0;
    if (difference > 0 && current >= 10000) {
        long long numerator = (long long)sample->full * difference * 60;
        long long denominator = 100000LL * current;
        minutes = (numerator + denominator - 1) / denominator;
    }
    if (minutes < 1 || minutes > 168 * 60) {
        value(field, "-");
        return;
    }
    g_autofree char *label = g_strdup_printf(ru ? "~%lld ч %02lld мин" : "~%lld h %02lld min",
                                             minutes / 60, minutes % 60);
    value(field, label);
}

static void pb_charge_telemetry(const char *mode, int limit)
{
    g_autofree char *state = file(PB_BAT "status"), *behaviour = file(PB_BAT "charge_behaviour");
    g_autofree char *label = g_strdup_printf("%s / %s", *state ? state : "-", *behaviour ? behaviour : "-");
    value("actual", label);

    long long online = 0, current = 0, rdc, percent, present;
    bool usb_known = pb_read_int64(PB_VBUS, &online) && (online == 0 || online == 1);
    bool battery = pb_read_int64(PB_BAT "present", &present) && present == 1;
    bool measured = battery && pb_read_int64(PB_BAT "current_now", &current) &&
                    current >= -2000000 && current <= 2000000;
    if (battery && pb_read_int64(PB_BAT "axp209_rdc_microohms", &rdc) && rdc > 0 && rdc <= 9000000) {
        g_autofree char *resistance = g_strdup_printf("%.0f", rdc / 1000.0);
        value("resistance", resistance);
    } else {
        value("resistance", "-");
    }

    const char *lang = g_getenv("LANGUAGE");
    if (!lang || !*lang)
        lang = g_getenv("LANG");
    bool ru = lang && !strncmp(lang, "ru", 2);
    bool bypass = !strcmp(mode, "bypass");
    bool inhibited = strstr(behaviour, "[inhibit-charge]") || !strcmp(behaviour, "inhibit-charge");
    bool charger_auto = strstr(behaviour, "[auto]") || !strcmp(behaviour, "auto");
    bool charging = !strcmp(state, "Charging");
    long long input_current;
    if (usb_known && online && pb_read_int64("/sys/class/power_supply/axp20x-usb/current_now",&input_current) &&
        input_current>=0 && input_current<=3000000) {
        g_autofree char *v=g_strdup_printf("%lld %s",input_current/1000,ru?"мА":"mA");
        value("usb-current",v);
    } else value("usb-current","-");
    if (measured) {
        g_autofree char *v=g_strdup_printf("%+lld %s",current/1000,ru?"мА":"mA");
        value("battery-current",v);
    } else value("battery-current","-");
    PbBatterySample sample = {0};
    bool soc_valid = usb_known && measured && pb_soc_sample(&sample) && sample.usb == online;
    bool stable = soc_valid && pb_battery_stable(&sample);
    g_autofree char *health = file("/run/pb626-battery-health");
    int design, usable, cycles, kind=0, pending=0; char health_extra;
    int health_fields=health?sscanf(health,"%d %d %d %d %d %c",
                                    &design,&usable,&cycles,&kind,&pending,&health_extra):0;
    int segments=0,trial=0;
    if (health_fields==6 && sscanf(health,"%d %d %d %d %d %d %d %c",
            &design,&usable,&cycles,&kind,&pending,&segments,&trial,&health_extra)==7 &&
            segments>=0 && segments<900 && (trial>=0 && trial<=3)) health_fields=5;
    if (health_fields==3) kind=2; /* legacy direct observations */
    if (battery && (health_fields==3||health_fields==5) &&
        design >= 50000 && design <= 10000000 && usable >= design / 10 &&
        usable <= design && cycles > 0 && cycles <= 1000 &&
        (kind==1||kind==2) && pending>=0 && pending<=3) {
        bool confirmed=cycles>=(kind==1?3:2);
        g_autofree char *capacity_label = g_strdup_printf("%d / %d mAh", usable / 1000, design / 1000);
        const char *label=kind==1?(ru?"част.":"partial"):(ru?"полн.":"full");
        const char *confidence=trial==2?(ru?"узкий диапазон":"limited range"):
            cycles>=6?(ru?"стаб.":"stable"):
            confirmed?(ru?"уточн.":"refining"):(ru?"предв.":"provisional");
        g_autofree char *health_label = g_strdup_printf("%lld%% (%s, %d %s, %s)",
            usable*100LL/design,label,cycles,ru?"набл.":"obs.",confidence);
        value("usable-capacity", capacity_label);
        g_autofree char *votes=pending?g_strdup_printf(" +%d",pending):NULL;
        g_autofree char *shorts=segments?g_strdup_printf(ru?" · коротких %d":" · short %d",segments):NULL;
        g_autofree char *progress=g_strconcat(health_label,votes?votes:"",shorts?shorts:"",
            trial==1?(ru?" · проверка снижения":" · verifying loss"):
            trial==3?(ru?" · расхождение оценок":" · conflicting estimates"):"",NULL);
        value("health",progress);
    } else if (battery && health_fields==5 && design>=50000 && design<=10000000 &&
               !cycles && !kind && !usable && !pending) {
        g_autofree char *label=g_strdup_printf("— / %d mAh",design/1000);
        value("usable-capacity",label);
        g_autofree char *learning=g_strdup_printf(ru?"Обучение · коротких %d":"Learning · short %d",segments);
        value("health",segments?learning:(ru?"Обучение · 0 наблюдений":"Learning · 0 observations"));
    } else {
        value("usable-capacity", "-");
        value("health", "-");
    }

    const char *source = "-";
    if (usb_known && !online && battery)
        source = ru ? "Аккумулятор" : "Battery";
    else if (usb_known && online && measured && current <= -10000)
        source = ru ? "USB + аккумулятор" : "USB + battery";
    else if (usb_known && online && measured && charging && !bypass && current >= 10000)
        source = "USB";
    else if (usb_known && online && measured && !charging && llabs(current) < 10000 &&
             stable && sample.flow == 0 && llabs(sample.average) < 10000 && (!bypass || inhibited))
        source = "USB";
    value("source", source);

    int target = !strcmp(mode, "limit") ? limit : 100;
    bool reached = false;
    if (!bypass && usb_known && online && measured && !charging &&
        pb_read_int64(PB_BAT "capacity", &percent) &&
        ((target < 100 && soc_valid && pb626_sample_percent(sample.soc) >= target) ||
         (target == 100 && percent == 100 && soc_valid && pb626_sample_percent(sample.soc) == 100))) {
        reached = target < 100 ? inhibited :
                  pb626_charge_complete((int)percent,true,charger_auto,!strcmp(state,"Full"),current);
    }
    if (reached)
        value("remaining", ru ? "Цель достигнута" : "Target reached");
    else if (!bypass && online && charging && target==100 && soc_valid && pb626_sample_percent(sample.soc)==100)
        value("remaining",ru?"Завершение зарядки":"Finishing charge");
    else if (!bypass && stable && online && charging && current >= 10000 && sample.flow == 1)
        pb_battery_duration("remaining", &sample, target * 1000 - sample.soc, sample.average, ru);
    else
        value("remaining", "-");

    int warning, critical, warn_on, shutdown_on;
    if (stable && !strcmp(state,"Discharging") && current<=-10000 && sample.flow==-1 &&
        battery_thresholds(&warning,&critical,&warn_on,&shutdown_on)) {
        if (shutdown_on)
            pb_battery_duration("runtime", &sample, sample.soc - critical * 1000, -sample.average, ru);
        else value("runtime",ru?"Без автовыключения":"Shutdown disabled");
    } else value("runtime", "-");
    if (battery && pb_read_int64(PB_BAT "capacity",&percent) && percent>=0 && percent<=100) {
        g_autofree char *levels=soc_valid?
            g_strdup_printf("%d%% / %lld%%",pb626_sample_percent(sample.soc),percent):
            g_strdup_printf("— / %lld%%",percent);
        value("levels",levels);
    } else value("levels","-");
}
static bool pb_charging_read(void){
    g_autofree char *out=PB_READ("charge-policy-read");char mode[16],extra;int limit,nominal;
    if(!out||sscanf(out,"%15s %d %d %c",mode,&limit,&nominal,&extra)!=3||
       !listed("auto limit bypass",mode)||limit<50||limit>100||nominal<0||nominal>10000)return false;
    value("mode",mode);number("limit",limit);number("nominal",nominal);pb_charge_telemetry(mode,limit);return true;
}
static bool pb_usb_wake_read(void){
    g_autofree char *v=PB_READ("usb-wake-read");
    if(!v||!listed("0 1",g_strstrip(v)))return false;
    value("enabled",v);return true;
}
static bool pb_solar_read(void){
    g_autofree char *out=PB_READ("solar-light-read");int enabled,level;char lat[25],lon[25],extra;
    if(!out||sscanf(out,"%d %24s %24s %d %c",&enabled,lat,lon,&level,&extra)!=4||enabled<0||enabled>1||level<1||level>100)return false;
    number("enabled",enabled);value("latitude",lat);value("longitude",lon);number("level",level);return true;
}
static bool pb_schedule_read(void){
    g_autofree char *out=PB_READ("poweroff-schedule-read");int enabled;char time[6],extra;
    if(!out||sscanf(out,"%d %5s %c",&enabled,time,&extra)!=2||enabled<0||enabled>1)return false;
    number("enabled",enabled);value("time",time);
    value("poweron","Not hardware-qualified / Не подтверждено аппаратно");return true;
}
static bool pb_write_args(const char *page,int n,char **v,bool invoke,char **args){
    args[0]=PB_DOAS;args[1]="-n";args[2]=PB_CONTROL;args[3]="operation";
    const char *proto=remote_proto(page);
    if(proto){
        const char *suffix=page+strlen("pb626.")+strlen(proto);
        int attempts;
        if(!invoke&&!strcmp(page,"pb626.rdp-password")&&EXACT("mode","password")&&listed("pin custom",v[1])&&!strcmp(v[3],"-")){
            args[4]="remote-rdp-password-set";args[5]=v[1];args[6]=NULL;return true;}
        if(!invoke&&!strcmp(suffix,"-ban")&&EXACT("enabled","attempts","cooldown")&&listed("0 1",v[1])&&integer(v[3],1,20,&attempts)&&listed("900 1800 3600 14400 86400 604800 -1",v[5])){
            args[4]="remote-ban-set";args[5]=(char *)proto;args[6]=v[1];args[7]=v[3];args[8]=v[5];args[9]=NULL;return true;}
        if(!invoke&&!strcmp(suffix,"-banned")&&EXACT("entry")&&remote_ip_literal(v[1])){
            args[4]="remote-ban-unban";args[5]=(char *)proto;args[6]=v[1];args[7]=NULL;return true;}
        if(!invoke&&!strcmp(page,"pb626.ssh-security")&&EXACT("password","root","idle")&&listed("0 1",v[1])&&listed("0 1",v[3])&&listed("off 15 30 60",v[5])){
            args[4]="remote-ssh-policy-set";args[5]=v[1];args[6]=v[3];args[7]=v[5];args[8]=NULL;return true;}
        if(!invoke&&!strcmp(page,"pb626.ssh-users")&&EXACT("entry")&&strlen(v[1])>2&&v[1][1]==':'&&(v[1][0]=='0'||v[1][0]=='1')&&ssh_account_name(v[1]+2)){
            args[4]="remote-ssh-user-set";args[5]=v[1]+2;args[6]=v[1][0]=='1'?"1":"0";args[7]=NULL;return true;}
        if(!invoke&&!strcmp(page,"pb626.ssh-keys")&&EXACT("account","operation","key","public","passphrase")&&ssh_account_name(v[1])&&listed("add generate remove",v[3])&&!strcmp(v[9],"-")){
            args[4]="remote-ssh-key-set";args[5]=v[1];args[6]=v[3];args[7]=v[5];args[8]=v[7];args[9]=NULL;return true;}
        if(!*suffix&&invoke&&n==1&&listed("start stop",v[0])){args[4]="remote-manual";args[5]=(char *)proto;args[6]=v[0];args[7]=NULL;return true;}
        if(!*suffix&&!invoke&&EXACT("auto","sleep","lock","indicator","count-label")&&listed("0 1",v[1])&&listed("0 1",v[3])&&listed("0 1",v[5])&&listed("0 1",v[7])&&listed("0 1",v[9])){args[4]="remote-policy";args[5]=(char *)proto;args[6]=v[1];args[7]=v[3];args[8]=v[5];args[9]=v[7];args[10]=v[9];args[11]=NULL;return true;}
        if(!invoke&&!strcmp(suffix,"-networks")&&EXACT("entry")&&strlen(v[1])==66&&v[1][1]==':'&&(v[1][0]=='0'||v[1][0]=='1')&&strspn(v[1]+2,"0123456789abcdef")==64){args[4]="remote-network-set";args[5]=(char *)proto;args[6]=v[1]+2;args[7]=v[1][0]=='1'?"1":"0";args[8]=NULL;return true;}
        if(!invoke&&!strcmp(suffix,"-sessions")&&EXACT("entry")&&g_str_has_prefix(v[1],"s:")&&strlen(v[1])>2&&strlen(v[1])<=66&&strspn(v[1]+2,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==strlen(v[1]+2)){args[4]="remote-disconnect";args[5]=(char *)proto;args[6]=v[1]+2;args[7]=NULL;return true;}
        if(!invoke&&!strcmp(page,"pb626.rdp-control")&&EXACT("view","clipboard","quality","cursor","idle")&&listed("0 1",v[1])&&listed("0 1",v[3])&&listed("eco balanced responsive",v[5])&&listed("0 1",v[7])&&listed("off 15 30 60",v[9])){args[4]="remote-control-set";args[5]="rdp";args[6]=v[1];args[7]=v[3];args[8]=v[5];args[9]=v[7];args[10]=v[9];args[11]=NULL;return true;}
        return false;
    }
    if(invoke){
        if(!strcmp(page,"pb626.battery-calibration")&&n==1&&!strcmp(v[0],"reset")){
            args[4]="battery-health-reset";args[5]=NULL;return true;
        }
        if(strcmp(page,"pb626.eink")||n!=1||strcmp(v[0],"restart"))return false;
        args[4]="restart-desktop";args[5]=NULL;return true;
    }
    if(!strcmp(page,"pb626.usb")&&EXACT("mode")&&listed("Charge Console MTP Tethering HID",v[1])){args[4]="usb-mode";args[5]=v[1];args[6]=NULL;}
    else if(!strcmp(page,"pb626.usb")&&EXACT("default-mode")&&listed("Charge Console MTP Tethering HID",v[1])){args[4]="usb-default-set";args[5]=v[1];args[6]=NULL;}
    else if(!strcmp(page,"pb626.wifi-mode")&&EXACT("adapter","mode")&&pb_name(v[1])&&strcmp(v[1],"none")&&listed("managed monitor",v[3])){args[4]="wifi-mode";args[5]=v[1];args[6]=v[3];args[7]=NULL;}
    else if(!strcmp(page,"pb626.battery")&&EXACT("warn-enabled","warning","shutdown-enabled","critical")){
        int w,c;if(!listed("0 1",v[1])||!listed("0 1",v[5])||
            !integer(v[3],5,30,&w)||!integer(v[7],2,10,&c)||c>=w)return false;
        args[4]="battery-settings";args[5]=v[3];args[6]=v[7];args[7]=v[1];args[8]=v[5];args[9]=NULL;
    }
    else if(!strcmp(page,"pb626.eink")&&EXACT("gray","depth","fast","tone","gamma","render")){
        if(!listed("balanced ui photo legacy mono",v[1])||!listed("16 24",v[3])||
           !listed("du auto a2 du4",v[5])||!listed("srgb cie-lstar",v[7])||
           !listed("0.5 0.6 0.7 0.8 0.9 1.0 1.1 1.2 1.3 1.4 1.5 1.6 1.7 1.8 1.9 2.0",v[9])||
           !listed("exact preview mixed",v[11]))return false;
        args[4]="desktop-display";for(int i=0;i<5;i++)args[5+i]=v[2*i+1];
        args[10]=!strcmp(v[11],"preview")?"1":"0";args[11]=!strcmp(v[11],"mixed")?"1":"0";args[12]=NULL;
    }
    else if(!strcmp(page,"pb626.charging")&&EXACT("mode","limit","nominal")&&listed("auto limit bypass",v[1])){
        int limit,nominal;if(!integer(v[3],50,100,&limit)||!integer(v[5],0,10000,&nominal))return false;
        args[4]="charge-policy-set";args[5]=v[1];args[6]=v[3];args[7]=v[5];args[8]=NULL;
    }
    else if(!strcmp(page,"pb626.usb-wake")&&EXACT("enabled")&&listed("0 1",v[1])){args[4]="usb-wake-set";args[5]=v[1];args[6]=NULL;}
    else if(!strcmp(page,"pb626.solar-light")&&EXACT("enabled","latitude","longitude","level")&&listed("0 1",v[1])){
        args[4]="solar-light-set";args[5]=v[1];args[6]=v[3];args[7]=v[5];args[8]=v[7];args[9]=NULL;
    }
    else if(!strcmp(page,"pb626.power-schedule")&&EXACT("enabled","time")&&listed("0 1",v[1])){
        args[4]="poweroff-schedule-set";args[5]=v[1];args[6]=v[3];args[7]=NULL;
    }
    else if(!strcmp(page,"pb626.led")&&EXACT("mode")&&listed("heartbeat on off",v[1])){args[4]="led";args[5]=v[1];args[6]=NULL;}
    else if(!strcmp(page,"pb626.applications")&&EXACT("package")&&*v[1]&&strcmp(v[1],"none")){
        args[2]=PB_PACKAGES;args[3]="remove";args[4]=v[1];args[5]=NULL;
    }else return false;
    return true;
}
static int pb_hid_settings(const char *verb,const char *page,int n,char **v){
    const char *names[10];int lo[10],hi[10],defaults[10],steps[10],count=0;
    char key[10][16];const char *file_name;
    bool keyboard=!strcmp(page,"pb626.hid-keyboard");
    if(keyboard){
        file_name="hid-keyboard";names[0]="pages";lo[0]=0;hi[0]=2;defaults[0]=1;steps[0]=1;count=1;
    }else if(!strcmp(page,"pb626.hid-touchpad")){
        file_name="hid-touchpad";const char *ids[]={"sensitivity","acceleration","scroll","pinch","pages"};
        const int low[]={25,0,1,0,0},high[]={300,200,10,1,3},def[]={100,50,4,1,1},step[]={25,25,1,1,1};
        count=5;for(int i=0;i<count;i++){names[i]=ids[i];lo[i]=low[i];hi[i]=high[i];defaults[i]=def[i];steps[i]=step[i];}
    }else if(!strcmp(page,"pb626.hid-controller")){
        file_name="hid-controller";count=10;
        for(int i=0;i<count;i++){snprintf(key[i],sizeof key[i],"button%d",i);names[i]=key[i];lo[i]=0;hi[i]=16;defaults[i]=i+1;steps[i]=1;}
    }else return 2;
    if(!strcmp(verb,"settings-read")&&!n){
        g_autofree char *stored=pref(file_name);g_auto(GStrv) vals=g_strsplit_set(stored," \t\r\n",-1);
        int have=g_strv_length(vals);
        for(int i=0;i<count;i++){
            int x=defaults[i];if(i<have){int parsed;if(integer(vals[i],lo[i],hi[i],&parsed)&&(parsed-lo[i])%steps[i]==0)x=parsed;}
            char s[16];snprintf(s,sizeof s,"%d",x);value(names[i],s);
        }
        if(keyboard)value("layout","System keyboard / Системная клавиатура");
        return fflush(stdout)==0?0:1;
    }
    if(strcmp(verb,"settings-write")||n!=count*2)return 2;
    GString *out=g_string_new("");
    for(int i=0;i<count;i++){
        int x;if(strcmp(v[i*2],names[i])||!integer(v[i*2+1],lo[i],hi[i],&x)||(x-lo[i])%steps[i]){g_string_free(out,TRUE);return 2;}
        g_string_append_printf(out,"%s%d",i?" ":"",x);
    }
    g_string_append_c(out,'\n');bool ok=save(file_name,out->str);g_string_free(out,TRUE);return ok?0:1;
}
/* The address book belongs to the desktop user, not to the privileged
 * network service. Profiles copy an address rather than reference a record. */
#define PB_MACBOOK "wifi-macs.conf"
#define PB_MAC_GROUP "Addresses"
#define PB_MAC_LIMIT 128
static bool pb_mac_address(const char *s){
    if(!s||strlen(s)!=17||!strcmp(s,"00:00:00:00:00:00"))return false;
    for(int i=0;i<17;i++)if(i%3==2?s[i]!=':':!g_ascii_isxdigit(s[i]))return false;
    return !(g_ascii_xdigit_value(s[1])&1);
}
static GKeyFile *pb_macbook_load(void){
    g_autoptr(GKeyFile) k=g_key_file_new();
    g_autofree char *path=cfg(PB_MACBOOK),*data=NULL;
    gsize len=0;GError *err=NULL;
    if(!g_file_get_contents(path,&data,&len,&err)){
        bool missing=g_error_matches(err,G_FILE_ERROR,G_FILE_ERROR_NOENT);
        g_clear_error(&err);
        return missing?g_steal_pointer(&k):NULL;
    }
    if(len>65536||memchr(data,0,len)||!g_key_file_load_from_data(k,data,len,G_KEY_FILE_NONE,NULL))return NULL;
    gsize count=0;g_auto(GStrv) keys=g_key_file_get_keys(k,PB_MAC_GROUP,&count,NULL);
    if(count>PB_MAC_LIMIT)return NULL;
    for(gsize i=0;i<count;i++){
        g_autofree char *name=g_key_file_get_string(k,PB_MAC_GROUP,keys[i],NULL);
        g_autofree char *lower=g_ascii_strdown(keys[i],-1);
        if(!pb_mac_address(keys[i])||strcmp(lower,keys[i])||!plain(name)||strlen(name)>96)return NULL;
    }
    return g_steal_pointer(&k);
}
static void pb_macbook_options(GKeyFile *k,const char *field){
    gsize count=0;g_auto(GStrv) keys=g_key_file_get_keys(k,PB_MAC_GROUP,&count,NULL);
    for(gsize i=0;i<count;i++){
        g_autofree char *name=g_key_file_get_string(k,PB_MAC_GROUP,keys[i],NULL);
        g_autofree char *label=name&&*name?g_strdup_printf("%s — %s",name,keys[i]):g_strdup(keys[i]);
        option(field,keys[i],label);
    }
}
static bool pb_macbook_change(GKeyFile *k,const char *entry,const char *operation,const char *address,const char *name){
    bool fresh=!strcmp(entry,"new");
    if(!fresh&&(!pb_mac_address(entry)||!g_key_file_has_key(k,PB_MAC_GROUP,entry,NULL)))return false;
    if(!strcmp(operation,"delete"))return !fresh&&g_key_file_remove_key(k,PB_MAC_GROUP,entry,NULL);
    if(strcmp(operation,"save")||!pb_mac_address(address)||!plain(name)||strlen(name)>96)return false;
    g_autofree char *key=g_ascii_strdown(address,-1);
    if((fresh||strcmp(entry,key))&&g_key_file_has_key(k,PB_MAC_GROUP,key,NULL))return false;
    gsize count=0;g_auto(GStrv) keys=g_key_file_get_keys(k,PB_MAC_GROUP,&count,NULL);
    if(fresh&&count>=PB_MAC_LIMIT)return false;
    if(!fresh&&strcmp(entry,key))g_key_file_remove_key(k,PB_MAC_GROUP,entry,NULL);
    g_key_file_set_string(k,PB_MAC_GROUP,key,name);return true;
}
static int pb_macbook_settings(const char *verb,int n,char **v){
    g_autoptr(GKeyFile) k=pb_macbook_load();if(!k)return 1;
    if(!strcmp(verb,"settings-read")){
        if(n&&!EXACT("entry"))return 2;
        const char *entry=n?v[1]:"list";
        bool fresh=!strcmp(entry,"new")||!strcmp(entry,"list");
        if(!fresh&&!g_key_file_has_key(k,PB_MAC_GROUP,entry,NULL))return 1;
        option("entry","list","MAC addresses / MAC-адреса");
        option("entry","new","Add address / Добавить адрес");
        pb_macbook_options(k,"entry");
        value("entry",entry);value("operation","save");
        if(fresh)puts("disabled\toperation\tdelete");
        g_autofree char *name=fresh?g_strdup(""):g_key_file_get_string(k,PB_MAC_GROUP,entry,NULL);
        value("address",fresh?"":entry);value("name",name);
        return fflush(stdout)==0?0:1;
    }
    if(strcmp(verb,"settings-write")||!EXACT("entry","operation","address","name"))return 2;
    if(!strcmp(v[1],"list")||!pb_macbook_change(k,v[1],v[3],v[5],v[7]))return 2;
    g_autofree char *data=g_key_file_to_data(k,NULL,NULL);
    return data&&save(PB_MACBOOK,data)?0:1;
}
/* Called by the adapted existing profile reader before its final value rows. */
bool pb_mac_profile_options(const char *hardware){
    g_autoptr(GKeyFile) k=pb_macbook_load();if(!k)return false;
    bool custom=pb_mac_address(hardware);
    g_autofree char *key=custom?g_ascii_strdown(hardware,-1):g_strdup("none");
    option("mac","none","Select address / Выбрать адрес");
    pb_macbook_options(k,"mac");
    /* Deleting an address-book entry never changes an existing profile. */
    if(custom&&!g_key_file_has_key(k,PB_MAC_GROUP,key,NULL))option("mac",key,key);
    value("mac-mode",custom?"saved":hardware);
    value("mac",key);
    return true;
}
static bool pb_profiles_read(const char *requested){
    if(!profiles_read(requested))return false;
    g_autofree char *out=requested&&g_str_has_prefix(requested,"iwd:")?PB_READ("wifi-network-read",requested+4):NULL;
    g_auto(GStrv) parts=out?g_strsplit(out,"\n",-1):NULL;
    bool valid=parts&&g_strv_length(parts)>=8&&listed("0 1",parts[5])&&listed("0 1",parts[6])&&listed("0 1",parts[7]);
    if(!valid)printf("disabled\toperation\tremote\n");
    value("ssh",valid?parts[5]:"0");value("rdp",valid?parts[6]:"0");value("rdp-eligible",valid?parts[7]:"0");
    return true;
}
static bool pb_profiles_write(int n,char **v){
    if(!EXACT("profile","operation","method","address","gateway","dns","mac-mode","mac","ssh","rdp"))return false;
    if(!strcmp(v[3],"remote")){
        if(!g_str_has_prefix(v[1],"iwd:")||!listed("0 1",v[17])||!listed("0 1",v[19]))return false;
        return DO(PB_DOAS,"-n",PB_CONTROL,"operation","wifi-known-remote",v[1]+4,v[17],v[19]);
    }
    const char *mode=v[13],*address=v[15],*hardware=mode;
    if(!strcmp(mode,"saved")){
        if(!pb_mac_address(address)){
            if(!strcmp(v[3],"configure"))return false;
            hardware="default";
        }else hardware=address;
    }else if(strcmp(mode,"default")&&strcmp(mode,"stable")&&strcmp(mode,"random"))return false;
    char *args[14];memcpy(args,v,12*sizeof *args);
    args[12]="mac";args[13]=(char *)hardware;
    return profiles_write(14,args);
}
static bool pb_macbook_self_test(void){
    g_autoptr(GKeyFile) k=g_key_file_new();
    const char *a="02:aa:bb:cc:dd:01",*b="02:aa:bb:cc:dd:02";
    if(!pb_macbook_change(k,"new","save","02:AA:BB:CC:DD:01","Home")||
       pb_macbook_change(k,"new","save",a,"Duplicate")||
       pb_macbook_change(k,"new","save","01:aa:bb:cc:dd:01","Multicast")||
       pb_macbook_change(k,"new","save","00:00:00:00:00:00","Zero")||
       !pb_macbook_change(k,a,"save",b,"Office")||
       g_key_file_has_key(k,PB_MAC_GROUP,a,NULL)||
       !g_key_file_has_key(k,PB_MAC_GROUP,b,NULL)||
       !pb_macbook_change(k,b,"delete","","")||
       g_key_file_has_key(k,PB_MAC_GROUP,b,NULL))return false;
    return true;
}
/* Scan preferences are user-owned and share the desktop's atomic writer.
 * 0 denotes manual refresh. No scanning service is installed. */
static bool pb_scan_interval(const char *s,int *out){
    return integer(s,0,60,out)&&(*out==0||*out==1||*out==5||*out==15||*out==30||*out==60);
}
static bool pb_scan_threshold(const char *s,int *out){
    int v;if(!s||*s!='-'||!integer(s+1,20,100,&v))return false;
    *out=-v;return true;
}
static void pb_scan_preferences(int *interval,int *threshold){
    *interval=15;*threshold=-90;
    g_autofree char *saved=pref("wifi-scan.conf");char a[16],b[16],extra;
    int i,t;
    if(sscanf(saved,"%15s %15s %c",a,b,&extra)==2&&pb_scan_interval(a,&i)&&pb_scan_threshold(b,&t)){
        *interval=i;*threshold=t;
    }
}
int pb_wifi_threshold(void){
    int interval,threshold;pb_scan_preferences(&interval,&threshold);return threshold;
}
/* A deliberately stopped iwd or monitor-mode adapter is a valid empty
 * network list, not a provider error. Never activate iwd just to list it. */
static bool pb_radio_inactive(void){
    if(g_file_test("/run/pb626-wifi-disabled",G_FILE_TEST_EXISTS))return true;
    GDir *dir=g_dir_open("/sys/class/rfkill",0,NULL);
    if(dir){
        const char *name;bool seen=false,enabled=false;
        while((name=g_dir_read_name(dir))){
            g_autofree char *type_path=g_build_filename("/sys/class/rfkill",name,"type",NULL),*type=NULL;
            if(!g_file_get_contents(type_path,&type,NULL,NULL)||strcmp(g_strstrip(type),"wlan"))continue;
            g_autofree char *soft_path=g_build_filename("/sys/class/rfkill",name,"soft",NULL),*soft=NULL;
            g_autofree char *hard_path=g_build_filename("/sys/class/rfkill",name,"hard",NULL),*hard=NULL;
            if(g_file_get_contents(soft_path,&soft,NULL,NULL)&&g_file_get_contents(hard_path,&hard,NULL,NULL)){
                seen=true;if(!strcmp(g_strstrip(soft),"0")&&!strcmp(g_strstrip(hard),"0"))enabled=true;
            }
        }
        g_dir_close(dir);if(seen&&!enabled)return true;
    }
    dir=g_dir_open("/sys/class/net",0,NULL);
    if(dir){
        const char *name;bool monitor=false;
        while((name=g_dir_read_name(dir))){
            g_autofree char *path=g_build_filename("/sys/class/net",name,"type",NULL),*type=NULL;
            if(g_file_get_contents(path,&type,NULL,NULL)&&!strcmp(g_strstrip(type),"803")){monitor=true;break;}
        }
        g_dir_close(dir);if(monitor)return true;
    }
    return false;
}
static bool pb_wifi_read(const char *station,bool scan){
    if(pb_radio_inactive()){
        int interval,threshold;pb_scan_preferences(&interval,&threshold);
        char a[16];snprintf(a,sizeof a,"%d",interval);
        option("station","none","Select adapter");option("network","none","Select network");
        value("station","none");value("network","none");value("operation","none");value("scan-interval",a);return true;
    }
    /* iwd completes a scheduled scan asynchronously. */
    if(scan&&station&&g_variant_is_object_path(station)&&g_str_has_prefix(station,"/net/connman/iwd/")){
        g_autoptr(GDBusConnection) bus=g_bus_get_sync(G_BUS_TYPE_SYSTEM,NULL,NULL);
        if(bus){
            g_autoptr(GVariant) owner=g_dbus_connection_call_sync(bus,"org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","GetNameOwner",g_variant_new("(s)","net.connman.iwd"),G_VARIANT_TYPE("(s)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,2000,NULL,NULL);
            if(owner){
                const char *unique;g_variant_get(owner,"(&s)",&unique);
                g_autoptr(GVariant) box=g_dbus_connection_call_sync(bus,unique,station,"org.freedesktop.DBus.Properties","Get",g_variant_new("(ss)","net.connman.iwd.Station","Scanning"),G_VARIANT_TYPE("(v)"),G_DBUS_CALL_FLAGS_NO_AUTO_START,2000,NULL,NULL);
                if(box){
                    g_autoptr(GVariant) inner=g_variant_get_child_value(box,0);
                    g_autoptr(GVariant) scanning=g_variant_get_variant(inner);
                    if(g_variant_is_of_type(scanning,G_VARIANT_TYPE_BOOLEAN)&&!g_variant_get_boolean(scanning)){
                        GVariant *reply=g_dbus_connection_call_sync(bus,unique,station,"net.connman.iwd.Station","Scan",NULL,G_VARIANT_TYPE("()"),G_DBUS_CALL_FLAGS_NO_AUTO_START,3000,NULL,NULL);
                        if(reply)g_variant_unref(reply);
                    }
                }
            }
        }
    }
    int interval,threshold;pb_scan_preferences(&interval,&threshold);
    if(!wifi_read(station))return false;
    char value_buf[16];snprintf(value_buf,sizeof value_buf,"%d",interval);
    value("scan-interval",value_buf);
    return true;
}
static int pb_adapter_settings(const char *verb,int n,char **v){
    if(!strcmp(verb,"settings-read")&&(!n||(EXACT("adapter")&&pb_name(v[1])))){
        if(!pb_adapter_read(n?v[1]:NULL))return 1;
        int interval,threshold;pb_scan_preferences(&interval,&threshold);
        char a[16];snprintf(a,sizeof a,"%d",interval);
        value("interval",a);number("threshold",threshold);return fflush(stdout)==0?0:1;
    }
    int interval,threshold;
    if(strcmp(verb,"settings-write")||!EXACT("adapter","monitor","interval","threshold")||
       !pb_name(v[1])||strlen(v[1])>15||!listed("0 1",v[3])||
       !pb_scan_interval(v[5],&interval)||!pb_scan_threshold(v[7],&threshold))return 2;
    char mode[16],freq[64];const char *wanted=!strcmp(v[3],"1")?"monitor":"managed";
    bool unavailable=!strcmp(v[1],"none");
    if(unavailable?strcmp(wanted,"managed")!=0:!pb_adapter_info(v[1],mode,freq))return 1;
    char data[64];snprintf(data,sizeof data,"%d %d\n",interval,threshold);
    int old_interval,old_threshold;pb_scan_preferences(&old_interval,&old_threshold);
    if(!save("wifi-scan.conf",data))return 1;
    if(unavailable||!strcmp(mode,wanted))return 0;
    /* Restore previous preferences if the privileged mode change fails. */
    char *args[13]={0},*fields[]={"adapter",v[1],"mode",(char *)wanted};
    if(pb_write_args("pb626.wifi-mode",4,fields,false,args)&&execv_ok((const char *const *)args,NULL))return 0;
    snprintf(data,sizeof data,"%d %d\n",old_interval,old_threshold);
    return save("wifi-scan.conf",data)?(uncertain?3:1):3;
}
bool pb_network_read(const char *);
bool pb_network_write(int,char **);
#include "pb626-gesture.h"
static int pb_gesture_settings(const char *verb,int n,char **v){
    if(!strcmp(verb,"settings-read")&&n==0){
        PgConfig c=pg_config();
        number("enabled",c.enabled);number("pages",c.pages);number("scroll",c.scroll);
        number("select",c.select);number("menu",c.menu);number("handles",c.handles);
        number("hold",c.hold);number("step",c.step);gesture_options();value("exceptions",c.exceptions);
        return fflush(stdout)==0?0:1;
    }
    PgConfig c=pg_defaults();
    if(strcmp(verb,"settings-write")||!EXACT("enabled","pages","scroll","select","menu","handles","hold","step","exceptions")||
       !integer(v[1],0,1,&c.enabled)||!integer(v[3],0,1,&c.pages)||!integer(v[5],0,1,&c.scroll)||
       !integer(v[7],0,1,&c.select)||!integer(v[9],0,1,&c.menu)||!integer(v[11],0,1,&c.handles)||
       !integer(v[13],300,1000,&c.hold)||!integer(v[15],24,96,&c.step)||strlen(v[17])>=sizeof c.exceptions)return 2;
    memcpy(c.exceptions,v[17],strlen(v[17])+1);if(!pg_valid(c))return 2;
    char line[384];snprintf(line,sizeof line,"%d %d %d %d %d %d %d %d\n%s\n",
        c.enabled,c.pages,c.scroll,c.select,c.menu,c.handles,c.hold,c.step,c.exceptions);
    return save("gestures.conf",line)?0:1;
}
static int pb_settings(const char *verb,const char *page,int n,char **v){
    if(!strcmp(page,"pb626.gestures"))return pb_gesture_settings(verb,n,v);
    if(!strcmp(page,"pb626.ssh-keys")&&!strcmp(verb,"settings-read")){
        if(n==0)return ssh_keys_read("none")&&fflush(stdout)==0?0:1;
        return EXACT("account")&&ssh_account_name(v[1])&&ssh_keys_read(v[1])&&fflush(stdout)==0?0:1;
    }
    if(!strcmp(page,"pb626.wifi-network")){
        if(!strcmp(verb,"settings-read")&&EXACT("network"))return pb_network_read(v[1])&&fflush(stdout)==0?0:1;
        if(!strcmp(verb,"settings-write"))return pb_network_write(n,v)?0:1;
        return 2;
    }
    if(!strcmp(page,"pb626.wifi-settings"))return pb_adapter_settings(verb,n,v);
    if(!strcmp(page,"pb626.macbook"))return pb_macbook_settings(verb,n,v);
    if(!strncmp(page,"pb626.hid-",10))return pb_hid_settings(verb,page,n,v);
    if(!strcmp(verb,"settings-write")||!strcmp(verb,"settings-invoke")){
        char *args[13]={0};
        if(!pb_write_args(page,n,v,!strcmp(verb,"settings-invoke"),args))return 2;
        execv(args[0],args);return 1;
    }
    if(strcmp(verb,"settings-read"))return 2;
    if(n)return 2;
    bool ok=false;
    if(!strcmp(page,"pb626.usb"))ok=pb_usb_read();
    else if(!strcmp(page,"pb626.battery"))ok=pb_battery_read();
    else if(!strcmp(page,"pb626.charging"))ok=pb_charging_read();
    else if(!strcmp(page,"pb626.battery-calibration")){
        const char *lang=g_getenv("LANGUAGE");if(!lang||!*lang)lang=g_getenv("LANG");
        value("notice",lang&&!strncmp(lang,"ru",2)?"После замены АКБ; ёмкость 0 = авто":"After battery replacement; capacity 0 = auto");
        ok=true;
    }
    else if(!strcmp(page,"pb626.usb-wake"))ok=pb_usb_wake_read();
    else if(!strcmp(page,"pb626.solar-light"))ok=pb_solar_read();
    else if(!strcmp(page,"pb626.power-schedule"))ok=pb_schedule_read();
    else if(!strcmp(page,"pb626.eink"))ok=pb_eink_read();
    else if(!strcmp(page,"pb626.led"))ok=pb_led_read();
    else if(remote_proto(page))ok=remote_read(page);
    else if(!strcmp(page,"pb626.diagnostics"))ok=pb_diagnostics_read();
    else if(!strcmp(page,"pb626.applications")){
        char *args[]={PB_PACKAGES,"inventory",NULL};execv(args[0],args);return 1;
    }else return 2;
    return ok&&fflush(stdout)==0?0:1;
}
static bool pb_sensor_self_test(void){
    const char *mode=pb_led_mode("none [heartbeat]","0");
    if(!mode||strcmp(mode,"heartbeat"))return false;
    mode=pb_led_mode("[none] heartbeat","255");
    if(!mode||strcmp(mode,"on"))return false;
    mode=pb_led_mode("[none] heartbeat","0");
    if(!mode||strcmp(mode,"off")||pb_led_mode("none [timer]","255")||
       pb_led_mode("[none]","invalid"))return false;
    g_autofree char *root=g_dir_make_tmp("pb626-sensor-XXXXXX",NULL);
    if(!root)return false;
    g_autofree char *other=g_build_filename(root,"class","thermal","thermal_zone0",NULL);
    g_autofree char *cpu=g_build_filename(root,"class","thermal","thermal_zone7",NULL);
    g_autofree char *hw=g_build_filename(root,"class","hwmon","hwmon5",NULL);
    g_autofree char *ot=g_build_filename(other,"type",NULL),*ov=g_build_filename(other,"temp",NULL);
    g_autofree char *ct=g_build_filename(cpu,"type",NULL),*cv=g_build_filename(cpu,"temp",NULL);
    g_autofree char *ht=g_build_filename(hw,"name",NULL),*hv=g_build_filename(hw,"temp1_input",NULL);
    bool ok=g_mkdir_with_parents(other,0700)==0&&g_mkdir_with_parents(cpu,0700)==0&&g_mkdir_with_parents(hw,0700)==0&&
        g_file_set_contents(ot,"battery\n",-1,NULL)&&g_file_set_contents(ov,"25000\n",-1,NULL)&&
        g_file_set_contents(ct,"cpu-thermal\n",-1,NULL)&&g_file_set_contents(cv,"42000\n",-1,NULL)&&
        g_file_set_contents(ht,"cpu_thermal\n",-1,NULL)&&g_file_set_contents(hv,"43000\n",-1,NULL);
    if(ok){g_autofree char *v=pb_cpu_temperature(root);ok=!strcmp(v,"42000");}
    if(ok){ok=unlink(cv)==0;g_autofree char *v=pb_cpu_temperature(root);ok=ok&&!strcmp(v,"43000");}
    if(ok){ok=unlink(hv)==0;g_autofree char *v=pb_cpu_temperature(root);ok=ok&&!strcmp(v,"-");}
    unlink(ot);unlink(ov);unlink(ct);unlink(cv);unlink(ht);unlink(hv);
    rmdir(other);rmdir(cpu);rmdir(hw);
    g_autofree char *thermal=g_build_filename(root,"class","thermal",NULL),*hwmon=g_build_filename(root,"class","hwmon",NULL),*classdir=g_build_filename(root,"class",NULL);
    rmdir(thermal);rmdir(hwmon);rmdir(classdir);rmdir(root);
    return ok;
}
static int pb_self_test(void){
    if(!pb_sensor_self_test())return 1;
    if(!listed("  one\ttwo\r\nthree  ","two")||listed("one two","tw")||
       listed("one two","one two")||listed("one","")||listed(NULL,"one")||
       listed("one\vtwo","two")||!listed("one\vtwo","one\vtwo"))return 1;
    const char *data="ignored\n\t key \r=  first = value \r\nkey=second\nempty= \t\nother: value";
    g_autofree char *first=property(data,"key",'='),*empty=property(data,"empty",'='),
        *absent=property(data,"missing",'='),*other=property(data,"other",':'),
        *null=property(NULL,"key",'='),*prefix=property("key2=no\nkey=yes","key",'=');
    if(strcmp(first,"first = value")||*empty||*absent||strcmp(other,"value")||
       *null||strcmp(prefix,"yes"))return 1;
    if(strcmp(dpi_value(""),"96")||strcmp(dpi_value("auto"),"96")||
       strcmp(dpi_value("invalid"),"96")||strcmp(dpi_value("144"),"144"))return 1;
    char *args[13]={0};
    char *touch[]={"power","0"},*led[]={"mode","heartbeat"},*usb[]={"mode","MTP"};
    char *wifi[]={"adapter","wlan0","mode","monitor"},*battery[]={"warn-enabled","1","warning","15","shutdown-enabled","0","critical","5"};
    char *eink[]={"gray","photo","depth","16","fast","du","tone","srgb","gamma","1.2","render","mixed"};
    char *ssh[]={"enabled","1"},*package[]={"package","example|1.0|20"},*restart[]={"restart"};
    if(pb_write_args("pb626.touch",2,touch,false,args))return 1;
    if(!pb_write_args("pb626.led",2,led,false,args)||strcmp(args[4],"led")||strcmp(args[5],"heartbeat"))return 1;
    if(!pb_write_args("pb626.usb",2,usb,false,args)||strcmp(args[4],"usb-mode")||strcmp(args[5],"MTP"))return 1;
    if(!pb_write_args("pb626.wifi-mode",4,wifi,false,args)||strcmp(args[4],"wifi-mode")||strcmp(args[6],"monitor"))return 1;
    if(!pb_write_args("pb626.battery",8,battery,false,args)||strcmp(args[4],"battery-settings")||strcmp(args[6],"5")||strcmp(args[7],"1")||strcmp(args[8],"0"))return 1;
    if(!pb_write_args("pb626.eink",12,eink,false,args)||strcmp(args[4],"desktop-display")||strcmp(args[10],"0")||strcmp(args[11],"1")||args[12])return 1;
    char *remote_policy[]={"auto","1","sleep","0","lock","1","indicator","1","count-label","0"},*remote_start[]={"start"};
    if(!pb_write_args("pb626.ssh",10,remote_policy,false,args)||strcmp(args[4],"remote-policy")||strcmp(args[5],"ssh"))return 1;
    if(!pb_write_args("pb626.rdp",1,remote_start,true,args)||strcmp(args[4],"remote-manual")||strcmp(args[5],"rdp"))return 1;
    if(!pb_write_args("pb626.applications",2,package,false,args)||strcmp(args[2],PB_PACKAGES)||strcmp(args[3],"remove"))return 1;
    if(!pb_write_args("pb626.eink",1,restart,true,args)||strcmp(args[4],"restart-desktop")||args[5])return 1;
    char *calibrate[]={"reset"};
    if(!pb_write_args("pb626.battery-calibration",1,calibrate,true,args)||
       strcmp(args[4],"battery-health-reset")||args[5]||
       pb_write_args("pb626.battery-calibration",1,calibrate,false,args)||
       pb_write_args("pb626.battery-calibration",1,restart,true,args))return 1;
    touch[1]="unknown";battery[7]="20";wifi[1]="../wlan0";eink[11]="unknown";usb[1]="invalid";
    if(pb_write_args("pb626.touch",2,touch,false,args)||pb_write_args("pb626.battery",8,battery,false,args)||
       pb_write_args("pb626.wifi-mode",4,wifi,false,args)||pb_write_args("pb626.eink",12,eink,false,args)||
       pb_write_args("pb626.usb",2,usb,false,args)||pb_write_args("pb626.restart",1,restart,true,args)||
       pb_write_args("pb626.diagnostics",2,ssh,false,args))return 1;
    char raw[]="mmcblk0p1 1G ext4 /media/My\\x20card";
    const char *mount=storage_mountpoint(raw,3);
    if(!mount||strcmp(mount,"/media/My\\x20card")||storage_mountpoint("incomplete",3))return 1;
    storage_unescape(raw);
    if(strcmp(raw,"mmcblk0p1 1G ext4 /media/My card"))return 1;
    mount=storage_mountpoint("mmcblk0p1 1G  ",3);
    if(!mount||*mount)return 1;
    puts("PB626 fixed settings commands: OK");return 0;
}

int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--pb626-self-test"))return pb_macbook_self_test()?pb_self_test():1;
    if(argc==4&&!strcmp(argv[1],"--list-files")){
        if(!*argv[3]||strlen(argv[3])>63||strspn(argv[3],"abcdefghijklmnopqrstuvwxyz0123456789,")!=strlen(argv[3]))return 2;
        KsField f={.type=KS_FILE,.suffixes=argv[3]};
        if(!ks_file_list(&f,argv[2]))return 1;
        for(int i=0;i<f.option_count;i++)printf("%s\t%s\t%s\n",f.options[i].directory?"dir":"file",f.options[i].id,f.options[i].label);
        ks_file_close(&f);return fflush(stdout)==0?0:1;
    }
    if(argc==2&&!strcmp(argv[1],"--apply-xkb"))return restore_xkb()?0:1;
    if(argc==2&&!strcmp(argv[1],"--apply-dpi")){
        g_autofree char *saved=pref("application-dpi");
        return dpi_apply(dpi_value(saved)) ? 0 : 1;
    }
    if(argc==3&&g_str_has_suffix(argv[0],"poweroff-frame")){
        int w,h;return integer(argv[1],1,4096,&w)&&integer(argv[2],1,4096,&h)&&frame(w,h)?0:1;
    }
    if(argc<3)return 2;
    const char *page=argv[2];int n=argc-3;char **v=argv+3;
    if(!strncmp(page,"pb626.",6))return pb_settings(argv[1],page,n,v);
    bool read=!strcmp(argv[1],"settings-read"),write=!strcmp(argv[1],"settings-write"),ok=false;
    if(read&&n==0){
        if(!strcmp(page,"kaarne.keyboard"))ok=keyboard_read();
        else if(!strcmp(page,"kaarne.clock"))ok=clock_read();
        else if(!strcmp(page,"kaarne.identity"))ok=identity_read();
        else if(!strcmp(page,"kaarne.cpu"))ok=cpu(false,NULL);
        else if(!strcmp(page,"kaarne.storage"))ok=storage_read();
        else if(!strcmp(page,"kaarne.dpi")){
            g_autofree char *saved=pref("application-dpi");
            value("dpi",dpi_value(saved));
            ok=true;
        }
        else if(!strcmp(page,"kaarne.icons"))ok=icon_read();
        else if(!strcmp(page,"kaarne.font"))ok=font_read();
        else if(!strcmp(page,"kaarne.about"))ok=about();
        else if(!strcmp(page,"kaarne.actions")){option("action","none","No action");system_options("action",true);value("action","none");ok=true;}
        else if(!strcmp(page,"kaarne.wifi"))ok=pb_wifi_read(NULL,false);
        else if(!strcmp(page,"kaarne.profiles"))ok=pb_profiles_read(NULL);
        else if(!strcmp(page,"kaarne.buttons"))ok=buttons_read(false);
        else if(!strcmp(page,"kaarne.powerkey"))ok=buttons_read(true);
        else if(!strcmp(page,"kaarne.poweroff")){value("path","");value("rotation","0");number("zoom",100);number("x",50);number("y",50);value("operation","none");ok=true;}
    }else if(read&&n==2){
        if(!strcmp(page,"kaarne.wifi")&&EXACT("station"))ok=pb_wifi_read(v[1],false);
        else if(!strcmp(page,"kaarne.profiles")&&EXACT("profile"))ok=pb_profiles_read(v[1]);
    }else if(read&&!strcmp(page,"kaarne.wifi")&&EXACT("station","scan")&&!strcmp(v[3],"1")){
        ok=pb_wifi_read(v[1],true);
    }else if(write){
        if(!strcmp(page,"kaarne.keyboard"))ok=keyboard_write(n,v);
        else if(!strcmp(page,"kaarne.clock"))ok=clock_write(n,v);
        else if(!strcmp(page,"kaarne.identity")&&EXACT("hostname")&&*v[1]&&strlen(v[1])<=63&&v[1][0]!='-'&&v[1][strlen(v[1])-1]!='-'&&strspn(v[1],"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")==strlen(v[1]))ok=system_set("hostname",v[1]);
        else if(!strcmp(page,"kaarne.cpu")&&EXACT("governor"))ok=cpu(true,v[1]);
        else if(!strcmp(page,"kaarne.storage")&&EXACT("device","operation"))ok=storage_write(v[1],v[3]);
        else if(!strcmp(page,"kaarne.storage")&&EXACT("automount")&&listed("0 1",v[1])){const char *adapter=getenv("KAARNE_PLATFORM");ok=adapter&&*adapter&&DO(adapter,"sd-automount-set",v[1]);}
        else if(!strcmp(page,"kaarne.dpi")&&EXACT("dpi")&&(dpi_valid(v[1])||!strcmp(v[1],"auto"))){
            const char *dpi=dpi_value(v[1]);
            g_autofree char *old=RUN("xrdb","-query"),*p=g_strdup_printf("%s\n",dpi);
            if(old){
                ok=dpi_apply(dpi)&&save("application-dpi",p);
                if(!ok&&!execv_ok((const char *const[]){"xrdb","-nocpp","-load",NULL},old))return 3;
            }
        }
        else if(!strcmp(page,"kaarne.icons")&&EXACT("theme"))ok=icon_write(v[1]);
        else if(!strcmp(page,"kaarne.font")&&EXACT("path","operation","family"))ok=font_write(v[1],v[3],v[5]);
        else if(!strcmp(page,"kaarne.actions")&&EXACT("action")&&platform()&&allowed_system(v[1],true))ok=DO(platform(),"button-action",v[1]);
        else if(!strcmp(page,"kaarne.wifi"))ok=wifi_write(n,v);
        else if(!strcmp(page,"kaarne.profiles"))ok=pb_profiles_write(n,v);
        else if(!strcmp(page,"kaarne.buttons"))ok=buttons_write(n,v,false);
        else if(!strcmp(page,"kaarne.powerkey"))ok=buttons_write(n,v,true);
        else if(!strcmp(page,"kaarne.poweroff"))ok=image_write(n,v);
    }
    return ok?0:uncertain?3:1;
}
