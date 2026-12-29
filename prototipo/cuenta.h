/* cuenta.h - what the screen showed: real frames, generated ones, shown ones, and how evenly.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Three rates that are easily taken for one another, kept apart:
 *   reales     frames drawn from the scene (in a game: the game's own work, which also sets how it responds)
 *   generados  frames made between two real ones by FGNG
 *   mostrados  different pictures the screen changed to, real and generated together. A picture held for two refreshes
 *              counts once: 30 frames a second on a 60 Hz screen are 30 shown, not 60
 * Counted from what the display reports as shown, never from what was submitted. Pure: tested on the PC.
 */
#ifndef PROTOTIPO_CUENTA_H
#define PROTOTIPO_CUENTA_H

#include <stddef.h>
#include <stdint.h>

#define CUENTA_HOLDS 6 /* pictures held 1, 2, .. refreshes; the last place takes the longer ones */

/* a picture's name, given with its flip and read back from the display: the stretch of the run, its time, its kind */
uint64_t cuenta_nombre(uint32_t tramo, uint32_t momento, int generado);

/* one change of the screen as it was read */
struct cuenta_muestra {
    uint64_t ns;     /* our clock when the change was seen */
    uint64_t own_us; /* the display's own time of that flip, 0 = not told */
    uint64_t nombre;
};

/* the screen changed to another picture */
struct cuenta_vista {
    uint64_t ns;      /* when it changed */
    uint64_t seen_ns; /* when it was seen, by the clock of cuenta_espera's starts */
    uint32_t momento; /* the scene's time in it, in 1/60 s: it must rise from one picture to the next */
    uint32_t generado;
};

struct cuenta {
    double segundos, reales, generados, mostrados; /* the rates: a second */
    double media_ms, desvio_ms, peor_ms;           /* between two changes */
    uint32_t cambios, tarde, desorden;             /* late: held longer than `expected` refreshes */
    uint32_t holds[CUENTA_HOLDS];
};

/* The pictures of one stretch out of the samples. *own = 1: `ns` is the display's own time (they rise and agree with our
 * clock over the stretch), 0: the time it was seen, a little late each time */
uint32_t cuenta_tramo(struct cuenta_vista *out, uint32_t max, const struct cuenta_muestra *m, uint32_t n, uint32_t tramo, int *own);

/* 0, or -1 when there is too little to count */
int cuenta_hacer(struct cuenta *out, const struct cuenta_vista *v, uint32_t n, double refresh_ns, uint32_t expected);

/* From the start of a real frame's work to that frame on the screen, mean in ms: what generation adds to a game's
 * response. starts[momento], 0 = no such frame. -1 when no frame can be told */
double cuenta_espera(const struct cuenta_vista *v, uint32_t n, const uint64_t *starts, uint32_t count);

/* Peak signal to noise (dB) of the w x h rgba8 picture x to the reference, one pixel of every `step` each way; place
 * says at which byte a pixel is. The colours alone; the HUD (alpha 255 in the reference) left out. 99 = no difference */
typedef uint64_t (*cuenta_lugar)(uint32_t w, uint32_t x, uint32_t y);
double cuenta_psnr(const uint8_t *x, const uint8_t *reference, uint32_t w, uint32_t h, uint32_t step, cuenta_lugar place);

#endif
