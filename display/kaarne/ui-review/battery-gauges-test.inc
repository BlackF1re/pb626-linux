static void battery_gauges(KuCanvas *c,Display *d,Drawable p){
    const int width=ku_battery_status_width(62,false),reserve=ku_battery_bolt_reserve(62);
    assert(width==68&&reserve==14&&ku_battery_status_width(62,true)==82);
    KuRect area={24,810,width+reserve,62};
    unsigned long paper=c->colors[KU_PAPER].pixel,ink=c->colors[KU_ACTION].pixel;
    XImage *images[4]={0};
    for(int i=0;i<4;i++){
        bool powered=(i&1)!=0;KuRect r=area;r.w=ku_battery_status_width(r.h,powered);
        ku_clear(c,area);ku_battery_power_scaled(c,r,50,powered,false,(i&2)!=0,true,"");
        images[i]=XGetImage(d,p,area.x,area.y,area.w,area.h,AllPlanes,ZPixmap);assert(images[i]);
        int x=powered?reserve:0;
        if(!(i&2))assert(XGetPixel(images[i],x+20,24)==ink);
        assert(XGetPixel(images[i],x+54,24)==paper);
    }
    int bolt=0,hatch=0;
    for(int y=0;y<62;y++){
        for(int x=0;x<reserve;x++){
            unsigned long powered=XGetPixel(images[1],x,y);
            assert(powered==XGetPixel(images[3],x,y));bolt+=powered!=paper;
        }
        for(int x=0;x<width;x++){
            unsigned long normal=XGetPixel(images[0],x,y),powered=XGetPixel(images[1],x+reserve,y);
            unsigned long bypass=XGetPixel(images[2],x,y),both=XGetPixel(images[3],x+reserve,y);
            assert(normal==powered&&bypass==both);hatch+=normal!=bypass;
        }
    }
    assert(bolt>0&&hatch>0);
    for(int i=0;i<4;i++)XDestroyImage(images[i]);
    ku_clear(c,area);KuRect r=area;r.w=width;
    ku_battery_power_scaled(c,r,100,false,true,false,true,"");
    assert(pixel(d,p,r.x+30,r.y+24)==ink);assert(pixel(d,p,r.x+55,r.y+24)==ink);
    /* Unknown is an empty outline with a visible dash, not 0% or hidden. */
    ku_clear(c,area);ku_battery_power_scaled(c,r,-1,false,false,true,true,"—");
    assert(pixel(d,p,r.x+1,r.y+24)==ink);
    assert(pixel(d,p,r.x+30,r.y+24)==paper);
    int label_pixels=0;
    for(int y=38;y<62;y++)for(int x=0;x<r.w;x++)label_pixels+=pixel(d,p,r.x+x,r.y+y)!=paper;
    assert(label_pixels>0);
}
