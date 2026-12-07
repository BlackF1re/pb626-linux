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
} PbBatterySample;

static inline bool pb626_counter_rate(int rate)
{
    return rate == 25 || rate == 50 || rate == 100 || rate == 200;
}

static inline bool pb626_sample_parse(const char *text, PbBatterySample *out)
{
    long long v[10];
    if (!text) return false;
    for (unsigned i = 0; i < 10; i++) {
        while (isspace((unsigned char)*text)) text++;
        char *end;
        errno = 0;
        v[i] = strtoll(text, &end, 10);
        if (errno || end == text || (*end && !isspace((unsigned char)*end)))
            return false;
        text = end;
    }
    while (isspace((unsigned char)*text)) text++;
    if (*text || v[1] < 0 || v[0] < v[1] || v[2] < 0 || v[2] > UINT32_MAX ||
        v[3] < 25 || v[3] > 200 || !pb626_counter_rate((int)v[3]) ||
        v[4] < 50000 || v[4] > 10000000 || v[5] < 0 || v[5] > 100000 ||
        v[6] < -2000000 || v[6] > 2000000 || v[7] < 0 || v[7] > 180 ||
        v[8] < -1 || v[8] > 1 || (v[9] != 0 && v[9] != 1))
        return false;
    *out = (PbBatterySample){v[0], v[1], (unsigned int)v[2], (int)v[3],
        (int)v[4], (int)v[5], (int)v[6], (int)v[7], (int)v[8], (int)v[9]};
    return true;
}

static inline bool pb626_sample_fresh(const PbBatterySample *s,
                                      long long boot, long long active,
                                      bool awake_only)
{
    if (boot < s->boot || active < s->active) return false;
    return (awake_only ? active - s->active : boot - s->boot) <= 150;
}

static inline int pb626_sample_percent(int soc)
{
    return (soc + 500) / 1000;
}
#endif
