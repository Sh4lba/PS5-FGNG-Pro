/* enlaces.c - see enlaces.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "enlaces.h"

#include <string.h>

#define BINDINGS    10
#ifdef PROTOTIPO_VRR
#define RESOLVES(shader) ((shader) == PLAN_RESOLVE || (shader) == PLAN_RESOLVE_SHORT)
#else
#define RESOLVES(shader) ((shader) == PLAN_RESOLVE)
#endif
#define PIECE_ALIGN 256u /* a block or a table never shares a cache line with another's */

enum what { NOTHING, SCENE_BLOCK, MOTION_BLOCK, UI_BLOCK, MOTION, DEPTH, MOTION_OUT, DEPTH_OUT, SNAP, DILATED, KEYS, FIELD,
            UI_BUFFER, UI_STATE, OLDER, NEWER, DST,
#ifdef PROTOTIPO_VRR
            LOAD_BLOCK, LOAD_OUT,
#endif
            WHATS };

/* what each shader has at each binding (the shaders' own sources; core/motion.c binds the same) */
static const uint8_t wanted[PLAN_SHADERS][BINDINGS] = {
    [PLAN_COLOR]   = { SCENE_BLOCK, DST },
    [PLAN_VECTORS] = { SCENE_BLOCK, NOTHING, MOTION_OUT, DEPTH_OUT },
    [PLAN_SNAP]    = { MOTION_BLOCK, MOTION, DEPTH, SNAP },
    [PLAN_PREP]    = { MOTION_BLOCK, KEYS, FIELD, SNAP, DILATED },
    [PLAN_CLEAR]   = { MOTION_BLOCK, KEYS, FIELD },
    [PLAN_KEYS]    = { MOTION_BLOCK, DILATED, KEYS },
    [PLAN_WRITE]   = { MOTION_BLOCK, DILATED, KEYS, FIELD },
    [PLAN_DOWN]    = { MOTION_BLOCK, FIELD },
    [PLAN_UP]      = { MOTION_BLOCK, FIELD },
    [PLAN_HOLES]   = { MOTION_BLOCK, SNAP, KEYS, FIELD },
    [PLAN_RESOLVE] = { MOTION_BLOCK, OLDER, NEWER, SNAP, KEYS, FIELD, DST, UI_BUFFER, UI_BLOCK, UI_STATE },
#ifdef PROTOTIPO_VRR
    [PLAN_SNAP_HALF] = { MOTION_BLOCK, MOTION, DEPTH, SNAP },
    [PLAN_RESOLVE_SHORT] = { MOTION_BLOCK, OLDER, NEWER, SNAP, KEYS, FIELD, DST, UI_BUFFER, UI_BLOCK, UI_STATE },
    [PLAN_LOAD]    = { LOAD_BLOCK, LOAD_OUT },
#endif
};

static const uint8_t kinds[WHATS] = {
    [SCENE_BLOCK] = NGS_UNIFORM_BUFFER, [MOTION_BLOCK] = NGS_UNIFORM_BUFFER, [UI_BLOCK] = NGS_UNIFORM_BUFFER,
    [MOTION] = NGS_SAMPLED_IMAGE, [DEPTH] = NGS_SAMPLED_IMAGE, [OLDER] = NGS_SAMPLED_IMAGE, [NEWER] = NGS_SAMPLED_IMAGE,
    [DST] = NGS_STORAGE_IMAGE,
#ifdef PROTOTIPO_VRR
    [LOAD_BLOCK] = NGS_UNIFORM_BUFFER, [LOAD_OUT] = NGS_STORAGE_IMAGE,
#endif
    [MOTION_OUT] = NGS_STORAGE_BUFFER, [DEPTH_OUT] = NGS_STORAGE_BUFFER, [SNAP] = NGS_STORAGE_BUFFER,
    [DILATED] = NGS_STORAGE_BUFFER, [KEYS] = NGS_STORAGE_BUFFER, [FIELD] = NGS_STORAGE_BUFFER,
    [UI_BUFFER] = NGS_STORAGE_BUFFER, [UI_STATE] = NGS_STORAGE_BUFFER,
};

static const struct ngs_binding *bindings_of(const struct ngs_header *shader)
{
    return (const struct ngs_binding *)(shader + 1);
}

int enlaces_check(const struct ngs_header *shader, enum plan_shader which)
{
    const struct ngs_binding *b = bindings_of(shader);
    for (uint32_t i = 0; i < shader->binding_count; i++) {
        const unsigned what = b[i].binding < BINDINGS ? wanted[which][b[i].binding] : NOTHING;
        if (what == NOTHING || kinds[what] != b[i].type)
            return -1;
    }
    return 0;
}

/* the blocks of this pass, by the GPU's addresses */
struct blocks {
    uint64_t first, ui;
    uint32_t first_bytes;
};

static void put_buffer(uint32_t *entry, uint64_t at, uint32_t words)
{
    ng_desc_storage_buffer(entry, at, words * 4u);
}

