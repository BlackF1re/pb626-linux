/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_FUEL_GAUGE_H
#define PB626_FUEL_GAUGE_H
/* Portable AXP209 fuel-gauge arithmetic shared by Debian and RAM charging. */
#include "pb626-battery-sample.h"
#include <limits.h>
static inline long long pb626_min(long long a, long long b) { return a < b ? a : b; }
static inline long long pb626_max(long long a, long long b) { return a > b ? a : b; }
static inline long long pb626_counter_delta(const PbBatterySample *next,
                                            const PbBatterySample *old)
{
    uint32_t wrapped = next->counter - old->counter;
    long long counts = wrapped;
    if (wrapped > INT32_MAX) counts -= 1LL << 32;
    return counts * 32768000LL / (3600 * next->rate);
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
    next->soc = full ? 100000 : raw * 1000;
    if (full || !old)
        return;

    /* A checkpoint is valid across boots only with a plausible counter delta.
     * Within one boot, retain the estimate if the counter becomes unreliable. */
    if (same_boot)
        next->soc = old->soc;
    if (old->rate != next->rate || old->full != next->full)
        return;
    long long elapsed = same_boot ? next->boot - old->boot : 0;
    long long active = same_boot ? next->active - old->active : 0;
    long long delta = pb626_counter_delta(next, old);
    long long max_delta = same_boot ? pb626_min(elapsed, 86400) * 2000000 / 3600 + 300
                                    : cross_boot_limit;
    if (elapsed < 0 || active < 0 || active > elapsed + 1 || llabs(delta) > max_delta)
        return;

    long long soc = old->soc + delta * 100000 / next->full;
    if (!same_boot && llabs(delta) > next->full / 33 &&
        llabs(pb626_min(pb626_max(soc, 0), 100000) - raw * 1000LL) > 35000)
        return;
    /* On unplug/replug the interval can straddle actual charging. Only
     * constrain its sign when both endpoints were on battery. */
    if (same_boot && !old->usb && !next->usb && delta > 0)
        soc = old->soc;
    if (!next->usb && next->flow < 0 && raw <= 2)
        soc = pb626_min(soc, raw * 1000);
    next->soc = (int)pb626_min(pb626_max(soc, 0), 100000);

    /* Only active time at the same power source and flow feeds the ETA. */
    if (!same_boot || elapsed - active > 2 || elapsed > 150 ||
        next->usb != old->usb || next->flow != old->flow)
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


/* Only measure delivered usable charge; do not extrapolate the raw gauge. */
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
static inline int pb626_health_update(int design, int prior, int *cycles,
                                     long long delivered)
{
    if (!pb626_health_candidate(design, delivered)) return prior;
    if (*cycles <= 0 || !pb626_health_candidate(design, prior) ||
        llabs(delivered - prior) > prior / 5) {
        *cycles = 1;
        return (int)delivered;
    }
    int weight = *cycles < 4 ? *cycles : 4;
    if (*cycles < 1000) ++*cycles;
    return (int)((prior * (long long)weight + delivered) / (weight + 1));
}
#endif
