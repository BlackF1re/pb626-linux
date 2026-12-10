/* Checked mixed workload for Cortex-A8; no filesystem or device writes. */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#define WORDS (1U<<20)
static volatile uint32_t sink;
static uint32_t pattern(uint32_t i, uint32_t seed)
{
    return (i * UINT32_C(2654435761)) ^ (seed + UINT32_C(0x9e3779b9));
}
static uint32_t rng(uint32_t x) { x ^= x<<13; x ^= x>>17; return x^(x<<5); }
static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) exit(3);
    return t.tv_sec + t.tv_nsec/1e9;
}
static int mixed(volatile uint32_t *mem, uint32_t seed, int corrupt)
{
    uint32_t x=seed|1U, sum=0, counts[2]={0,0};
    for (unsigned i=0;i<100000;i++) {
        x=rng(x);
        if (x&1) { sum+=x; counts[1]++; }
        else { sum-=x; counts[0]++; }
    }
    /* Independent replay: fixed-length xorshift and branch arithmetic. */
    uint32_t y=seed|1U, ref=0, ones=0;
    for (unsigned i=0;i<100000;i++) {
        y=rng(y);
        ref+=(y&1)?y:(0U-y);
        ones+=y&1;
    }
    if (x!=y || sum!=ref || counts[1]!=ones || counts[0]+counts[1]!=100000) return 10;
    sink=sum;
    for (unsigned i=0;i<WORDS;i++) mem[i]=pattern(i,seed);
    if (corrupt) mem[17]^=1;
    uint32_t j=seed&(WORDS-1);
    for (unsigned i=0;i<WORDS;i++,j=(j+65537)&(WORDS-1))
        if (mem[j]!=pattern(j,seed)) return 11;
    for (unsigned i=0;i<32768;i++) {
        uint32_t a=(i+seed)&65535U,b=(i*17U+seed)&65535U;
        volatile double da=(double)a, db=(double)b;
        volatile double q=(da*0.125+db*0.25)*0.5;
        if (q*16.0!=(double)(a+2*b)) return 12;
    }
#ifdef __ARM_NEON
    for (unsigned i=0;i<32768;i+=4) {
        uint32_t a[4],b[4],got[4];
        for(unsigned k=0;k<4;k++){a[k]=pattern(i+k,seed);b[k]=rng(a[k]);}
        uint32x4_t va=vld1q_u32(a),vb=vld1q_u32(b);
        vst1q_u32(got,veorq_u32(vmlaq_u32(va,vb,vdupq_n_u32(17)),vshlq_n_u32(va,3)));
        for(unsigned k=0;k<4;k++) if(got[k]!=((a[k]+17U*b[k])^(a[k]<<3))) return 13;
    }
#endif
    return 0;
}
int main(int argc,char **argv)
{
    int corrupt=argc==2&&!strcmp(argv[1],"--corrupt");
    int once=argc==2&&(!strcmp(argv[1],"--selftest")||corrupt);
    char *end=NULL;
    long seconds=once?0:(argc==2?strtol(argv[1],&end,10):0);
    if (!once && (argc!=2 || !end || *end || seconds<1 || seconds>300)) return 2;
    volatile uint32_t *mem=malloc(WORDS*sizeof(*mem));
    if(!mem) return 3;
    unsigned rounds=0;
    double start=now();
    do {
        int rc=mixed(mem,UINT32_C(0x12345678)+rounds,corrupt);
        if(rc){fprintf(stderr,"UV_STRESS_FAIL %d\n",rc);free((void *)mem);return rc;}
        rounds++;
    } while(!once && now()-start<seconds);
    free((void *)mem);
    printf("UV_STRESS_OK %u %.3f\n",rounds,now()-start);
    return 0;
}
