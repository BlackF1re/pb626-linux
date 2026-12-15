/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "settings-provider.h"
#include <assert.h>
#include <string.h>
int main(void){
    KsCatalog *c=ks_builtin(false);assert(c&&c->count==54);
    const char *ids[]={"pb626.usb","pb626.wifi-settings","pb626.battery","pb626.eink","pb626.led","pb626.ssh","pb626.diagnostics","pb626.applications"};
    const int fields[]={11,8,2,7,1,15,11,3};
    for(int i=0;i<8;i++){int j=ks_find(c,ids[i]);assert(j>=0&&c->pages[j]->count==fields[i]);}
    assert(ks_find(c,"kaarne.keyboard")>=0&&ks_find(c,"pb626.restart")<0);
    int about=ks_find(c,"kaarne.about");
    const char *system_info="value\tversion\t0.2.1\nvalue\tos\tDebian GNU/Linux 13 (trixie)\n"
        "value\tbuild\t00898ee2be3e\nvalue\truntime-version\t0.3+1007+git00898ee2be3e\n"
        "value\tkernel\t7.2.0-pb626-gfacc87117511-dirty\nvalue\tsession\tX11\n";
    assert(about>=0&&c->pages[about]->count==6&&ks_state(c->pages[about],system_info,strlen(system_info)));
    int gestures=ks_find(c,"pb626.gestures");assert(gestures>=0&&c->pages[gestures]->count==9&&!strcmp(c->pages[gestures]->parent,"input"));
    int storage_index=ks_find(c,"kaarne.storage");assert(storage_index>=0);
    KsPage *storage=c->pages[storage_index];
    assert(storage->count==2&&!strcmp(storage->fields[0].id,"device")&&!*storage->confirm);
    const char *devices="option\tdevice\tnone\tNone\noption\tdevice\t/dev/mmcblk0p1\tSD\nstorage-meta\tdevice\t/dev/mmcblk0p1\t1\noption\tdevice\t/dev/mmcblk1\tUnknown\ndisabled\tdevice\t/dev/mmcblk1\nvalue\tdevice\tnone\nvalue\tautomount\t1\n";
    assert(ks_state(storage,devices,strlen(devices)));
    assert(storage->fields[0].options[1].storage&&storage->fields[0].options[1].mounted);
    assert(storage->fields[0].options[2].disabled&&!storage->fields[0].options[2].storage);
    assert(!ks_changed(storage)&&storage->fields[0].draft==0);
    KsPage *u=c->pages[ks_find(c,"pb626.usb")];
    const char *hid="value\tmode\tHID\nvalue\ttablet\tUnavailable\nvalue\tconsole-parameters\t115200 8N1\nvalue\tmtp-home\t—\nvalue\tmtp-card\t—\nvalue\tdefault-mode\tConsole\nvalue\ttether-parameters\t—\n";
    assert(ks_state(u,hid,strlen(hid))&&ks_visible(u,1)&&ks_visible(u,5));
    const char *charge="value\tmode\tCharge\nvalue\ttablet\tUnavailable\nvalue\tconsole-parameters\t115200 8N1\nvalue\tmtp-home\t—\nvalue\tmtp-card\t—\nvalue\tdefault-mode\tConsole\nvalue\ttether-parameters\t—\n";
    assert(ks_state(u,charge,strlen(charge))&&!ks_visible(u,1)&&!ks_visible(u,5)&&!ks_visible(u,10));
    u->fields[0].draft=3;ks_apply_conditions(u);assert(ks_visible(u,10)&&!ks_visible(u,1));
    const char *unknown="value\tmode\tUnknown\nvalue\ttablet\tUnavailable\nvalue\tconsole-parameters\t115200 8N1\nvalue\tmtp-home\t—\nvalue\tmtp-card\t—\nvalue\tdefault-mode\tConsole\nvalue\ttether-parameters\t—\ndisabled\tmode\tUnknown\n";
    assert(ks_state(u,unknown,strlen(unknown))&&!ks_visible(u,1));
    assert(u->fields[0].actual==5&&u->fields[0].options[5].disabled&&ks_valid(&u->fields[0],1));
    KsPage *p=c->pages[ks_find(c,"pb626.eink")];assert(p->autosave&&p->restart_field==7&&!ks_visible(p,6));
    const char *state="value\tgray\tphoto\nvalue\tdepth\t16\nvalue\tfast\tdu\nvalue\ttone\tsrgb\nvalue\tgamma\t1.2\nvalue\trender\tmixed\n";
    assert(ks_state(p,state,strlen(state)));
    assert(ks_find(c,"pb626.touch")<0);
    p=c->pages[ks_find(c,"pb626.wifi-settings")];assert(p->refresh_field==1&&!p->section&&p->autosave);
    p=c->pages[ks_find(c,"pb626.applications")];assert(*p->confirm&&p->fields[0].dynamic);
    p=c->pages[ks_find(c,"pb626.charging")];assert(p->count==12&&*p->confirm);
    assert(!strcmp(p->fields[8].id,"usable-capacity")&&!strcmp(p->fields[9].id,"health"));
    state="value\tmode\tlimit\nvalue\tlimit\t80\nvalue\tnominal\t1500\nvalue\tactual\tCharging\nvalue\tremaining\t~2 h\nvalue\truntime\t-\nvalue\tsource\t-\nvalue\tresistance\t-\nvalue\tusable-capacity\t920 / 1500 mAh\nvalue\thealth\t61% (2 obs.)\nvalue\tusb-current\t230 mA\nvalue\tbattery-current\t+0 mA\n";
    assert(ks_state(p,state,strlen(state))&&ks_visible(p,1));
    assert(ks_find(c,"pb626.charging")<ks_find(c,"pb626.battery"));
    p=c->pages[ks_find(c,"pb626.battery-calibration")];
    assert(p->count==2&&*p->confirm&&!strcmp(p->parent,"power")&&p->fields[1].type==KS_ACTION);
    state="value\tnotice\tAfter battery replacement\n";
    assert(ks_state(p,state,strlen(state)));
    p=c->pages[ks_find(c,"pb626.ssh")];assert(!strcmp(p->parent,"pb626.remote-access"));
    assert(!strcmp(c->pages[ks_find(c,"pb626.remote-access")]->parent,"root"));
    KsPage *rdp=c->pages[ks_find(c,"pb626.rdp")];assert(!strcmp(rdp->parent,"pb626.remote-access")&&rdp->count==15&&rdp->autosave);
    state="value\tstatus\tActive\nvalue\twanted\t1\nvalue\tauto\t1\nvalue\tsleep\t0\nvalue\taddress\t192.168.1.42:22\nvalue\tauth\tSystem account\nvalue\tcount\t1\nvalue\tusers\troot\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tHome\nvalue\tindicator\t1\nvalue\tcount-label\t0\n";
    assert(ks_state(p,state,strlen(state))&&p->fields[1].type==KS_STATUS);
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
    p=c->pages[ks_find(c,"pb626.macbook")];
    assert(p->refresh_field==1&&!strcmp(p->parent,"pb626.wifi-settings"));
    state="option\tentry\tlist\tMAC addresses\noption\tentry\tnew\tAdd address\noption\tentry\t02:aa:bb:cc:dd:01\tHome — 02:aa:bb:cc:dd:01\nvalue\tentry\tnew\nvalue\toperation\tsave\ndisabled\toperation\tdelete\nvalue\taddress\t\nvalue\tname\t\n";
    assert(ks_state(p,state,strlen(state)));
    assert(p->fields[0].option_count==3&&p->fields[0].draft==1);
    assert(!strcmp(p->fields[0].options[0].id,"list"));
    assert(!strcmp(p->fields[0].options[1].id,"new"));
    assert(!strcmp(p->fields[0].options[2].id,"02:aa:bb:cc:dd:01"));
    assert(p->fields[1].options[1].disabled);
    state="option\tentry\tlist\tMAC addresses\noption\tentry\tnew\tAdd address\noption\tentry\t02:aa:bb:cc:dd:01\tHome\nvalue\tentry\tlist\nvalue\toperation\tsave\ndisabled\toperation\tdelete\nvalue\taddress\t\nvalue\tname\t\n";
    assert(ks_state(p,state,strlen(state))&&p->fields[0].draft==0);
    p=c->pages[ks_find(c,"kaarne.profiles")];assert(p->count==11);
    state="option\tprofile\tnone\tNone\nvalue\tprofile\tnone\nvalue\toperation\tconfigure\nvalue\tmethod\tauto\nvalue\taddress\t\nvalue\tgateway\t\nvalue\tdns\t\noption\tmac\tnone\tNone\noption\tmac\t02:aa:bb:cc:dd:01\tHome — 02:aa:bb:cc:dd:01\nvalue\tmac-mode\tstable\nvalue\tmac\tnone\nvalue\tssh\t1\nvalue\trdp\t0\nvalue\trdp-eligible\t1\n";
    assert(ks_state(p,state,strlen(state))&&!ks_visible(p,7));
    p->fields[6].draft=3;assert(ks_visible(p,7)&&ks_interactive(p,7));
    p->fields[1].draft=5;assert(ks_visible(p,8)&&ks_visible(p,9)&&ks_interactive(p,9)&&!ks_visible(p,10));
    p->fields[10].status[0]='0';assert(!ks_interactive(p,9));
    p=c->pages[ks_find(c,"pb626.wifi-settings")];
    state="option\tadapter\twlan0\twlan0\nvalue\tadapter\twlan0\nvalue\tstatus\tConnected\nvalue\tmonitor\t0\nvalue\tfrequency\t2412 MHz\nvalue\tinterval\t15\nvalue\tthreshold\t-90\n";
    assert(ks_state(p,state,strlen(state))&&p->fields[5].draft==-90&&ks_interactive(p,2));
    assert(ks_find(c,"pb626.wifi-scan")<0&&ks_find(c,"pb626.wifi-mode")<0);
    assert(!strcmp(c->pages[ks_find(c,"kaarne.profiles")]->parent,p->id));
    p=c->pages[ks_find(c,"kaarne.wifi")];
    state="option\tstation\twlan0\tWi-Fi\nvalue\tstation\twlan0\noption\tnetwork\tnone\tNone\noption\tnetwork\tstrong\tStrong\nwifi-meta\tnetwork\tstrong\t-4800\t0\t1\nvalue\tnetwork\tnone\nvalue\toperation\tnone\nvalue\tscan-interval\t15\n";
    assert(ks_state(p,state,strlen(state))&&p->fields[1].options[1].wifi&&p->fields[1].options[1].strength==-4800&&p->fields[1].options[1].saved);
    p=c->pages[ks_find(c,"pb626.wifi-network")];assert(p->count==22);
    state="option\tnetwork\t/net/connman/iwd/test\tTest\nvalue\tnetwork\t/net/connman/iwd/test\nvalue\ttitle\tTest\nvalue\tstate\tnew-psk\nvalue\tstatus\tNot connected\nvalue\trate\t-\nvalue\tfrequency\t-\nvalue\tsecurity\tWPA-Personal\nvalue\tsignal\t-70 dBm\nvalue\tmethod\tauto\nvalue\taddress\t\nvalue\tgateway\t\nvalue\tdns\t\nvalue\tmac-mode\tstable\noption\tmac\tnone\tNone\noption\tmac\t02:aa:bb:cc:dd:01\tHome — 02:aa:bb:cc:dd:01\nvalue\tmac\tnone\nvalue\tautoconnect\t1\nvalue\tadvanced\t0\nvalue\toperation\tnone\nvalue\teditable\t1\nvalue\tssh\t0\nvalue\trdp\t0\nvalue\trdp-eligible\t1\n";
    assert(ks_state(p,state,strlen(state))&&ks_visible(p,8)&&ks_visible(p,9)&&!ks_visible(p,10)&&!ks_visible(p,14)&&ks_visible(p,19)&&ks_visible(p,20)&&ks_interactive(p,20)&&!ks_visible(p,21));
    p->fields[21].status[0]='0';assert(ks_visible(p,20)&&!ks_interactive(p,20));
    p->fields[9].draft=1;p->fields[13].draft=2;
    assert(ks_visible(p,10)&&ks_visible(p,11)&&ks_visible(p,12)&&ks_visible(p,14));
    ks_free(c);return 0;
}
