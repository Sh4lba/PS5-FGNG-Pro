/* pantalla.h - the screen at 60 Hz: pictures registered once, one flip a refresh, and a watcher that reads what is shown.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef PROTOTIPO_PS5_PANTALLA_H
#define PROTOTIPO_PS5_PANTALLA_H

#include "../cuenta.h"

#define PANTALLA_MAX 8

/* `count` tiled rgba8 pictures. 0, or -1 with the reason in the log */
int pantalla_open(void *const pictures[], uint32_t count, uint32_t width, uint32_t height);
void pantalla_vblank(void);                              /* until the next refresh */
double pantalla_refresh_ns(int holding);                 /* measured over a second, with pantalla_hold or with nothing sent */
int pantalla_flip(uint32_t picture, uint64_t nombre);    /* shown from the next refresh on */
/* the picture shown is sent again, under its name: for a refresh with nothing new. With VRR a screen that is sent nothing
 * waits, down to 48 Hz (seen on a PS5 Pro); a picture for every refresh keeps it at 60 */
void pantalla_hold(void);
void pantalla_settle(void);                              /* until no flip waits */
#ifdef PROTOTIPO_VRR
/* a flip without waiting for the one before: up to three may wait. 0, or the system's answer (told in the log) */
int pantalla_lanza(uint32_t picture, uint64_t nombre);
uint64_t pantalla_a_la_vista(void); /* the name of the picture on the screen now; 0 = not told */
/* each picture stays at least this many refreshes: 1, or 2 as in a game at 30 a second. 0, or the system's answer */
int pantalla_cada(uint32_t refreshes);
#endif

/* a thread that notes each change of the picture shown */
int pantalla_watch(void);
uint32_t pantalla_samples(const struct cuenta_muestra **list); /* since pantalla_watch_clear */
void pantalla_watch_clear(void);

void pantalla_watch_end(void); /* the last picture stays on the screen */
void pantalla_close(void);

#endif
