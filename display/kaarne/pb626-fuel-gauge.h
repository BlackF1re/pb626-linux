/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_FUEL_GAUGE_H
#define PB626_FUEL_GAUGE_H
/* Portable AXP209 fuel-gauge arithmetic shared by Debian and RAM charging. */
#include "pb626-battery-sample.h"
#include <limits.h>
static inline long long pb626_min(long long a, long long b) { return a < b ? a : b; }
static inline long long pb626_max(long long a, long long b) { return a > b ? a : b; }
/* Exact for 25/50/100/200 Hz: one 200 Hz count is 2048/45 uAh. */
static inline long long pb626_counter_delta45(const PbBatterySample *next,
                                              const PbBatterySample *old)
{
    uint32_t wrapped = next->counter - old->counter;
    long long counts = wrapped;
    if (wrapped > INT32_MAX) counts -= 1LL << 32;
    return counts * 2048LL * (200 / next->rate);
}
static inline long long pb626_counter_delta(const PbBatterySample *next,
                                            const PbBatterySample *old)
{
    return pb626_counter_delta45(next, old) / 45;
}
static inline long long pb626_charge_from_soc(int full, int soc)
{
    return (full * 45LL * soc + 50000) / 100000;
}
static inline long long pb626_charge45(const PbBatterySample *sample)
{
    return sample->charge45 ? sample->charge45 - 1 :
           pb626_charge_from_soc(sample->full, sample->soc);
}
static inline void pb626_set_charge45(PbBatterySample *sample, long long charge)
{
    long long maximum = sample->full * 45LL;
    charge = pb626_min(pb626_max(charge, 0), maximum);
    sample->charge45 = charge + 1;
    sample->soc = (int)((charge * 100000 + maximum / 2) / maximum);
}
static inline bool pb626_quiet_battery(int current, int voltage, int ocv)
{
    return current >= -10000 && current <= 10000 &&
           voltage >= 3000000 && voltage <= 4350000 &&
           ocv >= 3000000 && ocv <= 4350000 &&
           llabs((long long)voltage - ocv) <= 25000;
}
static inline long long pb626_cross_boot_limit(int full, long long age)
{
    if (age < 0 || age > 7 * 86400LL) return full / 33;
    return pb626_min(full, age * 2000000LL / 3600 + 300);
}
/* Preserve the gauge as a reference and use coulombs to reject voltage
 * rebound. The raw gauge anchors a new cell and the empty/full endpoints. */
static inline void pb626_integrate_battery(PbBatterySample *next, const PbBatterySample *old,
                             int raw, bool same_boot, bool full, long long cross_boot_limit, int eta)
{
    next->average = 0;
    next->window = 0;
    next->rest = 0;
    next->residual = 0;
    /* Reserve the last point while the cell is still accepting charge.
     * This also covers startup, wakeup and a missing voltage sample. */
    bool charging=next->usb && next->flow>0;
    int seed=charging && raw==100 ? 99000 : raw*1000;
    pb626_set_charge45(next, pb626_charge_from_soc(next->full, full ? 100000 : seed));
    if (full || !old)
        return;

    /* A checkpoint is valid across boots only with a plausible counter delta.
     * Within one boot, retain the estimate if the counter becomes unreliable. */
    /* Preserve fractional SOC when calibration changes. The next real full
     * charge reanchors absolute charge; never reset to raw on a capacity edit. */
    long long baseline = (pb626_charge45(old) * next->full + old->full / 2) / old->full;
    if (same_boot)
        pb626_set_charge45(next, baseline);
    if (old->rate != next->rate)
        return;
    long long elapsed = same_boot ? next->boot - old->boot : 0;
    long long active = same_boot ? next->active - old->active : 0;
    long long delta45 = pb626_counter_delta45(next, old);
    long long delta = delta45 / 45;
    long long max_delta = same_boot ? pb626_min(elapsed, 86400) * 2000000 / 3600 + 300
                                    : cross_boot_limit;
    if (elapsed < 0 || active < 0 || active > elapsed + 1 || llabs(delta45) > max_delta * 45)
        return;

    /* Only a measured positive interval can incur a charging loss. */
    long long stored = delta45>0 ? (delta45*eta+500)/1000 : delta45;
    long long charge = baseline + stored;
    long long maximum = next->full * 45LL;
    long long candidate = pb626_min(pb626_max(charge, 0), maximum);
    if (!same_boot && llabs(delta45) > next->full * 45LL / 33 &&
        llabs(candidate * 100000 / maximum - raw * 1000LL) > 35000)
        return;
    /* Integrate both signs, including small ADC noise: rectifying individual
     * intervals would create a sampling-dependent discharge bias.
     * AXP209's independent raw shutdown guard is deliberately separate.
     * Do not turn a brief low-voltage excursion into an irreversible SOC jump. */
    if (charging)
        charge=pb626_min(charge,pb626_max(baseline,pb626_charge_from_soc(next->full,99000)));
    pb626_set_charge45(next, charge);

    /* Only active time at the same power source and flow feeds the ETA. */
    if (!same_boot || elapsed - active > 2 || elapsed > 150 ||
        next->usb != old->usb || next->flow != old->flow || old->full != next->full)
        return;
    if (active < 10) {
        next->average = old->average;
        next->window = old->window;
        return;
    }
    long long rate = delta * 3600 / active;
    if (llabs(rate) > 2000000 || (next->flow && rate * next->flow <= 0))
        return;
    long long window = old->window + active;
    next->window = (int)pb626_min(window, 180);
    next->average = (int)((old->average * (long long)old->window + rate * active) / window);
}

