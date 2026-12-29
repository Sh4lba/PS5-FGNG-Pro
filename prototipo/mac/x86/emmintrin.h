/* emmintrin.h - for the Mac's test only: the cache and pause instructions prototipo/ps5/gpu.c names, doing nothing, on
 * a processor that has none of them. Never on the console's include path. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PROTOTIPO_MAC_EMMINTRIN_H
#define PROTOTIPO_MAC_EMMINTRIN_H

static inline void _mm_pause(void) {}
static inline void _mm_lfence(void) {}

#endif
