/* gpu.h - the prototype's work on the console's GPU, one frame at a time.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A frame: gpu_begin, its passes (prototipo/enlaces.h) with gpu_mark after each group, gpu_end. gpu_begin waits until the
 * frame before it has finished, so nothing of two frames ever runs together.
 */
#ifndef PROTOTIPO_PS5_GPU_H
#define PROTOTIPO_PS5_GPU_H

#include "../enlaces.h"
#include "consola.h"

#ifdef PROTOTIPO_VRR /* the resolve apart from the passes before it, and the work for nothing */
enum gpu_group { GPU_SCENE, GPU_LOAD, GPU_SNAP, GPU_MAKE, GPU_RESOLVE, GPU_GROUPS };
#else
enum gpu_group { GPU_SCENE, GPU_SNAP, GPU_MAKE, GPU_GROUPS };
#endif

uint64_t gpu_memory(void);         /* bytes gpu_start takes from the piece it is given */
int gpu_start(struct memoria *m);  /* the library, the shaders' code, the frames' words. 0, or -1 with the reason in the log */

struct cinta *gpu_begin(void);
void gpu_mark(struct cinta *c, enum gpu_group group); /* the passes since the last mark were this group's */
uint32_t gpu_end(struct cinta *c);                    /* submits; the frame's number for gpu_wait */
void gpu_wait(uint32_t frame);                        /* until the GPU finished it; the process ends if it never does */

void gpu_drain(void);                                 /* until everything sent is finished: before memory or screen go back */

/* the GPU's own time by group, a frame that had it: mean in ms since the last call, 0 = none */
void gpu_times(double ms[GPU_GROUPS]);

#ifdef PROTOTIPO_VRR
int gpu_done(uint32_t frame); /* without waiting */
/* a finished frame's own clock, until two more have begun: at its start, then the end of each group; 0 = it had none */
struct gpu_ticks { uint64_t start, end[GPU_GROUPS]; };
struct gpu_ticks gpu_ticks(uint32_t frame);
#endif

#endif
