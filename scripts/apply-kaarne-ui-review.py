#!/usr/bin/env python3
"""Integrate PB626 UI changes after the runtime fixes on the disposable Kaarne tree.
Validate anchors before writing any changed source.
"""
from pathlib import Path
import sys,re
root=Path(sys.argv[1]); assets=Path(__file__).resolve().parent.parent/'display/kaarne/ui-review'
files={}
def get(p):
    if p not in files: files[p]=(root/p).read_text()
    return files[p]
def replace(p,a,b):
    s=get(p)
    if s.count(a)!=1: raise RuntimeError(f'{p}: expected one anchor, found {s.count(a)}: {a[:110]}')
    files[p]=s.replace(a,b,1)
def between(p,a,b,new):
    s=get(p); start=s.index(a); end=s.index(b,start+len(a)); files[p]=s[:start]+new+s[end:]
def read(p): return (assets/p).read_text()
c='src/canvas.c'; h='include/kaarne/ui.h'; sh='src/shell.c'; st='src/settings-view.h'; cat='src/catalog.c'; wh='src/shell.h'
# Native battery geometry shared by renderer and tests.
replace(c,read('battery-before.inc').split('\n',1)[1].strip(),read('battery-after.inc').split('\n',1)[1].strip())
replace(h,'bool charging, bool full, bool bypass, const char *label);','bool online, bool full, bool bypass, bool bolt_visible, const char *label);')
replace(c,'ku_battery_power_scaled(c,r,percent,charging,full,false,label);','ku_battery_power_scaled(c,r,percent,charging,full,false,true,label);')
replace(h,'void ku_battery_power_scaled(',read('battery-layout.inc')+'void ku_battery_power_scaled(')
replace(sh,'bar=min(240,w/3)','bar=min(280,w*385/1000)')
# Outline monochrome masks and scale native raster bounds.
replace(c,read('wifi-draw-before.inc').split('\n',1)[1].strip(),read('wifi-draw.inc').split('\n',1)[1].strip())
replace(c,'static const uint64_t glyph_disconnected[]=',read('wifi-outlines.inc')+'static const uint64_t glyph_disconnected[]=')
replace(c,read('wifi-levels-before.inc').strip(),read('wifi-levels-after.inc').strip())
replace(c,'void ku_wifi_status(KuCanvas *c,KuRect r,int bars,int state){',read('wifi-bounds.inc')+'void ku_wifi_status(KuCanvas *c,KuRect r,int bars,int state){')
replace(h,'void ku_wifi_status(', 'KuRect ku_wifi_status_bounds(int side,int state);\nvoid ku_wifi_status(')
# Quick controls: use the named symbolic icon; keep dirty cells disjoint.
replace(h,', KU_CUP, KU_CUP_STEAM','')
between(c,'    case KU_CUP:case KU_CUP_STEAM:', '    case KU_UP:', '')
replace(sh,'[Q_CAFFEINE]={quick_name(Q_CAFFEINE),"",s->caffeine?KU_CUP_STEAM:KU_CUP,CAFFEINE,0,s->caffeine,true},','[Q_CAFFEINE]={quick_name(Q_CAFFEINE),"@coffee",KU_MOON,CAFFEINE,0,s->caffeine,true},')
s=get(sh)
s,n=re.subn(r'(?m)^\s*else if\(q->action==CAFFEINE\)ku_icon_native\([^\n]*\);\n','\n',s)
if n!=1: raise RuntimeError('caffeine render branch changed')
files[sh]=s
replace(sh,'if(!force)ku_clear(&s->ui,(KuRect){x,yy-4,cell,step+4});','KuRect damage={x,yy-4,cell,step};\n        ku_clip(&s->ui,damage);\n        if(!force)ku_clear(&s->ui,damage);')
s=get(sh); start=s.index('static void quick_render('); end=s.index('static void quick_draw(',start); part=s[start:end]
anchor='        }\n        target_enabled(s,r,q->action,q->arg,q->enabled);'
if part.count(anchor)!=1: raise RuntimeError('quick paint end changed')
part=part.replace(anchor,'        ku_unclip(&s->ui);\n'+anchor)
anchor='bool focused=flags(s)!=0;'
if part.count(anchor)!=1: raise RuntimeError('quick focus changed')
part=part.replace(anchor,anchor+'''
        bool paint_enabled=q->enabled;
        if(!force&&!q->enabled&&quick_action!=q->action&&
           (s->job.kind==4||s->job.kind==7||s->job.kind==KA_WIFI_JOB||s->light_job.fd>=0||navigation_busy(s))&&
           quick_cache[i].action==q->action&&quick_cache[i].arg==q->arg)paint_enabled=quick_cache[i].enabled;''')
