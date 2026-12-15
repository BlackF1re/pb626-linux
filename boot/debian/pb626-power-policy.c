/* SPDX-License-Identifier: GPL-2.0-or-later */
/* On-demand board policy: standard Linux power_supply, wakeup, backlight
 * and systemd APIs. Called by the existing locked board controller. */
#define _POSIX_C_SOURCE 200809L
#include <glib.h>
#include <stdbool.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include "pb626-fuel-gauge.h"
#define STATE "/var/lib/pb626/"
#define BAT "/sys/class/power_supply/axp20x-battery/"
#define CHARGE BAT "charge_behaviour"
#define BYPASS_STATE "/run/pb626-bypass"
#define USB "/sys/class/power_supply/axp20x-usb/"
#define SAMPLE "/run/pb626-battery-sample"
#define CHECKPOINT "battery-sample"
#define LOW_SAMPLE SAMPLE ".low"
#define REST_SAMPLE SAMPLE ".rest"
#define WAKE "/sys/class/power_supply/axp20x-usb/power/wakeup"
static char *read_text(const char *path){
    char *s=NULL;gsize n=0;
    if(!g_file_get_contents(path,&s,&n,NULL)||n>4096){g_free(s);return NULL;}
    return g_strstrip(s);
}
static bool integer(const char *s,int lo,int hi,int *out){
    if(!s||!*s||strspn(s,"0123456789")!=strlen(s))return false;
    errno=0;char *end;long n=strtol(s,&end,10);
    if(errno||*end||n<lo||n>hi)return false;
    *out=(int)n;return true;
}
static bool read_int(const char *p,int lo,int hi,int *out){
    g_autofree char *s=read_text(p);return integer(s,lo,hi,out);
}
static bool write_text(const char *p,const char *s){
    int fd=open(p,O_WRONLY|O_CLOEXEC);if(fd<0)return false;
    size_t len=strlen(s);ssize_t n;
    do n=write(fd,s,len);while(n<0&&errno==EINTR);
    int rc=close(fd);return n==(ssize_t)len&&rc==0;
}
static bool write_int(const char *p,int n){
    char s[32];snprintf(s,sizeof s,"%d\n",n);return write_text(p,s);
}
static bool save(const char *name,const char *s){
    if(g_mkdir_with_parents(STATE,0700))return false;
    g_autofree char *p=g_strconcat(STATE,name,NULL);
    return g_file_set_contents_full(p,s,-1,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0600,NULL);
}
enum Mode { AUTO,LIMIT,BYPASS };
static const char *const modes[]={"auto","limit","bypass"};
typedef struct {enum Mode mode;int limit,mah;} Charge;
static bool parse_charge(const char *m,const char *l,const char *mah,Charge *c){
    int i=0;for(;i<3;i++)if(!strcmp(m,modes[i]))break;
    if(i==3||!integer(l,50,100,&c->limit)||!integer(mah,0,10000,&c->mah))return false;
    c->mode=(enum Mode)i;return true;
}
static bool charge_config(Charge *c){
    *c=(Charge){AUTO,80,0};
    g_autofree char *s=read_text(STATE "charge-policy");
    if(!s)return !g_file_test(STATE "charge-policy",G_FILE_TEST_EXISTS);
    char m[16],l[16],mah[16],extra;
    return sscanf(s,"%15s %15s %15s %c",m,l,mah,&extra)==3&&parse_charge(m,l,mah,c);
}
static int inhibited(const char *s){
    if(!s)return -1;
    if(strstr(s,"[inhibit-charge]")||!strcmp(s,"inhibit-charge"))return 1;
    if(strstr(s,"[auto]")||!strcmp(s,"auto"))return 0;
    return -1;
}
static int charge_state(void){
    g_autofree char *s=read_text(CHARGE);return inhibited(s);
}
static bool charge_write(bool disable){
    int old=charge_state();
    return old>=0&&(old==(int)disable||(write_text(CHARGE,disable?"inhibit-charge\n":"auto\n")&&charge_state()==(int)disable));
}
/* SOC in thousandths of a percentage point. The counter is mod 2^32. */
static long long seconds(clockid_t clock)
{
    struct timespec ts;
    return clock_gettime(clock, &ts) ? -1 : ts.tv_sec;
}

/* The original conservative cross-boot limit is retained for unit fixtures. */
static void estimate_battery(PbBatterySample *next, const PbBatterySample *old,
                             int raw, bool same_boot, bool full)
{
    pb626_estimate_battery(next, old, raw, same_boot, full, next->full / 33);
}
#define HEALTH "/run/pb626-battery-health"
#define CYCLE "/run/pb626-battery-health-cycle"
#define CYCLE_STATE "battery-health-cycle"
#define HEALTH_STATE "battery-health"
#define PARTIAL "/run/pb626-battery-partial"
#define PARTIAL_STATE "battery-partial"
typedef PbBatteryHealth Health;
static bool health_bucket_valid(int design,int value,int count,int source)
{
    return count>=0 && count<pb626_health_required(source) &&
           ((!count&&!value) || (count&&value<=design&&pb626_health_candidate(design,value)));
}
static Health health_parse(int design,const char *s)
{
    Health h={.design=design}, stored={0};
    if (!s) return h;
    int end=0;
    int n=sscanf(s,"%d %d %d %d %d %d %d %d%n",&stored.design,&stored.usable,
        &stored.cycles,&stored.source,&stored.full_candidate,&stored.full_count,
        &stored.partial_candidate,&stored.partial_count,&end);
    if (n==3 || n==4 || n==7) {
        int pending=0, pending_count=0, pending_source=0;
        stored=(Health){0}; end=0;
        n=sscanf(s,"%d %d %d %d %d %d %d%n",&stored.design,&stored.usable,
            &stored.cycles,&pending,&stored.source,&pending_count,&pending_source,&end);
        if(n==3 || n==4) {
            end=0;
            n=sscanf(s,"%d %d %d %d%n",&stored.design,&stored.usable,&stored.cycles,&pending,&end);
            if(n==3) { pending=0; n=sscanf(s,"%d %d %d%n",&stored.design,&stored.usable,&stored.cycles,&end); }
            stored.source=PB_HEALTH_FULL;
            pending_count=pending>0&&pending<stored.usable&&stored.cycles>=2?1:0;
            pending_source=pending_count?PB_HEALTH_FULL:0;
        } else if(n!=7) return h;
        if(stored.usable>design) stored.usable=design;
        if(!pb626_health_confirmed(&stored)) {
            if(stored.source==PB_HEALTH_FULL) {
                stored.full_candidate=stored.usable;stored.full_count=stored.cycles;
            } else {
                stored.partial_candidate=stored.usable;stored.partial_count=stored.cycles;
            }
        } else if(pending_count) {
            if(pending_source==PB_HEALTH_FULL) {
                stored.full_candidate=pending;stored.full_count=pending_count;
            } else if(pending_source==PB_HEALTH_PARTIAL) {
                stored.partial_candidate=pending;stored.partial_count=pending_count;
            } else return h;
        }
    } else if(n!=8) return h;
    if (n==8 && end && s[end] && stored.design==design) {
        char extra;
        if (s[end]==' ' && s[end+1]=='v') {
            if (sscanf(s+end," v2 %d %d %d %lld %lld %d %d %d %d %d %d %c",
                &stored.wear_trial,&stored.segments,&stored.weight,&stored.sum,&stored.squares,
                &stored.pool_mask,&stored.coverage,&stored.repeats,&stored.local,
                &stored.conflict,&stored.available,&extra)!=11) return h;
        } else {
            int centers,last;
            if (sscanf(s+end," %d %d %d %lld %lld %d %d %c",&stored.wear_trial,&stored.segments,
                &stored.weight,&stored.sum,&stored.squares,&centers,&last,&extra)!=7 ||
                last<0 || last>99 || centers<stored.weight || centers>99LL*stored.weight) return h;
            if (last) stored.coverage=pb626_region(last);
            if (stored.weight>0) stored.pool_mask=pb626_region(centers/stored.weight);
        }
        if (stored.pool_mask<0 || stored.pool_mask>=(1<<20) || stored.coverage<0 ||
            stored.coverage>=(1<<20) || (!!stored.pool_mask != !!stored.weight) ||
            (stored.coverage && !stored.partial_count) ||
            stored.repeats<0 || stored.repeats>3 || (stored.repeats && !stored.coverage) ||
            stored.local<0 || stored.local>1 || (stored.local && !stored.cycles) ||
            (stored.conflict && (!stored.cycles || stored.conflict>design ||
                !pb626_health_candidate(design,stored.conflict))) ||
            (stored.available && (!stored.wear_trial || stored.available>=stored.usable ||
                stored.available<stored.wear_trial)) ||
            (stored.wear_trial && (stored.cycles<6 || stored.wear_trial>=stored.usable ||
                !pb626_health_candidate(design,stored.wear_trial))) ||
            stored.weight<0 || stored.weight>=900 || stored.segments<0 ||
            stored.segments>stored.weight || stored.weight>stored.segments*400 ||
            stored.sum<0 || stored.sum>10000LL*stored.weight ||
            stored.squares<0 || stored.squares>100000000LL*stored.weight ||
            stored.squares*stored.weight<stored.sum*stored.sum) return h;
        if (!stored.cycles && !stored.usable && !stored.source && stored.segments &&
            !stored.full_count && !stored.partial_count && !stored.full_candidate &&
            !stored.partial_candidate) return stored;
        end=(int)strlen(s);
    }
    if(!end || s[end] || stored.design!=design || stored.cycles<1 || stored.cycles>1000 ||
       stored.usable>design || !pb626_health_candidate(design,stored.usable) ||
       stored.source<PB_HEALTH_PARTIAL || stored.source>PB_HEALTH_FULL ||
       !health_bucket_valid(design,stored.full_candidate,stored.full_count,PB_HEALTH_FULL) ||
       !health_bucket_valid(design,stored.partial_candidate,stored.partial_count,PB_HEALTH_PARTIAL))
        return h;
    if(!pb626_health_confirmed(&stored)) {
        if(stored.source==PB_HEALTH_FULL) {
            if(stored.cycles!=stored.full_count || stored.usable!=stored.full_candidate) return h;
        } else if(stored.full_count || stored.cycles!=stored.partial_count ||
                  stored.usable!=stored.partial_candidate) return h;
    }
    return stored;
}
static Health health_read(int design)
{
    g_autofree char *s=read_text(STATE HEALTH_STATE);
    return health_parse(design,s);
}
/* Keep the latest 64 accepted observations beyond detailed CSV rotation. */
#define OBSERVATIONS "battery-observations"
static void health_log(const Health *h,int source,long long candidate)
{
    g_autofree char *previous=read_text(STATE OBSERVATIONS);
    const char *tail=previous?previous:"";
    unsigned rows=0;
    for (const char *p=tail; *p; ++p) rows+=*p=='\n';
    while (rows>=63) {
        tail=strchr(tail,'\n')+1;
        --rows;
    }
    g_autofree char *line=g_strdup_printf("%s%s%lld %d %d %lld %d %d\n",
        tail,*tail?"\n":"",(long long)time(NULL),h->design,source,candidate,h->usable,h->cycles);
    if (!save(OBSERVATIONS,line)) fputs("Battery observation log failed\n",stderr);
}
static char *health_format(Health updated)
{
    g_autofree char *base=g_strdup_printf("%d %d %d %d %d %d %d %d",updated.design,
        updated.usable,updated.cycles,updated.source,updated.full_candidate,
        updated.full_count,updated.partial_candidate,updated.partial_count);
    if (!updated.wear_trial && !updated.segments && !updated.coverage &&
        !updated.local && !updated.conflict) return g_strconcat(base,"\n",NULL);
    return g_strdup_printf("%s v2 %d %d %d %lld %lld %d %d %d %d %d %d\n",base,
        updated.wear_trial,updated.segments,updated.weight,updated.sum,updated.squares,
        updated.pool_mask,updated.coverage,updated.repeats,updated.local,
        updated.conflict,updated.available);
}
static void health_accept(Health *h,int source,int candidate,int weight,int center)
{
    Health updated=*h;
    if (weight) candidate=pb626_pool_segment(&updated,candidate,weight,center);
    else if (source==PB_HEALTH_PARTIAL && updated.partial_count &&
             !pb626_agree(candidate,updated.partial_candidate,12)) {
        updated.coverage=updated.repeats=0;
        if (!pb626_health_confirmed(&updated)) updated.local=0;
    }
    if (candidate) pb626_health_learn(&updated,source,candidate);
    if(!memcmp(&updated,h,sizeof updated)) return;
    g_autofree char *line=health_format(updated);
    if(save(HEALTH_STATE,line)) {
        *h=updated;
        if (candidate) health_log(h,source,candidate);
    }
    else fputs("Battery health checkpoint failed\n",stderr);
}
static bool health_publish(Health h)
{
    int pending=pb626_health_confirmed(&h)?h.full_count+h.partial_count:
                h.full_count?h.partial_count:0;
    g_autofree char *s=h.segments || h.wear_trial || h.local || h.conflict ?
        g_strdup_printf("%d %d %d %d %d %d %d\n",h.design,h.usable,h.cycles,h.source,pending,
                        h.segments,h.conflict?3:h.local?2:h.wear_trial!=0) :
        g_strdup_printf("%d %d %d %d %d\n",h.design,h.usable,h.cycles,h.source,pending);
    g_autofree char *previous=NULL;
    if (g_file_get_contents(HEALTH,&previous,NULL,NULL) && !strcmp(previous,s)) return true;
    mode_t mask=umask(022);
    bool ok=g_file_set_contents_full(HEALTH,s,-1,G_FILE_SET_CONTENTS_CONSISTENT,0644,NULL);
    umask(mask);
    return ok;
}
/* Use one hardware snapshot for both net SOC integration and directional
 * throughput. A missing raw snapshot still permits SOC/partial learning,
 * but cannot prove a continuous full-to-low discharge. */
typedef struct { unsigned in, out; int rate; bool valid; } RawCounters;
static RawCounters raw_counters(void)
{
    RawCounters v={0};
    g_autofree char *s=read_text(BAT "axp209_coulomb_raw");
    char extra;
    v.valid=s && sscanf(s,"%u %u %d %c",&v.in,&v.out,&v.rate,&extra)==3 &&
            pb626_counter_rate(v.rate);
    return v;
}
/* A limit is an actuator setting, never a measured SOC. Qualify an
 * uninterrupted window of quiet samples. Count both directions so a
 * hidden top-up with zero net change cannot look like bypass. */
