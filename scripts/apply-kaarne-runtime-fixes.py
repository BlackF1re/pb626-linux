#!/usr/bin/env python3
"""Apply PB626 runtime fixes to the fully patched disposable Kaarne tree.
Fail closed on source drift; leave upstream and keyboard policy untouched.
"""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1])
source = Path(__file__).resolve().parent.parent / "display/kaarne"
shutil.copyfile(source / "pb626-runtime-policy.h", root / "src/pb626-runtime-policy.h")

def edit(path, pairs):
    p = root / path
    s = p.read_text()
    for old, new in pairs:
        if s.count(old) != 1:
            raise SystemExit(f"runtime integration anchor changed: {path}: {old!r} ({s.count(old)} matches)")
        s = s.replace(old, new)
    p.write_text(s)

def transform(path, fn):
    p = root / path
    p.write_text(fn(p.read_text()))

edit("src/shell.h", [
    ('    char wifi_interface[64],wifi_ssid[33],wifi_ssid_fallback[33];',
     '    char wifi_interface[64],wifi_ssid[33],wifi_ssid_fallback[33];\n'
     '    unsigned wifi_connectivity_failures;\n'
     '    unsigned long wifi_connectivity_due,wifi_scan_due;'),
])

edit("src/catalog.c", [
    ('int connectivity_command(Shell *s,const char *file,int custom){',
     '#include "pb626-runtime-policy.h"\n'
     'static void connectivity_result(Shell *s,enum PbProbe probe){\n'
     '    unsigned delay=pb_conn_result(&s->wifi_connectivity,&s->wifi_connectivity_failures,probe);\n'
     '    s->wifi_connectivity_due=(unsigned long)now_ms()+delay;\n'
     '}\n'
     'int connectivity_command(Shell *s,const char *file,int custom){'),
    ('    s->job.deadline=now_ms()+5000;return 1;\n}\nint ssid_command',
     '    s->job.deadline=now_ms()+9000;return 1;\n}\nint ssid_command'),
    ('if(kind==10){s->wifi_connectivity=0;continue;}',
     'if(kind==10){connectivity_result(s,PB_PROBE_FAILURE);continue;}'),
    ('static void cancel_slot(Shell *s,Job *j){\n',
     'static void cancel_slot(Shell *s,Job *j){\n'
     '    /* Foreground cancellation is not a failed HTTP probe. */\n'
     '    if(j->kind==10&&j->pid>0)s->wifi_connectivity_due=(unsigned long)now_ms()+1000;\n'),
    ('''    else if(j->kind==10){
        s->wifi_connectivity=0;
        if(ok&&j->data){''',
     '''    else if(j->kind==10){
        enum PbProbe probe=PB_PROBE_FAILURE;
        if(ok&&j->data){'''),
    ('''            if(!strcmp(j->data,"full"))s->wifi_connectivity=1;
            else if(!strcmp(j->data,"portal")||!strcmp(j->data,"limited")||!strcmp(j->data,"none"))s->wifi_connectivity=2;
        }
        cancel_slot(s,j);return;''',
     '''            if(!strcmp(j->data,"full"))probe=PB_PROBE_FULL;
            else if(!strcmp(j->data,"portal"))probe=PB_PROBE_PORTAL;
            else if(!strcmp(j->data,"unknown"))probe=PB_PROBE_UNKNOWN;
        }
        connectivity_result(s,probe);
        cancel_slot(s,j);return;'''),
])

def refresh(s):
    old = 'capability("KAARNE_REFRESH_COMMAND")'
    if s.count(old) != 3:
        raise SystemExit("unexpected full-refresh capability sites")
    s = s.replace(old, 'refresh_available(s)')
    anchor = 'static bool capability(const char *name){const char *v=getenv(name);return v&&*v;}'
    assert s.count(anchor)==1
    return s.replace(anchor, anchor + '''
static bool refresh_available(Shell *s){
    return capability("KAARNE_REFRESH_COMMAND")||
        (display_request!=None&&XGetSelectionOwner(s->d,display_request)!=None);
}
static bool request_full_refresh(Display *,Window,Atom);
''')
transform("src/shell.c", refresh)

