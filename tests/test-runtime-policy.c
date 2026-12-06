/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pb626-runtime-policy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    int state=PB_CONN_UNKNOWN;unsigned failures=0;
    assert(pb_conn_result(&state,&failures,PB_PROBE_FULL)==300000);
    assert(state==PB_CONN_FULL&&!failures);
    assert(pb_conn_result(&state,&failures,PB_PROBE_FAILURE)==5000);
    assert(state==PB_CONN_FULL&&failures==1&&!pb_conn_warning(state));
    assert(pb_conn_result(&state,&failures,PB_PROBE_FULL)==300000&&!failures);
    assert(pb_conn_result(&state,&failures,PB_PROBE_FAILURE)==5000);
    assert(pb_conn_result(&state,&failures,PB_PROBE_FAILURE)==10000);
    assert(pb_conn_result(&state,&failures,PB_PROBE_FAILURE)==30000);
    assert(state==PB_CONN_LIMITED&&pb_conn_warning(state));
    assert(pb_conn_result(&state,&failures,PB_PROBE_FULL)==300000);
    assert(state==PB_CONN_FULL&&!failures);
    assert(pb_conn_result(&state,&failures,PB_PROBE_PORTAL)==30000);
    assert(state==PB_CONN_PORTAL&&pb_conn_warning(state));
    assert(pb_conn_result(&state,&failures,PB_PROBE_UNKNOWN)==300000);
    assert(state==PB_CONN_UNKNOWN&&!failures&&!pb_conn_warning(state));
    for(int gap=0;gap<=32;gap++){
        for(unsigned mask=0;mask<8;mask++){
            int widths[]={74,40,40},cursor=744,last=744;
            for(unsigned i=0;i<3;i++)if(mask&(1u<<i)){
                int start=-1;
                assert(pb_status_take(&cursor,widths[i],gap,16,&start));
                assert(start+widths[i]==last);
                assert(cursor==start-gap);last=cursor;
            }
        }
    }
    int cursor=24,start=0;
    assert(!pb_status_take(&cursor,40,8,16,&start)&&cursor==24);
    puts("PB626 runtime policy: OK");return 0;
}