part=part.replace('quick_cache[i].enabled!=q->enabled','quick_cache[i].enabled!=paint_enabled').replace('quick_cache[i].enabled=q->enabled','quick_cache[i].enabled=paint_enabled').replace('if(!q->enabled){bg=', 'if(!paint_enabled){bg=').replace('q->enabled?KU_INK:KU_MUTED','paint_enabled?KU_INK:KU_MUTED')
files[sh]=s[:start]+'static int quick_action=-1;\n'+part+s[end:]
replace(sh,'static void action(Shell *s,int a,int arg,KuRect r,int x){','static void action(Shell *s,int a,int arg,KuRect r,int x){\n    if(s->quick)quick_action=a;')
replace(sh,'            ku_action(&s->input,t[i].id,t[i].rect,t[i].enabled,(KuEvent){KU_PRESS,e->x,e->y});','            uint32_t focus=s->input.focus;\n            ku_action(&s->input,t[i].id,t[i].rect,t[i].enabled,(KuEvent){KU_PRESS,e->x,e->y});\n            if(which==3)s->input.focus=focus;')
replace(sh,'if(s->quick){quick_draw(s);return;}','if(s->quick){quick_update(s);return;}')
# RSSI is session state. A retained sample must not renew its own expiry.
replace(wh,'    unsigned wifi_connectivity_failures;', '    unsigned wifi_connectivity_failures;\n    unsigned long wifi_rssi_at;')
replace(sh,'s->wifi_connectivity_due=0;ssid_due=0;s->wifi_ssid[0]=0;', 's->wifi_connectivity_due=0;ssid_due=0;s->wifi_ssid[0]=0;s->wifi_rssi_at=0;')
replace(sh,'    if(s->wifi_enabled==0)s->wifi=0;\n    sample_ssid(s);','''    if(s->wifi_enabled==0)s->wifi=0;
    if(s->wifi!=1||s->wifi_monitor){s->wifi_dbm=0;s->wifi_rssi_at=0;}
    else if(s->wifi_dbm)s->wifi_rssi_at=monotonic_ms();
    else if(s->wifi_rssi_at&&monotonic_ms()-s->wifi_rssi_at<90000ul)s->wifi_dbm=previous_dbm;
    else s->wifi_rssi_at=0;
    sample_ssid(s);''')
replace(sh,'s->wifi_connectivity=PB_CONN_UNKNOWN;s->wifi_ssid[0]=0;','s->wifi_connectivity=PB_CONN_UNKNOWN;s->wifi_ssid[0]=0;s->wifi_dbm=0;s->wifi_rssi_at=0;')
replace(st,'    if(s->wifi_dbm)return s->wifi_dbm;','    if(s->wifi_dbm&&(!s->wifi_rssi_at||monotonic_ms()-s->wifi_rssi_at<90000ul))return s->wifi_dbm;')
replace(sh,'bool changed=sample_wifi(s);\n                if(background','bool changed=sample_wifi(s);\n                int dbm=wifi_link_dbm(s);\n                if(dbm&&(!s->wifi_dbm||!s->wifi_rssi_at||monotonic_ms()-s->wifi_rssi_at>=90000ul)){s->wifi_dbm=dbm;s->wifi_rssi_at=monotonic_ms();changed=true;}\n                if(background')
replace(sh,'bool show_ssid=s->quick||','bool show_ssid=(s->status_visible&&(s->status_mask&STATUS_WIFI))||s->quick||')
replace(sh,'if(kind==10&&s->job.fd<0)draw_panels(s,1,0);','if((kind==10||kind==11)&&s->job.fd<0)draw_panels(s,1,0);')
replace(cat,'char *args[]={KAARNE_WIFI_HELPER,"ssid",s->wifi_interface,NULL};','char *args[]={KAARNE_WIFI_HELPER,"link",s->wifi_interface,NULL};')
replace(cat,'s->job.deadline=now_ms()+4000;return 1;\n}\n','s->job.deadline=now_ms()+6000;return 1;\n}\n')
replace(cat,'        bool valid=ok&&j->data&&j->len>0&&j->len<sizeof s->wifi_ssid;', '''        if(ok&&j->data){char *end=strchr(j->data,'\\n');int dbm=0;char extra[2];
            if(end){*end=0;if(sscanf(j->data,"%d %1s",&dbm,extra)==1&&dbm<0&&dbm>=-120){s->wifi_dbm=dbm;s->wifi_rssi_at=(unsigned long)now_ms();}
                size_t offset=(size_t)(end+1-j->data);j->len-=offset;memmove(j->data,end+1,j->len+1);}
        }
        bool valid=ok&&j->data&&j->len>0&&j->len<sizeof s->wifi_ssid;''')