edit("src/shell.c", [
    ('check(s,(KuRect){24,y,s->w-192,64},quick_name(id),quick_mask(s)&(1<<id),QUICK_TOGGLE,id);',
     'check_enabled(s,(KuRect){24,y,s->w-192,64},quick_name(id),quick_mask(s)&(1<<id),QUICK_TOGGLE,id,id!=Q_REFRESH||refresh_available(s));'),
    ('case REFRESH:spawn_command(s,getenv("KAARNE_REFRESH_COMMAND"),NULL);break;',
     '''case REFRESH:
        if(!session_suspending&&!s->blank.window&&refresh_available(s)){
            if(capability("KAARNE_REFRESH_COMMAND"))spawn_command(s,getenv("KAARNE_REFRESH_COMMAND"),NULL);
            else request_full_refresh(s->d,s->root,display_request);
        }
        break;'''),
    ('#include "shell.h"', '#include "shell.h"\n#include "pb626-runtime-policy.h"'),
    ('s->wifi_connectivity==2?2:0', 'pb_conn_warning(s->wifi_connectivity)?2:0'),
    ('static unsigned long connectivity_due,ssid_due;', 'static unsigned long ssid_due;'),
    ('''        s->wifi_connectivity=0;connectivity_due=0;ssid_due=0;s->wifi_ssid[0]=0;
        if(s->job.kind==10||s->job.kind==11)job_cancel(s);''',
     '''        if(s->job.kind==10||s->job.kind==11)job_cancel(s);
        s->wifi_connectivity=PB_CONN_UNKNOWN;s->wifi_connectivity_failures=0;
        s->wifi_connectivity_due=0;ssid_due=0;s->wifi_ssid[0]=0;'''),
    ('''    int scale=min(64,thick),icon=max(10,40*scale/64),slot=80;
    int stride=slot+s->status_gap;
    int center=span-16-slot/2;''',
     '''    int scale=min(64,thick),icon=max(10,40*scale/64);
    int cursor=span-16;'''),
])

