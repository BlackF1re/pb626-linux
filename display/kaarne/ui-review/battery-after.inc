/* Native status battery and bypass gauge. */
/* Evaluate rounded corners at pixel centres, symmetrically on both edges. */
static int battery_inset(int row,int height,int radius){
    int depth=min(row,height-1-row);
    if(depth>=radius)return 0;
    int dy=2*(radius-depth)-1;
    for(int inset=0;inset<radius;inset++){
        int dx=2*(radius-inset)-1;
        if(dx*dx+dy*dy<=4*radius*radius)return inset;
    }
    return radius;
}
void ku_battery_terminal(KuCanvas *c,KuRect r){
    if(!good(r))return;
    int radius=min(r.w,(r.h+2)/5);
    color(c,KU_ACTION);
    for(int y=0;y<r.h;y++){
        int width=r.w-battery_inset(y,r.h,radius);
        if(width>0)XFillRectangle(c->display,c->drawable,c->gc,r.x,r.y+y,width,1);
    }
}
static void ku_battery_level(KuCanvas *c,KuRect inside,int percent,bool bypass,int radius){
    if(!good(inside))return;
    int p=max(0,min(100,percent)),units=inside.w*p;
    int width=units/100,rem=units%100;
    if(!units)return;
    radius=min(radius,min(inside.h,inside.w)/2);
    int step=max(4,min(127,inside.h/3));
    int border=inside.h>=12?2:1;
    int hatch=inside.h>=12?2:1;
    KuColor edge=rem>=75?KU_ACTION:rem>=50?KU_MUTED:rem>=25?KU_CONTROL:KU_LINE;
    for(int y=0;y<inside.h;y++){
        int left=battery_inset(y,inside.h,radius);
        int right=p==100?width-left:width;
        if(right>left){
            color(c,bypass?KU_INK:KU_ACTION);
            XFillRectangle(c->display,c->drawable,c->gc,inside.x+left,inside.y+y,right-left,1);
        }
        if(rem&&width>=left&&(!bypass||rem>=50)){
            color(c,bypass?KU_INK:edge);
            XDrawPoint(c->display,c->drawable,c->gc,inside.x+width,inside.y+y);
        }
        if(!bypass||y<border||y>=inside.h-border)continue;
        int inner=border+battery_inset(y-border,inside.h-2*border,max(0,radius-border));
        int end=width-(p==100?inner:border);
        if(end<=inner)continue;
        color(c,KU_PAPER);
        for(int x=inner;x<end;){
            if((x+y)%step<hatch){x++;continue;}
            int start=x++;
            while(x<end&&(x+y)%step>=hatch)x++;
            XFillRectangle(c->display,c->drawable,c->gc,inside.x+start,inside.y+y,x-start,1);
        }
    }
}
/* Use the same pixel-centre geometry for all three concentric contours. */
static void battery_surface(KuCanvas *c,KuRect r,int radius,KuColor ink){
    if(!good(r))return;
    radius=min(radius,min(r.w,r.h)/2);
    color(c,ink);
    if(r.h>2*radius)
        XFillRectangle(c->display,c->drawable,c->gc,r.x,r.y+radius,r.w,r.h-2*radius);
    for(int y=0;y<radius;y++){
        int cut=battery_inset(y,r.h,radius);
        int width=r.w-2*cut;
        if(width<=0)continue;
        XFillRectangle(c->display,c->drawable,c->gc,r.x+cut,r.y+y,width,1);
        XFillRectangle(c->display,c->drawable,c->gc,r.x+cut,r.y+r.h-1-y,width,1);
    }
}
void ku_battery_body(KuCanvas *c,KuRect body,int percent,bool bypass,int radius,int stroke,int gap){
    int margin=stroke+gap;
    battery_surface(c,body,radius,KU_ACTION);
    battery_surface(c,inset(body,stroke),max(0,radius-stroke),KU_PAPER);
    ku_battery_level(c,inset(body,margin),percent,bypass,max(0,radius-margin));
}
void ku_power_bolt(KuCanvas *c,KuRect r){
    if(!good(r))return;
    int stroke=max(1,min(r.w,r.h)/3);
    int pad=stroke/2;
    int x=r.x+pad,y=r.y+pad,w=max(0,r.w-stroke),h=max(0,r.h-stroke);
    XPoint bolt[]={{x+3*w/4,y},{x,y+3*h/5},{x+w,y+2*h/5},{x+w/4,y+h}};
    color(c,KU_ACTION);
    XSetLineAttributes(c->display,c->gc,stroke,LineSolid,CapRound,JoinRound);
    XDrawLines(c->display,c->drawable,c->gc,bolt,4,CoordModeOrigin);
    XSetLineAttributes(c->display,c->gc,0,LineSolid,CapButt,JoinMiter);
}
void ku_battery_power_scaled(KuCanvas *c,KuRect r,int percent,bool online,bool full,bool bypass,bool bolt_visible,const char *label){
    bool clipped=c->clipped;KuRect old=c->clip;
    KuRect outer=clipped?ku_intersect(r,old):r;
    if(outer.w<=0||outer.h<=0)return;
    ku_clip(c,outer);
    bool show_bolt=online&&bolt_visible;
    int reserve=show_bolt?min(r.w/3,ku_battery_bolt_reserve(r.h)):0;
    int top=10*r.h/62,height=38*r.h/62-top;
    int terminal_w=max(1,5*r.h/62),terminal_h=max(1,10*r.h/62);
    int overlap=max(1,2*r.h/62);
    KuRect terminal={r.x+r.w-terminal_w,r.y+top+(height-terminal_h)/2,terminal_w,terminal_h};
    KuRect body={r.x+reserve,r.y+top,r.w-reserve-terminal_w+overlap,height};
    if(show_bolt&&reserve>0)ku_power_bolt(c,(KuRect){r.x,body.y,max(1,reserve*3/4),body.h});
    ku_battery_terminal(c,terminal);
    ku_battery_body(c,body,full?100:percent,bypass,max(1,r.h*8/62),max(1,r.h*3/62),max(1,r.h*2/62));
    if(label&&*label)ku_text(c,(KuRect){r.x,r.y+38*r.h/62,r.w,r.h-38*r.h/62},KU_META,KU_ACTION,label,true);
    restore_clip(c,clipped,old);
}
