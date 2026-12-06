/* Base power-panel drawing. */
static KuRect battery_rect(KuRect r,int x,int y,int w,int h){
    return (KuRect){r.x+x*r.w/74,r.y+y*r.h/62,(x+w)*r.w/74-x*r.w/74,(y+h)*r.h/62-y*r.h/62};
}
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
    char dash[2]={(char)(step-1),1};
    KuColor edge=rem>=75?KU_ACTION:rem>=50?KU_MUTED:rem>=25?KU_CONTROL:KU_LINE;
    for(int y=0;y<inside.h;y++){
        int left=battery_inset(y,inside.h,radius);
        int right=p==100?width-left:width;
        if(right>left){
            color(c,KU_ACTION);
            XFillRectangle(c->display,c->drawable,c->gc,inside.x+left,inside.y+y,right-left,1);
        }
        if(rem&&width>=left){
            color(c,edge);
            XDrawPoint(c->display,c->drawable,c->gc,inside.x+width,inside.y+y);
        }
        if(!bypass||y==0||y==inside.h-1)continue;
        int inner=1+battery_inset(y-1,inside.h-2,max(0,radius-1));
        int end=width-(p==100?inner:1);
        if(end<=inner)continue;
        color(c,KU_PAPER);
        XSetLineAttributes(c->display,c->gc,0,LineOnOffDash,CapButt,JoinMiter);
        XSetDashes(c->display,c->gc,(inner+y)%step,dash,2);
        XDrawLine(c->display,c->drawable,c->gc,inside.x+inner,inside.y+y,inside.x+end-1,inside.y+y);
    }
    if(bypass)XSetLineAttributes(c->display,c->gc,0,LineSolid,CapButt,JoinMiter);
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
void ku_battery_power_scaled(KuCanvas *c,KuRect r,int percent,bool charging,bool full,bool bypass,const char *label){
    bool clipped=c->clipped;KuRect old=c->clip;
    KuRect outer=clipped?ku_intersect(r,old):r;
    if(outer.w<=0||outer.h<=0)return;
    ku_clip(c,outer);
    KuRect terminal=battery_rect(r,67,19,5,10),body=battery_rect(r,0,10,69,28);
    int reserve=max(2,r.w*14/74);
    if(charging)ku_power_bolt(c,(KuRect){body.x,body.y,max(1,reserve*3/4),body.h});
    body.x+=reserve;body.w-=reserve;
    terminal.y=body.y+(body.h-terminal.h)/2;
    ku_battery_terminal(c,terminal);
    ku_battery_body(c,body,full?100:percent,bypass,max(1,r.h*8/62),max(1,r.h*3/62),max(1,r.h*2/62));
    if(label&&*label)ku_text(c,battery_rect(r,0,38,69,24),KU_META,KU_ACTION,label,true);
    restore_clip(c,clipped,old);
}