static inline void pb626_estimate_battery(PbBatterySample *next,const PbBatterySample *old,
        int raw,bool same_boot,bool full,long long cross_boot_limit)
{
    pb626_integrate_battery(next,old,raw,same_boot,full,cross_boot_limit,1000);
}

/* Linear confidence in thousandths. Inputs are validated telemetry. */
static inline int pb626_ramp(int x,int start,int end)
{
    return (int)pb626_min(1000,pb626_max(0,(x-start)*1000LL/(end-start)));
}

/* Correct a sustained discharge discrepancy without feeding the correction
 * back into SOH or the current average. Require two agreeing errors. */
static inline void pb626_track_discharge(PbBatterySample *n, const PbBatterySample *old,
                                         int raw, int current, int voltage, int ocv)
{
    n->residual=0;
    if (!old || n->flow!=-1 || n->window<60 || n->average>=0 ||
        current > -10000 || current < -700000 || voltage<3000000 ||
        ocv<voltage || ocv-voltage>150000 || ocv>4350000) return;
    /* Voltage limits how far an implausible endpoint can pull the
     * estimate. Clamp the target, not the gain as a function of raw SOC:
     * a lower raw reading must never cause a higher corrected SOC. */
    int floor_soc=10*pb626_ramp(ocv,3550000,3680000);
    int ceiling_soc=90000+10*pb626_ramp(ocv,3900000,4050000);
    int load=1000-pb626_ramp(-current,400000,700000);
    if (!load) return;
    long long dt=n->active-old->active;
    long long delta=pb626_counter_delta45(n,old);
    if (dt<10 || dt>150 || delta>=0 || n->boot-old->boot>dt+2) return;
    int target=(int)pb626_min(ceiling_soc,pb626_max(raw*1000,floor_soc));
    int error=target-n->soc;
    /* Clipping an endpoint cannot reverse the indicated direction. */
    if ((target>raw*1000 && error>=0) || (target<raw*1000 && error<=0)) return;
    n->residual=error;
    /* The smaller of two same-sign errors limits a single outlier.
     * Rejecting a larger error outright would invert the response. */
    if (!old->residual || (error<0)!=(old->residual<0)) return;
    /* Widen the dead band with load. Filter over six minutes and cap
     * slew at 0.6 percentage points/min. Never rise during discharge. */
    int band=1000+(ocv-voltage)/50;
    int excess=(int)pb626_min(abs(error),abs(old->residual))-band;
    if (excess<=0) return;
    long long step=pb626_min(excess,3600)*dt*n->full*45LL/36000000;
    /* A sag cannot spend several times the metered discharge, even
     * when the nominal capacity is much larger than the current load. */
    step=pb626_min(step*load/1000,-delta/4);
    /* Apply the correction before clipping at empty. Adding it to an
     * already clamped zero could keep a tiny positive balance forever. */
    long long corrected=pb626_charge45(old)+delta+(error<0 ? -step : pb626_min(step,-delta/2));
    pb626_set_charge45(n,corrected);
}

