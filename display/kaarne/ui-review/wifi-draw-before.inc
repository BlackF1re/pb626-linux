/* Original native Wi-Fi raster. */
static void glyph_mask(KuCanvas *c,KuRect r,const uint64_t *rows,int first,int count,KuColor col){
    int ox=r.x+(r.w-40)/2,oy=r.y+(r.h-40)/2;
    XRectangle rects[800];int n=0;
    for(int y=0;y<count;y++){
        for(int x=0;x<40;){
            if(!(rows[y]&(UINT64_C(1)<<(39-x)))){x++;continue;}
            int start=x++;while(x<40&&(rows[y]&(UINT64_C(1)<<(39-x))))x++;
            rects[n++]=(XRectangle){(short)(ox+start),(short)(oy+first+y),(unsigned short)(x-start),1};
        }
    }
    color(c,col);if(n)XFillRectangles(c->display,c->drawable,c->gc,rects,n);
}
