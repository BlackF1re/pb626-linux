/* Tight bounds of the same sampled native glyphs as glyph_mask(). */
static void glyph_bounds_add(KuRect *b,int side,const uint64_t *rows,int first,int count){
    for(int y=0;y<side;y++){
        int sy=y*40/side-first;if(sy<0||sy>=count)continue;
        for(int x=0;x<side;x++)if(rows[sy]&(UINT64_C(1)<<(39-x*40/side))){
            if(!b->w)*b=(KuRect){x,y,1,1};
            else {int right=max(b->x+b->w,x+1),bottom=max(b->y+b->h,y+1);
                b->x=min(b->x,x);b->y=min(b->y,y);b->w=right-b->x;b->h=bottom-b->y;}
        }
    }
}
KuRect ku_wifi_status_bounds(int side,int state){
    side=min(40,side);if(side<=0)return (KuRect){0};KuRect b={0};
    if(state==1)glyph_bounds_add(&b,side,GLYPH_disconnected);
    else if(state==2)glyph_bounds_add(&b,side,GLYPH_alert);
    else if(state==3)glyph_bounds_add(&b,side,GLYPH_monitor);
    else {glyph_bounds_add(&b,side,GLYPH_wifi0);glyph_bounds_add(&b,side,GLYPH_wifi1);
        glyph_bounds_add(&b,side,GLYPH_wifi2);glyph_bounds_add(&b,side,GLYPH_wifi3);}
    return b.w?b:(KuRect){0,0,side,side};
}
