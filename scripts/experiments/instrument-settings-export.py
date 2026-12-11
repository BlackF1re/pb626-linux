#!/usr/bin/env python3
"""Instrument a disposable, already prepared Kaarne source tree."""
import sys
from pathlib import Path

src=Path(sys.argv[1])
def replace(s,a,b):
    if s.count(a)!=1: raise RuntimeError("Missing or ambiguous export anchor: "+a[:100])
    return s.replace(a,b,1)

p=src/"src/canvas.c"
s=p.read_text()
s=replace(s,'#include "kaarne/ui.h"','#include "kaarne/ui.h"\n#include "export-trace.h"')
s=replace(s,'    radius=max(0,min(radius,min(r.w,r.h)/2));\n    color(c,col);','    radius=max(0,min(radius,min(r.w,r.h)/2));\n    trace_surface(c,r,radius,col,col,0);\n    color(c,col);')
s=replace(s,'    GlyphBatch batch={0};\n    for(size_t i=0;i<n;){','    GlyphBatch batch={0};\n    size_t emitted=0;\n    for(size_t i=0;i<n;){')
s=replace(s,'        glyph(c,f,col,cp,&x,y,&batch);used+=w;','        glyph(c,f,col,cp,&x,y,&batch);used+=w;emitted=i;')
s=replace(s,'    if(cut&&ell<=r.w)glyph(c,f,col,0x2026,&x,y,&batch);\n    flush(c,col,&batch);','    if(cut&&ell<=r.w)glyph(c,f,col,0x2026,&x,y,&batch);\n    flush(c,col,&batch);\n    trace_text(c,r,f,col,s,emitted,cut&&ell<=r.w,center&&!cut);')
s=replace(s,'    if((flags&KU_FOCUSED)&&!(flags&KU_UNAVAILABLE))\n        fill(c,(KuRect){area.x+cw-scroll,area.y+8,2,max(1,area.h-16)},0,KU_INK);','    trace_text(c,area,KU_BODY,col,s,n,0,0);\n    if((flags&KU_FOCUSED)&&!(flags&KU_UNAVAILABLE))\n        fill(c,(KuRect){area.x+cw-scroll,area.y+8,2,max(1,area.h-16)},0,KU_INK);')
# These are raw X11 operations outside the rounded-rectangle renderer.
i=s.index('void ku_battery_terminal(')
a,b=s[:i],s[i:]
b=b.replace('XFillRectangle(','export_fill_rectangle(').replace('XDrawPoint(','export_draw_point(').replace('XFillRectangles(','export_fill_rectangles(').replace('XDrawLines(','export_draw_lines(')
p.write_text(a+b)

p=src/"tests/export-trace.h"
s=p.read_text()
s=replace(s,'#endif',"""int export_fill_rectangle(Display *,Drawable,GC,int,int,unsigned,unsigned);
int export_draw_point(Display *,Drawable,GC,int,int);
int export_fill_rectangles(Display *,Drawable,GC,XRectangle *,int);
int export_draw_lines(Display *,Drawable,GC,XPoint *,int,int);
int export_put_image(Display *,Drawable,GC,XImage *,int,int,int,int,unsigned,unsigned);
#endif""")
p.write_text(s)

p=src/"tests/export-trace.c"
s=p.read_text()
s+=r'''
int export_fill_rectangle(Display *d,Drawable w,GC gc,int x,int y,unsigned a,unsigned b){
    if(active){int line;unsigned c=gc_gray(d,gc,&line);rect(d,w,(KuRect){x,y,(int)a,(int)b},0,c,c,0);}
    return XFillRectangle(d,w,gc,x,y,a,b);
}
int export_draw_point(Display *d,Drawable w,GC gc,int x,int y){
    if(active){int line;unsigned c=gc_gray(d,gc,&line);rect(d,w,(KuRect){x,y,1,1},0,c,c,0);}
    return XDrawPoint(d,w,gc,x,y);
}
int export_fill_rectangles(Display *d,Drawable w,GC gc,XRectangle *rs,int n){
    if(active){int line;unsigned c=gc_gray(d,gc,&line);
        for(int i=0;i<n;i++)rect(d,w,(KuRect){rs[i].x,rs[i].y,rs[i].width,rs[i].height},0,c,c,0);}
    return XFillRectangles(d,w,gc,rs,n);
}
int export_draw_lines(Display *d,Drawable w,GC gc,XPoint *p,int n,int mode){
    if(active&&mode==CoordModeOrigin)trace_gc_path(d,w,gc,p,n);
    return XDrawLines(d,w,gc,p,n,mode);
}
int export_put_image(Display *d,Drawable w,GC gc,XImage *im,int sx,int sy,int x,int y,unsigned a,unsigned b){
    int rc=XPutImage(d,w,gc,im,sx,sy,x,y,a,b);
    if(active&&a&&b&&a<=2048&&b<=2048&&sx>=0&&sy>=0&&sx+(int)a<=im->width&&sy+(int)b<=im->height){
        static unsigned serial;char file[8192],name[160];int wx,wy;
        offset(d,w,&wx,&wy);
        snprintf(name,sizeof name,"%s-icon-%06u.ppm",prefix,++serial);
        snprintf(file,sizeof file,"%s/%s",folder,name);
        FILE *f=fopen(file,"wb");assert(f);
        fprintf(f,"P6\n%u %u\n255\n",a,b);
        for(unsigned j=0;j<b;j++)for(unsigned i=0;i<a;i++){
            unsigned long v=XGetPixel(im,sx+(int)i,sy+(int)j);
            fputc((int)component(v,im->red_mask),f);
            fputc((int)component(v,im->green_mask),f);
            fputc((int)component(v,im->blue_mask),f);
        }
        fclose(f);
        fprintf(logfile,"IMAGE\t%d\t%d\t%u\t%u\t%s\n",wx+x,wy+y,a,b,name);
    }
    return rc;
}
'''
p.write_text(s)

