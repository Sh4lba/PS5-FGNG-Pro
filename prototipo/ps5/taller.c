/* taller.c - see taller.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "taller.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../cuenta.h"

#define PICTURE_ALIGN 0x200000u
#define BUFFER_ALIGN  0x1000u
#define HALF          0.5f
#define TIMED         12 /* frames timed, the first ones left out */
#define TIMED_SKIP    2
#define COMPARED      3u /* one pixel of every three each way: the picture is slow for the CPU to read */
#define CHECK_TIME(moment) ((moment) / 60.0)

static int buffer_take(struct taller *t, struct enlace_buffer *b, uint32_t words)
{
    void *const at = memoria_piece(&t->memory, (uint64_t)words * 4u, BUFFER_ALIGN);
    *b = (struct enlace_buffer){ (uint64_t)(uintptr_t)at, words };
    return at ? 0 : -1;
}

static int image_take(struct taller *t, struct ng_image *image, uint32_t align)
{
    void *const at = memoria_piece(&t->memory, image->bytes, align);
    image->address = (uint64_t)(uintptr_t)at;
    return at ? 0 : -1;
}

static uint64_t bytes_for(const struct taller *t)
{
    const struct plan_sizes *const s = &t->sizes;
    const uint64_t words = (uint64_t)s->snap + s->dilated + s->keys + s->field + s->ui_buffer + s->ui_state;
    return TALLER_COUNT * (t->pictures[0].bytes + PICTURE_ALIGN) + words * 4u + t->links.motion.bytes + t->links.depth.bytes +
           8u * BUFFER_ALIGN + gpu_memory();
}

static int describe(struct taller *t)
{
    const struct plan_sizes *const s = &t->sizes;
    int bad = ng_image_linear(&t->links.motion, NG_FMT_RG16F, (uint32_t)s->rw, (uint32_t)s->rh);
    bad |= ng_image_linear(&t->links.depth, NG_FMT_R32F, (uint32_t)s->rw, (uint32_t)s->rh);
    for (uint32_t i = 0; i < TALLER_COUNT; i++)
        bad |= ng_image_tiled(&t->pictures[i], NG_FMT_RGBA8, (uint32_t)s->w, (uint32_t)s->h);
    return bad || t->links.motion.pitch != t->links.depth.pitch ? -1 : 0;
}

static int take_all(struct taller *t)
{
    const struct plan_sizes *const s = &t->sizes;
    for (uint32_t i = 0; i < TALLER_COUNT; i++)
        if (image_take(t, &t->pictures[i], PICTURE_ALIGN) != 0)
            return -1;
    struct enlaces *const l = &t->links;
    if (image_take(t, &l->motion, BUFFER_ALIGN) != 0 || image_take(t, &l->depth, BUFFER_ALIGN) != 0 ||
        buffer_take(t, &l->snap, s->snap) != 0 || buffer_take(t, &l->dilated, s->dilated) != 0 ||
        buffer_take(t, &l->keys, s->keys) != 0 || buffer_take(t, &l->field, s->field) != 0 ||
        buffer_take(t, &l->ui_buffer, s->ui_buffer) != 0 || buffer_take(t, &l->ui_state, s->ui_state) != 0)
        return -1;
    return gpu_start(&t->memory);
}

int taller_open(struct taller *t, int32_t w, int32_t h, int32_t rw, int32_t rh)
{
    memset(t, 0, sizeof *t);
    if (plan_layout(&t->sizes, w, h, rw, rh) != 0 || describe(t) != 0) {
        consola_log("  Tamano no admitido");
        return -1;
    }
    t->ui = plan_ui_block(&t->sizes);
    if (memoria_take(&t->memory, bytes_for(t)) != 0)
        return -1;
    if (take_all(t) == 0)
        return 0;
    consola_log("  No se pueden preparar las imagenes, los datos o los shaders");
    taller_close(t);
    return -1;
}

void taller_close(struct taller *t)
{
    memoria_give_back(&t->memory);
}

void *taller_picture(const struct taller *t, uint32_t picture)
{
    return (void *)(uintptr_t)t->pictures[picture].address;
}

static void put_made(struct taller *t, struct cinta *c, const struct encargo *e, struct enlaces *l)
{
    struct plan_pass passes[PLAN_MAX];
    l->older = t->pictures[e->older], l->newer = t->pictures[e->real], l->dst = t->pictures[e->made];
    const int count = plan_frame(passes, &t->sizes, e->older_slot, e->slot, HALF, 1);
    for (int i = 0; i < count; i++)
        cinta_pass(c, &passes[i], &t->ui, l);
    gpu_mark(c, GPU_MAKE);
}

