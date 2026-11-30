/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_ROTATION_H
#define PB626_ROTATION_H
#include "pb626-epd.h"

/* Logical coordinates -> native portrait panel. RandR left = PB_ROT_90. */
enum pb_rotation { PB_ROT_0, PB_ROT_90, PB_ROT_180, PB_ROT_270 };
static inline int logical_width(enum pb_rotation r)
{
	return r == PB_ROT_90 || r == PB_ROT_270 ? HEIGHT : WIDTH;
}
static inline int logical_height(enum pb_rotation r)
{
	return r == PB_ROT_90 || r == PB_ROT_270 ? WIDTH : HEIGHT;
}
static inline size_t panel_index(enum pb_rotation r, int x, int y)
{
	switch (r) {
	case PB_ROT_90: return (size_t)x * WIDTH + WIDTH - 1 - y;
	case PB_ROT_180: return (size_t)(HEIGHT - 1 - y) * WIDTH + WIDTH - 1 - x;
	case PB_ROT_270: return (size_t)(HEIGHT - 1 - x) * WIDTH + y;
	default: return (size_t)y * WIDTH + x;
	}
}
#endif
