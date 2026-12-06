/* Tight bounds of the exact alpha samples used by themed_render(). */
static KuRect status_symbol_bounds(const unsigned char *data,int side){
    if(!data||side<=0)return (KuRect){0,0,side,side};
    int left=side,top=side,right=0,bottom=0;
    for(int y=0;y<side;y++)for(int x=0;x<side;x++)
        if(data[(y*ICON_SIZE/side)*ICON_SIZE+x*ICON_SIZE/side]>>4){
            left=min(left,x);top=min(top,y);right=max(right,x+1);bottom=max(bottom,y+1);
        }
    return right>left&&bottom>top?(KuRect){left,top,right-left,bottom-top}:(KuRect){0,0,side,side};
}
static KuRect status_themed_bounds(Shell *s,const char *tag,int side){
    Icon *i=icon_get(s,tag);
    /* Keep a provisional slot while the async cache is loading. */
    return status_symbol_bounds(i&&i->found?i->data:NULL,side);
}
static KuRect status_icon_rect(bool vertical,int pos,int thick,int side,KuRect b){
    return vertical?(KuRect){(thick-b.w)/2-b.x,pos-b.y,side,side}:
        (KuRect){pos-b.x,(thick-b.h)/2-b.y,side,side};
}
