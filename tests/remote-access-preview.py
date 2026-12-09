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
        s->theme=0;apply_theme(s);s->quick=0;s->view=NETWORK_SETTINGS;
        s->app_page=0;body(s);panels(s);
        int last=body_page_max;
        for(int j=0;j<=last;j++){s->app_page=j;body(s);review_snapshot(s,"01-network",j);}
        const char *ids[]={"pb626.remote-access","pb626.ssh","pb626.rdp","pb626.rdp","pb626.rdp","pb626.rdp"};
        const char *names[]={"02-remote-access","03-ssh","04-rdp-off","05-rdp-on","06-rdp-no-pin","07-rdp-blocked"};
        const char *states[]={"",
          "value\tenabled\t1\nvalue\tstatus\tАктивен\n",
          "value\tenabled\t0\nvalue\tstatus\tВыключен\nvalue\taddress\t—\nvalue\tlogin\treader\nvalue\tauth\tPIN блокировки\nvalue\tduration\t30 мин или до сна\n",
          "value\tenabled\t1\nvalue\tstatus\tАктивен\nvalue\taddress\t192.168.1.42:3389\nvalue\tlogin\treader\nvalue\tauth\tPIN блокировки\nvalue\tduration\t30 мин или до сна\n",
          "value\tenabled\t0\nvalue\tstatus\tВыключен\nvalue\taddress\t—\nvalue\tlogin\treader\nvalue\tauth\tНастрой PIN блокировки\nvalue\tduration\t30 мин или до сна\n",
          "value\tenabled\t1\nvalue\tstatus\tВход заблокирован\nvalue\taddress\t192.168.1.42:3389\nvalue\tlogin\treader\nvalue\tauth\tPIN блокировки\nvalue\tduration\t30 мин или до сна\n"};
        for(int k=0;k<6;k++){
            int idx=ks_find(catalog,ids[k]);assert(idx>=0);
            KsPage *p=catalog->pages[idx];catalog->current=idx;
            if(k)assert(ks_state(p,states[k],strlen(states[k])));
            s->view=EXT_SETTINGS_VIEW;s->app_page=0;s->damage=(KuRect){0};body(s);panels(s);
            int last=body_page_max;
            for(int j=0;j<=last;j++){
                s->app_page=j;body(s);audit_targets(s,names[k],s->targets,s->target_count,s->w,s->body_h);
                review_snapshot(s,names[k],j);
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
