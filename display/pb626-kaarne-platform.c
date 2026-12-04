/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Compiled into the unprivileged Kaarne shell; root operations remain in
 * the existing authorized controller. No provider subprocess for these pages. */
#define _POSIX_C_SOURCE 200809L
#include "settings-provider.h"
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool read_attr(const char *path,char *buf,size_t size){
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if(fd<0)return false;
    ssize_t n;
    do n=read(fd,buf,size-1);while(n<0&&errno==EINTR);
    close(fd);
    if(n<=0||(size_t)n>=size-1)return false;
    buf[n]=0;return true;
}
static int touch_state(void){
    glob_t paths={0};int state=-1;
    if(glob("/sys/bus/i2c/drivers/ektf2227/*/touch_enabled",GLOB_NOSORT,NULL,&paths)==0&&paths.gl_pathc==1){
        char buf[8];
        if(read_attr(paths.gl_pathv[0],buf,sizeof buf)){
            if(!strcmp(buf,"0\n")||!strcmp(buf,"0"))state=0;
            if(!strcmp(buf,"1\n")||!strcmp(buf,"1"))state=1;
        }
    }
    globfree(&paths);return state;
}
static int direct_contacts(Display *d){
    int opcode,event,error,major=2,minor=2,count=0,maximum=0;
    if(!d||!XQueryExtension(d,"XInputExtension",&opcode,&event,&error)||
       XIQueryVersion(d,&major,&minor)!=Success||major<2||(major==2&&minor<2))return 0;
    XIDeviceInfo *devices=XIQueryDevice(d,XIAllDevices,&count);
    if(!devices)return 0;
    for(int i=0;i<count;i++)for(int j=0;j<devices[i].num_classes;j++){
        XIAnyClassInfo *info=devices[i].classes[j];
        if(info->type!=XITouchClass)continue;
        XITouchClassInfo *touch=(XITouchClassInfo *)info;
        if(touch->mode==XIDirectTouch&&touch->num_touches>maximum)maximum=touch->num_touches;
    }
    XIFreeDeviceInfo(devices);return maximum;
}
static bool touch_read(KsPage *p,void *display){
    int state=touch_state();
    if(state<0)return false;
    char contacts[32];int n=direct_contacts(display);
    if(n>0)snprintf(contacts,sizeof contacts,"%d",n);else strcpy(contacts,"-");
    p->fields[1].actual=state;
    return ks_native_status(&p->fields[0],contacts);
}
static bool board_command(char **args,size_t cap,char *operation,char *value){
    if(cap<7)return false;
    args[0]="/usr/bin/doas";args[1]="-n";
    args[2]="/usr/libexec/pb626/button-actions/control";
    args[3]="operation";args[4]=operation;args[5]=value;args[6]=NULL;
    return true;
}
static bool touch_command(const KsPage *p,int field,char **args,size_t cap){
    int value=p->fields[1].draft;
    return field==-1&&(value==0||value==1)&&board_command(args,cap,"touch-set",value?"1":"0");
}
static bool led_read(KsPage *p,void *display){
    (void)display;
    char trigger[4096],brightness[32];
    if(read_attr("/sys/class/leds/led/trigger",trigger,sizeof trigger)&&strstr(trigger,"[heartbeat]")){
        p->fields[0].actual=0;return true;
    }
    if(!read_attr("/sys/class/leds/led/brightness",brightness,sizeof brightness))return false;
    char *end;errno=0;long value=strtol(brightness,&end,10);
    if(errno||end==brightness||value<0||(*end&&strcmp(end,"\n")))return false;
    p->fields[0].actual=value>0?1:2;return true;
}
static bool led_command(const KsPage *p,int field,char **args,size_t cap){
    int value=p->fields[0].draft;
    char *modes[]={"heartbeat","on","off"};
    return field==-1&&value>=0&&value<3&&board_command(args,cap,"led",modes[value]);
}
void kaarne_platform_register(KsCatalog *catalog,bool ru){
    KsField touch_fields[]={
        {.id="contacts",.label=ru?"Максимум прямых касаний по данным X11":"Maximum direct-touch contacts reported by X11",.type=KS_STATUS},
        {.id="power",.label=ru?"Питание тачскрина":"Touchscreen power",.type=KS_SWITCH}
    };
    KsPage touch={.id="pb626.touch",.label=ru?"Тачскрин":"Touchscreen",.slot="-",.parent="input",
        .icon="input-keyboard",.group=2,.autosave=true,.count=2,.fields=touch_fields,
        .confirm=ru?"Изменить питание тачскрина? Отключай его только при наличии физической кнопки для обратного включения.":
                    "Change touchscreen power? Turn it off only if a physical button can turn it back on.",
        .native_read=touch_read,.native_command=touch_command};
    if(!ks_register_native(catalog,&touch))fprintf(stderr,"pb626: compiled touchscreen page unavailable\n");
    KsOption led_options[]={
        {.id="heartbeat",.label=ru?"Пульсация":"Heartbeat"},
        {.id="on",.label=ru?"Включён":"On"},
        {.id="off",.label=ru?"Выключен":"Off"}
    };
    KsField led_fields[]={{.id="mode",.label=ru?"Режим светодиода":"LED mode",.type=KS_CHOICE,
                           .options=led_options,.option_count=3}};
    KsPage led={.id="pb626.led",.label=ru?"Индикатор питания":"Power indicator",.slot="-",.parent="power",
        .icon="display-brightness",.confirm="",.group=0,.autosave=true,.count=1,.fields=led_fields,
        .native_read=led_read,.native_command=led_command};
    if(!ks_register_native(catalog,&led))fprintf(stderr,"pb626: compiled LED page unavailable\n");
}