#define SETTLE_SAMPLE SAMPLE ".settle"
#define TRACE_SAMPLE SAMPLE ".trace"
#define CELL_STATE "battery-cell"
typedef struct {
    long long boot, start;
    unsigned in,out;
    int lo,hi,raw;
} Plateau;

static bool plateau_step(Plateau *p,const PbBatterySample *n,const PbBatterySample *old,
                         RawCounters c,int raw,int ocv)
{
    unsigned in=c.valid?c.in:n->counter, out=c.valid?c.out:0;
    if (!old || n->rest<=1 || !old->rest || p->boot!=old->boot ||
        p->start<0 || p->start>p->boot || p->lo<3300000 || p->hi>4350000 ||
        p->lo>p->hi || p->raw<0 || p->raw>100 || abs(p->raw-raw)>1 ||
        p->in!=in || p->out!=out || old->rate!=n->rate ||
        MAX(p->hi,ocv)-MIN(p->lo,ocv)>6000) {
        *p=(Plateau){.boot=n->boot,.start=n->boot,.in=in,.out=out,.lo=ocv,.hi=ocv,.raw=raw};
        return false;
    }
    p->boot=n->boot;
    p->lo=MIN(p->lo,ocv);
    p->hi=MAX(p->hi,ocv);
    /* Five minutes at constant voltage, up to 25 with ADC scatter.
     * A net-only fallback must also pass the original half-hour test. */
    return n->boot-p->start>=300+(p->hi-p->lo)/5 && (c.valid || n->rest==1801);
}

static bool settled(const PbBatterySample *n,const PbBatterySample *old,
                    RawCounters c,int raw,int ocv)
{
    if (!n->rest || ocv<3300000 || ocv>4350000) {
        if (old && old->rest) unlink(SETTLE_SAMPLE);
        return false;
    }
    Plateau p={0};
    int directional;
    char extra;
    g_autofree char *s=read_text(SETTLE_SAMPLE);
    if (!s || sscanf(s,"%lld %lld %u %u %d %d %d %d %c",
            &p.boot,&p.start,&p.in,&p.out,&p.lo,&p.hi,&p.raw,&directional,&extra)!=8 ||
            directional!=c.valid) old=NULL;
    bool ready=plateau_step(&p,n,old,c,raw,ocv);
    g_autofree char *line=g_strdup_printf("%lld %lld %u %u %d %d %d %d",
        p.boot,p.start,p.in,p.out,p.lo,p.hi,p.raw,c.valid);
    return g_file_set_contents(SETTLE_SAMPLE,line,-1,NULL) && ready;
}

/* Store one rested OCV observation per 25 mV band per independent
 * full-to-low discharge. Label it retrospectively using measured charge
 * before/after that rest, never the displayed percentage or limit. */
enum { CELL_BINS=43 };
typedef struct { int uv,soc,votes; } CellPoint;
typedef struct { int eta,votes; CellPoint point[CELL_BINS]; } Cell;
static int cell_bin(int uv) { return (uv-3300000)/25000; }

/* A cell kept under a charge limit may never supply a Full anchor.
 * In that case compare separate visits to the same rested voltage.
 * This weak reference is display-only; it never labels the OCV curve or
 * replaces an independent SOH endpoint. Repeated polls are one visit. */
#define VISITS_SAMPLE SAMPLE ".visits"
typedef struct {
    int rate,design;
    struct { unsigned in,out; int raw,uv,votes; } point[CELL_BINS];
} Visits;

static int visit_step(Visits *v,RawCounters c,int raw,int uv,int design)
{
    int i=cell_bin(uv);
    if (v->rate!=c.rate || v->design!=design)
        *v=(Visits){.rate=c.rate,.design=design};
    if (v->point[i].votes && v->point[i].raw>=0 && v->point[i].raw<=100 &&
        v->point[i].uv>=3300000 && v->point[i].uv<=4350000) {
        long long scale=2048LL*(200/c.rate);
        long long added=(uint32_t)(c.in-v->point[i].in)*scale;
        long long removed=(uint32_t)(c.out-v->point[i].out)*scale;
        bool agree=abs(v->point[i].uv-uv)<=6000 && abs(v->point[i].raw-raw)<=2;
        /* Require movement in both directions, so idle leakage and a
         * monotonic pass through this bin cannot qualify as revisits. */
        if (MAX(added,removed)<=design*135LL) {
            if (MIN(added,removed)<design*45LL/20)
                return agree && v->point[i].votes>=2 ? v->point[i].raw*1000 : -1;
            if (agree) {
                v->point[i].votes=2;
                v->point[i].in=c.in; v->point[i].out=c.out;
                return v->point[i].raw*1000;
            }
        }
    }
    v->point[i].votes=1;
    v->point[i].raw=raw; v->point[i].uv=uv;
    v->point[i].in=c.in; v->point[i].out=c.out;
    return -1;
}
static int visit_reference(RawCounters c,int raw,int uv,int design)
{
    Visits v={0};
    g_autofree char *data=NULL;
    gsize size=0;
    if (g_file_get_contents(VISITS_SAMPLE,&data,&size,NULL) && size==sizeof v)
        memcpy(&v,data,sizeof v);
    int target=visit_step(&v,c,raw,uv,design);
    if (!data || size!=sizeof v || memcmp(data,&v,sizeof v)) {
        if (!g_file_set_contents(VISITS_SAMPLE,(const char *)&v,sizeof v,NULL)) return -1;
    }
    return target;
}

static Cell cell_parse(int design,const char *s)
{
    Cell cell={0};
    int d,end;
    if (!s || sscanf(s,"1 %d %d %d%n",&d,&cell.eta,&cell.votes,&end)!=3 || d!=design ||
        cell.votes<0 || cell.votes>8 || (cell.votes ? cell.eta<950 || cell.eta>1000 : cell.eta!=0))
        return (Cell){0};
    s+=end;
    for (int i=0;i<CELL_BINS;i++) {
        CellPoint *p=&cell.point[i];
        if (sscanf(s," %d %d %d%n",&p->uv,&p->soc,&p->votes,&end)!=3 ||
            p->votes<0 || p->votes>8 || p->soc<0 || p->soc>100000 ||
            (p->votes ? p->uv<3300000 || p->uv>4350000 || cell_bin(p->uv)!=i :
             p->uv!=0 || p->soc!=0)) return (Cell){0};
        s+=end;
    }
    if (*s) return (Cell){0};
    return cell;
}
static char *cell_format(int design,const Cell *cell)
{
    char buf[1536];
    int len=snprintf(buf,sizeof buf,"1 %d %d %d",design,cell->eta,cell->votes);
    for (int i=0;i<CELL_BINS;i++) {
        const CellPoint *p=&cell->point[i];
        len+=snprintf(buf+len,sizeof buf-len," %d %d %d",p->uv,p->soc,p->votes);
    }
    return g_strdup(buf);
}
static void cell_point(Cell *cell,int uv,int soc)
{
    if (uv<3300000 || uv>4350000 || soc<0 || soc>100000) return;
    CellPoint *p=&cell->point[cell_bin(uv)];
    if (p->votes && abs(p->soc-soc)>5000) {
        if (p->votes>1) { --p->votes; return; }
        *p=(CellPoint){0};
    }
    int w=MIN(p->votes,7);
    p->uv=(p->uv*w+uv)/(w+1);
    p->soc=(p->soc*w+soc)/(w+1);
    p->votes=w+1;
}
static int cell_reference(const Cell *cell,int uv)
{
    const CellPoint *lo=NULL,*hi=NULL;
    for (int i=0;i<CELL_BINS;i++) {
        const CellPoint *p=&cell->point[i];
        if (p->votes<2) continue;
        if (p->uv<=uv) lo=p;
        if (p->uv>=uv) { hi=p; break; }
    }
    /* Account for ADC quantisation around a measured point, but do
     * not extrapolate from a single bin to a new part of the curve. */
    if (lo && hi && lo!=hi && hi->soc<=lo->soc) return -1;
    if (lo && uv-lo->uv<=2200) return lo->soc;
    if (hi && hi->uv-uv<=2200) return hi->soc;
    if (!lo || !hi) return -1;
    int span=hi->uv-lo->uv, change=hi->soc-lo->soc;
    if (span>100000 || change<=0 || change>span/2) return -1;
    return lo->soc+(int)((long long)(uv-lo->uv)*change/span);
}
static void cell_efficiency(Cell *cell,long long added,long long removed,int design)
{
    /* Only closed, substantial Full -> Full loops. Reject reversals of
     * the expected loss and large unexplained losses instead of fitting them. */
    if (removed<design*45LL/3 || added>design*54LL || removed>added ||
        removed*100<added*95) return;
    int eta=(int)((removed*1000+added/2)/added);
    if (cell->votes && abs(eta-cell->eta)>15) {
        if (cell->votes>1) { --cell->votes; return; }
        cell->votes=0;
    }
    int w=MIN(cell->votes,7);
    cell->eta=(w*cell->eta+eta+w/2)/(w+1);
    cell->votes=w+1;
}
/* Volatile trace. A missing tick or a counter reset loses this calibration
 * opportunity only. Ordinary health checkpoints are independent of it. */
typedef struct {
    long long boot,added,removed;
    unsigned in,out;
    int design,rate;
    struct { int uv; long long delivered; } point[CELL_BINS];
} CellTrace;

static void cell_observe(Cell *cell,int design,const PbBatterySample *n,const PbBatterySample *old,
                         RawCounters c,bool full,bool stable,int ocv,int direct,bool drift)
{
    CellTrace t={0};
    g_autofree char *data=NULL;
    gsize size=0;
    if (!c.valid || drift) { unlink(TRACE_SAMPLE); return; }
    bool open=old && g_file_get_contents(TRACE_SAMPLE,&data,&size,NULL) && size==sizeof t;
    if (open) {
        memcpy(&t,data,sizeof t);
        open=t.design==design && t.boot==old->boot && t.rate==old->rate && t.rate==n->rate &&
             (uint32_t)(t.in-t.out)==old->counter && t.added>=0 && t.removed>=0 &&
             t.added<=design*54LL && t.removed<=design*54LL;
    }
    Cell before=*cell;
    if (open) {
        long long scale=2048LL*(200/n->rate);
        long long added=(uint32_t)(c.in-t.in)*scale,removed=(uint32_t)(c.out-t.out)*scale;
        long long elapsed=n->boot-old->boot;
        t.added+=added;
        t.removed+=removed;
        open=elapsed>=0 && added+removed<=(MIN(elapsed,86400)*2000000/3600+300)*45 &&
             t.added<=design*54LL && t.removed<=design*54LL;
        if (open && full) cell_efficiency(cell,t.added,t.removed,design);
        if (open && t.added<=300*45LL) {
            if (stable && ocv>=3300000 && ocv<=4350000 && t.removed>t.added) {
                int i=cell_bin(ocv);
                t.point[i].uv=ocv;
                t.point[i].delivered=t.removed-t.added;
            }
            if (direct>0) {
                for (int i=0;i<CELL_BINS;i++) {
                    long long q=t.point[i].delivered;
                    if (q<=0 || q>=t.removed-t.added || q>=direct*45LL) continue;
                    cell_point(cell,t.point[i].uv,100000-(int)(q*100000/(direct*45LL)));
                }
            }
        }
    }
    if (memcmp(&before,cell,sizeof before)) {
        g_autofree char *line=cell_format(design,cell);
        if (!save(CELL_STATE,line)) fputs("Battery calibration save failed\n",stderr);
    }
    if (full) t=(CellTrace){.design=design,.rate=n->rate};
    else if (!open) { if (data) unlink(TRACE_SAMPLE); return; }
    t.in=c.in; t.out=c.out; t.boot=n->boot;
    if (!g_file_set_contents(TRACE_SAMPLE,(const char *)&t,sizeof t,NULL)) unlink(TRACE_SAMPLE);
}

/* Keep the PMIC and coulomb changes across quiet intervals separately.
 * Signed changes telescope, so a gauge rebound cancels the earlier dip.
 * Never assign a loss per hour. An unchanged cell may wait indefinitely. */
typedef struct {
    int last, span;
    long long net45;
} RestBalance;
static bool balance_step(RestBalance *r, int raw, long long elapsed, long long active,
                         bool quiet, long long delta, long long gross)
{
    if (r->last<0 || r->last>100 || r->span < -1000 || r->span>1000 ||
        r->net45 < -1350000000LL || r->net45>1350000000LL ||
        elapsed<0 || elapsed>LLONG_MAX/2000000 || active<0 || active>elapsed+1 ||
        gross>(elapsed*2000000/3600+300)*45) return false;
    if ((quiet || elapsed>active+2) && gross<=elapsed*10000*45/3600+16384) {
        r->span+=raw-r->last;
        r->net45+=delta;
    }
    r->last=raw;
    return true;
}

/* The whole span measures delivered charge. Compare it with the same
 * observation excluding both the gauge movement and the measured charge
 * at rest. When the estimates disagree, only the change supported by
 * both can move an established baseline. Never subtract sleep drain twice. */
static int capacity_evidence(const Health *h, RestBalance rest, int span,
                             long long net45, int whole)
{
    if (!whole || !span || (!rest.span && !rest.net45)) return whole;
    int moving_span=span-rest.span;
    long long moving=net45-rest.net45;
    if (!moving || (moving>0)!=(net45>0) || abs(moving_span)<30 ||
        (moving_span>0)!=(span>0)) return 0;
    long long active=llabs(moving)*100/(45LL*abs(moving_span));
    if (!pb626_health_candidate(h->design,active)) return 0;
    int measured=(int)MIN(active,h->design);
    /* Before confirmation, correct only a downward discrepancy at rest.
     * Voltage recovery on waking must not inflate the discharge span. */
    if (!pb626_health_confirmed(h))
        return span<0 ? MAX(whole,measured) : MIN(whole,measured);
    return CLAMP(h->usable,MIN(whole,measured),MAX(whole,measured));
}