static void describe(uint32_t entry[12], unsigned what, const struct enlaces *r, const struct blocks *b)
{
    switch (what) {
    case SCENE_BLOCK:
    case MOTION_BLOCK: ng_desc_uniform_buffer(entry, b->first, b->first_bytes); break;
    case UI_BLOCK:     ng_desc_uniform_buffer(entry, b->ui, sizeof(struct plan_ui)); break;
    case MOTION:       ng_desc_sampled_image(entry, &r->motion, NG_NEAREST); break;
    case DEPTH:        ng_desc_sampled_image(entry, &r->depth, NG_NEAREST); break;
    case OLDER:        ng_desc_sampled_image(entry, &r->older, NG_BILINEAR); break;
    case NEWER:        ng_desc_sampled_image(entry, &r->newer, NG_BILINEAR); break;
    case DST:          ng_desc_storage_image(entry, &r->dst); break;
#ifdef PROTOTIPO_VRR
    case LOAD_BLOCK:   ng_desc_uniform_buffer(entry, b->first, b->first_bytes); break;
    case LOAD_OUT:     ng_desc_storage_image(entry, &r->load); break;
#endif
    case MOTION_OUT:   put_buffer(entry, r->motion.address, (uint32_t)(r->motion.bytes / 4u)); break;
    case DEPTH_OUT:    put_buffer(entry, r->depth.address, (uint32_t)(r->depth.bytes / 4u)); break;
    case SNAP:         put_buffer(entry, r->snap.at, r->snap.words); break;
    case DILATED:      put_buffer(entry, r->dilated.at, r->dilated.words); break;
    case KEYS:         put_buffer(entry, r->keys.at, r->keys.words); break;
    case FIELD:        put_buffer(entry, r->field.at, r->field.words); break;
    case UI_BUFFER:    put_buffer(entry, r->ui_buffer.at, r->ui_buffer.words); break;
    case UI_STATE:     put_buffer(entry, r->ui_state.at, r->ui_state.words); break;
    default: break;
    }
}

/* `bytes` of the frame's memory; the offset, or -1 and `bad` */
static int64_t take(struct cinta *c, uint32_t bytes)
{
    const uint32_t at = (c->used + PIECE_ALIGN - 1u) & ~(PIECE_ALIGN - 1u);
    if (c->bad || at > c->size || bytes > c->size - at) {
        c->bad = 1;
        return -1;
    }
    c->used = at + bytes;
    return at;
}

static uint64_t put_block(struct cinta *c, const void *block, uint32_t bytes)
{
    const int64_t at = take(c, bytes);
    if (at < 0)
        return 0;
    memcpy(c->cpu + at, block, bytes);
    return c->gpu + (uint64_t)at;
}

static void put_pass(struct cinta *c, enum plan_shader which, int32_t width, int32_t height, const struct blocks *b,
                     const struct enlaces *r)
{
    const struct ngs_header *const shader = c->shaders[which];
    const int64_t table = take(c, shader->table_bytes);
    if (table < 0)
        return;
    memset(c->cpu + table, 0, shader->table_bytes);
    const struct ngs_binding *binding = bindings_of(shader);
    for (uint32_t i = 0; i < shader->binding_count; i++) {
        uint32_t entry[12] = { 0 };
        describe(entry, wanted[which][binding[i].binding], r, b);
        memcpy(c->cpu + table + binding[i].offset, entry, binding[i].stride);
    }
    ng_emit_barrier(&c->words, c->fence, ++c->fence_value);
    const int put = ng_emit_dispatch(&c->words, shader, c->code[which], c->gpu + (uint64_t)table,
                                     ng_groups((uint32_t)width, shader->workgroup[0]),
                                     ng_groups((uint32_t)height, shader->workgroup[1]));
    c->bad = c->bad || put != 0 || c->words.overflow;
    c->passes++;
}

void cinta_scene(struct cinta *c, enum plan_shader which, const struct escena_bloque *scene, const struct enlaces *r)
{
    const int32_t *const size = which == PLAN_COLOR ? scene->shown : scene->render;
    const struct blocks b = { put_block(c, scene, sizeof *scene), 0, sizeof *scene };
    put_pass(c, which, size[0], size[1], &b, r);
}

void cinta_pass(struct cinta *c, const struct plan_pass *pass, const struct plan_ui *ui, const struct enlaces *r)
{
    const uint64_t first = put_block(c, &pass->block, sizeof pass->block);
    const struct blocks b = { first, RESOLVES(pass->shader) ? put_block(c, ui, sizeof *ui) : 0, sizeof pass->block };
    put_pass(c, pass->shader, pass->width, pass->height, &b, r);
}

#ifdef PROTOTIPO_VRR
void cinta_load(struct cinta *c, uint32_t turns, const struct enlaces *r)
{
    const struct enlace_carga block = { .render = { (int32_t)r->load.width, (int32_t)r->load.height }, .turns = (int32_t)turns, .phase = 0.5f };
    const struct blocks b = { put_block(c, &block, sizeof block), 0, sizeof block };
    put_pass(c, PLAN_LOAD, block.render[0], block.render[1], &b, r);
}
#endif