/* OCV rebounds on connection. In bulk charge even a persistent AXP
 * lead is not evidence of incoming charge. Only allow a small upward
 * correction near termination, backed by both voltage and taper. */
static inline void pb626_track_charge(PbBatterySample *n,const PbBatterySample *old,
                                     int raw,int current,int voltage,int ocv)
{
    n->residual=0;
    if (!old || !n->usb || n->flow!=1 || n->window<60 || n->average<=0 ||
        current<10000 || ocv<3000000 || voltage<ocv || voltage>4350000 ||
        voltage-ocv>150000) return;
    long long dt=n->active-old->active;
    long long delta=pb626_counter_delta45(n,old);
    if (dt<10 || dt>150 || delta<=0 || n->boot-old->boot>dt+2) return;
    long long ceiling=pb626_max(pb626_charge45(old),pb626_charge_from_soc(n->full,99000));
    int error=(int)pb626_min(99000,raw*1000)-n->soc;
    int taper=pb626_ramp(ocv,4050000,4150000)*
        (1000-pb626_ramp(current,n->full/10,n->full/4))/1000;
    taper=error>0 ? taper*pb626_ramp(raw,85,98)/1000 : 0;
    int trust=taper*(1000-pb626_ramp(abs(current-n->average),100000,300000))/1000;
    if (!trust) return;
    n->residual=error;
    if (!old->residual || (error<0)!=(old->residual<0)) return;
    int band=(1000-taper)*(1000+(voltage-ocv)/50)/1000;
    long long excess=pb626_min(abs(error),abs(old->residual))-band;
    if (excess<=0) return;
    long long step=pb626_min(3600,excess)*dt*n->full*45LL/36000000;
    step=step*trust/1000;
    step=pb626_min(step,delta*taper/1000);
    pb626_set_charge45(n,pb626_min(pb626_charge45(n)+step,ceiling));
}

/* A rested PMIC estimate is a weak reference, not an independent OCV curve.
 * No correction during load, charging, sleep, or a telemetry gap. After
 * thirty minutes, approach the reference by at most one pp per ten minutes. */
static inline void pb626_relax_battery(PbBatterySample *next, const PbBatterySample *old,
                                      bool same_boot, bool quiet)
{
    next->rest = 0;
    if (!quiet || next->flow) return;
    next->rest = 1;
    if (!same_boot || !old || !old->rest || old->usb != next->usb || old->flow ||
        next->rate != old->rate || next->full != old->full) return;
    long long elapsed = next->boot - old->boot;
    long long active = next->active - old->active;
    if (active < 0 || elapsed < active || elapsed - active > 2 || elapsed > 150 ||
        llabs(pb626_counter_delta45(next, old)) > elapsed * 10000LL * 45 / 3600 + 32768)
        return;
    long long prior = old->rest - 1;
    long long after = prior + active;
    next->rest = (int)pb626_min(after, 1800) + 1;
}

static inline void pb626_rest_correct(PbBatterySample *next,const PbBatterySample *old,
                                      int target_soc)
{
    if (!old || next->rest<=1 || target_soc<0 || target_soc>100000) return;
    long long correction_time=next->active-old->active;
    if (correction_time<=0 || correction_time>150) return;
    long long maximum = next->full * 45LL;
    long long limit = maximum * correction_time / 60000;
    long long charge = pb626_charge45(next);
    long long target = pb626_charge_from_soc(next->full, target_soc);
    pb626_set_charge45(next, charge + pb626_min(pb626_max(target - charge, -limit), limit));
}

/* A low reading under a moderate load must agree with cell voltage. */
static inline bool pb626_health_endpoint(int raw, int voltage, int current)
{
    return raw >= 0 && raw <= 10 && voltage >= 2500000 &&
           voltage <= 3550000 && current <= -10000 && current >= -150000;
}
static inline bool pb626_health_candidate(int design, long long delivered)
{
    /* A learned capacity must also fit the sample reader's range. */
    return design >= 50000 && delivered >= pb626_max(50000,design / 10) &&
           delivered <= design * 12LL / 10 && delivered <= 10000000;
}
/* Partial capacity uses two settled PMIC references, not the integrated SOC
 * or an invented cell-specific OCV curve. Reject mixed throughput rather than biasing the span. */
