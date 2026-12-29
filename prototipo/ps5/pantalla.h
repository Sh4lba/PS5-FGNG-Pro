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

/* a thread that notes each change of the picture shown */
int pantalla_watch(void);
uint32_t pantalla_samples(const struct cuenta_muestra **list); /* since pantalla_watch_clear */
void pantalla_watch_clear(void);

void pantalla_watch_end(void); /* the last picture stays on the screen */
void pantalla_close(void);

#endif
