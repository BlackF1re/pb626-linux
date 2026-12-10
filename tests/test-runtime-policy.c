/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pb626-runtime-policy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    int dbm;char bssid[18];
    assert(pb_link_parse("-67 00:11:22:33:44:55",&dbm,bssid)&&dbm==-67&&!strcmp(bssid,"00:11:22:33:44:55"));
    assert(pb_link_parse("0 -",&dbm,bssid)&&dbm==0&&!strcmp(bssid,"-"));
    assert(!pb_link_parse("-121 -",&dbm,bssid));
    assert(!pb_link_parse("-55 xx:11:22:33:44:55",&dbm,bssid));
    assert(!pb_link_parse("-55 00:11:22:33:44:55 extra",&dbm,bssid));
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
    /* In particular, exactly 512 KiB and 8 MiB of valid output must not
     * consume an extra power-of-two allocation for the NUL terminator. */
    const size_t limits[]={524288u,8u*1024u*1024u};
    for(unsigned i=0;i<sizeof limits/sizeof limits[0];i++){
        size_t limit=limits[i],cap=0,len=0;
        while(len<limit){
            size_t n=limit-len<8192?limit-len:8192;
            cap=pb_job_capacity(cap,len,n,limit);len+=n;
            assert(cap>=len+1&&cap<=limit+1);
        }
        assert(cap==limit+1);
        assert(!pb_job_capacity(cap,len,1,limit));
        assert(!pb_job_capacity(cap,len,(size_t)-1,limit));
        assert(pb_job_capacity(cap,len,0,limit)==cap);
    }
    assert(pb_job_capacity(0,0,1,1)==2);
    assert(!pb_job_capacity(2,2,0,1));
    assert(!pb_job_capacity(0,0,0,(size_t)-1));
    int cursor=24,start=0;
    assert(!pb_status_take(&cursor,40,8,16,&start)&&cursor==24);
    puts("PB626 runtime policy: OK");return 0;
}
