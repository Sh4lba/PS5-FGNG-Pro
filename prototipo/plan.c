/* plan.c - see plan.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "plan.h"

#include <string.h>

#include "../common/ng_switch.h"
#include "../core/motion_flags.h"

#define FLAG_PREV   1u /* shaders/common/ng_motion.glsl */
#define FLAG_LEVEL0 4u
#define UI_HUD        16u /* shaders/common/ng_hud.glsl */
#define UI_MARKS_ONLY 128u
/* shaders/common/ng_ui.glsl: the largest the UI buffers get, whole even with no UI layer (the resolve binds them) */
#define UI_WORDS    (6u * 120u * 2160u + 3u * 4096u + 2u * 8160u + 3u * 8160u * 8u)
#define STATE_WORDS (32u + 256u)
#define SIDE_MAX 16384

_Static_assert(sizeof(struct plan_motion) == 64, "the block of ng_motion.glsl");
_Static_assert(sizeof(struct plan_ui) == 64, "the block of ng_ui.glsl");

int plan_layout(struct plan_sizes *s, int32_t w, int32_t h, int32_t rw, int32_t rh)
{
    memset(s, 0, sizeof *s);
    if (rw < 16 || rh < 16 || w < rw || h < rh || w > SIDE_MAX || h > SIDE_MAX)
        return -1;
    s->w = w, s->h = h, s->rw = rw, s->rh = rh;
    uint32_t cells = 0;
    for (int i = 0, lw = rw, lh = rh; i < PLAN_LEVELS; i++, lw = (lw + 1) / 2, lh = (lh + 1) / 2) {
        s->level_w[i] = lw, s->level_h[i] = lh, s->level_at[i] = cells * 2u;
        cells += (uint32_t)lw * (uint32_t)lh;
    }
    const uint32_t texels = (uint32_t)rw * (uint32_t)rh;
    s->snap_slot = texels * 2u, s->snap = s->snap_slot * PLAN_SLOTS;
    s->dilated = texels * 2u, s->keys = texels, s->field = cells * 2u;
    s->ui_buffer = UI_WORDS, s->ui_state = STATE_WORDS;
    return 0;
}

static struct plan_motion block_of(const struct plan_sizes *s)
{
    struct plan_motion b;
    memset(&b, 0, sizeof b);
    b.render[0] = s->rw, b.render[1] = s->rh, b.shown[0] = s->w, b.shown[1] = s->h;
    return b;
}

void plan_snap(struct plan_pass *out, const struct plan_sizes *s, uint32_t slot)
{
    out->shader = PLAN_SNAP, out->width = s->rw, out->height = s->rh;
    out->block = block_of(s);
    out->block.cur = slot * s->snap_slot;
}

/* the block with the pyramid's levels i (finer) and i + 1 (coarser) */
static struct plan_motion pair_of(const struct plan_sizes *s, struct plan_motion b, int i)
{
    b.flags |= i == 0 ? FLAG_LEVEL0 : 0u;
    b.fine_size[0] = s->level_w[i], b.fine_size[1] = s->level_h[i], b.fine = s->level_at[i];
    b.reach = s->level_at[PLAN_REACH];
    b.coarse_size[0] = s->level_w[i + 1], b.coarse_size[1] = s->level_h[i + 1], b.coarse = s->level_at[i + 1];
    return b;
}

static struct plan_pass pass_of(enum plan_shader shader, int32_t w, int32_t h, struct plan_motion block)
{
    return (struct plan_pass){ shader, w, h, block };
}

int plan_frame(struct plan_pass out[PLAN_MAX], const struct plan_sizes *s, uint32_t slot_a, uint32_t slot_b, float t, int first)
{
    struct plan_motion b = block_of(s);
    b.t = t, b.cur = slot_b * s->snap_slot, b.prev = slot_a * s->snap_slot;
    b.flags = FLAG_PREV | motion_rule_flags(NG_DEF_same_place, NG_DEF_hold_fix, NG_DEF_pan_fix);
    const struct plan_motion finest = pair_of(s, b, 0);
    int n = 0;
    out[n++] = pass_of(first ? PLAN_PREP : PLAN_CLEAR, s->rw, s->rh, finest);
    out[n++] = pass_of(PLAN_KEYS, s->rw, s->rh, finest);
    out[n++] = pass_of(PLAN_WRITE, s->rw, s->rh, finest);
    for (int i = 0; i < PLAN_LEVELS - 1; i++)
        out[n++] = pass_of(PLAN_DOWN, s->level_w[i + 1], s->level_h[i + 1], pair_of(s, b, i));
    for (int i = PLAN_LEVELS - 2; i >= 0; i--)
        out[n++] = pass_of(PLAN_UP, s->level_w[i], s->level_h[i], pair_of(s, b, i));
    out[n++] = pass_of(PLAN_HOLES, s->rw, s->rh, finest);
    out[n++] = pass_of(PLAN_RESOLVE, s->w, s->h, finest);
    return n;
}

struct plan_ui plan_ui_block(const struct plan_sizes *s)
{
    struct plan_ui u;
    memset(&u, 0, sizeof u);
    u.flags = UI_HUD | UI_MARKS_ONLY;
    u.flags |= motion_hud_flags(NG_DEF_hud_fix, 0, u.flags);
    u.frame = 2, u.ntimes = 1, u.t0 = u.t1 = 0.5f; /* no HUD check runs: the state stays 0, "none for this frame" */
    u.render[0] = s->rw, u.render[1] = s->rh, u.shown[0] = s->w, u.shown[1] = s->h;
    u.to_render = (float)s->rw / 3840.0f;
    return u;
}
