/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "settings-provider.h"
#include <assert.h>
#include <string.h>
int main(void){
    KsCatalog *c=ks_builtin(false);assert(c&&c->count==28);
    const char *ids[]={"pb626.usb","pb626.wifi-mode","pb626.battery","pb626.eink","pb626.led","pb626.touch","pb626.ssh","pb626.diagnostics","pb626.applications"};
    const int fields[]={1,2,2,7,1,2,1,10,3};
    for(int i=0;i<9;i++){int j=ks_find(c,ids[i]);assert(j>=0&&c->pages[j]->count==fields[i]);}
    assert(ks_find(c,"kaarne.keyboard")>=0&&ks_find(c,"pb626.restart")<0);
    KsPage *p=c->pages[ks_find(c,"pb626.eink")];assert(p->autosave&&p->restart_field==7&&!ks_visible(p,6));
    const char *state="value\tgray\tphoto\nvalue\tdepth\t16\nvalue\tfast\tdu\nvalue\ttone\tsrgb\nvalue\tgamma\t1.2\nvalue\trender\tmixed\n";
    assert(ks_state(p,state,strlen(state)));
    p=c->pages[ks_find(c,"pb626.touch")];assert(*p->confirm&&p->autosave);
    state="value\tcontacts\t2\noption\tpower\t0\tOff\noption\tpower\t1\tOn\nvalue\tpower\t1\n";
    assert(ks_state(p,state,strlen(state))&&p->fields[1].actual==1);
    p=c->pages[ks_find(c,"pb626.wifi-mode")];assert(p->refresh_field==1&&*p->confirm);
    p=c->pages[ks_find(c,"pb626.applications")];assert(*p->confirm&&p->fields[0].dynamic);
    p=c->pages[ks_find(c,"pb626.charging")];assert(p->count==6&&*p->confirm);
    state="value\tmode\tlimit\nvalue\tlimit\t80\nvalue\tnominal\t1500\nvalue\tactual\tCharging\nvalue\tremaining\t~2 h\nvalue\tresistance\t-\n";
    assert(ks_state(p,state,strlen(state))&&ks_visible(p,1));
    p=c->pages[ks_find(c,"pb626.solar-light")];assert(p->count==4);
    p=c->pages[ks_find(c,"pb626.usb-wake")];assert(p->autosave);
    p=c->pages[ks_find(c,"pb626.power-schedule")];assert(p->count==3);
    ks_free(c);return 0;
}
