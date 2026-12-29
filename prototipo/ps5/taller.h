/* taller.h - the pictures and buffers of the prototype, a frame's work in them, and the check of a generated frame.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef PROTOTIPO_PS5_TALLER_H
#define PROTOTIPO_PS5_TALLER_H

#include "gpu.h"

#ifdef PROTOTIPO_VRR /* one more of each: with VRR two flips may still wait when the next frame starts */
#define TALLER_REAL  4u
#define TALLER_MADE  3u
#else
#define TALLER_REAL  3u /* pictures for real frames: 0 .. 2 */
#define TALLER_MADE  2u /* for generated ones: 3, 4 */
#endif
#define TALLER_FREE  (TALLER_REAL + TALLER_MADE)
#define TALLER_CARD  TALLER_FREE /* the still picture between two stretches */
#define TALLER_COUNT (TALLER_CARD + 1u)

struct taller {
    struct memoria memory;
    struct plan_sizes sizes;
    struct plan_ui ui;
    struct enlaces links;
    struct ng_image pictures[TALLER_COUNT];
#ifdef PROTOTIPO_VRR
    struct plan_sizes half; /* the motion field at half the size, in the same buffers */
    struct plan_ui half_ui;
#endif
};

/* a frame's work: the scene, and with `make` the frame half way between it and the real frame before it */
struct encargo {
    double now, before; /* the scene's seconds, of this frame and of the real one before it */
    uint32_t from_fps, to_fps; /* on the HUD */
    uint32_t real;      /* the picture it is drawn into */
    int vectors;        /* also its motion and depth, into snapshot `slot` */
    uint32_t slot;
    int make;           /* needs `vectors`, and those of the frame before in `older_slot` */
    uint32_t older, older_slot, made;
#ifdef PROTOTIPO_VRR
    const struct escena_bloque *scene; /* the scene's block as it is, in place of now, before and the HUD's numbers */
    int cheap;                         /* the optimised passes: the field at half the size, the resolve's shortcut */
    uint32_t load_turns, load_parts;   /* work for nothing after the scene: so many passes of so many turns */
#endif
};

struct prueba {
    double fgng_db, repeat_db; /* against the scene drawn at the time in between: the generated frame, the older one again */
    double frame_ms;           /* a frame's whole work, submitted to finished */
};

/* 0, or -1 with nothing kept */
int taller_open(struct taller *t, int32_t w, int32_t h, int32_t rw, int32_t rh);
void taller_close(struct taller *t);
uint32_t taller_frame(struct taller *t, const struct encargo *e); /* its number for gpu_wait */
/* the pair the Mac measured (frames 20 and 21 at 30 a second), and how long a frame takes. Leaves two pictures in the
 * log's folder: the generated one and the real one */
struct prueba taller_check(struct taller *t);
#ifdef PROTOTIPO_VRR
void taller_save(const struct taller *t, uint32_t picture, const char *name); /* half its size each way, as PPM */
#endif
void *taller_picture(const struct taller *t, uint32_t picture);

#endif