# Pack the current power-panel gauge, preserving the separate power bolt,
# bypass hatching, local cleanup and the common Wi-Fi signal source.
# The obsolete standalone bypass icon is intentionally not restored.
def status_layout(s):
    start=s.index('    if(s->status_mask&STATUS_BATTERY){',s.index('static void draw_status(Shell *s){'))
    end=s.index('    int start=16;',start)
    old=s[start:end]
    for required in ("ku_battery_power_scaled", "battery_bolt_visible", "bypass_state==1",
                     "refresh_battery_style", "wifi_link_dbm"):
        if required not in old:
            raise SystemExit("power-panel status drawing changed: "+required)
    return s[:start]+'''    if((s->status_mask&STATUS_BATTERY)&&s->battery>=0){
        char label[16];battery_label(s->battery_state,label);
        int battery_scale=vertical?min(scale,thick*64/74):scale;
        int w=74*battery_scale/64,h=62*battery_scale/64;
        bool labeled=s->battery_label_visible;
        int top=labeled?0:10*h/62;
        int bottom=labeled?h:38*h/62;
        int extent=vertical?max(1,bottom-top):w,pos;
        if(pb_status_take(&cursor,extent,s->status_gap,16,&pos)){
            int x=vertical?(thick-w)/2:pos;
            int y=vertical?pos-top:(thick-(bottom-top))/2-top;
            ku_battery_power_scaled(&s->ui,(KuRect){x,y,w,h},s->battery,s->battery_state.online&&s->battery_bolt_visible,
                s->battery_state.status==BAT_FULL,bypass_state==1,labeled?label:"");
            refresh_battery_style(s,false,(KuRect){x,y+10*h/62,w,38*h/62-10*h/62});
        }
    }
    if((s->status_mask&STATUS_WIFI)&&(s->wifi_enabled>=0||s->wifi>=0||s->wifi_monitor)){
        int dbm=wifi_link_dbm(s);
        bool labeled=s->wifi_label_visible&&dbm;
        char signal[24]="";int h=0,labelw=0;
        if(labeled){
            snprintf(signal,sizeof signal,"%d dBm",dbm);
            if(vertical&&ku_text_width(&s->ui,KU_META,signal)>thick)
                snprintf(signal,sizeof signal,"%d",dbm);
            h=max(8,24*scale/64);
            labelw=ku_text_width(&s->ui,KU_META,signal);
        }
        int extent=vertical?icon+h:max(icon,labelw),pos;
        if(pb_status_take(&cursor,extent,s->status_gap,16,&pos)){
            KuRect r=vertical?(KuRect){0,pos,thick,extent}:(KuRect){pos,0,extent,thick};
            int y=r.y+(r.h-icon-h)/2;
            status_wifi(s,(KuRect){r.x+(r.w-icon)/2,y,icon,icon});
            if(labeled)ku_text(&s->ui,(KuRect){r.x,y+icon,r.w,h},KU_META,KU_ACTION,signal,true);
        }
    }
    if((s->status_mask&STATUS_LIGHT)&&s->light>0){
        int pos;
        if(pb_status_take(&cursor,icon,s->status_gap,16,&pos)){
            KuRect r=vertical?(KuRect){(thick-icon)/2,pos,icon,icon}:(KuRect){pos,(thick-icon)/2,icon,icon};
            ku_icon(&s->ui,r,KU_SUN,KU_ACTION);
        }
    }
    int text_end=min(span-16,max(16,cursor));
'''+s[end:]
transform("src/shell.c",status_layout)