enum { PB_HEALTH_PARTIAL=1, PB_HEALTH_FULL=2 };
typedef struct {
    int design, usable, cycles, source;
    int full_candidate, full_count, partial_candidate, partial_count;
    int wear_trial, available;
    int segments, weight, pool_mask, coverage, repeats, local, conflict;
    long long sum, squares; /* weighted mAh and mAh squared */
} PbBatteryHealth;

static inline int pb626_health_required(int source)
{
    return source == PB_HEALTH_FULL ? 2 : 3;
}
static inline bool pb626_health_confirmed(const PbBatteryHealth *h)
{
    return h->source >= PB_HEALTH_PARTIAL && h->source <= PB_HEALTH_FULL &&
           h->cycles >= pb626_health_required(h->source);
}
/* One bit per five percentage points. Neighbouring bin centres within
 * ten points are correlated. Keep every occupied bin, not their mean. */
static inline int pb626_region(int center)
{
    return 1 << (center/5);
}
static inline int pb626_neighbours(int mask)
{
    return mask | (mask<<1) | (mask>>1) | (mask<<2) | (mask>>2);
}
static inline bool pb626_agree(int a,int b,int percent)
{
    return llabs((long long)a-b)*100<=b*(long long)percent;
}
/* For independent short spans the quantisation error is roughly inversely
 * proportional to depth. Cap each vote and require at least three spans.
 * Aggregate to one partial observation only after checking dispersion. */
static inline int pb626_pool_segment(PbBatteryHealth *h,int candidate,int weight,int center)
{
    if (!pb626_health_candidate(h->design,candidate) || weight<1 || weight>400 || center<1 || center>99) return 0;
    long long mah=(candidate+500)/1000;
    if (h->weight && llabs(mah*h->weight-h->sum)*5 > h->sum) {
        h->segments=h->weight=h->pool_mask=0; h->sum=h->squares=0;
    }
    ++h->segments;
    h->weight+=weight;
    h->pool_mask=h->pool_mask | pb626_region(center);
    h->sum+=mah*weight;
    h->squares+=mah*mah*weight;
    if (h->weight<900) return 0;
    long long variance=h->squares*h->weight-h->sum*h->sum;
    int value=variance*100<=h->sum*h->sum ? (int)(h->sum*1000/h->weight) : 0;
    int regions=h->pool_mask;
    h->segments=h->weight=h->pool_mask=0; h->sum=h->squares=0;
    if (!value) return 0;
    /* A contradictory series starts with its own coverage. Nearby repeats
     * refine the provisional value. Four consistent repeats can contribute
     * one discounted vote, never evidence of permanent wear. */
    if (h->partial_count && !pb626_agree(value,h->partial_candidate,12)) {
        h->coverage=h->repeats=0;
        if (!pb626_health_confirmed(h)) h->local=0;
    }
    if ((regions & ~pb626_neighbours(h->coverage))==0) {
        if (!h->partial_count) return 0;
        if (pb626_health_confirmed(h)) {
            /* A local calibration may keep improving inside its range.
             * Never age a settled baseline on correlated repeats. */
            if (h->local && h->cycles<6 && !h->full_count &&
                pb626_agree(value,h->usable,12)) {
                h->partial_candidate=(3*h->partial_candidate+value)/4;
                h->usable=(7*h->usable+h->partial_candidate)/8;
            }
            return 0;
        }
        h->partial_candidate=(3*h->partial_candidate+value)/4;
        if (!h->full_count) h->usable=h->partial_candidate;
        ++h->repeats;
        if (h->repeats<4) return 0;
        h->local=1;
        value=h->partial_candidate;
    }
    h->coverage=h->coverage | regions;
    h->repeats=0;
    return value;
}
static inline int pb626_partial_capacity(int design, int raw0, int raw1,
                                        int ocv0, int ocv1,
                                        long long net45, long long gross45)
{
    int span = raw1 - raw0, volts = ocv1 - ocv0;
    if (raw0 < 0 || raw0 > 100 || raw1 < 0 || raw1 > 100 ||
        ocv0 < 3300000 || ocv0 > 4350000 || ocv1 < 3300000 || ocv1 > 4350000 ||
        abs(span) < 30 || abs(volts) < 100000 ||
        (span > 0) != (volts > 0) || (span > 0) != (net45 > 0) ||
        !net45 || gross45 < llabs(net45) ||
        gross45 > design * 135LL ||
        llabs(net45) * 5 < gross45 * 4)
        return 0;
    long long central = llabs(net45) * 100 / (45LL * abs(span));
    if (!pb626_health_candidate(design, central)) return 0;
    return (int)pb626_min(central, design);
}
/* Separate evidence buckets prevent one direct measurement from blocking
 * partial-cycle learning (or vice versa). */
