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
static inline void pb626_estimate_battery(PbBatterySample *next, const PbBatterySample *old,
                             int raw, bool same_boot, bool full, long long cross_boot_limit)
{
    next->average = 0;
    next->window = 0;
    next->rest = 0;
    pb626_set_charge45(next, pb626_charge_from_soc(next->full, full ? 100000 : raw * 1000));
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

    long long charge = baseline + delta45;
    long long maximum = next->full * 45LL;
    long long candidate = pb626_min(pb626_max(charge, 0), maximum);
    if (!same_boot && llabs(delta45) > next->full * 45LL / 33 &&
        llabs(candidate * 100000 / maximum - raw * 1000LL) > 35000)
        return;
    /* Integrate both signs, including small ADC noise: rectifying individual
     * intervals would create a sampling-dependent discharge bias.
     * AXP209's independent raw shutdown guard is deliberately separate.
     * Do not turn a brief low-voltage excursion into an irreversible SOC jump. */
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

/* A rested PMIC estimate is a weak reference, not an independent OCV curve.
 * No correction during load, charging, sleep, or a telemetry gap. After
 * thirty minutes, approach the reference by at most one pp per ten minutes. */
static inline void pb626_relax_battery(PbBatterySample *next, const PbBatterySample *old,
                                      bool same_boot, bool quiet, int raw)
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
    /* Preserve the integrated charge during externally powered bypass. */
    if (next->usb && next->counter==old->counter) return;
    long long correction_time = pb626_max(after - 1800, 0) - pb626_max(prior - 1800, 0);
    long long maximum = next->full * 45LL;
    long long limit = maximum * correction_time / 60000;
    long long charge = pb626_charge45(next);
    long long target = pb626_charge_from_soc(next->full, raw * 1000);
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
    return design >= 50000 && delivered >= design / 10 &&
           delivered <= design * 12LL / 10 && delivered <= 10000000;
}
/* Partial capacity uses two settled PMIC references, not the integrated SOC
 * or an invented cell-specific OCV curve. Reject mixed throughput rather than biasing the span. */
enum { PB_HEALTH_PARTIAL=1, PB_HEALTH_FULL=2 };
typedef struct {
    int design, usable, cycles, source;
    int full_candidate, full_count, partial_candidate, partial_count;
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
    if (!*count || llabs((long long)candidate-*value)*100 > *value*(long long)tolerance) {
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
    /* A completed batch must be internally consistent. Until six
     * observations the baseline can move either way. Once settled, only
     * repeated downward evidence outside the noise band changes capacity. */
    pb626_health_bucket(value,count,candidate,source==PB_HEALTH_FULL?10:12);
    if (*count>=pb626_health_required(source)) {
        if (!confirmed) h->usable=*value;
        else {
            bool direct=source==PB_HEALTH_FULL;
            int band=direct?1:3;
            long long change=(long long)*value-h->usable;
            if (h->cycles<6) {
                /* Give a full discharge precedence over partial estimates. */
                int weight=direct?2:1;
                int prior=h->source==PB_HEALTH_FULL?2:1;
                h->usable=(int)((prior*(long long)h->usable+weight*(long long)*value)/(prior+weight));
            } else if (-change*100>h->usable*(long long)band) {
                /* Bound the effect of atypical load or temperature. */
                long long step=pb626_min(-change/(direct?2:4),h->usable/20);
                h->usable-=(int)step;
            }
        }
        h->cycles=confirmed?(int)pb626_min(1000,h->cycles+*count):*count;
        h->source=source;
        h->full_candidate=h->full_count=h->partial_candidate=h->partial_count=0;
    } else if (!confirmed) {
        /* Prefer direct evidence for provisional display without discarding
         * the independent series. Either can establish the baseline. */
        h->source=h->full_count?PB_HEALTH_FULL:PB_HEALTH_PARTIAL;
        h->usable=h->full_count?h->full_candidate:h->partial_candidate;
        h->cycles=h->full_count?h->full_count:h->partial_count;
    }
}
#endif
