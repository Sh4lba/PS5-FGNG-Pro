/* consola.h - what the prototype asks of the console: its libraries, a log, a clock, notices, memory.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The prototype runs in its own process. It opens no other process, reads and writes no game's memory, and writes one
 * folder: consola_folder().
 *
 * Two builds. The first is an ELF for websrv, which cannot start one on firmware 14.2x (ps5-payload-dev/websrv issue 62).
 * PROTOTIPO_APP is an application of its own, with its own title: the system starts it and links its libraries, and the
 * user closes it from the PS button. ShadowMountPlus gives it /data; without that it has CONSOLA_FOLDER_OWN.
 */
#ifndef PROTOTIPO_PS5_CONSOLA_H
#define PROTOTIPO_PS5_CONSOLA_H

#include <stddef.h>
#include <stdint.h>

#ifdef PROTOTIPO_APP
#define CONSOLA_APP    1
#else
#define CONSOLA_APP    0
#endif
#ifdef PROTOTIPO_VRR
#define CONSOLA_FOLDER     "/data/fgng-prototipo-vrr" /* the older prototype's results stay where they are */
#else
#define CONSOLA_FOLDER     "/data/fgng-prototipo"
#endif
#define CONSOLA_FOLDER_OWN "/download0" /* an application's own, when it is not given /data */

/* the functions of the console's libraries, looked up by name: a missing one is told in the log, by its name */
struct consola_api {
    int (*agc_init)(uint32_t);
    uint32_t *(*agc_acquire)(void *, uint8_t, uint32_t, uint32_t, uint64_t, uint64_t, uint32_t);
    int (*agc_suspend_point)(void);
    int (*submit)(void *);
    int (*video_open)(int32_t, int32_t, int32_t, const void *);
    int (*video_close)(int32_t);
    int (*video_set_flip_rate)(int32_t, int32_t);
    void (*video_attribute)(void *, uint64_t, uint32_t, uint32_t, uint32_t, uint64_t, uint32_t, uint64_t);
    int (*video_register)(int32_t, int32_t, int32_t, void *, int32_t, void *, int32_t, void *);
    int (*video_unregister)(int32_t, int32_t);
    int (*video_flip)(int32_t, int32_t, uint32_t, int64_t);
    int (*video_flip_pending)(int32_t);
    int (*video_flip_status)(int32_t, void *);
    int (*video_wait_vblank)(int32_t);
    int (*hide_splash)(void);
};
extern struct consola_api consola;

void consola_log_open(void);
const char *consola_folder(void); /* where the log is, since consola_log_open */
void consola_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
/* on the screen, as the system's notices, and in the log */
void consola_note(const char *format, ...) __attribute__((format(printf, 1, 2)));

int consola_libraries(void); /* 0, or -1 with the names in the log */

/* is a game open (also one in the background)? 1 with its title in `title`; -1 when it cannot be told: no list, or a
 * process the system says nothing about. An application need not ask: the system closes the open game to start it */
int consola_game_open(char title[16]);

uint64_t consola_ns(void);
/* CPU caches to memory: before the GPU reads what the CPU wrote, and before the CPU reads what the GPU wrote */
void consola_flush(const void *at, size_t bytes);

/* The GPU did not answer in time. Its memory may still be written: nothing is given back or used again, the process ends */
_Noreturn void consola_gpu_lost(const char *where);

/* the program is over. An application stays, idle, until the user closes it; the ELF for websrv goes on to its end */
void consola_stay(void);

/* one piece of the GPU's memory, mapped at 0x2_xxxxxxxx: where the shaders expect their tables (ngs_header.address32_hi) */
struct memoria {
    uint8_t *base;
    uint64_t bytes, used;
    int64_t physical;
};
int memoria_take(struct memoria *m, uint64_t bytes);                    /* 0, or -1 */
void *memoria_piece(struct memoria *m, uint64_t bytes, uint64_t align); /* all zero; NULL = it does not fit */
void memoria_give_back(struct memoria *m); /* only with nothing of it in use by the GPU or the display */

#endif