/* After a continuous half hour of rest, compare like-for-like readings
 * at unchanged directional counters. This is evidence of unexplained drift,
 * not an estimate of chemical leakage. Keep the reference in tmpfs only. */
static bool rest_drift(PbBatterySample *next, const PbBatterySample *old,
                       RawCounters c, int raw, int ocv)
{
    if (!c.valid || next->rest!=1801 || !old || old->rest!=1801) {
        if ((old && old->rest==1801) || next->rest==1801) unlink(REST_SAMPLE);
        return false;
    }
    g_autofree char *s=read_text(REST_SAMPLE);
    unsigned in,out;
    int level,volts,soc;
    long long start,pending;
    char extra;
    if (!s || sscanf(s,"%u %u %d %d %d %lld %lld %c",
                     &in,&out,&level,&volts,&soc,&start,&pending,&extra)!=7 ||
        in!=c.in || out!=c.out || level<0 || level>100 || soc<0 || soc>100000 ||
        volts<3000000 || volts>4350000 || start<0 || start>old->boot ||
        pending<0 || (pending && pending<start) || pending>old->boot) {
        g_autofree char *line=g_strdup_printf("%u %u %d %d %d %lld 0\n",
            c.in,c.out,raw,ocv,next->soc,next->boot);
        return !g_file_set_contents(REST_SAMPLE,line,-1,NULL);
    }
    bool drop=level-raw>=3 && volts-ocv>=40000;
    if (drop!=(pending!=0)) {
        pending=drop?next->boot:0;
        g_autofree char *line=g_strdup_printf("%u %u %d %d %d %lld %lld\n",
            in,out,level,volts,soc,start,pending);
        if (!g_file_set_contents(REST_SAMPLE,line,-1,NULL)) return true;
    }
    /* On battery, normal rest correction already runs. In bypass allow
     * at most one percentage point per ten minutes after confirmation,
     * bounded by both the observed drop and the current gauge reading. */
    if (drop && next->usb && next->boot-pending>=120) {
        int target=MAX(raw*1000,soc-(level-raw)*1000);
        if (target<next->soc) {
            long long limit=next->full*45LL*(next->active-old->active)/60000;
            pb626_set_charge45(next,MAX(pb626_charge45(next)-limit,
                                       pb626_charge_from_soc(next->full,target)));
        }
    }
    return drop;
}

/* A partial window is tied to the exact last telemetry record. Keep it in
 * RAM between samples; checkpoint it beside SOC on orderly shutdown. A
 * mismatched pair, unknown clock, rate change or implausible delta discards it. */
typedef struct {
    int design, raw, ocv, rate;
    unsigned counter, in, out;
    int directional, load, pending, weight, center;
    long long boot, net45, gross45;
    RestBalance rest;
} Partial;
static bool partial_read(const char *text, int design, const PbBatterySample *old, Partial *w)
{
    int version,end=0;
    if (!text || !old) return false;
    /* Version 4 ends after the rest balance and has no deferred vote. */
    int legacy_end=0;
    int fields=sscanf(text,"%d %d %d %d %d %u %lld %lld %lld %d %d %u %u %d %lld%n %d %d %d %d%n",
            &version,&w->design,&w->raw,&w->ocv,&w->rate,&w->counter,
            &w->boot,&w->net45,&w->gross45,&w->rest.last,&w->directional,&w->in,&w->out,
            &w->rest.span,&w->rest.net45,&legacy_end,&w->load,&w->pending,&w->weight,&w->center,&end);
    if (fields==15 && version==4) {
        end=legacy_end;
        w->load=w->pending=w->weight=w->center=0;
    } else if (fields!=19 || version!=5) return false;
    if (!end || text[end] || w->center<0 || w->center>99 || (w->weight && !w->center) ||
        w->load<0 || w->load>500000 ||
        w->weight<0 || w->weight>400 || (!w->pending && w->weight) ||
        (w->pending && (!pb626_health_candidate(design,w->pending) || w->pending>design)) ||
        (w->directional!=0 && w->directional!=1) ||
        (w->directional && (uint32_t)(w->in-w->out)!=w->counter) || w->design!=design ||
        w->raw<0 || w->raw>100 || w->ocv<3300000 || w->ocv>4350000 ||
        w->rate!=old->rate || w->counter!=old->counter || w->boot!=old->boot ||
        w->gross45<0 || w->gross45>design*135LL ||
        w->net45 < -w->gross45 || w->net45>w->gross45) return false;
    return true;
}
/* Use the last qualified discharge endpoint before recharge. A short
 * interval never votes on its own. Prefer settled endpoints, and compare
 * loaded samples only at similar currents. Use raw SOC, never corrected SOC. */
static void segment_endpoint(Partial *w,const Health *h,int raw,int ocv,int load)
{
    int span=w->raw-raw;
    int depth=span+w->rest.span;
    int volts=w->ocv-ocv;
    long long charge=w->rest.net45-w->net45;
    int effective=MIN(span,depth);
    if (effective<((load || w->load)?4:2) || volts<effective*2500 || volts>span*20000 ||
        (w->load && load && abs(w->load-load)>75000) ||
        charge<=0 || w->net45>=0 || w->gross45+w->net45>600*45LL) return;
    long long active=charge*100/(45LL*depth);
    long long whole=-w->net45*100/(45LL*span);
    if (!pb626_health_candidate(h->design,active) || !pb626_health_candidate(h->design,whole)) return;
    active=MIN(active,h->design);
    whole=MIN(whole,h->design);
    int value=(int)MAX(active,whole);
    if (pb626_health_confirmed(h))
        value=CLAMP(h->usable,(int)MIN(active,whole),value);
    int width=MIN(effective,20);
    w->pending=value;
    w->center=(w->raw+raw)/2;
    w->weight=width*width;
    if (load || w->load) w->weight/=2;
}
/* A short charge between independently rested endpoints can help
 * bootstrap a limited cell. Require directional counters, reject mixed
 * flow, and discount input measurements relative to delivered charge. */
static int short_charge(const Partial *w,int design,int raw,int ocv,int eta)
{
    int span=raw-w->raw, volts=ocv-w->ocv;
    if (!w->directional || w->load || span<4 || span>=30 || w->rest.span ||
        volts<span*2500 || volts>span*20000 || w->net45<=0 ||
        w->gross45-w->net45>600*45LL) return 0;
    long long value=w->net45*eta/(450LL*span);
    return pb626_health_candidate(design,value)?(int)MIN(value,design):0;
}
static void partial_observe(Health *h, const PbBatterySample *next, const PbBatterySample *old,
                            bool same_boot, long long boot_age, bool reference, int raw, int ocv,
                            bool discard, bool checkpoint, RawCounters counters, bool anchor, int load, bool full_open, int eta)
{
    Partial w={0};
    g_autofree char *text=read_text(same_boot?PARTIAL:STATE PARTIAL_STATE);
    bool valid=!discard && partial_read(text,h->design,old,&w);
    /* A persisted observation is one-use; a later power loss must not replay
     * accepted evidence against an obsolete checkpoint. */
    if (!same_boot) unlink(STATE PARTIAL_STATE);
    if (valid) {
        long long elapsed=same_boot?next->boot-old->boot:boot_age;
        long long delta=pb626_counter_delta45(next,old);
        long long gross=llabs(delta);
        if (w.directional && counters.valid) {
            long long scale=2048LL*(200/next->rate);
            long long added=(uint32_t)(counters.in-w.in)*scale;
            long long removed=(uint32_t)(counters.out-w.out)*scale;
            gross=added+removed;
            if (added-removed!=delta) valid=false;
        }
        if (!valid || w.directional!=counters.valid || next->rate!=old->rate ||
            !balance_step(&w.rest,raw,elapsed,same_boot?next->active-old->active:0,
                          !same_boot || (!old->flow && !next->flow),delta,gross) ||
            (!same_boot && gross>h->design*45LL))
            valid=false;
        else {
            /* Close the old interval before integrating a reversal. Only
             * directional counts can establish a real recharge. */
            if (w.directional && w.net45 < -300*45LL && w.gross45+w.net45+gross+delta>600*45LL && !full_open) {
                if (w.pending) health_accept(h,PB_HEALTH_PARTIAL,w.pending,w.weight,w.center);
                valid=false;
            } else {
                w.net45+=delta; w.gross45+=gross;
                if (w.gross45>h->design*135LL) valid=false;
            }
        }
    }
    if (reference && raw>=0 && raw<=100 && ocv>=3300000 && ocv<=4350000) {
        if (valid && raw>w.raw && w.net45>0) {
            int value=short_charge(&w,h->design,raw,ocv,eta);
            if (value) {
                int width=MIN(raw-w.raw,20);
                health_accept(h,PB_HEALTH_PARTIAL,value,width*width/2,(w.raw+raw)/2);
                valid=false;
            }
        }
        if (valid && !w.load && abs(raw-w.raw)>=30 && abs(raw-w.raw-w.rest.span)>=30) {
            /* Apply efficiency before the design-capacity clamp, keeping
             * the same units for both estimates of unmetered drift. */
            int factor=w.net45>0?eta:1000;
            long long net=w.net45*factor/1000;
            RestBalance rest=w.rest;
            rest.net45=rest.net45*factor/1000;
            int candidate=pb626_partial_capacity(h->design,w.raw,raw,w.ocv,ocv,
                                                net,w.gross45*factor/1000);
            if (w.directional && w.gross45-llabs(w.net45)>600*45LL) candidate=0;
            candidate=capacity_evidence(h,rest,raw-w.raw,net,candidate);
            if (full_open && raw<w.raw) {
                /* Reserve this discharge for the full cycle. Release a
                 * single fallback only if charging interrupts it. */
                if (candidate) { w.pending=candidate; w.weight=0; }
            } else {
                if (candidate) health_accept(h,PB_HEALTH_PARTIAL,candidate,0,0);
                valid=false;
            }
        } else if (valid && w.gross45>h->design*45LL && llabs(w.net45)*2<w.gross45)
            valid=false;
        if (valid && w.directional && raw<w.raw) {
            if (!w.pending || w.weight) segment_endpoint(&w,h,raw,ocv,0);
            if (w.pending && !full_open && anchor) {
                health_accept(h,PB_HEALTH_PARTIAL,w.pending,w.weight,w.center);
                valid=false;
            }
        }
        /* After a partial recharge start the next discharge at its own
         * rested top, even when the rise is too short for a capacity vote.
         * Keep the earlier high point through intermediate discharge rests. */
        if (!valid || w.net45>300*45LL || (anchor && !(full_open && raw<w.raw))) {
            w=(Partial){.design=h->design,.raw=raw,.ocv=ocv,.rest.last=raw};
            valid=true;
        }
    } else if (load && counters.valid) {
        if (!valid || w.net45>0) {
            w=(Partial){.design=h->design,.raw=raw,.ocv=ocv,.rest.last=raw,.load=load};
            valid=true;
        } else if (!w.pending || w.weight) segment_endpoint(&w,h,raw,ocv,load);
    }
    if (valid) {
        w.counter=next->counter; w.rate=next->rate; w.boot=next->boot;
        g_autofree char *line=g_strdup_printf("5 %d %d %d %d %u %lld %lld %lld %d %d %u %u %d %lld %d %d %d %d\n",
            w.design,w.raw,w.ocv,w.rate,w.counter,w.boot,w.net45,w.gross45,w.rest.last,
            counters.valid,counters.in,counters.out,w.rest.span,w.rest.net45,w.load,w.pending,w.weight,w.center);
        if (!g_file_set_contents(PARTIAL,line,-1,NULL)) valid=false;
        if (checkpoint && valid && !save(PARTIAL_STATE,line)) valid=false;
    }
    if (!valid) {
        unlink(PARTIAL);
        if (checkpoint) unlink(STATE PARTIAL_STATE);
    }
}
/* Absence alone can be transient. Only two clean deep discharges after
 * a recorded removal can establish a materially different cell. */
