/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "pb626-gesture.h"
#include <unistd.h>
#include <assert.h>
int main(void){
    PgConfig c=pg_defaults();assert(pg_valid(c)&&c.hold==500&&c.step==48);
    c.hold=299;assert(!pg_valid(c));c=pg_defaults();c.scroll=2;assert(!pg_valid(c));
    assert(pg_parse("1 1 1 1 500 48",&c)&&c.select&&c.menu&&c.handles&&c.hold==500&&c.step==48);
    assert(pg_parse("1 1 0 1 0 1 550 64",&c)&&!c.scroll&&!c.menu&&c.handles);
    assert(!pg_parse("1 1 0 1 0 1 551 64",&c));
    strcpy(c.exceptions,"Firefox, NEdit, foo-bar");assert(pg_excluded(&c,"firefox")&&pg_excluded(&c,"NEdit")&&!pg_excluded(&c,"fire"));
    strcpy(c.exceptions,",  Firefox  ,, foo-bar , NEdit,  ");
    assert(pg_excluded(&c,"FIREFOX")&&pg_excluded(&c,"foo-bar")&&pg_excluded(&c,"nedit"));
    assert(!pg_excluded(&c,"Firefox ")&&!pg_excluded(&c,"foo")&&!pg_excluded(&c,"")&&!pg_excluded(&c,NULL));
    assert(pg_axis(4,5,16)==PG_PENDING);
    assert(pg_axis(24,22,16)==PG_PENDING);
    assert(pg_axis(-32,10,16)==PG_HORIZONTAL);
    assert(pg_axis(5,32,16)==PG_VERTICAL);
    assert(pg_page_delta(PG_HORIZONTAL,-100,20,76)==1);
    assert(pg_page_delta(PG_HORIZONTAL,100,20,76)==-1);
    assert(!pg_page_delta(PG_HORIZONTAL,30,0,76));
    assert(!pg_page_delta(PG_VERTICAL,200,0,76));
    assert(!pg_page_delta(PG_HORIZONTAL,100,90,76));
    PgDrag drag=pg_drag_begin(100,100);
    assert(!pg_drag_motion(&drag,110,105)&&!drag.moved);
    assert(pg_drag_motion(&drag,70,100)&&drag.moved&&drag.axis==PG_HORIZONTAL);
    assert(!pg_drag_finish(&drag,100,100,76)&&drag.moved);
    drag=pg_drag_begin(100,100);
    assert(pg_drag_motion(&drag,100,160)&&drag.axis==PG_VERTICAL);
    assert(!pg_drag_finish(&drag,10,100,76));
    drag=pg_drag_begin(100,100);
    assert(pg_drag_finish(&drag,10,100,76)==1&&drag.moved);
    drag=pg_drag_begin(100,100);
    assert(!pg_drag_finish(&drag,104,104,76)&&!drag.moved);
    char dir[]="/tmp/pb626-gesture-XXXXXX",sub[128],path[4096],replacement[160];
    assert(mkdtemp(dir));assert(setenv("XDG_CONFIG_HOME",dir,1)==0);
    snprintf(sub,sizeof sub,"%s/kaarne",dir);assert(mkdir(sub,0700)==0);
    assert(pg_cached_config().hold==500);
    assert(pg_config_path(path));
    snprintf(replacement,sizeof replacement,"%s/new",sub);
    FILE *file=fopen(replacement,"w");assert(file);
    assert(fputs("1 1 1 1 1 1 550 64\n",file)>=0);assert(fclose(file)==0);
    assert(rename(replacement,path)==0);assert(pg_cached_config().hold==550);
    file=fopen(replacement,"w");assert(file);
    assert(fputs("1 1 1 1 1 1 600 64\n",file)>=0);assert(fclose(file)==0);
    assert(rename(replacement,path)==0);assert(pg_cached_config().hold==600);
    assert(unlink(path)==0);assert(pg_cached_config().hold==500);
    assert(rmdir(sub)==0);assert(rmdir(dir)==0);
    puts("Gesture policy: OK");return 0;
}