uint32_t taller_frame(struct taller *t, const struct encargo *e)
{
    const struct plan_sizes *const s = &t->sizes;
    const struct escena_bloque scene = escena_en(e->now, e->before, s->w, s->h, s->rw, s->rh, t->links.motion.pitch, e->from_fps, e->to_fps);
    struct enlaces links = t->links;
    links.dst = t->pictures[e->real];
    struct cinta *const c = gpu_begin();
    cinta_scene(c, PLAN_COLOR, &scene, &links);
    if (e->vectors)
        cinta_scene(c, PLAN_VECTORS, &scene, &links);
    gpu_mark(c, GPU_SCENE);
    if (e->vectors) {
        struct plan_pass snap;
        plan_snap(&snap, s, e->slot);
        cinta_pass(c, &snap, &t->ui, &links);
        gpu_mark(c, GPU_SNAP);
    }
    if (e->make)
        put_made(t, c, e, &links);
    return gpu_end(c);
}

/* every second pixel of every second row, as PPM */
static void save(const struct taller *t, uint32_t picture, const char *name)
{
    char path[128];
    snprintf(path, sizeof path, "%s/%s", consola_folder(), name);
    const uint32_t w = (uint32_t)t->sizes.w, h = (uint32_t)t->sizes.h;
    const uint8_t *const from = taller_picture(t, picture);
    uint8_t *const row = malloc(w / 2u * 3u);
    FILE *const f = row ? fopen(path, "wb") : NULL;
    if (!f) {
        consola_log("No se puede guardar %s", path);
        free(row);
        return;
    }
    fprintf(f, "P6\n%u %u\n255\n", w / 2u, h / 2u);
    int bad = 0;
    for (uint32_t y = 0; y < h / 2u; y++) {
        for (uint32_t x = 0; x < w / 2u; x++)
            memcpy(row + x * 3u, from + ng_tiled_offset(w, x * 2u, y * 2u), 3);
        bad |= fwrite(row, 3, w / 2u, f) != w / 2u;
    }
    bad |= fclose(f) != 0;
    free(row);
    if (bad)
        consola_log("%s ha quedado incompleto", path);
}

struct prueba taller_check(struct taller *t)
{
    enum { OLDER = 0, NEWER = 1, MADE = 3, TRUTH = 4 };
    const struct encargo older = { .now = CHECK_TIME(40), .before = CHECK_TIME(38), .from_fps = 30, .to_fps = 60, .real = OLDER,
                                   .vectors = 1, .slot = 0 };
    const struct encargo newer = { .now = CHECK_TIME(42), .before = CHECK_TIME(40), .from_fps = 30, .to_fps = 60, .real = NEWER,
                                   .vectors = 1, .slot = 1, .make = 1, .older = OLDER, .older_slot = 0, .made = MADE };
    const struct encargo truth = { .now = CHECK_TIME(41), .before = CHECK_TIME(39), .from_fps = 30, .to_fps = 60, .real = TRUTH };
    struct prueba out = { 0 };
    gpu_wait(taller_frame(t, &older));
    for (int i = 0; i < TIMED; i++) {
        const uint64_t start = consola_ns();
        gpu_wait(taller_frame(t, &newer));
        out.frame_ms += i < TIMED_SKIP ? 0.0 : (double)(consola_ns() - start) / 1e6 / (TIMED - TIMED_SKIP);
    }
    gpu_wait(taller_frame(t, &truth));
    const size_t bytes = t->pictures[0].bytes;
    const uint32_t read[] = { OLDER, MADE, TRUTH };
    for (size_t i = 0; i < sizeof read / sizeof read[0]; i++)
        consola_flush(taller_picture(t, read[i]), bytes);
    const uint32_t w = (uint32_t)t->sizes.w, h = (uint32_t)t->sizes.h;
    out.fgng_db = cuenta_psnr(taller_picture(t, MADE), taller_picture(t, TRUTH), w, h, COMPARED, ng_tiled_offset);
    out.repeat_db = cuenta_psnr(taller_picture(t, OLDER), taller_picture(t, TRUTH), w, h, COMPARED, ng_tiled_offset);
    save(t, MADE, "generado.ppm");
    save(t, TRUTH, "real.ppm");
    return out;
}
