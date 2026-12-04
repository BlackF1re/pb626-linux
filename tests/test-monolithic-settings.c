/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "settings-provider.h"
#include <assert.h>
#include <string.h>
int main(void){
    KsCatalog *c=ks_builtin(false);assert(c&&c->count==32);
    const char *ids[]={"pb626.usb","pb626.wifi-mode","pb626.battery","pb626.eink","pb626.led","pb626.touch","pb626.ssh","pb626.diagnostics","pb626.applications"};
    const int fields[]={6,2,2,7,1,2,1,10,3};
    for(int i=0;i<9;i++){int j=ks_find(c,ids[i]);assert(j>=0&&c->pages[j]->count==fields[i]);}
    assert(ks_find(c,"kaarne.keyboard")>=0&&ks_find(c,"pb626.restart")<0);
    KsPage *u=c->pages[ks_find(c,"pb626.usb")];
    const char *hid="value\tmode\tHID\nvalue\ttablet\tUnavailable\n";
    assert(ks_state(u,hid,strlen(hid))&&ks_visible(u,1)&&ks_visible(u,5));
    const char *charge="value\tmode\tCharge\nvalue\ttablet\tUnavailable\n";
    assert(ks_state(u,charge,strlen(charge))&&!ks_visible(u,1)&&!ks_visible(u,5));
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
    assert(ks_find(c,"pb626.charging")<ks_find(c,"pb626.battery"));
    assert(!strcmp(c->pages[ks_find(c,"pb626.ssh")]->parent,"network"));
    p=c->pages[ks_find(c,"pb626.solar-light")];assert(p->count==4);
    state="value\tenabled\t0\nvalue\tlatitude\t55.0\nvalue\tlongitude\t83.0\nvalue\tlevel\t30\n";
    assert(ks_state(p,state,strlen(state)));
    assert(ks_visible(p,0)&&!ks_visible(p,1)&&!ks_visible(p,2)&&!ks_visible(p,3));
    p->fields[0].draft=1;
    assert(ks_visible(p,1)&&ks_visible(p,2)&&ks_visible(p,3));
    assert(!strcmp(p->fields[1].input,"55.0"));
    p=c->pages[ks_find(c,"pb626.usb-wake")];assert(p->autosave);
    p=c->pages[ks_find(c,"pb626.power-schedule")];assert(p->count==3);
    state="value\tenabled\t0\nvalue\ttime\t23:00\nvalue\tpoweron\tNot supported\n";
    assert(ks_state(p,state,strlen(state))&&!ks_visible(p,1)&&ks_visible(p,2));
    p->fields[0].draft=1;assert(ks_visible(p,1)&&!strcmp(p->fields[1].input,"23:00"));
    ks_free(c);return 0;
}
