/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_RUNTIME_POLICY_H
#define PB626_RUNTIME_POLICY_H
#include <stdbool.h>
enum { PB_CONN_UNKNOWN, PB_CONN_FULL, PB_CONN_LIMITED, PB_CONN_PORTAL };
enum PbProbe { PB_PROBE_UNKNOWN, PB_PROBE_FULL, PB_PROBE_FAILURE, PB_PROBE_PORTAL };
static inline unsigned pb_conn_result(int *state,unsigned *failures,enum PbProbe probe){
    switch(probe){
    case PB_PROBE_FULL:
        *state=PB_CONN_FULL;*failures=0;return 300000;
    case PB_PROBE_PORTAL:
        *state=PB_CONN_PORTAL;*failures=0;return 30000;
    case PB_PROBE_UNKNOWN:
        *state=PB_CONN_UNKNOWN;*failures=0;return 300000;
    case PB_PROBE_FAILURE:
        if(*failures<3)++*failures;
        if(*failures>=3){*state=PB_CONN_LIMITED;return 30000;}
        return *failures==1?5000:10000;
    }
    return 300000;
}
static inline bool pb_conn_warning(int state){
    return state==PB_CONN_LIMITED||state==PB_CONN_PORTAL;
}
/* Take only visible logical bounds, from the trailing edge. */
static inline bool pb_status_take(int *cursor,int extent,int gap,int padding,int *start){
    if(extent<=0||*cursor-padding<extent)return false;
    *start=*cursor-extent;*cursor=*start-gap;return true;
}
#endif