#define REMOVAL_STATE "battery-removal"
static bool replacement_consistent(const Health *h,int prior,int measured)
{
    return pb626_health_confirmed(h) && pb626_health_candidate(h->design,prior) &&
        prior<=h->design && !pb626_agree(prior,h->usable,15) &&
        !pb626_agree(measured,h->usable,15) && pb626_agree(measured,prior,6);
}
static bool replacement_observe(Health *h,int measured)
{
    g_autofree char *s=read_text(STATE REMOVAL_STATE);
    if (!s || !measured) return false;
    int prior;
    char extra;
    if (!pb626_health_confirmed(h) || pb626_agree(measured,h->usable,15) ||
        sscanf(s,"%d %c",&prior,&extra)!=1) {
        unlink(STATE REMOVAL_STATE);
        return false;
    }
    if (!replacement_consistent(h,prior,measured)) {
        g_autofree char *value=g_strdup_printf("%d\n",measured);
        if (!save(REMOVAL_STATE,value)) unlink(STATE REMOVAL_STATE);
        return false;
    }
    Health fresh={.design=h->design};
    pb626_health_learn(&fresh,PB_HEALTH_FULL,prior);
    pb626_health_learn(&fresh,PB_HEALTH_FULL,measured);
    g_autofree char *line=health_format(fresh);
    if (!save(HEALTH_STATE,line)) return false;
    *h=fresh;
    health_log(h,PB_HEALTH_FULL,measured);
    unlink(STATE REMOVAL_STATE);
    unlink(STATE CELL_STATE);
    unlink(VISITS_SAMPLE);
    unlink(TRACE_SAMPLE);
    return true;
}
static bool health_observe(Health *h, const PbBatterySample *next,
                           const PbBatterySample *old, bool same_boot,
                           bool is_full, int raw, int current, int inhibit,
                           const char *status, RawCounters counters, int voltage, int ocv,
                           long long age, bool checkpoint, int *measured)
{
    long long delivered=0, charged=0;
    RestBalance rest={.last=raw};
    int low=0;
    g_autofree char *s=is_full?NULL:read_text(same_boot?CYCLE:STATE CYCLE_STATE);
    /* Consume a shutdown checkpoint at most once, including on errors. */
    if ((!same_boot || checkpoint) && unlink(STATE CYCLE_STATE) && errno!=ENOENT) {
        unlink(CYCLE); return false;
    }
    if (!counters.valid) { unlink(CYCLE); return false; }
    if (!is_full) {
        int version, design, rate; unsigned in,out; long long boot; char extra;
        if (!s) return false;
        /* At termination AXP209 alternates Full and Discharging with
         * the charger enabled. Directional counts still catch top-ups. */
        if (!old || next->rate != old->rate ||
            (next->usb && inhibit!=1 &&
             !(inhibit==0 && (!strcmp(status,"Discharging") || !strcmp(status,"Not charging")))) || !strcmp(status,"Charging") ||
            current>=10000 ||
            sscanf(s,"%lld %d %d %lld %u %u %d %lld %d %d %d %lld %c",
                   &delivered,&low,&version,&charged,&in,&out,&rate,&boot,&design,&rest.last,&rest.span,&rest.net45,&extra)!=12 ||
            version!=5 || design!=h->design || rate!=old->rate || boot!=old->boot ||
            (uint32_t)(in-out)!=old->counter ||
            delivered<0 || delivered>h->design*54LL || low<0 || low>1 ||
            charged<0 || charged>300*45LL) {
            unlink(CYCLE); return false;
        }
        long long elapsed=same_boot?next->boot-old->boot:age;
        if (!same_boot) low=0;
        long long scale=2048LL*(200/next->rate);
        long long added=(uint32_t)(counters.in-in)*scale;
        long long removed=(uint32_t)(counters.out-out)*scale;
        /* Separate counters detect recharge hidden by a negative net delta.
         * Allow only a small cumulative tolerance, not 300 uAh per sample. */
        if ((!same_boot && added+removed>h->design*45LL) ||
            !balance_step(&rest,raw,elapsed,same_boot?next->active-old->active:0,
                          !same_boot || (!old->flow && !next->flow),added-removed,added+removed) ||
            charged+added>300*45LL ||
            added-removed!=pb626_counter_delta45(next,old)) {
            unlink(CYCLE); return false;
        }
        charged+=added;
        delivered+=removed-added;
        if (delivered<0) delivered=0;
        if (delivered>h->design*54LL) { unlink(CYCLE); return false; }
        bool endpoint=pb626_health_endpoint(raw,voltage,current) ||
            (current < -150000 && current >= -500000 && raw<=5 &&
             voltage>=2500000 && ocv>=voltage && ocv<=3550000 && ocv-voltage<=150000);
        /* Compare the same 100-point span as partial observations. */
        long long capacity=delivered*100/(45LL*(100-MIN(raw,10)));
        if (endpoint && low && elapsed>=10 && elapsed<=150 &&
            pb626_health_candidate(h->design,capacity)) {
            int evidence=capacity_evidence(h,rest,raw-100,-delivered,(int)MIN(capacity,h->design));
            /* Keep a rest-adjusted capacity out of the OCV training labels. */
            if (!rest.span && evidence && capacity<=h->design) *measured=evidence;
            if (evidence && !replacement_observe(h,*measured))
                health_accept(h,PB_HEALTH_FULL,evidence,0,0);
            unlink(CYCLE);
            return true;
        }
        low=endpoint?1:0;
    }
    g_autofree char *line=g_strdup_printf("%lld %d 5 %lld %u %u %d %lld %d %d %d %lld\n",
        delivered,low,charged,counters.in,counters.out,next->rate,next->boot,h->design,rest.last,rest.span,rest.net45);
    if (!g_file_set_contents(CYCLE,line,-1,NULL)) unlink(CYCLE);
    else if (checkpoint && !save(CYCLE_STATE,line))
        fputs("Battery cycle checkpoint failed\n",stderr);
    return false;
}
static int battery_percent(int raw)
{
    g_autofree char *s = read_text(SAMPLE);
    if (!s) return g_file_test(SAMPLE, G_FILE_TEST_EXISTS) ? -1 : raw;
    PbBatterySample sample;
    long long boot = seconds(CLOCK_BOOTTIME), active = seconds(CLOCK_MONOTONIC);
    if (!pb626_sample_parse(s, &sample) || !pb626_sample_fresh(&sample, boot, active, true))
        return -1;
    return pb626_sample_percent(sample.soc);
}

/* Bounded, best-effort diagnostics. No history I/O can change the power
 * policy result. A new boot ID, ADC rate or missing counter is explicit. */
#define HISTORY STATE "battery-history.csv"
#define HISTORY_OLD STATE "battery-history.csv.1"
#define HISTORY_MAX (512*1024)
static const char history_header[] =
    "epoch,boot_id,boottime_s,awake_s,usb,raw_soc,soc_milli_pct,capacity_uAh,"
    "voltage_uV,ocv_uV,current_uA,usb_voltage_uV,usb_current_uA,rdc_uOhm,"
    "status,charge_enabled,full,net_count,adc_hz,charge_count,discharge_count,"
    "raw_adc_hz,soh_capacity_uAh,soh_observations,soh_source\n";
