/* plan.h - which of FGNG's MOTION passes make an added frame, in order, with their blocks and sizes.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * What core/motion.c does inside a game (motion_ready, motion_emit), without the game: no hooks, no memory taken from
 * anyone, no GPU call. It gives a list; whoever runs it brings the memory and the GPU (prototipo/ps5) or runs the same
 * shaders as C++ (prototipo/mac). So what the Mac measures is the list the console gets.
 */
#ifndef PROTOTIPO_PLAN_H
#define PROTOTIPO_PLAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLAN_LEVELS 10 /* core/motion.c LEVELS */
#define PLAN_REACH  6  /* ... REACH_LEVEL */
#define PLAN_SLOTS  3  /* snapshots kept apart, as FGNG keeps them */
#define PLAN_MAX    (5 + 2 * (PLAN_LEVELS - 1))

/* PROTOTIPO_VRR: the prototype for 28 to 56 (prototipo/vrr) has three shaders more. Without it nothing here changes */
enum plan_shader { PLAN_COLOR, PLAN_VECTORS, PLAN_SNAP, PLAN_PREP, PLAN_CLEAR, PLAN_KEYS, PLAN_WRITE, PLAN_DOWN, PLAN_UP,
                   PLAN_HOLES, PLAN_RESOLVE,
#ifdef PROTOTIPO_VRR
                   PLAN_SNAP_HALF,     /* shaders/prototipo/snap_medio.comp */
                   PLAN_RESOLVE_SHORT, /* the resolve with shaders/prototipo/atajo.glsl */
                   PLAN_LOAD,          /* carga/carga.comp: work for nothing, of a known length */
#endif
                   PLAN_SHADERS };

/* shaders/common/ng_motion.glsl's block */
struct plan_motion {
    int32_t render[2], shown[2];
    float t;
    uint32_t cur, prev, flags;
    int32_t fine_size[2];
    uint32_t fine, reach;
    int32_t coarse_size[2];
    uint32_t coarse, pad1;
};

/* shaders/common/ng_ui.glsl's block */
struct plan_ui {
    uint32_t flags, frame, maskB, maskA, list, ntimes;
    float t0, t1;
    int32_t render[2];
    float to_render;
    uint32_t snapB;
    int32_t shown[2];
    uint32_t sampB, result;
};

/* the buffers of the passes, in 32-bit words */
struct plan_sizes {
    int32_t w, h, rw, rh;
    int32_t level_w[PLAN_LEVELS], level_h[PLAN_LEVELS];
    uint32_t level_at[PLAN_LEVELS];
    uint32_t snap_slot, snap, dilated, keys, field, ui_buffer, ui_state;
};

struct plan_pass {
    enum plan_shader shader;
    int32_t width, height; /* invocations asked for: the groups are these over the shader's own group size */
    struct plan_motion block;
};

/* 0, or -1 for sizes the passes cannot take */
int plan_layout(struct plan_sizes *s, int32_t w, int32_t h, int32_t rw, int32_t rh);
/* a game frame's motion and depth into snapshot slot `slot` */
void plan_snap(struct plan_pass *out, const struct plan_sizes *s, uint32_t slot);
/* an added frame at time t (0..1) between the game frames whose snapshots are in slot_a (older) and slot_b (newer).
 * first: the first added frame between these two (it also prepares what the others read). Returns the passes written */
int plan_frame(struct plan_pass out[PLAN_MAX], const struct plan_sizes *s, uint32_t slot_a, uint32_t slot_b, float t, int first);
/* the resolve's second block: no UI layer known, the HUD told by the picture's alpha (8-bit frames) */
struct plan_ui plan_ui_block(const struct plan_sizes *s);

#ifdef __cplusplus
}
#endif
#endif