# Keep discovery/read and active scan deadlines independent.
edit("src/shell.c", [
    ('''                bool auto_scan=wifi&&interval>0&&s->wifi_enabled>0&&!s->wifi_monitor&&p->loaded&&*c->read_value&&strcmp(c->read_value,"none");
                s->settings_poll_at=now+(wifi?(unsigned long)(interval?interval:15)*1000ul:15000ul);
                if(wifi&&!auto_scan)live=false;
                if(live&&strcmp(p->id,"kaarne.about")&&!p->refresh&&extension_command(s,KS_READ_JOB,c->current,auto_scan?-2:-1))s->settings_poll=p->loaded;''',
     '''                bool station=wifi&&p->loaded&&*c->read_value&&strcmp(c->read_value,"none");
                bool auto_scan=station&&interval>0&&s->wifi_enabled>0&&!s->wifi_monitor&&now>=s->wifi_scan_due;
                if(wifi)live=s->wifi_enabled!=0&&!s->wifi_monitor;
                unsigned long delay=wifi?(!station||auto_scan?3000ul:5000ul):15000ul;
                s->settings_poll_at=now+delay;
                if(live&&strcmp(p->id,"kaarne.about")&&!p->refresh&&extension_command(s,KS_READ_JOB,c->current,auto_scan?-2:-1)){
                    s->settings_poll=p->loaded;
                    if(auto_scan)s->wifi_scan_due=now+(unsigned long)interval*1000ul;
                }'''),
    ('''        if(!panel_mode&&!fullscreen_active&&!session_suspending&&s->wifi==1&&s->wifi_enabled!=0&&!s->wifi_monitor&&
           s->job.fd<0&&!s->quick&&!modal&&*s->wifi_interface&&monotonic_ms()>=connectivity_due){
            const char *provider=getenv("KAARNE_CONNECTIVITY_COMMAND");
            connectivity_due=monotonic_ms()+((provider&&*provider)?300000ul:60000ul);
            if(provider&&*provider)connectivity_command(s,provider,1);
            else if(access("/usr/bin/nmcli",X_OK)==0)connectivity_command(s,"/usr/bin/nmcli",0);
        }''',
     '''        if(connectivity_ready(s)&&monotonic_ms()>=s->wifi_connectivity_due){
            const char *provider=getenv("KAARNE_CONNECTIVITY_COMMAND");
            int started=provider&&*provider?connectivity_command(s,provider,1):
                connectivity_command(s,"/usr/bin/nmcli",0);
            s->wifi_connectivity_due=monotonic_ms()+(started?300000ul:5000ul);
        }'''),
    ('        int wait=job_wait_ms(s);if(wait>=0&&(timeout<0||wait<timeout))timeout=wait;',
     '''        int wait=job_wait_ms(s);if(wait>=0&&(timeout<0||wait<timeout))timeout=wait;
        if(connectivity_ready(s))pb_deadline(&timeout,s->wifi_connectivity_due);
        if(wifi_poll_ready(s))pb_deadline(&timeout,s->settings_poll_at);'''),
    ('        job_timeout(s);',
     '''        int previous_connectivity=s->wifi_connectivity;
        job_timeout(s);
        if(previous_connectivity!=s->wifi_connectivity)draw_panels(s,1,0);'''),
    ('int main(int argc,char **argv){',
     '''static bool connectivity_ready(Shell *s){
    return !panel_mode&&!fullscreen_active&&!session_suspending&&!s->blank.window&&
        s->wifi==1&&s->wifi_enabled!=0&&!s->wifi_monitor&&s->job.fd<0&&!s->quick&&!modal&&
        *s->wifi_interface&&(capability("KAARNE_CONNECTIVITY_COMMAND")||access("/usr/bin/nmcli",X_OK)==0);
}
static bool wifi_poll_ready(Shell *s){
    if(!s->visible||s->view!=EXT_SETTINGS_VIEW||session_suspending||s->settings_job.fd>=0||
       s->input.capture||s->quick||s->confirm||*s->message||s->wifi_enabled==0||s->wifi_monitor)return false;
    KsPage *p=extension_page(s);KsCatalog *c=s->extensions;
    return p&&!p->section&&!p->refresh&&!strcmp(p->id,"kaarne.wifi")&&
        c->choice<0&&c->edit_field==-1&&c->gesture_key<0&&!ks_changed(p);
}
static void pb_deadline(int *timeout,unsigned long due){
    unsigned long now=monotonic_ms();
    unsigned long remaining=due<=now?0:due-now;
    int delay=remaining>INT_MAX?INT_MAX:(int)remaining;
    if(*timeout<0||delay<*timeout)*timeout=delay;
}
int main(int argc,char **argv){'''),
])

# Extend the existing two netlink watches: no additional resident process.
edit("src/shell.c", [
    ('#include <linux/rtnetlink.h>', '#include <linux/rtnetlink.h>\n#include <linux/nl80211.h>'),
    ('netlink_watch(NETLINK_ROUTE,RTMGRP_LINK)',
     'netlink_watch(NETLINK_ROUTE,RTMGRP_LINK|RTMGRP_IPV4_IFADDR|RTMGRP_IPV6_IFADDR|RTMGRP_IPV4_ROUTE|RTMGRP_IPV6_ROUTE)'),
    ('''        int group=genl_ctrl_resolve_grp(sock,"nl80211","config");
        if(group>=0&&nl_socket_add_membership(sock,group)==0&&''',
     '''        int group=genl_ctrl_resolve_grp(sock,"nl80211","config");
        int mlme=genl_ctrl_resolve_grp(sock,"nl80211","mlme");
        if(mlme>=0)(void)nl_socket_add_membership(sock,mlme);
        if(group>=0&&nl_socket_add_membership(sock,group)==0&&'''),
])