static int history_int(const char *path,int lo,int hi)
{
    int value;
    return read_int(path,lo,hi,&value)?value:-1;
}
#define HISTORY_MARK SAMPLE ".history"
static void battery_history(const PbBatterySample *n,bool same_boot,bool checkpoint,
    int raw,int current,int voltage,int ocv,const char *status,bool full,
    Health h,RawCounters counters,int inhibit)
{
    const char *st=!strcmp(status,"Charging")?"charging":
        !strcmp(status,"Discharging")?"discharging":
        !strcmp(status,"Full")?"full":
        !strcmp(status,"Not charging")?"idle":
        !strcmp(status,"Absent")?"absent":"unknown";
    /* Compare against the last written row, even with frequent uevents. */
    bool idle=n->usb && !n->flow;
    g_autofree char *key=g_strdup_printf("%s %d %d %d %d %d %d %d %d",st,
        n->usb,n->flow,inhibit,full,counters.valid,n->rate,h.cycles,idle?raw:-1);
    if (same_boot && !checkpoint) {
        g_autofree char *mark=read_text(HISTORY_MARK);
        long long last;
        int offset=0;
        if (mark && sscanf(mark,"%lld %n",&last,&offset)==1 && offset &&
            last>=0 && last<=n->boot && n->boot-last<(idle?300:60) &&
            !strcmp(mark+offset,key)) return;
    }
    g_autofree char *id=read_text("/proc/sys/kernel/random/boot_id");
    if (!id || strlen(id)!=36 || strspn(id,"0123456789abcdef-")!=36) return;
    bool have=raw>=0 && counters.valid;
    int usb_v=n->usb?history_int(USB "voltage_now",0,6000000):-1;
    int usb_i=n->usb?history_int(USB "current_now",0,3000000):-1;
    int rdc=history_int(BAT "axp209_rdc_microohms",1,9000000);
    time_t now=time(NULL);
    g_autofree char *line=g_strdup_printf(
        "%lld,%s,%lld,%lld,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%d,%d,%u,%d,%lld,%lld,%d,%d,%d,%d\n",
        now>=1700000000?(long long)now:0LL,id,n->boot,n->active,n->usb,raw,n->soc,n->full,
        voltage?voltage:-1,ocv?ocv:-1,current,usb_v,usb_i,rdc,st,
        inhibit<0?-1:!inhibit,full,n->counter,n->rate,
        have?(long long)counters.in:-1LL,have?(long long)counters.out:-1LL,
        have?counters.rate:0,
        h.usable,h.cycles,h.source);
    if (g_mkdir_with_parents(STATE,0700)) return;
    struct stat stbuf;
    if (!lstat(HISTORY,&stbuf)) {
        if (!S_ISREG(stbuf.st_mode)) return;
        if (stbuf.st_size+(off_t)strlen(line)>HISTORY_MAX &&
            rename(HISTORY,HISTORY_OLD)) return;
    } else if (errno!=ENOENT) return;
    int fd=open(HISTORY,O_WRONLY|O_APPEND|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if (fd<0) return;
    if (fstat(fd,&stbuf) || !S_ISREG(stbuf.st_mode)) { close(fd); return; }
    /* A leading newline makes a torn previous row distinguishable from this
     * one. Readers skip blank/malformed rows. One write for each new record. */
    g_autofree char *record=g_strconcat(stbuf.st_size?"\n":history_header,line,NULL);
    ssize_t written;
    do written=write(fd,record,strlen(record)); while(written<0&&errno==EINTR);
    if (written==(ssize_t)strlen(record)) {
        if (checkpoint) (void)fdatasync(fd);
        g_autofree char *mark=g_strdup_printf("%lld %s",n->boot,key);
        (void)g_file_set_contents(HISTORY_MARK,mark,-1,NULL);
    }
    close(fd);
}

enum SampleResult { SAMPLE_UPDATED, SAMPLE_DEFERRED, SAMPLE_FAILED, SAMPLE_ABSENT };

static enum SampleResult battery_sample_impl(Charge c, bool checkpoint)
{
    int present, raw, current, full;
    char extra;
    PbBatterySample next = {0}, old;
    if (!read_int(BAT "present", 0, 1, &present))
        return SAMPLE_FAILED;
    if (!present) {
        /* No integration across a known absent battery. Record a boundary
         * once, before removing the live sample. */
        if (g_file_test(SAMPLE,G_FILE_TEST_EXISTS)) {
            if (g_file_test(STATE HEALTH_STATE,G_FILE_TEST_EXISTS) && !save(REMOVAL_STATE,"0\n"))
                unlink(STATE REMOVAL_STATE);
            PbBatterySample boundary={0};
            boundary.boot=seconds(CLOCK_BOOTTIME);
            boundary.active=seconds(CLOCK_MONOTONIC);
            if (boundary.active>=0 && boundary.boot>=boundary.active)
                battery_history(&boundary,false,false,-1,0,0,0,"Absent",false,(Health){0},(RawCounters){0},-1);
        }
        bool ok = unlink(SAMPLE) == 0 || errno == ENOENT;
        if (unlink(STATE CHECKPOINT) && errno != ENOENT) ok = false;
        unlink(SETTLE_SAMPLE); unlink(TRACE_SAMPLE); unlink(VISITS_SAMPLE);
        unlink(REST_SAMPLE); unlink(LOW_SAMPLE); unlink(CYCLE); unlink(HEALTH); unlink(PARTIAL); unlink(STATE CYCLE_STATE);
        if (unlink(STATE PARTIAL_STATE) && errno != ENOENT) ok = false;
        /* A transient absence is not evidence of replacement. Retain
         * confirmed wear until corroborated by new measurements. */
        return ok ? SAMPLE_ABSENT : SAMPLE_FAILED;
    }
    RawCounters counters=raw_counters();
    g_autofree char *counter=counters.valid?NULL:read_text(BAT "axp209_coulomb");
    if (counters.valid) {
        next.counter=(uint32_t)(counters.in-counters.out);
        next.rate=counters.rate;
    }
    g_autofree char *current_text = read_text(BAT "current_now");
    g_autofree char *status = read_text(BAT "status");
    if (!read_int(BAT "capacity", 0, 100, &raw) ||
        !read_int(USB "online", 0, 1, &next.usb) || !status ||
        (!counters.valid && (!counter ||
         sscanf(counter, "%u %d %c", &next.counter, &next.rate, &extra) != 2)) ||
        !pb626_counter_rate(next.rate) || !current_text || sscanf(current_text, "%d %c", &current, &extra) != 1 ||
        current < -2000000 || current > 2000000) {
        return SAMPLE_FAILED; /* Preserve the integration baseline, report failure. */
    }

    next.active = seconds(CLOCK_MONOTONIC);
    next.boot = seconds(CLOCK_BOOTTIME);
    if (next.active < 0 || next.boot < next.active)
        return SAMPLE_FAILED;
    if (!read_int(BAT "charge_full_design", 50000, 10000000, &full) &&
        !read_int(BAT "charge_full", 50000, 10000000, &full)) {
        /* The AXP driver need not expose the monitored battery's DT design
         * capacity as a power_supply property. Read the board value in uAh. */
        g_autofree char *data = NULL;
        gsize len;
        guint32 design;
        if (g_file_get_contents("/sys/firmware/devicetree/base/battery/charge-full-design-microamp-hours",
                                &data, &len, NULL) && len == sizeof design) {
            memcpy(&design, data, sizeof design);
            design = GUINT32_FROM_BE(design);
            full = design >= 50000 && design <= 10000000 ? (int)design : 0;
        } else full = 0;
    }
    if (!full && c.mah < 50) return SAMPLE_FAILED;
    if (c.mah >= 50) full = c.mah * 1000;
    else if (c.mah) return SAMPLE_FAILED;
    Health health = health_read(full);
    g_autofree char *calibration=read_text(STATE CELL_STATE);
    Cell cell=cell_parse(full,calibration);
    int eta=cell.votes>=3 ? cell.eta : 1000;
    if (!c.mah && pb626_health_confirmed(&health)) full = health.available ? health.available : health.usable;
    next.full = full;
    next.flow = current >= 10000 ? 1 : current <= -10000 ? -1 : 0;
    int inhibit=charge_state();
    bool is_full = pb626_charge_complete(raw,next.usb,c.mode!=BYPASS&&inhibit==0,
                                         !strcmp(status,"Full"),current);
    g_autofree char *previous = read_text(SAMPLE);
    bool same_boot = pb626_sample_parse(previous, &old) && old.boot <= next.boot && old.active <= next.active;
    /* Uevents can arrive in bursts. Keep one integration baseline. */
    if (same_boot && !checkpoint && next.active - old.active < 10 &&
        next.boot - old.boot - (next.active - old.active) <= 2 && next.rate == old.rate &&
        next.usb == old.usb && next.flow == old.flow && full == old.full && !is_full)
        return SAMPLE_DEFERRED;
    g_autofree char *stored = same_boot ? NULL : read_text(STATE CHECKPOINT);
    bool have_old = same_boot || pb626_sample_parse(stored, &old);
    struct stat checkpoint_stat;
    time_t wall = time(NULL);
    long long age = -1;
    if (!same_boot && have_old && wall >= 1700000000 &&
        !stat(STATE CHECKPOINT, &checkpoint_stat) &&
        checkpoint_stat.st_mtime >= 1700000000 && wall >= checkpoint_stat.st_mtime)
        age = (long long)(wall - checkpoint_stat.st_mtime);
    pb626_integrate_battery(&next, have_old ? &old : NULL, raw, same_boot, is_full,
                            pb626_cross_boot_limit(next.full, age),eta);
    int voltage=0, ocv=0;
    /* Preserve low voltage and OCV for diagnostics even if not quiet. */
    (void)read_int(BAT "voltage_now", 2000000, 5000000, &voltage);
    (void)read_int(BAT "voltage_ocv", 2000000, 5000000, &ocv);
    bool quiet = pb626_quiet_battery(current, voltage, ocv) &&
                 (!next.usb || strcmp(status,"Charging"));
    if (!is_full)
        pb626_relax_battery(&next,have_old?&old:NULL,same_boot,quiet);
    /* Some AXP boards expose no cell thermistor. Do not substitute
     * die temperature. Exclude known cold/hot points from calibration. */
    int temperature;
    g_autofree char *temp=read_text(BAT "temp");
    bool thermal=!temp || (sscanf(temp,"%d %c",&temperature,&extra)==1 &&
                           temperature>=100 && temperature<=400);
    bool stable=thermal && settled(&next,same_boot?&old:NULL,counters,raw,ocv);
    if (!is_full && counters.valid && same_boot && !strcmp(status,"Discharging"))
        pb626_track_discharge(&next,&old,raw,current,voltage,ocv);
    /* Once calibrated, preserve measured charge through taper as well.
     * The actual Full event always takes precedence over integration. */
    if (!pb626_health_confirmed(&health) && cell.votes<3 && c.mode!=BYPASS &&
        inhibit==0 && counters.valid && same_boot && !strcmp(status,"Charging"))
        pb626_track_charge(&next,&old,raw,current,voltage,ocv);
    bool drift=rest_drift(&next,same_boot?&old:NULL,counters,raw,ocv);
    int reference=stable ? cell_reference(&cell,ocv) : -1;
    bool conflict=reference>=0 && abs(reference-raw*1000)>5000;
    if (stable && same_boot && !drift) {
        if (reference>=0 && counters.valid) {
            if (!conflict) pb626_rest_correct(&next,&old,reference);
        } else if (next.rest==1801 && old.rest==1801) {
            if (!next.usb) pb626_rest_correct(&next,&old,raw*1000);
            else if (inhibit==1 && counters.valid) {
                int target=visit_reference(counters,raw,ocv,health.design);
                if (target>=0 && abs(target-next.soc)<=5000)
                    pb626_rest_correct(&next,&old,target);
            }
        }
    }
    /* Confirm low endpoints for SOH only. Display SOC follows the bounded
     * correction above. The independent raw shutdown guard stays active. */
    bool low=false,new_low=false;
    if (raw<=10 && current<=-10000 && current>=-500000 && !strcmp(status,"Discharging") &&
        voltage>=2500000 && ocv>=voltage && ocv<=3550000 && ocv-voltage<=150000) {
        g_autofree char *prior=read_text(LOW_SAMPLE);
        long long stamp;
        int confirmed=0;
        low=same_boot && prior && sscanf(prior,"%lld %d",&stamp,&confirmed)==2 &&
            stamp==old.boot && next.boot-old.boot>=10 && next.boot-old.boot<=150 && old.rate==next.rate;
        new_low=low && !confirmed;
        g_autofree char *mark=g_strdup_printf("%lld %d",next.boot,low);
        (void)g_file_set_contents(LOW_SAMPLE,mark,-1,NULL);
    } else if (same_boot && old.flow<0) unlink(LOW_SAMPLE);
    g_autofree char *line = g_strdup_printf("%lld %lld %u %d %d %d %d %d %d %d %lld %d %d\n",
                                           next.boot, next.active, next.counter, next.rate, next.full,
                                           next.soc, next.average, next.window, next.flow, next.usb,
                                           next.charge45, next.rest, next.residual);
    if (checkpoint && !save(CHECKPOINT,line)) return SAMPLE_FAILED;
    /* The privileged controller normally runs with umask 077. Publish the
     * complete, non-sensitive sample readable by the desktop at rename. */
    mode_t previous_mask = umask(022);
    bool ok = g_file_set_contents_full(SAMPLE, line, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0644, NULL);
    umask(previous_mask);
    if (ok) {
        if (health.design) {
            int measured=0;
            if (!thermal) { unlink(CYCLE); unlink(STATE CYCLE_STATE); }
            bool direct=thermal && health_observe(&health,&next,have_old?&old:NULL,same_boot,is_full,raw,current,
                                       inhibit,status,counters,voltage,ocv,age,checkpoint,&measured);
            cell_observe(&cell,health.design,&next,same_boot?&old:NULL,counters,is_full,
                         stable,ocv,measured,drift || !thermal);
            /* A single post-suspend sample cannot prove a plateau. */
            bool rested=stable && !conflict;
            /* A late unplug before termination is only a partial reference.
             * Never infer a completed charge merely from USB or 100%. */
            bool top=is_full && quiet && ocv>=4000000;
            bool unplugged=same_boot && old.usb && old.flow>0 && !next.usb &&
                raw==100 && ocv>=4150000 && voltage>=4050000 && voltage<=ocv &&
                ocv-voltage<=100000 && next.boot-old.boot<=150 && counters.valid;
            bool edge=top || unplugged || new_low;
            int load=next.window>=120 && next.average<0 && current<=-10000 && current>=-500000 &&
                !strcmp(status,"Discharging") && voltage>=3000000 && ocv>=3300000 && ocv<=4350000 &&
                ocv>=voltage && ocv-voltage<=150000 ? -current : 0;
            partial_observe(&health,&next,have_old?&old:NULL,same_boot,age,
                            thermal && !drift && (rested||edge),raw,ocv,direct || conflict || !thermal || (is_full && !top),
                            checkpoint,counters,edge,thermal?load:0,g_file_test(CYCLE,G_FILE_TEST_EXISTS),eta);
        } else { unlink(CYCLE); unlink(PARTIAL); if(checkpoint) unlink(STATE PARTIAL_STATE); }
        if (!health_publish(health)) fputs("Battery health publication failed\n", stderr);
        battery_history(&next,same_boot,checkpoint,
                        raw,current,voltage,ocv,status,is_full,health,counters,inhibit);
    } else if(checkpoint) unlink(STATE PARTIAL_STATE);
    return ok ? SAMPLE_UPDATED : SAMPLE_FAILED;
}

static enum SampleResult battery_sample(Charge c, bool checkpoint)
{
    enum SampleResult result=battery_sample_impl(c,checkpoint);
    if (result==SAMPLE_FAILED) {
        /* Keep the SOC baseline and learned capacity, discard open windows. */
        unlink(SETTLE_SAMPLE); unlink(TRACE_SAMPLE); unlink(VISITS_SAMPLE);
        unlink(REST_SAMPLE); unlink(LOW_SAMPLE); unlink(CYCLE); unlink(STATE CYCLE_STATE);
        unlink(PARTIAL); unlink(STATE PARTIAL_STATE);
    }
    return result;
}

static bool charge_target(Charge c,int cap,bool old){
    return c.mode==BYPASS||(c.mode==LIMIT&&c.limit<100&&(cap>=c.limit||(old&&cap>c.limit-3)));
}
static bool charge_apply(Charge c,bool sleep)
{
    if (c.mode == BYPASS)
        return charge_write(true);
    if (c.mode == AUTO || c.limit == 100)
        return charge_write(false);
    /* Limit charging while userspace is asleep and cannot monitor capacity. */
    if (sleep)
        return charge_write(true);

    int present, cap, old = charge_state();
    if (old < 0 || !read_int(BAT "present", 1, 1, &present) ||
        !read_int(BAT "capacity", 0, 100, &cap))
        return false;
    cap = battery_percent(cap);
    if (cap < 0) return false;
    return charge_write(charge_target(c, cap, old));
}
/* Publish the saved policy, not the hardware inhibit bit (LIMIT also inhibits). */
static void publish_bypass(Charge c){
    const char *value=c.mode==BYPASS?"1\n":"0\n";
    g_autofree char *old=read_text(BYPASS_STATE);
    if(old&&old[0]==value[0]&&!old[1])return;
    if(!g_file_set_contents_full(BYPASS_STATE,value,-1,G_FILE_SET_CONTENTS_CONSISTENT,0644,NULL)||
       chmod(BYPASS_STATE,0644)){
        unlink(BYPASS_STATE);
        fputs("Unable to publish bypass state\n",stderr);
    }
}
static Charge charge_toggle(Charge c){
    c.mode=c.mode==BYPASS?AUTO:BYPASS;
    return c;
}
static bool charge_set(Charge c){
    int old=charge_state();if(old<0||!charge_apply(c,false))return false;
    g_autofree char *s=g_strdup_printf("%s %d %d\n",modes[c.mode],c.limit,c.mah);
    if(save("charge-policy",s)){publish_bypass(c);return true;}
    (void)charge_write(old);return false;
}
static int wake_state(void){
    g_autofree char *s=read_text(WAKE);
    return !s?-1:!strcmp(s,"enabled")?1:!strcmp(s,"disabled")?0:-1;
}
static bool wake_write(int e){
    return wake_state()==e||(write_text(WAKE,e?"enabled\n":"disabled\n")&&wake_state()==e);
}
static bool wake_set(int e){
    int old=wake_state();if(old<0||!wake_write(e))return false;
    if(save("usb-wake",e?"1\n":"0\n"))return true;
    (void)wake_write(old);return false;
}
static bool light_transition(int enabled,int level){
    glob_t paths={0};bool ok=false;
    g_autofree char *dir=NULL,*power=NULL,*brightness=NULL;
    int maximum,current,p,stored,target,from;
    if(glob("/sys/class/backlight/*/max_brightness",GLOB_NOSORT,NULL,&paths)||paths.gl_pathc!=1)goto done;
    if(!read_int(paths.gl_pathv[0],1,1000000,&maximum))goto done;
    dir=g_path_get_dirname(paths.gl_pathv[0]);power=g_build_filename(dir,"bl_power",NULL);
    brightness=g_build_filename(dir,"brightness",NULL);
    if(!read_int(power,0,4,&p)||!read_int(brightness,0,maximum,&current))goto done;
    stored=(maximum*level+50)/100;if(stored<1)stored=1;
    if(!enabled&&p!=0){ok=current==stored||write_int(brightness,stored);goto done;}
    if(enabled&&p!=0){if(!write_int(brightness,1)||!write_int(power,0))goto done;current=1;}
    target=enabled?stored:1;from=current;
    for(int i=1;i<=12&&current!=target;i++){
        int next=from+(target-from)*i/12;
        if(next==current)continue;
        if(!write_int(brightness,next))goto done;
        current=next;
        if(current!=target){struct timespec d={0,20000000};while(nanosleep(&d,&d)&&errno==EINTR){}}
    }
    if(!enabled&&(!write_int(power,4)||!write_int(brightness,stored)))goto done;
    ok=true;
done:globfree(&paths);return ok;
}
typedef struct {int enabled,level;double lat,lon;} Solar;
static bool coordinate(const char *s,double min,double max,double *v){
    if(!s||!*s||strlen(s)>24||strspn(s,"0123456789.-+")!=strlen(s))return false;
    char *end;double n=g_ascii_strtod(s,&end);
    if(*end||end==s||!isfinite(n)||n<min||n>max)return false;
    *v=n;return true;
}
static bool solar_parse(const char *e,const char *lat,const char *lon,const char *l,Solar *s){
    return integer(e,0,1,&s->enabled)&&coordinate(lat,-90,90,&s->lat)&&coordinate(lon,-180,180,&s->lon)&&integer(l,1,100,&s->level);
}
static bool solar_config(Solar *s){
    *s=(Solar){.level=30};
    g_autofree char *v=read_text(STATE "solar-light");if(!v)return !g_file_test(STATE "solar-light",G_FILE_TEST_EXISTS);
    char a[16],b[25],c[25],d[16],extra;
    return sscanf(v,"%15s %24s %24s %15s %c",a,b,c,d,&extra)==4&&solar_parse(a,b,c,d,s);
}
static char *solar_string(Solar s){
    char lat[G_ASCII_DTOSTR_BUF_SIZE],lon[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(lat,sizeof lat,"%.5f",s.lat);g_ascii_formatd(lon,sizeof lon,"%.5f",s.lon);
    return g_strdup_printf("%d %s %s %d\n",s.enabled,lat,lon,s.level);
}
/* NOAA fractional-year approximation. UTC and longitude account for DST
 * automatically; polar day/night is represented by the solar elevation. */
static bool solar_night(Solar s,int day,int days,double minutes){
    double gamma=2*G_PI/days*(day-1+(minutes/60-12)/24);
    double eq=229.18*(0.000075+0.001868*cos(gamma)-0.032077*sin(gamma)-0.014615*cos(2*gamma)-0.040849*sin(2*gamma));
    double dec=0.006918-0.399912*cos(gamma)+0.070257*sin(gamma)-0.006758*cos(2*gamma)+0.000907*sin(2*gamma)-0.002697*cos(3*gamma)+0.00148*sin(3*gamma);
    double ha=(minutes+eq+4*s.lon-720)*G_PI/720,lat=s.lat*G_PI/180;
    return sin(lat)*sin(dec)+cos(lat)*cos(dec)*cos(ha)<sin(-0.833*G_PI/180);
}
static bool solar_now(Solar s,bool *night){
    g_autoptr(GDateTime) t=g_date_time_new_now_utc();if(!t||g_date_time_get_year(t)<2020)return false;
    int year=g_date_time_get_year(t),day=g_date_time_get_day_of_year(t);
    double minutes=g_date_time_get_hour(t)*60+g_date_time_get_minute(t)+g_date_time_get_second(t)/60.0;
    *night=solar_night(s,day,g_date_is_leap_year((GDateYear)year)?366:365,minutes);return true;
}
static bool time_valid(const char *s){
    return strlen(s)==5&&s[2]==':'&&g_ascii_isdigit(s[0])&&g_ascii_isdigit(s[1])&&g_ascii_isdigit(s[3])&&g_ascii_isdigit(s[4])&&
        (s[0]-'0')*10+s[1]-'0'<24&&(s[3]-'0')*10+s[4]-'0'<60;
}
static bool systemctl(const char *verb,const char *unit){
    char *args[]={"/usr/bin/systemctl",(char *)verb,(char *)unit,NULL};gint status=0;
    return g_spawn_sync(NULL,args,NULL,G_SPAWN_STDOUT_TO_DEV_NULL|G_SPAWN_STDERR_TO_DEV_NULL,NULL,NULL,NULL,NULL,&status,NULL)&&g_spawn_check_wait_status(status,NULL);
}
#define TIMER "pb626-scheduled-poweroff.timer"
#define DROP "/etc/systemd/system/" TIMER ".d"
static bool schedule_config(int *e,char time[6]){
    *e=0;memcpy(time,"23:00",6);
    g_autofree char *s=read_text(STATE "poweroff-schedule");if(!s)return !g_file_test(STATE "poweroff-schedule",G_FILE_TEST_EXISTS);
    char a[16],t[16],extra;if(sscanf(s,"%15s %15s %c",a,t,&extra)!=2||!integer(a,0,1,e)||!time_valid(t))return false;
    memcpy(time,t,6);return true;
}
static bool schedule_apply(int e,const char *time){
    if(!e)return systemctl("stop",TIMER);
    if(g_mkdir_with_parents(DROP,0755))return false;
    g_autofree char *d=g_strdup_printf("[Timer]\nOnCalendar=\nOnCalendar=*-*-* %s:00\n",time);
    if(!g_file_set_contents_full(DROP "/schedule.conf",d,-1,G_FILE_SET_CONTENTS_CONSISTENT|G_FILE_SET_CONTENTS_DURABLE,0644,NULL))return false;
    return systemctl("daemon-reload",NULL)&&systemctl("restart",TIMER);
}
static bool schedule_set(int e,const char *time){
    int old;char previous[6];
    if(!schedule_config(&old,previous))return false;
    if(!schedule_apply(e,time)){(void)schedule_apply(old,previous);return false;}
    g_autofree char *s=g_strdup_printf("%d %s\n",e,time);
    if(save("poweroff-schedule",s))return true;
    (void)schedule_apply(old,previous);return false;
}
#define TEST_FAIL() do { fprintf(stderr, "Power policy self-test failed at %s:%d\n", __FILE__, __LINE__); return 1; } while (0)
/* Test every initial SOC against every AXP percentage. Keep signed
 * counter deltas fixed while changing only the reference reading. */
static int test_soc_range(void)
{
    static const struct { int current, ocv, voltage, counts; } profile[]={
        {560000,3903000,4015000,102}, {90000,4194300,4211900,16},
        {-250000,3680000,3630000,-45}, {-100000,4100000,4080000,-18}
    };
    /* Neither an unchanged bypass counter nor a gap in awake time
     * supplies evidence for a raw SOC correction. */
    for (int hz=25;hz<=200;hz*=2) {
        for (int raw=0;raw<=100;raw++) {
            PbBatterySample a={.full=1500000,.rate=hz,.soc=50000,.rest=1801,.usb=1};
            PbBatterySample b=a;
            b.boot=b.active=60;
            pb626_estimate_battery(&b,&a,raw,true,false,0);
            pb626_relax_battery(&b,&a,true,true);
            if (b.soc!=a.soc || b.residual) TEST_FAIL();
            a.usb=b.usb=0;
            b.boot+=36000;
            pb626_estimate_battery(&b,&a,raw,true,false,0);
            pb626_relax_battery(&b,&a,true,true);
            if (b.soc!=a.soc || b.residual || b.window) TEST_FAIL();
        }
    }
    for (unsigned k=0;k<G_N_ELEMENTS(profile);k++) {
        int current=profile[k].current;
        for (int start=0;start<=100;start++) {
            long long previous=-1;
            for (int raw=0;raw<=100;raw++) {
                PbBatterySample a={.full=1500000,.counter=50000,.rate=100,.flow=current>0?1:-1,
                    .usb=current>0,.soc=start*1000,.boot=60,.active=60,.window=180,.average=current};
                for (int i=0;i<2;i++) {
                    PbBatterySample b=a;
                    b.boot+=60; b.active+=60; b.counter+=profile[k].counts;
                    pb626_estimate_battery(&b,&a,raw,true,false,0);
                    if (current>0)
                        pb626_track_charge(&b,&a,raw,current,profile[k].voltage,profile[k].ocv);
                    else
                        pb626_track_discharge(&b,&a,raw,current,profile[k].voltage,profile[k].ocv);
                    long long change=pb626_charge45(&b)-pb626_charge45(&a);
                    if (b.soc<0 || b.soc>100000 || change*a.flow<0 ||
                        (current>0 && start<100 && b.soc>99000) ||
                        (current<0 && a.soc>0 && !change)) {
                        fprintf(stderr,"SOC direction: %d uA, start %d, raw %d, step %d\n",current,start,raw,i);
                        TEST_FAIL();
                    }
                    a=b;
                }
                if (pb626_charge45(&a)<previous) {
                    fprintf(stderr,"SOC inversion: %d uA, start %d, raw %d\n",current,start,raw);
                    TEST_FAIL();
                }
                previous=pb626_charge45(&a);
            }
        }
    }
    return 0;
}
/* Ideal 1300 mAh cell. Exercise both directions and every possible
 * pair of integer endpoints independently of the SOC correction. */
static int test_health_range(void)
{
    for (int start=0;start<=100;start++) {
        Health h={.design=1500000,.usable=1300000,.source=PB_HEALTH_FULL,.cycles=6};
        for (int i=0;i<4;i++) pb626_health_learn(&h,PB_HEALTH_FULL,start*15000);
        for (int i=0;i<8;i++) pb626_health_learn(&h,PB_HEALTH_FULL,1350000);
        if (h.usable!=1300000 || h.available || h.wear_trial) TEST_FAIL();
        for (int end=0;end<=100;end++) {
            int span=end-start;
            long long q=span*13000*45LL;
            int v0=3350000+start*8000, v1=3350000+end*8000;
            int capacity=pb626_partial_capacity(h.design,start,end,v0,v1,q,llabs(q));
            if (capacity!=(abs(span)>=30?1300000:0)) TEST_FAIL();
            if (span>0) {
                Partial w={.raw=start,.ocv=v0,.net45=q,.gross45=q,.directional=1};
                if (short_charge(&w,h.design,end,v1,1000)!=(span>=4 && span<30?1300000:0))
                    TEST_FAIL();
                w.gross45+=2*1000*45LL;
                if (short_charge(&w,h.design,end,v1,1000)) TEST_FAIL();
            }
            if (span<0) {
                Partial w={.raw=start,.ocv=v0,.net45=q,.gross45=-q};
                segment_endpoint(&w,&h,end,v1,0);
                if (w.pending!=(span<=-2?1300000:0)) TEST_FAIL();
            }
        }
    }
    return 0;
}
static int test_calibration(void)
{
    Health prior={.design=1500000,.usable=1000000,.cycles=8,.source=PB_HEALTH_FULL};
    if (replacement_consistent(&prior,0,1300000) ||
        replacement_consistent(&prior,1350000,1100000) ||
        !replacement_consistent(&prior,1350000,1320000)) TEST_FAIL();
    Cell cell={0};
    for (int i=0;i<3;i++) {
        cell_efficiency(&cell,1000000*45LL,985000*45LL,1500000);
        if (cell.votes!=i+1 || cell.eta!=985) TEST_FAIL();
    }
    cell_efficiency(&cell,1000000*45LL,800000*45LL,1500000);
    cell_efficiency(&cell,10000*45LL,9900*45LL,1500000);
    if (cell.votes!=3 || cell.eta!=985) TEST_FAIL();
    for (int i=0;i<2;i++) {
        cell_point(&cell,3800000,40000);
        cell_point(&cell,3900000,55000);
        if (cell_reference(&cell,3850000)!=(i?47500:-1)) TEST_FAIL();
    }
    if (cell_reference(&cell,3790000)!=-1 || cell_reference(&cell,4100000)!=-1 ||
        cell_reference(&cell,3901100)!=55000) TEST_FAIL();
    g_autofree char *text=cell_format(1500000,&cell);
    Cell copy=cell_parse(1500000,text);
    if (copy.eta!=985 || cell_reference(&copy,3850000)!=47500 ||
        cell_parse(1400000,text).votes || cell_parse(1500000,"1 1500000 985 3").votes) TEST_FAIL();
    cell_point(&copy,3800000,90000);
    if (cell_reference(&copy,3850000)!=-1) TEST_FAIL();

    for (int raw=0;raw<=100;raw++) {
        Visits visits={0};
        RawCounters visit={.valid=true,.rate=100};
        if (visit_step(&visits,visit,raw,3850000,1500000)!=-1) TEST_FAIL();
        visit.in+=1000;
        if (visit_step(&visits,visit,raw,3850000,1500000)!=-1) TEST_FAIL();
        visit.out+=1000;
        if (visit_step(&visits,visit,raw,3850000,1500000)!=raw*1000) TEST_FAIL();
        if (visit_step(&visits,visit,100-raw,3860000,1500000)!=-1) TEST_FAIL();
        Plateau p={0};
        RawCounters counters={.valid=true,.in=400,.out=100,.rate=100};
        PbBatterySample a={.full=1500000,.soc=raw*1000,.usb=1,.rate=100,.rest=1,.counter=300};
        for (int minute=0;minute<=5;minute++) {
            PbBatterySample b=a;
            b.boot=b.active=60*minute; b.rest=1+60*minute;
            bool ok=plateau_step(&p,&b,&a,counters,raw,3850000);
            if (ok!=(minute==5)) TEST_FAIL();
            a=b;
        }
        PbBatterySample b=a;
        b.boot+=60; b.active+=60;
        pb626_rest_correct(&b,&a,cell_reference(&cell,3850000));
        if (abs(b.soc-a.soc)>100 || abs(b.soc-47500)>=abs(a.soc-47500)) TEST_FAIL();
        Plateau prior=p;
        if (plateau_step(&p,&b,&a,counters,raw,3860000)) TEST_FAIL();
        ++counters.in; ++counters.out;
        if (plateau_step(&prior,&b,&a,counters,raw,3850000)) TEST_FAIL();
        for (int hz=25;hz<=200;hz*=2) {
            a.rate=b.rate=hz;
            b.counter=a.counter+10;
            pb626_integrate_battery(&b,&a,raw,true,false,0,cell.eta);
            long long expected=pb626_charge45(&a)+(10*2048LL*(200/hz)*985+500)/1000;
            if (pb626_charge45(&b)!=MIN(expected,b.full*45LL)) TEST_FAIL();
            pb626_integrate_battery(&b,&a,raw,true,true,0,cell.eta);
            if (b.soc!=100000) TEST_FAIL();
        }
    }
    return 0;
}
static int self_test(void){
    if (test_soc_range() || test_health_range() || test_calibration()) TEST_FAIL();
    Charge c;Solar s;
    PbBatterySample parsed;
    if (!pb626_sample_parse("100 80 4294967295 100 1500000 50000 -100000 60 -1 0", &parsed) ||
        !pb626_sample_fresh(&parsed, 1000, 100, true) ||
        pb626_sample_fresh(&parsed, 1000, 100, false) ||
        pb626_sample_fresh(&parsed, 99, 80, true) ||
        pb626_sample_fresh(&parsed, 1000, 79, true) ||
        pb626_sample_parse("100 80 -1 100 1500000 50000 0 0 0 0", &parsed) ||
        pb626_sample_parse("100 80 1 75 1500000 50000 0 0 0 0", &parsed) ||
        pb626_sample_parse("100 80 1 100 1500000 50000 0 0 0 0 garbage", &parsed) ||
        pb626_sample_parse("99999999999999999999999 80 1 100 1500000 50000 0 0 0 0", &parsed))
        TEST_FAIL();
    if(!parse_charge("limit","80","1500",&c)||!charge_target(c,80,false)||!charge_target(c,78,true)||charge_target(c,77,true)||charge_target(c,79,false)||
       !parse_charge("bypass","80","0",&c)||!charge_target(c,0,false)||parse_charge("limit","40","0",&c)||parse_charge("unknown","80","0",&c))TEST_FAIL();
    if(!parse_charge("limit","75","1500",&c))TEST_FAIL();
    c=charge_toggle(c);if(c.mode!=BYPASS||c.limit!=75||c.mah!=1500)TEST_FAIL();
    c=charge_toggle(c);if(c.mode!=AUTO||c.limit!=75||c.mah!=1500)TEST_FAIL();
    PbBatterySample old = {.boot=100, .active=100, .counter=10, .rate=100,
                         .full=1500000, .soc=99000, .flow=-1};
    /* 18 counts across wraparound at 100 Hz give 1638 uAh in 60 seconds. */
    PbBatterySample next = {.boot=160, .active=160, .counter=UINT32_MAX-7, .rate=100,
                          .full=1500000, .flow=-1};
    estimate_battery(&next, &old, 100, true, false);
    if (next.soc != 98891 || pb626_sample_percent(next.soc) != 99 ||
        next.average != -98280 || next.window != 60) {
        fputs("Battery test: counter wraparound and voltage rebound\n", stderr);
        TEST_FAIL();
    }
    /* With a stationary coulomb counter, a 100 -> 99 gauge change is not discharge. */
    PbBatterySample steady = {.boot=160, .active=160, .counter=10, .rate=100,
                            .full=1500000, .flow=0, .usb=1};
    PbBatterySample charged = old;
    charged.soc=100000;charged.flow=0;charged.usb=1;
    estimate_battery(&steady, &charged, 99, true, false);
    if (steady.soc != 100000 || pb626_sample_percent(steady.soc) != 100) TEST_FAIL();
    PbBatterySample discharging = old;
    discharging.soc = 50000;
    for (int raw = 50; raw <= 55; raw++) {
        PbBatterySample rebound = next;
        estimate_battery(&rebound, &discharging, raw, true, false);
        if (rebound.soc != 49891) TEST_FAIL();
    }
    old.average = -98280;
    old.window = 60;
    next = (PbBatterySample){.boot=10, .active=10, .counter=10, .rate=100, .full=1500000, .flow=-1};
    estimate_battery(&next, &old, 100, false, false);
    if (next.soc != old.soc || next.window != 0) {
        fputs("Battery test: state-of-charge anchor across reboot\n", stderr);
        TEST_FAIL();
    }
    estimate_battery(&next, &old, 100, false, true);
    if (next.soc != 100000) {
        fputs("Battery test: full charge recalibration\n", stderr);
        TEST_FAIL();
    }
    PbBatterySample checkpoint = {.boot=60035, .active=9931, .counter=4294965572U,
                                  .rate=100, .full=1500000, .soc=89622, .usb=1};
    next = (PbBatterySample){.boot=738, .active=738, .counter=4294956723U,
                             .rate=100, .full=1500000, .usb=1};
    estimate_battery(&next, &checkpoint, 35, false, false);
    if (next.soc != 35000 || next.window != 0) {
        fputs("Battery test: stale checkpoint must fall back to the gauge\n", stderr);
        TEST_FAIL();
    }
    next = (PbBatterySample){.boot=160, .active=103, .counter=10, .rate=100, .full=1500000, .flow=-1};
    estimate_battery(&next, &old, 100, true, false);
    if (next.soc != old.soc || next.window != 0) {
        fputs("Battery test: state-of-charge anchor across suspend\n", stderr);
        TEST_FAIL();
    }
    /* Capacity/rate change and implausible reset keep the SOC anchor but
     * invalidate the current averaging window; a real full charge reanchors. */
    next = (PbBatterySample){.boot=160, .active=160, .counter=10, .rate=50,
                           .full=2000000, .flow=-1};
    estimate_battery(&next, &old, 70, true, false);
    if (next.soc != old.soc || next.window != 0) TEST_FAIL();
    next = (PbBatterySample){.boot=160, .active=160, .counter=1000000000, .rate=100,
                           .full=1500000, .flow=-1};
    estimate_battery(&next, &old, 70, true, false);
    if (next.soc != old.soc || next.window != 0) TEST_FAIL();
    if (!parse_charge("limit","100","0",&c) || charge_target(c,100,false)) TEST_FAIL();
    if(inhibited("[auto] inhibit-charge")!=0||inhibited("auto [inhibit-charge]")!=1||inhibited("unknown")!=-1)TEST_FAIL();
    if(!solar_parse("1","0","0","30",&s)||solar_night(s,80,365,720)||!solar_night(s,80,365,0))TEST_FAIL();
    if(!solar_parse("1","89","0","30",&s)||solar_night(s,172,365,0)||!solar_night(s,355,365,720)||solar_parse("1","91","0","30",&s)||solar_parse("1","0","nan","30",&s))TEST_FAIL();
    if(!time_valid("00:00")||!time_valid("23:59")||time_valid("24:00")||time_valid("01:60")||time_valid("1:00"))TEST_FAIL();
    /* Identical reading sessions, with and without overnight standby. */
    RestBalance pauses={.last=100};
    Health baseline={.design=1500000,.usable=1300000,.source=PB_HEALTH_FULL,.cycles=6};
    for (int day=0;day<10;day++) {
        int level=100-9*(day+1);
        if (!balance_step(&pauses,level,3600,3600,false,-117000*45LL,117000*45LL) ||
            !balance_step(&pauses,level,23*3600,5,false,0,0)) TEST_FAIL();
    }
    if (pauses.span || pauses.net45 ||
        capacity_evidence(&baseline,pauses,-90,-1170000*45LL,1300000)!=1300000 ||
        !balance_step(&pauses,5,30*86400,0,true,0,0) ||
        capacity_evidence(&baseline,pauses,-95,-1170000*45LL,1231578)!=1300000 ||
        !balance_step(&pauses,10,60,60,true,0,0) || pauses.span ||
        balance_step(&pauses,10,-1,0,false,0,0)) TEST_FAIL();
    /* Real standby current counts, even if there was also unmetered loss. */
    RestBalance sleep_loss={.last=80};
    if (!balance_step(&sleep_loss,74,82800,2,false,-52000*45LL,52000*45LL) ||
        capacity_evidence(&baseline,sleep_loss,-56,-702000*45LL,1253571)!=1300000 ||
        capacity_evidence(&baseline,sleep_loss,-56,-652000*45LL,1164285)!=1200000 ||
        capacity_evidence(&baseline,sleep_loss,-6,-52000*45LL,866666)!=0) TEST_FAIL();
    Health initial={.design=1500000};
    RestBalance recovery={.span=1,.net45=-40960};
    if (capacity_evidence(&initial,recovery,-97,-14126LL*4096,1325546)!=1325546 ||
        capacity_evidence(&initial,sleep_loss,-56,-702000*45LL,1253571)!=1300000 ||
        capacity_evidence(&initial,sleep_loss,44,598000*45LL,1359090)!=1300000 ||
        capacity_evidence(&initial,sleep_loss,-31,-377000*45LL,1216129)!=0) TEST_FAIL();
    Health learned={.design=1500000};
    pb626_health_learn(&learned,PB_HEALTH_FULL,900000);
    if (learned.usable!=900000 || learned.cycles!=1 || pb626_health_confirmed(&learned) ||
        !pb626_health_endpoint(6,3500000,-100000) ||
        pb626_health_endpoint(6,3700000,-100000) ||
        pb626_health_endpoint(6,3500000,-300000) ||
        pb626_cross_boot_limit(1500000,-1)!=1500000/33 ||
        pb626_cross_boot_limit(1500000,3600)!=1500000) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,1000);
    if(learned.usable!=900000 || learned.cycles!=1) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,940000);
    if(learned.usable!=920000 || !pb626_health_confirmed(&learned)) TEST_FAIL();
    /* Exact accumulation: one large interval and thousands of tiny
     * intervals must give the same charge, for every ADC frequency. */
    for (int hz = 25; hz <= 200; hz *= 2) {
        PbBatterySample anchor = {.boot=1,.active=1,.counter=200000,.rate=hz,
            .full=1500000,.soc=90000,.flow=-1};
        PbBatterySample many = anchor, single = anchor;
        for (int i = 1; i <= 1800; ++i) {
            PbBatterySample n = {.boot=1+i*10,.active=1+i*10,
                .counter=anchor.counter-(unsigned)(i*hz/40),.rate=hz,
                .full=anchor.full,.flow=-1};
            pb626_estimate_battery(&n,&many,50,true,false,n.full/33);
            many=n;
        }
        single.boot=many.boot; single.active=many.active; single.counter=many.counter;
        pb626_estimate_battery(&single,&anchor,50,true,false,single.full/33);
        long long expected = pb626_charge_from_soc(anchor.full, anchor.soc) -
                             (anchor.counter-many.counter)*2048LL*(200/hz);
        if (single.charge45 != many.charge45 || single.soc != many.soc ||
            expected <= 0 || expected >= anchor.full*45LL ||
            pb626_charge45(&many) != expected) TEST_FAIL();
        PbBatterySample changed = many;
        changed.full=900000; changed.counter -= (unsigned)(hz/40+1);
        changed.boot+=10; changed.active+=10;
        pb626_estimate_battery(&changed,&many,95,true,false,changed.full/33);
        if (changed.soc > many.soc || many.soc-changed.soc > 100 || changed.window) TEST_FAIL();
    }
    /* Signed measurement noise and raw low-voltage excursions must not
     * manufacture a loss of charge. No rounding between samples. */
    PbBatterySample base={.boot=100,.active=100,.counter=UINT32_MAX-2,
        .rate=100,.full=1500000,.soc=50000,.flow=-1};
    PbBatterySample noisy={.boot=160,.active=160,.counter=2,
        .rate=100,.full=1500000,.flow=-1};
    pb626_estimate_battery(&noisy,&base,0,true,false,noisy.full/33);
    if (pb626_charge45(&noisy) != pb626_charge45(&base)+5*4096LL) TEST_FAIL();
    PbBatterySample recovered={.boot=220,.active=220,.counter=base.counter,
        .rate=100,.full=1500000,.flow=-1};
    pb626_estimate_battery(&recovered,&noisy,99,true,false,recovered.full/33);
    if (pb626_charge45(&recovered)!=pb626_charge45(&base) || recovered.soc!=50000) TEST_FAIL();
    PbBatterySample calm={.boot=1,.active=1,.counter=100,.rate=100,
        .full=1500000,.soc=50000,.rest=1};
    for (int i=1; i<=40; ++i) {
        PbBatterySample n={.boot=1+i*60,.active=1+i*60,.counter=100,.rate=100,
            .full=1500000};
        pb626_estimate_battery(&n,&calm,80,true,false,n.full/33);
        pb626_relax_battery(&n,&calm,true,true);
        if (calm.rest==1801) pb626_rest_correct(&n,&calm,80000);
        if (i<=30 && n.soc != 50000) TEST_FAIL();
        calm=n;
    }
    if (calm.soc != 51000 || calm.rest != 1801) TEST_FAIL();
    PbBatterySample bypass_old=calm;
    bypass_old.usb=1;
    PbBatterySample bypass_next=bypass_old;
    bypass_next.boot+=60; bypass_next.active+=60;
    pb626_relax_battery(&bypass_next,&bypass_old,true,true);
    if (pb626_charge45(&bypass_next)!=pb626_charge45(&bypass_old)) TEST_FAIL();
    PbBatterySample loaded=calm;
    loaded.boot+=60; loaded.active+=60; loaded.flow=-1;
    pb626_relax_battery(&loaded,&calm,true,false);
    if (loaded.rest || loaded.soc != calm.soc ||
        !pb626_quiet_battery(0,3800000,3800000) ||
        pb626_quiet_battery(-100000,3800000,3800000) ||
        pb626_quiet_battery(0,3700000,3800000)) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,500000);
    if(learned.usable!=920000||learned.full_candidate!=500000||learned.full_count!=1) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,520000);
    if(learned.usable!=715000||learned.full_candidate||learned.full_count) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,1000000);
    if(learned.usable!=715000) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,1020000);
    if (learned.cycles!=6 || learned.usable!=862500) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,1200000);
    pb626_health_learn(&learned,PB_HEALTH_FULL,1200000);
    if (learned.cycles!=8 || learned.usable!=862500) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,600000);
    if (learned.usable!=862500) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,600000);
    if (learned.cycles!=10 || learned.usable!=862500 || learned.wear_trial!=600000) TEST_FAIL();
    pb626_health_learn(&learned,PB_HEALTH_FULL,860000);
    pb626_health_learn(&learned,PB_HEALTH_FULL,860000);
    if (learned.wear_trial || learned.usable!=862500) TEST_FAIL();
    for (int i=0;i<4;i++) pb626_health_learn(&learned,PB_HEALTH_FULL,600000);
    if (learned.cycles!=16 || learned.usable!=862500 || learned.available!=819375) TEST_FAIL();
    g_autofree char *trial_text=health_format(learned);
    Health recovered_trial=health_parse(1500000,trial_text);
    if (recovered_trial.available!=819375 || recovered_trial.wear_trial!=600000) TEST_FAIL();
    for (int i=0;i<2;i++) pb626_health_learn(&learned,PB_HEALTH_FULL,600000);
    if (learned.cycles!=18 || learned.usable!=819375 || learned.wear_trial || learned.available) TEST_FAIL();
    for (int i=0;i<8;i++) pb626_health_learn(&recovered_trial,PB_HEALTH_FULL,900000);
    if (recovered_trial.available || recovered_trial.wear_trial || recovered_trial.usable!=862500) TEST_FAIL();

    Health pool={.design=1500000};
    if (pb626_pool_segment(&pool,1300000,400,70) || pb626_pool_segment(&pool,1290000,400,70) ||
        pb626_pool_segment(&pool,1340000,100,70)!=1300000 || pool.weight || pool.segments ||
        pb626_pool_segment(&pool,750000,400,70) || pb626_pool_segment(&pool,1300000,400,70) ||
        pool.segments!=1 || pool.sum!=520000) TEST_FAIL();
    Health repeated={.design=1500000};
    for (int batch=0;batch<4;batch++) {
        int center=batch<2?70:batch==2?50:30;
        for (int i=0;i<3;i++) {
            int vote=pb626_pool_segment(&repeated,batch?1290000:1300000,400,center);
            if (vote) pb626_health_learn(&repeated,PB_HEALTH_PARTIAL,vote);
        }
        if (batch==1 && (repeated.cycles!=1 || repeated.usable!=1297500)) TEST_FAIL();
    }
    if (repeated.cycles!=3 || repeated.usable!=1292500) TEST_FAIL();
    Health returning={.design=1500000}, narrow={.design=1500000};
    for (int batch=0;batch<9;batch++) {
        for (int i=0;i<3;i++) {
            int vote=pb626_pool_segment(&narrow,1300000,400,70);
            if (vote) pb626_health_learn(&narrow,PB_HEALTH_PARTIAL,vote);
            if (batch<3) {
                vote=pb626_pool_segment(&returning,900000,400,batch==1?50:70);
                if (vote) pb626_health_learn(&returning,PB_HEALTH_PARTIAL,vote);
                g_autofree char *record=health_format(returning);
                returning=health_parse(1500000,record);
            }
        }
    }
    if (returning.cycles!=2 || returning.repeats!=1 || pb626_health_confirmed(&returning) ||
        returning.coverage!=(pb626_region(70)|pb626_region(50))) TEST_FAIL();
    if (!narrow.local || narrow.usable!=1300000 || narrow.cycles!=3) TEST_FAIL();
    for (int i=0;i<6;i++) {
        int vote=pb626_pool_segment(&narrow,1260000,400,70);
        if (vote) pb626_health_learn(&narrow,PB_HEALTH_PARTIAL,vote);
    }
    if (!narrow.local || narrow.usable!=1295000 || narrow.cycles!=3 || narrow.wear_trial) TEST_FAIL();
    Health legacy=health_parse(1500000,"1500000 1300000 1 1 0 0 1300000 1 0 0 0 0 0 0 70");
    if (legacy.coverage!=pb626_region(70)) TEST_FAIL();
    if (health_parse(1500000,"1500000 1300000 1 1 0 0 1300000 1 v2 0 0 0 0 0 0 1048576 0 0 0 0").usable) TEST_FAIL();
    Partial segment={.raw=80,.ocv=4050000,.net45=-260000*45LL,.gross45=260000*45LL};
    segment_endpoint(&segment,&pool,60,3900000,100000);
    if (segment.pending!=1300000 || segment.weight!=200) TEST_FAIL();
    segment.rest.span=-5;
    segment_endpoint(&segment,&pool,55,3870000,0);
    if (segment.pending!=1300000 || segment.weight!=400) TEST_FAIL();

    /* Two consecutive readings with a 20-point gap. A one-off sag,
     * suspension or voltage disagreement must not move the baseline. */
    PbBatterySample prior={.full=1500000,.counter=50000,.rate=100,.flow=-1,
                           .soc=37000,.boot=60,.active=60,.window=180,.average=-330000};
    PbBatterySample now=prior;
    now.counter-=45; now.boot+=60; now.active+=60;
    pb626_estimate_battery(&now,&prior,16,true,false,0);
    long long integrated=pb626_charge45(&now);
    pb626_track_discharge(&now,&prior,16,-331000,3630000,3696000);
    if (pb626_charge45(&now)!=integrated || now.residual>=0) TEST_FAIL();
    prior=now; now.counter-=45; now.boot+=60; now.active+=60;
    pb626_estimate_battery(&now,&prior,16,true,false,0);
    integrated=pb626_charge45(&now);
    pb626_track_discharge(&now,&prior,16,-331000,3630000,3696000);
    if (integrated-pb626_charge45(&now)!=45*4096LL/4) TEST_FAIL();
    now.boot+=3600;
    pb626_track_discharge(&now,&prior,16,-331000,3630000,3696000);
    if (now.residual) TEST_FAIL();
    now.boot-=3600;
    /* A more extreme reading must not cancel an already supported
     * correction or apply it twice. */
    long long before_sag=pb626_charge45(&now);
    pb626_estimate_battery(&now,&prior,2,true,false,0);
    pb626_track_discharge(&now,&prior,2,-331000,3630000,3696000);
    if (pb626_charge45(&now)!=before_sag) TEST_FAIL();
    prior.soc=100; prior.charge45=0; prior.residual=50000;
    pb626_estimate_battery(&now,&prior,50,true,false,0);
    pb626_track_discharge(&now,&prior,50,-250000,3630000,3680000);
    if (pb626_charge45(&now)) TEST_FAIL();
    prior=(PbBatterySample){.full=1500000,.rate=100,.flow=1,.usb=1,.window=120,
                             .average=90000,.soc=90000,.residual=9000};
    now=prior; now.counter=18; now.boot=now.active=60;
    pb626_estimate_battery(&now,&prior,100,true,false,0);
    integrated=pb626_charge45(&now);
    pb626_track_charge(&now,&prior,100,560000,4211900,4194300);
    if (now.residual || pb626_charge45(&now)!=integrated) TEST_FAIL();
    pb626_track_charge(&now,&prior,100,87500,4211900,4194300);
    if (pb626_charge45(&now)-integrated!=18*4096LL) TEST_FAIL();
    prior.soc=98980;
    now=prior; now.counter=18; now.boot=now.active=60;
    pb626_estimate_battery(&now,&prior,100,true,false,0);
    pb626_track_charge(&now,&prior,100,87500,4211900,4194300);
    if (now.soc!=99000) TEST_FAIL();
    PbBatterySample bulk=prior;
    bulk.soc=30000; bulk.residual=30000; bulk.average=560000;
    now=bulk; now.counter=102; now.boot=now.active=60;
    pb626_estimate_battery(&now,&bulk,65,true,false,0);
    integrated=pb626_charge45(&now);
    pb626_track_charge(&now,&bulk,65,560000,4015000,3903000);
    long long large_lead=pb626_charge45(&now);
    if (large_lead!=integrated) TEST_FAIL();
    pb626_estimate_battery(&now,&bulk,37,true,false,0);
    pb626_track_charge(&now,&bulk,37,560000,4015000,3903000);
    if (pb626_charge45(&now)!=integrated) TEST_FAIL();
    pb626_estimate_battery(&now,NULL,100,false,false,0);
    if (now.soc!=99000 || now.residual) TEST_FAIL();
    now.boot+=3600;
    pb626_estimate_battery(&now,&prior,100,true,false,0);
    if (now.soc!=99000 || now.window) TEST_FAIL();
    if (pb626_health_candidate(100000,20000) || !pb626_health_candidate(100000,50000)) TEST_FAIL();
    int previous_soc=0;
    for (int raw_test=0;raw_test<=100;raw_test++) {
        PbBatterySample start={.full=1500000,.counter=50000,.rate=100,.flow=-1,
            .soc=37000,.boot=60,.active=60,.window=180,.average=-250000};
        for (int i=0;i<30;i++) {
            now=start; now.counter-=45; now.boot+=60; now.active+=60;
            pb626_estimate_battery(&now,&start,raw_test,true,false,0);
            pb626_track_discharge(&now,&start,raw_test,-250000,3630000,3680000);
            if (now.soc>start.soc || start.soc-now.soc>875) TEST_FAIL();
            start=now;
        }
        if (previous_soc && (start.soc<previous_soc || start.soc-previous_soc>1001)) TEST_FAIL();
        previous_soc=start.soc;
    }
    long long q=450000*45LL;
    int partial=pb626_partial_capacity(1500000,80,30,4050000,3750000,-q,q);
    if(partial!=900000 ||
        pb626_partial_capacity(1500000,30,80,3750000,4050000,q,q)!=partial ||
        pb626_partial_capacity(1500000,80,30,4050000,3750000,-q,q*2) ||
        pb626_partial_capacity(1500000,80,60,4050000,3950000,-q,q) ||
        pb626_partial_capacity(1500000,80,30,3750000,4050000,-q,q) ||
        pb626_partial_capacity(1500000,80,30,4050000,4010000,-q,q)) TEST_FAIL();
    Health weak={.design=1500000};
    for(int i=0;i<3;i++) pb626_health_learn(&weak,PB_HEALTH_PARTIAL,1000000);
    if(!pb626_health_confirmed(&weak)||weak.usable!=1000000) TEST_FAIL();
    pb626_health_learn(&weak,PB_HEALTH_PARTIAL,700000);
    pb626_health_learn(&weak,PB_HEALTH_PARTIAL,710000);
    if(weak.usable!=1000000||weak.partial_count!=2) TEST_FAIL();
    pb626_health_learn(&weak,PB_HEALTH_PARTIAL,720000);
    if(weak.usable!=855000||weak.partial_count) TEST_FAIL();
    pb626_health_learn(&weak,PB_HEALTH_FULL,1100000);
    if(weak.usable!=855000) TEST_FAIL();
    Health mixed={.design=1500000};
    pb626_health_learn(&mixed,PB_HEALTH_FULL,1325546);
    for (int i=0;i<3;i++) pb626_health_learn(&mixed,PB_HEALTH_PARTIAL,900000);
    if (mixed.usable!=1325546 || mixed.full_count!=1 || mixed.partial_count ||
        mixed.conflict!=900000 || pb626_health_confirmed(&mixed)) TEST_FAIL();
    g_autofree char *mixed_text=health_format(mixed);
    Health corroborated=health_parse(1500000,mixed_text);
    for (int i=0;i<3;i++) pb626_health_learn(&corroborated,PB_HEALTH_PARTIAL,900000);
    if (!pb626_health_confirmed(&corroborated) || corroborated.usable!=1112773) TEST_FAIL();
    pb626_health_learn(&mixed,PB_HEALTH_FULL,1325546);
    if (mixed.usable!=1325546 || mixed.conflict || !pb626_health_confirmed(&mixed)) TEST_FAIL();
    for (int i=0;i<3;i++) pb626_health_learn(&mixed,PB_HEALTH_PARTIAL,900000);
    if (mixed.usable!=1325546 || mixed.conflict!=900000) TEST_FAIL();
    if (!pb626_sample_parse("100 80 1 100 1500000 50000 0 0 0 0 33750001 0 -20000",&parsed) ||
        parsed.residual!=-20000 ||
        pb626_sample_parse("100 80 1 100 1500000 50000 0 0 0 0 33750001 0 -100001",&parsed) ||
        !pb626_sample_parse("100 80 1 100 1500000 50000 0 0 0 0 33750001 0",&parsed) ||
        pb626_sample_parse("100 80 1 100 1500000 50000 0 0 0 0 1 0",&parsed) ||
        pb626_sample_parse("100 80 1 100 1500000 50000 0 0 0 0 33750001 1802",&parsed))
        TEST_FAIL();
    puts("Power policy, exact fuel gauge, solar horizon and schedule validation: OK");return 0;
}
#undef TEST_FAIL
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--self-test"))return self_test();
    if(geteuid()!=0||argc<2)return 2;
    const char *op=argv[1];Charge c;Solar s;int e,l;char time[6];
    if(!strcmp(op,"charge-read")&&argc==2){
        if(!charge_config(&c)||charge_state()<0)return 1;
        printf("%s %d %d\n",modes[c.mode],c.limit,c.mah);return 0;
    }
    if(!strcmp(op,"charge-set")&&argc==5)return parse_charge(argv[2],argv[3],argv[4],&c)&&charge_set(c)?0:1;
    if(!strcmp(op,"bypass-toggle")&&argc==2)return charge_config(&c)&&charge_set(charge_toggle(c))?0:1;
    if (!strcmp(op,"battery-update") && argc == 2) {
        if (!charge_config(&c)) return 1;
        enum SampleResult result=battery_sample(c,false);
        if (g_file_test(STATE "charge-policy",G_FILE_TEST_EXISTS)) {
            if (charge_apply(c,false)) publish_bypass(c);
            else {
                unlink(BYPASS_STATE);
                fputs("Charge policy update failed\n",stderr);
            }
        } else if (charge_state()>=0) publish_bypass(c);
        else unlink(BYPASS_STATE);
        if (result==SAMPLE_FAILED) return 1;
        if (result!=SAMPLE_ABSENT) {
            int percent=battery_percent(-1);
            if (percent>=0) printf("%d\n",percent);
        }
        return 0;
    }
    if (!strcmp(op,"battery-tick") && argc == 2)
        return charge_config(&c) && battery_sample(c, false) != SAMPLE_FAILED ? 0 : 1;
    if (!strcmp(op,"battery-percent") && argc == 2) {
        int raw, percent;
        if (!read_int(BAT "capacity", 0, 100, &raw) || (percent = battery_percent(raw)) < 0) return 1;
        printf("%d\n", percent); return 0;
    }
    if (!strcmp(op,"battery-health-reset") && argc == 2) {
        const char *const paths[] = {STATE HEALTH_STATE, STATE CYCLE_STATE, STATE CHECKPOINT, STATE PARTIAL_STATE,
                                    STATE CELL_STATE, STATE REMOVAL_STATE, SETTLE_SAMPLE, TRACE_SAMPLE, VISITS_SAMPLE,
                                    HEALTH, CYCLE, PARTIAL, SAMPLE,LOW_SAMPLE,REST_SAMPLE,HISTORY_MARK,HISTORY,HISTORY_OLD,STATE OBSERVATIONS};
        for (size_t i = 0; i < sizeof(paths)/sizeof(paths[0]); ++i)
            if (unlink(paths[i]) && errno != ENOENT) return 1;
        return 0;
    }
    if((!strcmp(op,"charge-apply")||!strcmp(op,"charge-suspend")||!strcmp(op,"charge-reset"))&&argc==2){
        /* Delimit the last reading interval before the clocks diverge. */
        if(!strcmp(op,"charge-suspend") && charge_config(&c) && battery_sample(c,false)==SAMPLE_FAILED)
            fputs("Battery pre-suspend sample unavailable\n", stderr);
        if(!strcmp(op,"charge-reset") && charge_config(&c) && battery_sample(c, true) == SAMPLE_FAILED)
            fputs("Battery checkpoint failed\n", stderr);
        bool applying=!strcmp(op,"charge-apply");
        if(!g_file_test(STATE "charge-policy",G_FILE_TEST_EXISTS)){
            if(applying){if(charge_config(&c)&&charge_state()>=0)publish_bypass(c);else unlink(BYPASS_STATE);}
            return 0;
        }
        if(!strcmp(op,"charge-reset"))return charge_write(false)?0:1;
        bool ok=charge_config(&c)&&charge_apply(c,!strcmp(op,"charge-suspend"));
        if(applying){if(ok)publish_bypass(c);else unlink(BYPASS_STATE);}
        return ok?0:1;
    }
    if(!strcmp(op,"wake-read")&&argc==2){e=wake_state();if(e<0)return 1;printf("%d\n",e);return 0;}
    if(!strcmp(op,"wake-set")&&argc==3)return integer(argv[2],0,1,&e)&&wake_set(e)?0:1;
    if(!strcmp(op,"wake-restore")&&argc==2){
        if(!g_file_test(STATE "usb-wake",G_FILE_TEST_EXISTS))return 0;
        if(!read_int(STATE "usb-wake",0,1,&e))return 1;
        /* The power_supply class can still be registering at early boot. */
        for(int i=0;i<4;i++){
            if(wake_write(e))return 0;
            if(i<3)sleep(1);
        }
        fprintf(stderr,"USB wake policy: %s unavailable or rejected (state=%d, requested=%d)\n",WAKE,wake_state(),e);
        return 1;
    }
    if(!strcmp(op,"light-transition")&&argc==4)return integer(argv[2],0,1,&e)&&integer(argv[3],1,100,&l)&&light_transition(e,l)?0:1;
    if(!strcmp(op,"solar-read")&&argc==2){if(!solar_config(&s))return 1;g_autofree char *v=solar_string(s);fputs(v,stdout);return 0;}
    if(!strcmp(op,"solar-set")&&argc==6){
        if(!solar_parse(argv[2],argv[3],argv[4],argv[5],&s))return 2;
        g_autofree char *v=solar_string(s);return save("solar-light",v)?0:1;
    }
    if(!strcmp(op,"solar-phase")&&argc==2){
        bool night;if(!solar_config(&s)||!s.enabled||!solar_now(s,&night))return 1;
        printf("%d %d\n",night?1:0,s.level);return 0;
    }
    if(!strcmp(op,"schedule-read")&&argc==2){if(!schedule_config(&e,time))return 1;printf("%d %s\n",e,time);return 0;}
    if(!strcmp(op,"schedule-set")&&argc==4)return integer(argv[2],0,1,&e)&&time_valid(argv[3])&&schedule_set(e,argv[3])?0:1;
    if(!strcmp(op,"schedule-restore")&&argc==2){
        if(!g_file_test(STATE "poweroff-schedule",G_FILE_TEST_EXISTS))return 0;
        return schedule_config(&e,time)&&schedule_apply(e,time)?0:1;
    }
    return 2;
}
