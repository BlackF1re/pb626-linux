/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_RUNTIME_POLICY_H
#define PB626_RUNTIME_POLICY_H
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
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
/* Link helper header: actual RSSI and associated BSSID, or '-' if unknown. */
static inline bool pb_link_parse(const char *text,int *dbm,char bssid[18]){
    char addr[18],extra;int value;
    if(!text||sscanf(text,"%d %17s %c",&value,addr,&extra)!=2||value>0||value<-120)return false;
    if(strcmp(addr,"-")){
        if(strlen(addr)!=17)return false;
        for(int i=0;i<17;i++)
            if(i%3==2?addr[i]!=':':!strchr("0123456789abcdefABCDEF",addr[i]))return false;
    }
    *dbm=value;snprintf(bssid,18,"%s",addr);return true;
}
/* A helper's byte limit excludes the trailing NUL. Never double the
 * allocation past that limit merely to fit the terminator. Zero is failure.
 * Current callers use limits far below SIZE_MAX. */
static inline size_t pb_job_capacity(size_t cap,size_t len,size_t extra,size_t limit){
    if(limit==(size_t)-1||len>limit||extra>limit-len||cap>limit+1)return 0;
    size_t needed=len+extra+1;
    if(cap>=needed)return cap;
    size_t maximum=limit+1;
    size_t grown=cap? (cap>maximum/2?maximum:cap*2):16384;
    if(grown>maximum)grown=maximum;
    return grown<needed?needed:grown;
}
/* Take only visible logical bounds, from the trailing edge. */
static inline bool pb_status_take(int *cursor,int extent,int gap,int padding,int *start){
    if(extent<=0||*cursor-padding<extent)return false;
    *start=*cursor-extent;*cursor=*start-gap;return true;
}
#endif
