/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_GESTURE_H
#define PB626_GESTURE_H
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {int enabled,pages,scroll,menu,hold,step;} PgConfig;
static inline PgConfig pg_defaults(void){return (PgConfig){1,1,1,1,500,48};}
static inline bool pg_valid(PgConfig c){
    return (c.enabled==0||c.enabled==1)&&(c.pages==0||c.pages==1)&&
           (c.scroll==0||c.scroll==1)&&(c.menu==0||c.menu==1)&&
           c.hold>=300&&c.hold<=1000&&c.step>=24&&c.step<=96;
}
static inline PgConfig pg_config(void){
    PgConfig c=pg_defaults(),v;char path[4096],extra;
    const char *base=getenv("XDG_CONFIG_HOME"),*suffix="/kaarne/gestures.conf";
    if(!base||!*base){base=getenv("HOME");suffix="/.config/kaarne/gestures.conf";}
    if(!base||snprintf(path,sizeof path,"%s%s",base,suffix)>=(int)sizeof path)return c;
    FILE *file=fopen(path,"r");if(!file)return c;
    int n=fscanf(file,"%d %d %d %d %d %d %c",&v.enabled,&v.pages,&v.scroll,&v.menu,&v.hold,&v.step,&extra);
    fclose(file);return n==6&&pg_valid(v)?v:c;
}
enum { PG_PENDING,PG_HORIZONTAL,PG_VERTICAL,PG_HOLD,PG_CANCEL };
/* Coordinates are root pixels, not raw sensor units. Axis is immutable once chosen. */
static inline int pg_axis(int dx,int dy,int slop){
    int x=abs(dx),y=abs(dy);
    if(x<slop&&y<slop)return PG_PENDING;
    if(x*3>=y*4)return PG_HORIZONTAL;
    if(y*3>=x*4)return PG_VERTICAL;
    return PG_PENDING;
}
static inline int pg_page_delta(int axis,int dx,int dy,int threshold){
    return axis==PG_HORIZONTAL&&abs(dx)>=threshold&&abs(dx)*3>=abs(dy)*4?(dx<0?1:-1):0;
}
#endif
