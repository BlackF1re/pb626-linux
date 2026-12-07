/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "battery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void path(char out[512],const char *root,const char *name){
    int n=snprintf(out,512,"%s/%s",root,name);
    assert(n>0&&n<512);
}
static void set(const char *root,const char *name,const char *value){
    char p[512];path(p,root,name);
    FILE *f=fopen(p,"w");assert(f);
    assert(fputs(value,f)>=0);assert(!fclose(f));
}
static void check(const char *root,int percent,BatteryStatus status){
    Battery b=battery_read(root);
    assert(b.percent==percent&&b.status==status);
}
int main(void){
    char unknown[16];battery_label((Battery){.percent=-1,.status=BAT_UNKNOWN},unknown);
    assert(!strcmp(unknown,"—"));
    char root[]="/tmp/pb626-battery-ui-XXXXXX",p[512];
    assert(mkdtemp(root));
    path(p,root,"axp20x-battery");assert(!mkdir(p,0700));
    path(p,root,"axp20x-usb");assert(!mkdir(p,0700));
    const char *names[]={"axp20x-battery/type","axp20x-battery/present",
        "axp20x-battery/capacity","axp20x-battery/status",
        "axp20x-battery/charge_behaviour","axp20x-battery/current_now","axp20x-usb/online"};
    set(root,names[0],"Battery\n");set(root,names[1],"1\n");
    set(root,names[2],"100\n");set(root,names[3],"Full\n");
    set(root,names[4],"[auto] inhibit-charge\n");set(root,names[5],"0\n");set(root,names[6],"1\n");
    check(root,100,BAT_FULL);
    set(root,names[4],"auto [inhibit-charge]\n");check(root,100,BAT_OTHER);
    set(root,names[3],"Charging\n");check(root,100,BAT_OTHER);
    set(root,names[4],"[auto] inhibit-charge\n");check(root,100,BAT_CHARGING);
    set(root,names[3],"Full\n");set(root,names[2],"99\n");check(root,99,BAT_OTHER);
    set(root,names[2],"100\n");set(root,names[5],"-12000\n");check(root,100,BAT_OTHER);
    set(root,names[5],"0\n");set(root,names[6],"0\n");check(root,100,BAT_OTHER);
    set(root,names[6],"1\n");check(root,100,BAT_FULL);
    assert(battery_read(root).online);
    set(root,names[5],"-500");assert(battery_read(root).online);
    set(root,names[5],"invalid");assert(battery_read(root).online);
    set(root,names[5],"50000");assert(battery_read(root).online);
    set(root,names[6],"0");assert(!battery_read(root).online);
    for(size_t i=0;i<sizeof names/sizeof names[0];i++){path(p,root,names[i]);assert(!unlink(p));}
    path(p,root,"axp20x-battery");assert(!rmdir(p));path(p,root,"axp20x-usb");assert(!rmdir(p));assert(!rmdir(root));
    puts("PB626 battery status regression: OK");return 0;
}
