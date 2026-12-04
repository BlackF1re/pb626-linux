/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "settings-provider.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static void check_command(const KsPage *p,const char *op,const char *value){
    char *args[7]={0};
    assert(p->native_command(p,-1,args,7));
    assert(!strcmp(args[0],"/usr/bin/doas")&&!strcmp(args[1],"-n"));
    assert(!strcmp(args[2],"/usr/libexec/pb626/button-actions/control"));
    assert(!strcmp(args[3],"operation")&&!strcmp(args[4],op)&&!strcmp(args[5],value)&&!args[6]);
    assert(!p->native_command(p,-1,args,6)&&!p->native_command(p,0,args,7));
}
int main(void){
    KsCatalog *c=calloc(1,sizeof *c);assert(c);
    kaarne_platform_register(c,false);
    assert(c->count==2);
    int i=ks_find(c,"pb626.touch");assert(i>=0);
    KsPage *touch=c->pages[i];assert(touch->native_read&&touch->autosave&&*touch->confirm&&!touch->provider);
    assert(touch->count==2&&touch->fields[1].type==KS_SWITCH);
    touch->fields[1].draft=0;check_command(touch,"touch-set","0");
    touch->fields[1].draft=1;check_command(touch,"touch-set","1");
    char *args[7]={0};touch->fields[1].draft=2;assert(!touch->native_command(touch,-1,args,7));
    i=ks_find(c,"pb626.led");assert(i>=0);KsPage *led=c->pages[i];
    assert(led->count==1&&led->fields[0].option_count==3&&!led->provider);
    const char *modes[]={"heartbeat","on","off"};
    for(int v=0;v<3;v++){led->fields[0].draft=v;check_command(led,"led",modes[v]);}
    led->fields[0].draft=-1;assert(!led->native_command(led,-1,args,7));
    ks_free(c);return 0;
}