def events(s):
    start=s.index('static bool wifi_event(int fd){')
    end=s.index('static bool sample_wifi(Shell *s){',start)
    return s[:start]+'''static int wifi_ifindex(Shell *s){
    if(!*s->wifi_interface)return -1;
    char path[1024];snprintf(path,sizeof path,"%s/class/net/%s/ifindex",sysfs_root(),s->wifi_interface);
    return read_number(path,-1);
}
static bool wifi_event(int fd,Shell *s,bool generic,bool *network_changed){
    bool changed=false;
    int ifindex=wifi_ifindex(s);
    for(int i=0;i<64;i++){
        union {struct nlmsghdr align;char bytes[8192];} buf;
        struct sockaddr_nl addr={0};socklen_t len=sizeof addr;
        ssize_t n=recvfrom(fd,buf.bytes,sizeof buf.bytes,MSG_DONTWAIT|MSG_TRUNC,(struct sockaddr *)&addr,&len);
        if(n<0){if(errno==ENOBUFS){changed=true;*network_changed=true;}break;}
        if(!n||addr.nl_pid!=0)continue;
        if((size_t)n>sizeof buf.bytes){changed=true;*network_changed=true;continue;}
        int remaining=(int)n;
        for(struct nlmsghdr *h=(struct nlmsghdr *)buf.bytes;NLMSG_OK(h,remaining);h=NLMSG_NEXT(h,remaining)){
            if(h->nlmsg_type<NLMSG_MIN_TYPE)continue;
            if(generic){
                changed=true;
                if(h->nlmsg_len<NLMSG_LENGTH(GENL_HDRLEN))continue;
                struct genlmsghdr *g=NLMSG_DATA(h);
                if(g->cmd!=NL80211_CMD_CONNECT&&g->cmd!=NL80211_CMD_DISCONNECT&&g->cmd!=NL80211_CMD_ROAM)continue;
                struct nlattr *attrs[NL80211_ATTR_MAX+1]={0};
                if(!genlmsg_parse(h,0,attrs,NL80211_ATTR_MAX,NULL)&&attrs[NL80211_ATTR_IFINDEX]&&
                   nla_len(attrs[NL80211_ATTR_IFINDEX])>=4&&(int)nla_get_u32(attrs[NL80211_ATTR_IFINDEX])==ifindex)
                    *network_changed=true;
            }else if(h->nlmsg_type==RTM_NEWLINK||h->nlmsg_type==RTM_DELLINK){
                changed=true;
            }else if(h->nlmsg_type==RTM_NEWADDR||h->nlmsg_type==RTM_DELADDR){
                if(h->nlmsg_len>=NLMSG_LENGTH(sizeof(struct ifaddrmsg))&&
                   (int)((struct ifaddrmsg *)NLMSG_DATA(h))->ifa_index==ifindex)changed=*network_changed=true;
            }else if(h->nlmsg_type==RTM_NEWROUTE||h->nlmsg_type==RTM_DELROUTE){
                if(h->nlmsg_len<NLMSG_LENGTH(sizeof(struct rtmsg)))continue;
                struct rtmsg *r=NLMSG_DATA(h);
                if(r->rtm_dst_len||r->rtm_type!=RTN_UNICAST)continue;
                int left=RTM_PAYLOAD(h);
                for(struct rtattr *a=RTM_RTA(r);RTA_OK(a,left);a=RTA_NEXT(a,left)){
                    if(a->rta_type==RTA_OIF&&RTA_PAYLOAD(a)>=sizeof(int)){
                        int index;memcpy(&index,RTA_DATA(a),sizeof index);
                        if(index==ifindex)changed=*network_changed=true;
                    }
                }
            }
        }
    }
    return changed;
}
'''+s[end:]
transform("src/shell.c",events)

