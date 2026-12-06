/* Original geometry at 40 px; scale the native mask into smaller slots. */
static void glyph_mask(KuCanvas *c,KuRect r,const uint64_t *rows,int first,int count,KuColor col){
    int side=min(40,min(r.w,r.h));if(side<=0)return;
    int ox=r.x+(r.w-side)/2,oy=r.y+(r.h-side)/2;
    XRectangle rects[800];int n=0;
    for(int y=0;y<side;y++){
        int sy=y*40/side-first;if(sy<0||sy>=count)continue;
        for(int x=0;x<side;){
            if(!(rows[sy]&(UINT64_C(1)<<(39-x*40/side)))){x++;continue;}
            int start=x++;while(x<side&&(rows[sy]&(UINT64_C(1)<<(39-x*40/side))))x++;
            rects[n++]=(XRectangle){(short)(ox+start),(short)(oy+y),(unsigned short)(x-start),1};
        }
    }
    color(c,col);if(n)XFillRectangles(c->display,c->drawable,c->gc,rects,n);
}
