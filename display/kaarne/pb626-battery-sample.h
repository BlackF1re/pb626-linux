/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Board telemetry wire format. One parser for the writer and both readers. */
#ifndef PB626_BATTERY_SAMPLE_H
#define PB626_BATTERY_SAMPLE_H
#include <stdbool.h>
#include <stdint.h>
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>

typedef struct {
    long long boot, active;
    unsigned int counter;
    int rate, full, soc, average, window, flow, usb;
    /* Charge in 1/45 uAh, encoded as q+1; zero is a legacy anchor.
     * rest is seconds of observed quiet plus one (zero means not quiet). */
    long long charge45;
    int rest, residual; /* previous eligible raw minus integrated SOC, in 0.001% */
} PbBatterySample;

static inline bool pb626_counter_rate(int rate)
{
    return rate == 25 || rate == 50 || rate == 100 || rate == 200;
}

static inline bool pb626_sample_parse(const char *text, PbBatterySample *out)
{
    long long v[13] = {0};
    unsigned count = 0;
    if (!text) return false;
    for (unsigned i = 0; i < 13; i++) {
        while (isspace((unsigned char)*text)) text++;
        if (!*text) break;
        char *end;
        errno = 0;
        v[i] = strtoll(text, &end, 10);
        if (errno || end == text || (*end && !isspace((unsigned char)*end)))
            return false;
        text = end;
        count++;
    }
    while (isspace((unsigned char)*text)) text++;
    if (*text || (count != 10 && count != 12 && count != 13) || v[1] < 0 || v[0] < v[1] || v[2] < 0 || v[2] > UINT32_MAX ||
        v[3] < 25 || v[3] > 200 || !pb626_counter_rate((int)v[3]) ||
        v[4] < 50000 || v[4] > 10000000 || v[5] < 0 || v[5] > 100000 ||
        v[6] < -2000000 || v[6] > 2000000 || v[7] < 0 || v[7] > 180 ||
        v[8] < -1 || v[8] > 1 || (v[9] != 0 && v[9] != 1))
        return false;
    if (v[12] < -100000 || v[12] > 100000) return false;
    if (count >= 12) {
        long long maximum = v[4] * 45;
        if (v[10] < 1 || v[10] > maximum + 1 || v[11] < 0 || v[11] > 1801 ||
            ((v[10] - 1) * 100000 + maximum / 2) / maximum != v[5])
            return false;
    }
    *out = (PbBatterySample){.boot=v[0], .active=v[1], .counter=(unsigned int)v[2],
        .rate=(int)v[3], .full=(int)v[4], .soc=(int)v[5], .average=(int)v[6],
        .window=(int)v[7], .flow=(int)v[8], .usb=(int)v[9],
        .charge45=v[10], .rest=(int)v[11], .residual=(int)v[12]};
    return true;
}

static inline bool pb626_sample_fresh(const PbBatterySample *s,
                                      long long boot, long long active,
                                      bool awake_only)
{
    if (boot < s->boot || active < s->active) return false;
    return (awake_only ? active - s->active : boot - s->boot) <= 150;
}

/* Gauge saturation is not charge termination. The hardware charger must
 * report non-charging Full with a quiet cell and an enabled charger. */
static inline bool pb626_charge_complete(int raw, bool external, bool enabled,
                                         bool full_status, long long current)
{
    return raw == 100 && external && enabled && full_status &&
           current > -10000 && current < 10000;
}
static inline int pb626_sample_percent(int soc)
{
    return (soc + 500) / 1000;
}
#endif