static inline void pb626_health_bucket(int *value,int *count,int candidate,int tolerance)
{
    if (!*count || !pb626_agree(candidate,*value,tolerance)) {
        *value=candidate; *count=1;
    } else {
        *value=(int)((*value*(long long)*count+candidate)/(*count+1));
        ++*count;
    }
}
static inline void pb626_health_learn(PbBatteryHealth *h,int source,long long delivered)
{
    if ((source!=PB_HEALTH_PARTIAL && source!=PB_HEALTH_FULL) ||
        !pb626_health_candidate(h->design,delivered)) return;
    int candidate=(int)pb626_min(delivered,h->design);
    bool confirmed=pb626_health_confirmed(h);
    int *value=source==PB_HEALTH_FULL?&h->full_candidate:&h->partial_candidate;
    int *count=source==PB_HEALTH_FULL?&h->full_count:&h->partial_count;
    bool direct=source==PB_HEALTH_FULL;
    if (!direct && *count && !pb626_agree(candidate,*value,12)) {
        h->conflict=0;
        h->repeats=0;
    }
    if (direct && *count && !pb626_agree(candidate,*value,10)) h->conflict=0;
    pb626_health_bucket(value,count,candidate,direct?10:12);
    if (*count>=pb626_health_required(source)) {
        int estimate=*value;
        /* A conflicting partial batch cannot erase a direct observation.
         * Require independent corroboration. A stale single full reading
         * must not indefinitely veto a consistent new series. */
        int reference=h->full_count?h->full_candidate:
            (confirmed && h->source==PB_HEALTH_FULL?h->usable:0);
        if (!direct && reference && !pb626_agree(estimate,reference,12)) {
            if (!h->conflict || !pb626_agree(estimate,h->conflict,12) || (h->local && !confirmed)) {
                h->conflict=estimate;
                h->partial_candidate=h->partial_count=h->coverage=h->repeats=0;
                if (!confirmed) h->local=0;
                return;
            }
            estimate=(2*reference+estimate+h->conflict)/4;
        } else if (!direct && h->full_count) {
            estimate=(2*reference+estimate)/3;
        }
        if (!confirmed) h->usable=estimate;
        else {
            int band=direct?1:3;
            long long change=(long long)estimate-h->usable;
            if (h->cycles<6) {
                int weight=direct?2:1;
                int prior=h->source==PB_HEALTH_FULL?2:1;
                h->usable=(int)((prior*(long long)h->usable+weight*(long long)estimate)/(prior+weight));
            } else if (-change*100>h->usable*(long long)band) {
                /* The second consistent batch changes only the working
                 * capacity for SOC. Require a third before recording wear. */
                if (!h->wear_trial || !pb626_agree(estimate,h->wear_trial,6)) {
                    h->wear_trial=estimate;
                    h->available=0;
                } else {
                    h->wear_trial=(int)pb626_max(estimate,h->wear_trial);
                    long long loss=h->usable-h->wear_trial;
                    int reduced=h->usable-(int)pb626_min(loss/(direct?2:4),h->usable/20);
                    if (!h->available) h->available=reduced;
                    else {
                        h->usable=(int)pb626_max(reduced,h->available);
                        h->available=h->wear_trial=0;
                    }
                }
            } else h->available=h->wear_trial=0;
        }
        h->cycles=confirmed?(int)pb626_min(1000,h->cycles+*count):*count;
        h->source=source;
        if (direct || confirmed) h->local=0;
        h->full_candidate=h->full_count=h->partial_candidate=h->partial_count=0;
        h->coverage=h->repeats=h->conflict=0;
    } else if (!confirmed) {
        h->source=h->full_count?PB_HEALTH_FULL:PB_HEALTH_PARTIAL;
        h->usable=h->full_count?h->full_candidate:h->partial_candidate;
        h->cycles=h->full_count?h->full_count:h->partial_count;
    }
}
#endif
