/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_GESTURE_H
#define PB626_GESTURE_H
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef struct {int enabled,pages,scroll,select,menu,handles,hold,step;char exceptions[256];} PgConfig;
static inline PgConfig pg_defaults(void){
    return (PgConfig){.enabled=1,.pages=1,.scroll=1,.select=1,.menu=1,.handles=1,.hold=500,.step=48};
}
static inline bool pg_bit(int v){return v==0||v==1;}
static inline bool pg_valid(PgConfig c){
    return pg_bit(c.enabled)&&pg_bit(c.pages)&&pg_bit(c.scroll)&&pg_bit(c.select)&&
           pg_bit(c.menu)&&pg_bit(c.handles)&&c.hold>=300&&c.hold<=1000&&
           (c.hold-300)%50==0&&c.step>=24&&c.step<=96&&(c.step-24)%8==0&&
           strlen(c.exceptions)<sizeof c.exceptions&&
           strspn(c.exceptions,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-, ")==strlen(c.exceptions);
}
static inline bool pg_parse(const char *line,PgConfig *out){
    PgConfig c=pg_defaults();char extra;int n=sscanf(line,"%d %d %d %d %d %d %d %d %c",
        &c.enabled,&c.pages,&c.scroll,&c.select,&c.menu,&c.handles,&c.hold,&c.step,&extra);
    if(n==6){
        /* Migrate the initial six-field distribution format. */
        c.hold=c.menu;c.step=c.handles;c.menu=c.select;c.handles=1;
    }else if(n!=8)return false;
    if(!pg_valid(c))return false;
    *out=c;return true;
}
static inline PgConfig pg_config(void){
    PgConfig c=pg_defaults(),v;char path[4096],line[512];
    const char *base=getenv("XDG_CONFIG_HOME"),*suffix="/kaarne/gestures.conf";
    if(!base||!*base){base=getenv("HOME");suffix="/.config/kaarne/gestures.conf";}
    if(!base||snprintf(path,sizeof path,"%s%s",base,suffix)>=(int)sizeof path)return c;
    FILE *file=fopen(path,"r");if(!file)return c;
    bool ok=fgets(line,sizeof line,file)&&pg_parse(line,&v);
    if(ok&&fgets(line,sizeof line,file)){
        line[strcspn(line,"\r\n")]=0;
        if(strlen(line)>=sizeof v.exceptions)ok=false;
        else memcpy(v.exceptions,line,strlen(line)+1);
    }
    fclose(file);return ok&&pg_valid(v)?v:c;
}
static inline bool pg_excluded(const PgConfig *c,const char *name){
    if(!name||!*name)return false;
    const char *p=c->exceptions;
    while(*p){
        p+=strspn(p," ,");size_t n=strcspn(p,",");
        while(n&&p[n-1]==' ')n--;
        if(n==strlen(name)){
            bool same=true;
            for(size_t i=0;i<n;i++)if(tolower((unsigned char)p[i])!=tolower((unsigned char)name[i]))same=false;
            if(same)return true;
        }
        p+=strcspn(p,",");
        if(*p)p++;
    }
    return false;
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
