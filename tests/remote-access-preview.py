#!/usr/bin/env python3
"""Render only the remote-access navigation and explicit RDP fixture states.
The test harness uses the original Kaarne draw routines. No synthetic pixels.
"""
import sys
from pathlib import Path
p=Path(sys.argv[1])/"tests/export-shell.c"
s=p.read_text()
anchor="        for(int theme=0;theme<3;theme++){"
assert s.count(anchor)==1
body=r'''
        s->theme=0;apply_theme(s);s->quick=0;s->view=SETTINGS;
        s->app_page=0;body(s);panels(s);
        int last=body_page_max;
        for(int j=0;j<=last;j++){s->app_page=j;body(s);review_snapshot(s,"01-settings",j);}
        int wi=ks_find(catalog,"kaarne.wifi");assert(wi>=0);
        catalog->current=wi;KsPage *wp=catalog->pages[wi];
        const char *wifi_state="option\tstation\twlan0\tWi-Fi\nvalue\tstation\twlan0\noption\tnetwork\tnone\tNone\noption\tnetwork\thome\tДом\nwifi-meta\tnetwork\thome\t-4800\t1\t1\noption\tnetwork\tmobile\tТелефон\nwifi-meta\tnetwork\tmobile\t-6200\t0\t1\noption\tnetwork\tguest\tGuest\nwifi-meta\tnetwork\tguest\t-7100\t0\t0\nvalue\tnetwork\tnone\nvalue\toperation\tnone\nvalue\tscan-interval\t15\n";
        assert(ks_state(wp,wifi_state,strlen(wifi_state)));
        s->wifi_enabled=1;s->wifi=1;s->view=EXT_SETTINGS_VIEW;s->app_page=0;body(s);panels(s);
        last=body_page_max;
        for(int j=0;j<=last;j++){s->app_page=j;body(s);review_snapshot(s,"02-wifi",j);}
        const struct {const char *id,*name,*state;} remote_cases[]={
            {"pb626.remote-access","03-remote-access",""},
            {"pb626.ssh","04-ssh-on","value\tstatus\tАктивна\nvalue\twanted\t1\nvalue\tauto\t1\nvalue\tsleep\t0\nvalue\taddress\t192.168.1.42:22\nvalue\tauth\tСистемная учётная запись\nvalue\tcount\t2\nvalue\tusers\troot,reader\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
            {"pb626.rdp","05-rdp-on","value\tstatus\tАктивна\nvalue\twanted\t1\nvalue\tauto\t0\nvalue\tsleep\t1\nvalue\taddress\t192.168.1.42:3389\nvalue\tauth\tPIN блокировки\nvalue\tcount\t1\nvalue\tusers\treader\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
            {"pb626.rdp","06-rdp-off","value\tstatus\tОстановлена\nvalue\twanted\t0\nvalue\tauto\t0\nvalue\tsleep\t1\nvalue\taddress\t—\nvalue\tauth\tPIN блокировки\nvalue\tcount\t0\nvalue\tusers\treader\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
            {"pb626.rdp","07-rdp-no-pin","value\tstatus\tНе настроен PIN\nvalue\twanted\t0\nvalue\tauto\t0\nvalue\tsleep\t1\nvalue\taddress\t—\nvalue\tauth\tНастроить PIN блокировки\nvalue\tcount\t0\nvalue\tusers\treader\nvalue\tcan-start\t0\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
            {"pb626.ssh-networks","08-ssh-networks","option\tentry\tnone\t—\noption\tentry\t0:1111111111111111111111111111111111111111111111111111111111111111\tДом\noption\tentry\t1:2222222222222222222222222222222222222222222222222222222222222222\tТелефон\noption\tentry\t0:3333333333333333333333333333333333333333333333333333333333333333\tУниверситет\noption\tentry\t1:4444444444444444444444444444444444444444444444444444444444444444\tGuest\nvalue\tentry\tnone\n"},
            {"pb626.rdp-networks","09-rdp-networks","option\tentry\tnone\t—\noption\tentry\t0:1111111111111111111111111111111111111111111111111111111111111111\tДом\noption\tentry\t1:2222222222222222222222222222222222222222222222222222222222222222\tТелефон\noption\tentry\t1:3333333333333333333333333333333333333333333333333333333333333333\tУниверситет\noption\tentry\t1:4444444444444444444444444444444444444444444444444444444444444444\tGuest (Открытая)\ndisabled\tentry\t1:4444444444444444444444444444444444444444444444444444444444444444\nvalue\tentry\tnone\n"},
            {"pb626.ssh-identity","10-ssh-identity","value\ted25519\tSHA256:TestOnlyA8l4S2p9rB5fM6wQ3tY7cZ0v1nK8sE4\nvalue\tecdsa\tSHA256:TestOnlyG2h6K3p9rX5fM6wQ3tY7cZ0v1nK8sE4\nvalue\trsa\tSHA256:TestOnlyY4n2S2p9rB5fM6wQ3tY7cZ0v1nK8sE4\n"},
            {"pb626.rdp-identity","11-rdp-certificate","value\tfingerprint\t12:34:56:78:9A:BC:DE:F0:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:10:20:30:40:50:60:70:80\nvalue\texpiry\tDec 9 14:30:00 2036 GMT\n"},
            {"pb626.ssh-sessions","12-ssh-connections","option\tentry\tnone\t—\noption\tentry\ts:12\troot — 192.168.1.20\noption\tentry\ts:15\treader — 192.168.1.21\nvalue\tentry\tnone\n"},
            {"pb626.rdp-sessions","13-rdp-connections","option\tentry\tnone\t—\noption\tentry\ts:rdp\treader — 192.168.1.20:49821\nvalue\tentry\tnone\n"},
            {"pb626.ssh-log","14-ssh-log","option\tentry\tnone\t—\noption\tentry\tlog-0\t21:15:20  Started OpenBSD Secure Shell server.\ndisabled\tentry\tlog-0\noption\tentry\tlog-1\t21:22:31  Stopped OpenBSD Secure Shell server.\ndisabled\tentry\tlog-1\noption\tentry\tlog-2\t21:25:00  Listening on SSH socket.\ndisabled\tentry\tlog-2\nvalue\tentry\tnone\n"},
            {"pb626.rdp-log","15-rdp-log","option\tentry\tnone\t—\noption\tentry\tlog-0\t21:15:20  Started PocketBook remote desktop.\ndisabled\tentry\tlog-0\noption\tentry\tlog-1\t21:22:31  Stopped PocketBook remote desktop.\ndisabled\tentry\tlog-1\nvalue\tentry\tnone\n"},
            {"pb626.ssh-ban","23-ssh-ban","value\tenabled\t1\nvalue\tattempts\t5\nvalue\tcooldown\t900\nvalue\tstatus\tАктивна\n"},
            {"pb626.rdp-banned","24-rdp-banned","option\tentry\tnone\t—\noption\tentry\t192.168.1.20\t192.168.1.20\noption\tentry\t192.168.1.21\t192.168.1.21\nvalue\tentry\tnone\n"},
            {"pb626.ssh-security","20-ssh-security","value\tpassword\t1\nvalue\troot\t1\nvalue\tidle\toff\n"},
            {"pb626.ssh-users","21-ssh-users","option\tentry\tnone\t—\noption\tentry\t0:root\troot\noption\tentry\t0:reader\treader\nvalue\tentry\tnone\n"},
            {"pb626.ssh-keys","22-ssh-keys","option\taccount\tnone\tNone\noption\taccount\troot\troot\noption\tkey\tnone\t—\nvalue\taccount\troot\nvalue\toperation\tnone\nvalue\tkey\tnone\nvalue\tpublic\t\nvalue\texport\tInternal storage / SSH-exports\n"},
            {"pb626.rdp-password","25-rdp-password","value\tmode\tcustom\n"},
            {"pb626.rdp-control","16-rdp-control","value\tview\t0\nvalue\tclipboard\t0\nvalue\tquality\tbalanced\nvalue\tcursor\t1\nvalue\tidle\toff\n"},
            {"pb626.ssh","17-ssh-waiting","value\tstatus\tОжидание разрешённой сети\nvalue\twanted\t1\nvalue\tauto\t1\nvalue\tsleep\t0\nvalue\taddress\t—\nvalue\tauth\tСистемная учётная запись\nvalue\tcount\t0\nvalue\tusers\troot\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
            {"pb626.rdp","18-rdp-blocked","value\tstatus\tВход заблокирован\nvalue\twanted\t1\nvalue\tauto\t0\nvalue\tsleep\t1\nvalue\taddress\t192.168.1.42:3389\nvalue\tauth\tPIN блокировки\nvalue\tcount\t0\nvalue\tusers\treader\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
            {"pb626.ssh","19-ssh-off","value\tstatus\tОстановлена\nvalue\twanted\t0\nvalue\tauto\t1\nvalue\tsleep\t0\nvalue\taddress\t—\nvalue\tauth\tСистемная учётная запись\nvalue\tcount\t0\nvalue\tusers\troot\nvalue\tcan-start\t1\nvalue\tlock\t0\nvalue\tnetwork\tДом\nvalue\tindicator\t1\nvalue\tcount-label\t0\n"},
        };
        for(unsigned k=0;k<sizeof remote_cases/sizeof remote_cases[0];k++){
            int idx=ks_find(catalog,remote_cases[k].id);assert(idx>=0);
            KsPage *p=catalog->pages[idx];catalog->current=idx;
            if(!p->section)assert(ks_state(p,remote_cases[k].state,strlen(remote_cases[k].state)));
            s->view=EXT_SETTINGS_VIEW;s->app_page=0;s->damage=(KuRect){0};body(s);panels(s);
            int last=body_page_max;
            for(int j=0;j<=last;j++){
                s->app_page=j;body(s);audit_targets(s,remote_cases[k].name,s->targets,s->target_count,s->w,s->body_h);
                review_snapshot(s,remote_cases[k].name,j);
            }
        }
        XCloseDisplay(s->d);return 0;
'''
s=s.replace(anchor,"{\n"+body+"\n}\n"+anchor)