replace(cat,'dbm<0&&dbm>=-120)s->wifi_dbm=dbm;','dbm<0&&dbm>=-120){s->wifi_dbm=dbm;s->wifi_rssi_at=(unsigned long)now_ms();}')
w='src/wifi.c'; replace(w,'static int iwd_ssid(const char *iface){',read('iwd-signal.inc')+'static int iwd_ssid(const char *iface){')
replace(w,'gboolean ssid=argc==3&&!strcmp(argv[1],"ssid");','gboolean link=argc==3&&!strcmp(argv[1],"link");\n    gboolean ssid=link||(argc==3&&!strcmp(argv[1],"ssid"));')
replace(w,'        int rc=nm_ssid(argv[2]);','        if(link)printf("%d\\n",iwd_signal(argv[2]));\n        int rc=nm_ssid(argv[2]);')
replace(w,'        g_object_unref(bus);return rc;','        g_object_unref(bus);return link?0:rc;')
# Storage: direct mount/unmount, using the existing validated root provider.
replace('src/settings-provider.h','bool wifi,connected,saved;','bool wifi,connected,saved,storage,mounted;')
replace('src/settings-provider.c','        if(!strcmp(v[0],"wifi-meta")){','''        if(!strcmp(v[0],"storage-meta")){
            int mounted,j=option_index(f,v[2]);
            if(count!=4||strcmp(p->id,"kaarne.storage")||strcmp(f->id,"device")||seen[i]||j<0||!integer(v[3],0,1,&mounted))return false;
            f->options[j].storage=true;f->options[j].mounted=mounted!=0;continue;
        }
        if(!strcmp(v[0],"wifi-meta")){''')
replace(sh,'#include "settings-view.h"','enum { STORAGE_TOGGLE=1300 };\n#include "settings-view.h"')
replace(st,'static void extension_view(Shell *s){',read('storage-page.inc')+'static void extension_view(Shell *s){')
replace(st,'if(c->choice<0&&c->edit_field<0&&c->gesture_key<0&&wifi_page(s,p,busy))return;','if(c->choice<0&&c->edit_field<0&&c->gesture_key<0&&storage_page(s,p,busy))return;\n    if(c->choice<0&&c->edit_field<0&&c->gesture_key<0&&wifi_page(s,p,busy))return;')
replace(sh,'    case EXT_OPEN:open_extension(s,arg);break;','''    case STORAGE_TOGGLE:{
        KsPage *p=extension_page(s);
        if(!p||strcmp(p->id,"kaarne.storage")||p->count!=2||!p->loaded||p->refresh||extension_busy(s))break;
        KsField *d=&p->fields[0];
        if(arg<=0||!ks_valid(d,arg)||d->options[arg].disabled||!d->options[arg].storage)break;
        d->draft=arg;p->fields[1].draft=d->options[arg].mounted?2:1;
        ks_apply_conditions(p);extension_submit(s,-1);break;}
    case EXT_OPEN:open_extension(s,arg);break;''')