p=src/"tests/export-shell.c"
s=p.read_text()
s=replace(s,'#define main kaarne_program_main\n#include "../src/shell.c"\n#undef main','#include "export-trace.h"\n#define XPutImage export_put_image\n#define main kaarne_program_main\n#include "../src/shell.c"\n#undef main\n#undef XPutImage')
s=replace(s,'    XSync(s->d,False);assert(kv_capture(path)==0);\n}',r'''    char label[256];
    snprintf(label,sizeof label,"%s-%02d",name,page+1);
    trace_begin(s->d,s->root,root_w,root_h,label);
    s->damage=(KuRect){0};
    body(s);panels(s);
    if(s->quick)quick_draw(s);
    trace_end();
    XSync(s->d,False);assert(kv_capture(path)==0);
}''')
s=replace(s,'        const int views[]={HOME,APPS,WINDOWS,SETTINGS,DESKTOP,APPEARANCE,PANELS,NAV_SETTINGS,TABS_SETTINGS,STATUS_LABEL_SETTINGS,INPUT,POWER,POWER_SETTINGS,DISPLAY_SETTINGS,NETWORK_SETTINGS,QUICK_EDITOR};','''        trace_open(snapshot_dir,"settings");
        setenv("KAARNE_IDLE_LIGHT_CONTROL","1",1);
        setenv("KAARNE_IDLE_POWEROFF_CONTROL","1",1);
        s->idle_counter=1;
        const int views[]={HOME,SETTINGS,DESKTOP,APPEARANCE,PANELS,STATUS_LABEL_SETTINGS,INPUT,POWER_SETTINGS,DISPLAY_SETTINGS,NETWORK_SETTINGS,QUICK_EDITOR,RESET_SETTINGS,WIDGETS,PAGES,IDLE_DIM_SETTINGS,IDLE_BLANK_SETTINGS,IDLE_SLEEP_SETTINGS,IDLE_OFF_SETTINGS,POWERSAVE,LOCK_VIEW,TRAY_VIEW,STATUS_ORDER_VIEW};''')
s=replace(s,'        const char *names[]={"home","applications","windows","settings","desktop","appearance","panels","navigation","tabs","status-panel","input","power","battery","display","network","quick-editor"};','        const char *names[]={"home","settings","desktop","appearance","panels","status-panel","input","battery","display","network","quick-editor","reset","widgets","pages","idle-dim","idle-blank","idle-sleep","idle-off","powersave","lock-view","tray","status-order"};')
s=replace(s,'        for(int theme=0;theme<3;theme++){','        for(int theme=0;theme<1;theme++){')
s=replace(s,'            audit_compiled_pages(s);\n        }\n        XCloseDisplay',r'''            audit_compiled_pages(s);
            /* Real editor fixtures; no actions or persistent config changes. */
            PanelModel model;panel_migrate(s,&model);
            panel_draft=model.panels[0];panel_draft_active=true;
            panel_edit_index=0;panel_edit_order=0;panel_catalog=false;panel_edit_selected=-1;
            const int editor_views[]={PANEL_DETAIL,PANEL_CONSTRUCTOR,PANEL_CONSTRUCTOR,PANEL_CONSTRUCTOR,STATUS_ORDER_VIEW,QUICK_EDITOR,QUICK_EDITOR};
            const char *editor_names[]={"panel-detail","panel-layout-horizontal","panel-layout-vertical","panel-catalog","status-catalog","quick-catalog","quick-side"};
            for(int i=0;i<7;i++){
                s->view=editor_views[i];s->app_page=0;
                panel_draft.edge=i==2?2:0;panel_catalog=i==3;
                status_order_catalog=i==4;
                if(i>=5){quick_edit_begin(s);quick_edit_catalog=i==5;quick_edit_profile=i==6;}
                body(s);int last=body_page_max;
                for(int j=0;j<=last;j++){s->app_page=j;body(s);review_snapshot(s,editor_names[i],j);}
            }
            panel_draft_active=false;panel_catalog=false;status_order_catalog=false;quick_draft_active=false;
            s->view=WIDGET_SETTINGS;
            for(widget_index=0;widget_index<W_COUNT;widget_index++){
                s->app_page=0;body(s);int last=body_page_max;
                char name[64];snprintf(name,sizeof name,"widget-%02d",widget_index);
                for(int j=0;j<=last;j++){s->app_page=j;body(s);review_snapshot(s,name,j);}
            }
        }
        XCloseDisplay''')
s=replace(s,'for(int variant=0;variant<(snapshot_dir?1:2);variant++){','for(int variant=0;variant<(snapshot_dir&&strcmp(p->id,"pb626.usb")==0?6:2);variant++){')
s=replace(s,'value=f->options[variant?f->option_count-1:0].id;','value=f->options[snapshot_dir&&!strcmp(p->id,"pb626.usb")&&i==0?min(variant,f->option_count-1):variant?f->option_count-1:0].id;')
s=replace(s,'char name[KS_VALUE+32];snprintf(name,sizeof name,"theme-%d-%s",s->theme,p->id);review_snapshot(s,name,page);','char name[KS_VALUE+32];snprintf(name,sizeof name,"theme-%d-%s-v%d",s->theme,p->id,variant);review_snapshot(s,name,page);')
p.write_text(s)
