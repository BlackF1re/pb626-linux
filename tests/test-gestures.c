/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pb626-gesture.h"
#include <assert.h>
int main(void){
    PgConfig c=pg_defaults();assert(pg_valid(c)&&c.hold==500&&c.step==48);
    c.hold=299;assert(!pg_valid(c));c=pg_defaults();c.scroll=2;assert(!pg_valid(c));
    assert(pg_parse("1 1 1 1 500 48",&c)&&c.select&&c.menu&&c.handles&&c.hold==500&&c.step==48);
    assert(pg_parse("1 1 0 1 0 1 550 64",&c)&&!c.scroll&&!c.menu&&c.handles);
    assert(!pg_parse("1 1 0 1 0 1 551 64",&c));
    strcpy(c.exceptions,"Firefox, NEdit, foo-bar");assert(pg_excluded(&c,"firefox")&&pg_excluded(&c,"NEdit")&&!pg_excluded(&c,"fire"));
    assert(pg_axis(4,5,16)==PG_PENDING);
    assert(pg_axis(24,22,16)==PG_PENDING);
    assert(pg_axis(-32,10,16)==PG_HORIZONTAL);
    assert(pg_axis(5,32,16)==PG_VERTICAL);
    assert(pg_page_delta(PG_HORIZONTAL,-100,20,76)==1);
    assert(pg_page_delta(PG_HORIZONTAL,100,20,76)==-1);
    assert(!pg_page_delta(PG_HORIZONTAL,30,0,76));
    assert(!pg_page_delta(PG_VERTICAL,200,0,76));
    assert(!pg_page_delta(PG_HORIZONTAL,100,90,76));
    puts("Gesture policy: OK");return 0;
}