edit("src/shell.c", [
    ('''        bool link_event=link_fd>=0&&(p[8].revents&(POLLIN|POLLERR))&&wifi_event(link_fd);
        bool mode_event=mode_fd>=0&&(p[9].revents&(POLLIN|POLLERR))&&wifi_event(mode_fd);''',
     '''        bool route_changed=false,association_changed=false;
        bool link_event=link_fd>=0&&(p[8].revents&(POLLIN|POLLERR))&&wifi_event(link_fd,s,false,&route_changed);
        bool mode_event=mode_fd>=0&&(p[9].revents&(POLLIN|POLLERR))&&wifi_event(mode_fd,s,true,&association_changed);
        if(link_event||mode_event)s->settings_poll_at=0;
        if(route_changed||association_changed){
            if(s->job.kind==10||s->job.kind==11)job_cancel(s);
            s->wifi_connectivity_due=0;s->wifi_connectivity_failures=0;ssid_due=0;
            if(association_changed){
                s->wifi_connectivity=PB_CONN_UNKNOWN;s->wifi_ssid[0]=0;
                draw_panels(s,1,0);
            }
        }'''),
])
edit("src/settings-view.h", [
    ('if(!ready&&y+40<=s->body_h)text(s,(KuRect){24,y,w,32},KU_META,KU_MUTED,busy?_("Loading…"):_("Unknown"));',
     '''if(y+40<=s->body_h&&(!ready||station->draft<=0||!networks))
        text(s,(KuRect){24,y,w,32},KU_META,KU_MUTED,
             !ready||station->draft<=0?_("Initializing Wi-Fi…"):_("No networks in current scan"));'''),
])

# The power-panel redesign moved the battery body right by 14 px. Test
# fill/empty/bolt zones and verify that bypass and power remain independent.
edit("tests/render.c", [
    ('    assert(pixel(d,p,36,674)==c.colors[KU_ACTION].pixel);',
     '    assert(pixel(d,p,36,674)==c.colors[KU_PAPER].pixel); /* reserved bolt area */\n'
     '    assert(pixel(d,p,50,674)==c.colors[KU_ACTION].pixel); /* filled body */'),
    ('int main(void){', '''static void battery_gauges(KuCanvas *c,Display *d,Drawable p){
    KuRect r={24,810,74,62};
    unsigned long paper=c->colors[KU_PAPER].pixel,ink=c->colors[KU_ACTION].pixel;
    XImage *images[4]={0};
    /* Bit 0: input power; bit 1: bypass. */
    for(int i=0;i<4;i++){
        ku_clear(c,r);
        ku_battery_power_scaled(c,r,50,(i&1)!=0,false,(i&2)!=0,"");
        images[i]=XGetImage(d,p,r.x,r.y,r.w,r.h,AllPlanes,ZPixmap);
        assert(images[i]);
        if(!(i&2))assert(XGetPixel(images[i],20,24)==ink);
        assert(XGetPixel(images[i],54,24)==paper);
    }
    int bolt=0,hatch=0;
    for(int y=0;y<62;y++)for(int x=0;x<74;x++){
        unsigned long normal=XGetPixel(images[0],x,y);
        unsigned long powered=XGetPixel(images[1],x,y);
        unsigned long bypass=XGetPixel(images[2],x,y);
        unsigned long both=XGetPixel(images[3],x,y);
        if(x<14){assert(normal==paper&&bypass==paper);assert(powered==both);bolt+=powered==ink;}
        else{assert(normal==powered&&bypass==both);hatch+=normal!=bypass;}
    }
    assert(bolt>0&&hatch>0);
    for(int i=0;i<4;i++)XDestroyImage(images[i]);
    ku_clear(c,r);
    ku_battery_power_scaled(c,r,100,false,true,false,"");
    assert(pixel(d,p,r.x+30,r.y+24)==ink);
    assert(pixel(d,p,r.x+55,r.y+24)==ink);
}
int main(void){'''),
    ('    wifi_glyphs(&c,d,p);','    wifi_glyphs(&c,d,p);\n    battery_gauges(&c,d,p);'),
])