# kv_capture is deliberately a blurred privacy backdrop for the lock screen.
# For design review capture the exact X11 framebuffer, without its filter.
capture=r'''
static unsigned preview_channel(unsigned long pixel,unsigned long mask){
    if(!mask)return 0;
    while(!(mask&1)){mask>>=1;pixel>>=1;}
    return (unsigned)(((pixel&mask)*255ul+mask/2)/mask);
}
static int preview_capture(const char *path){
    Display *d=XOpenDisplay(NULL);if(!d)return 1;
    Window root=DefaultRootWindow(d);XWindowAttributes a;
    if(!XGetWindowAttributes(d,root,&a)){XCloseDisplay(d);return 1;}
    XImage *im=XGetImage(d,root,0,0,(unsigned)a.width,(unsigned)a.height,AllPlanes,ZPixmap);
    if(!im){XCloseDisplay(d);return 1;}
    FILE *out=fopen(path,"wb");
    int ok=out!=NULL;
    if(out){
        ok=fprintf(out,"P5\n%d %d\n255\n",a.width,a.height)>0;
        for(int y=0;ok&&y<a.height;y++)for(int x=0;x<a.width;x++){
            unsigned long v=XGetPixel(im,x,y);
            unsigned r=preview_channel(v,im->red_mask),g=preview_channel(v,im->green_mask),b=preview_channel(v,im->blue_mask);
            if(fputc((77*r+150*g+29*b+128)>>8,out)==EOF){ok=0;break;}
        }
        if(fclose(out))ok=0;
    }
    XDestroyImage(im);XCloseDisplay(d);return !ok;
}
'''
anchor_capture="static void review_snapshot(Shell *s,const char *name,int page){"
assert s.count(anchor_capture)==1
s=s.replace(anchor_capture,capture+"\n"+anchor_capture)
assert s.count("assert(kv_capture(path)==0)")==1
s=s.replace("assert(kv_capture(path)==0)","assert(preview_capture(path)==0)")

p.write_text(s)
