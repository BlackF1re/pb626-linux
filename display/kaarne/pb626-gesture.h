/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_GESTURE_H
#define PB626_GESTURE_H
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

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
static inline bool pg_config_path(char path[4096]){

    const char *base=getenv("XDG_CONFIG_HOME"),*suffix="/kaarne/gestures.conf";
    if(!base||!*base){base=getenv("HOME");suffix="/.config/kaarne/gestures.conf";}
    if(!base)return false;
    int n=snprintf(path,4096,"%s%s",base,suffix);
    return n>=0&&n<4096;
}
static inline PgConfig pg_read_config(const char *path){
    PgConfig c=pg_defaults(),v;char line[512];
    FILE *file=fopen(path,"r");if(!file)return c;
    bool ok=fgets(line,sizeof line,file)&&pg_parse(line,&v);
    if(ok&&fgets(line,sizeof line,file)){
        line[strcspn(line,"\r\n")]=0;
        if(strlen(line)>=sizeof v.exceptions)ok=false;
        else memcpy(v.exceptions,line,strlen(line)+1);
    }
    fclose(file);return ok&&pg_valid(v)?v:c;
}
static inline PgConfig pg_config(void){
    char path[4096];
    return pg_config_path(path)?pg_read_config(path):pg_defaults();
}
/* The settings writer replaces the file atomically. Check metadata at the
 * start of a gesture, never open and parse it on every touch. */
static inline PgConfig pg_cached_config(void){
    static PgConfig cached;
    static struct stat previous;
    static char previous_path[4096];
    static bool valid;
    char path[4096];struct stat current;
    if(!pg_config_path(path)||stat(path,&current)!=0){
        valid=false;return pg_defaults();
    }
    if(!valid||strcmp(path,previous_path)||current.st_dev!=previous.st_dev||
       current.st_ino!=previous.st_ino||current.st_size!=previous.st_size||
       current.st_mtime!=previous.st_mtime||current.st_ctime!=previous.st_ctime){
        cached=pg_read_config(path);previous=current;
        memcpy(previous_path,path,strlen(path)+1);valid=true;
    }
    return cached;
}
static inline bool pg_excluded(const PgConfig *c,const char *name){
    if(!name||!*name)return false;
    const char *p=c->exceptions;size_t len=strlen(name);
    while(*p){
        p+=strspn(p," ,");size_t span=strcspn(p,","),n=span;
        while(n&&p[n-1]==' ')n--;
        if(n==len){
            size_t i=0;
            while(i<n&&tolower((unsigned char)p[i])==tolower((unsigned char)name[i]))i++;
            if(i==n)return true;
        }
        p+=span;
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
/* Shared touch-only page drag state. Once movement crosses the slop,
 * a return to the original point must not become a click. */
typedef struct {int x,y,axis;bool moved;} PgDrag;
static inline PgDrag pg_drag_begin(int x,int y){
    return (PgDrag){.x=x,.y=y,.axis=PG_PENDING};
}
static inline bool pg_drag_motion(PgDrag *drag,int x,int y){
    int dx=x-drag->x,dy=y-drag->y;
    if(abs(dx)<16&&abs(dy)<16)return false;
    drag->moved=true;
    if(drag->axis==PG_PENDING)drag->axis=pg_axis(dx,dy,16);
    return true;
}
static inline int pg_drag_finish(PgDrag *drag,int x,int y,int threshold){
    pg_drag_motion(drag,x,y);
    return pg_page_delta(drag->axis,x-drag->x,y-drag->y,threshold);
}
#endif
