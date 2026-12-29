/* enlaces.h - a pass of prototipo/plan.h as GPU words: its block, its resource table, its dispatch.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pure: it fills memory it is given and calls no system. The console's prototype gives it memory the GPU sees
 * (prototipo/ps5), the host test plain arrays (tests/host/prototipo_ps5_test.c). The words are FGNG's (gpu/ng_gpu.h).
 */
#ifndef PROTOTIPO_ENLACES_H
#define PROTOTIPO_ENLACES_H

#include <stdint.h>

#include "../gpu/ng_gpu.h"
#include "escena.h"
#include "plan.h"

struct enlace_buffer {
    uint64_t at;
    uint32_t words;
};

/* what the passes of a frame read and write, by the addresses the GPU uses */
struct enlaces {
    struct ng_image motion, depth; /* linear, RG16F and R32F: the scene writes them as buffers, snap samples them */
    struct ng_image older, newer, dst;
    struct enlace_buffer snap, dilated, keys, field, ui_buffer, ui_state;
#ifdef PROTOTIPO_VRR
    struct ng_image load; /* linear, rgba8: what the work for nothing writes */
#endif
};

/* A frame's words, blocks and tables, in one piece of memory: seen by the CPU at `cpu`, by the GPU at `gpu` */
struct cinta {
    struct ng_words words;
    uint8_t *cpu;
    uint64_t gpu;
    uint32_t used, size;
    uint64_t fence;       /* 8 bytes, zero at the start */
    uint32_t fence_value; /* rises with every barrier, over all frames */
    const struct ngs_header *shaders[PLAN_SHADERS];
    uint64_t code[PLAN_SHADERS];
    uint32_t passes;
    int bad; /* a pass did not fit or could not be described: the words must not be submitted */
};

/* 0 when every binding of the compiled shader is one the prototype gives, of the kind the shader wants */
int enlaces_check(const struct ngs_header *shader, enum plan_shader which);

/* the barrier and the pass. scene: the block of the scene's two passes; ui: the resolve's second block */
void cinta_scene(struct cinta *c, enum plan_shader which, const struct escena_bloque *scene, const struct enlaces *r);
void cinta_pass(struct cinta *c, const struct plan_pass *pass, const struct plan_ui *ui, const struct enlaces *r);

#ifdef PROTOTIPO_VRR
/* carga/carga.comp's block: shaders/common/ng_frame.glsl's, where the shown width carries the turns of the loop */
struct enlace_carga {
    int32_t render[2], turns, unused;
    float phase;
    int32_t rest[11];
};
void cinta_load(struct cinta *c, uint32_t turns, const struct enlaces *r);
#endif

#endif