replace(sh,'bool live=wifi||!strcmp(p->id,"pb626.usb");','bool live=wifi||!strcmp(p->id,"pb626.usb")||!strcmp(p->id,"kaarne.storage");')
# USB's unavailable state must still expose valid modes for recovery.
replace(st,'p->fields[0].option_count!=5','p->fields[0].option_count!=6')
replace(st,'for(int i=0;i<5;i++)longest=', 'for(int i=0;i<6;i++)longest=')
replace(st,'int y=options_y+((5+cols-1)/cols)*68;', 'int y=options_y+((6+cols-1)/cols)*68;')
usb=get(st); a=usb.index('static bool pb_usb_view('); b=usb.index('\n}',a)+2
part=usb[a:b]
if part.count('for(int i=0;i<5;i++)')!=1: raise RuntimeError('USB option loop changed')
files[st]=usb[:a]+part.replace('for(int i=0;i<5;i++)','for(int i=0;i<6;i++)')+usb[b:]
# Optional touch-off icon. Kernel resume restores touch, no power guards.
replace(wh,'STATUS_ALL=31','STATUS_TOUCH=32, STATUS_ALL=63')
replace(sh,'_("Power bolt")};','_("Power bolt"),_("Touchscreen disabled")};')
replace(sh,'s->battery_bolt_visible};','s->battery_bolt_visible,s->status_mask&STATUS_TOUCH};')
replace(sh,'260,261,262,263,264,250,251,252};','260,261,262,263,264,250,251,252,265};')
replace(sh,'arg>=260&&arg<=264','arg>=260&&arg<=265')
replace(sh,'static void draw_status(Shell *s){',read('status-symbol-bounds.inc')+'static void draw_status(Shell *s){')
start='    if((s->status_mask&STATUS_BATTERY)&&s->battery>=0){'
end='    int start=16;'
if get(sh).count(start)!=1 or get(sh).index(start)<get(sh).index('static void draw_status(Shell *s){'):
    raise RuntimeError('status layout anchor changed')
between(sh,start,end,read('status-stack.inc'))
replace(sh,'    while(s->running){','''    int last_touch_state=touch_state();
    while(s->running){
        int touch=touch_state();
        if(touch!=last_touch_state){last_touch_state=touch;draw_panels(s,1,0);}''')
# Reconcile network state on the existing 15-second fallback tick as well as netlink.
replace(sh,'if(power_event||(!panel_mode&&!fullscreen_active&&monotonic_ms()-battery_last>=15000)){','bool status_tick=!panel_mode&&!fullscreen_active&&monotonic_ms()-battery_last>=15000;\n        if(power_event||status_tick){')
replace(sh,'battery_changed(s);battery_last=monotonic_ms();','battery_changed(s);\n            if(status_tick){battery_last=monotonic_ms();if(sample_wifi(s)){draw_panels(s,1,0);if(s->quick&&!modal)quick_update(s);}}')
replace(sh,'            s->wifi=linked;','            s->wifi=linked;\n            if(linked&&s->wifi_enabled<0)s->wifi_enabled=1;')
# Unknown radio state is distinct from a confirmed disconnect.
replace(sh,'static int status_wifi_state(Shell *s){','static int status_wifi_state(Shell *s){\n    if(s->wifi<0&&s->wifi_enabled!=0&&!s->wifi_monitor)return 0;')
# Update regression tests for the no-bolt slot and aligned body pixels.
replace('tests/render.c','    assert(pixel(d,p,36,674)==c.colors[KU_PAPER].pixel); /* reserved bolt area */','    assert(pixel(d,p,36,674)==c.colors[KU_ACTION].pixel); /* filled battery, no bolt reservation */')
between('tests/render.c','static void battery_gauges(KuCanvas *c,Display *d,Drawable p){','int main(void){',read('battery-gauges-test.inc'))
for msg,tr in [('Touchscreen disabled','Тачскрин отключён'),('No removable storage','Нет съёмных накопителей'),('Unmount safely','Безопасно извлечь'),('Mount','Подключить')]:
    po=get('po/ru.po')
    if f'msgid "{msg}"' not in po:files['po/ru.po']=po+f'\nmsgid "{msg}"\nmsgstr "{tr}"\n'
for p,s in files.items():(root/p).write_text(s)
for name in ['coffee-symbolic.svg','kaarne-touchscreen-off-symbolic.svg']:
    (root/'data/icons/KaarneUI/scalable/actions'/name).write_text(read(name))
p=root/'data/icons/KaarneUI/README.md'
p.write_text(p.read_text()+'\n- coffee: coffee\n- kaarne-touchscreen-off: device-tablet-off\n')
print('PB626 UI integration: OK')
