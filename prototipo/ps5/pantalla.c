/* pantalla.c - see pantalla.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The calls and their arguments are those of public homebrew (ps5-opengl, the SDL2 port), GPL-3.0-or-later.
 */
#include "pantalla.h"

#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

#include "consola.h"

#define USER_SYSTEM   0xff
#define FORMAT_RGBA8  0x8000000022000000ull /* 8 bits a channel, sRGB */
#define TILED         0u
#define RATE_60       0
#define ON_VBLANK     1u
#define QUEUE_FULL    0x80290012u
#define OPEN_TRIES    3
#define OPEN_PAUSE_US 500000
#define WATCH_US      1000
#define SAMPLES       4096u
#define MEASURED      60
#define TAKEN_NS      3000000u /* after a refresh the flip made for it is told as done within this time */
#define TAKEN_US      200

struct picture {
    void *data, *metadata, *reserved0, *reserved1;
};

/* what sceVideoOutGetFlipStatus fills; the names of the places the prototype reads */
enum { STATUS_TIME_US = 1, STATUS_NAME = 3, STATUS_WORDS = 16 };

static int handle = -1;
static int registered;
static struct { int sent, refused; uint32_t picture; uint64_t nombre; } last; /* the picture sent last */
static pthread_t watcher;
static atomic_int watching;
static atomic_uint sample_count;
static struct cuenta_muestra samples[SAMPLES];

int pantalla_open(void *const pictures[], uint32_t count, uint32_t width, uint32_t height)
{
    for (int i = 0; i < OPEN_TRIES && handle < 0; i++) {
        if (i > 0)
            usleep(OPEN_PAUSE_US);
        handle = consola.video_open(USER_SYSTEM, 0, 0, NULL);
    }
    if (handle < 0) {
        consola_log("Pantalla: sceVideoOutOpen devuelve 0x%x", (unsigned)handle);
        return -1;
    }
    int result = consola.video_set_flip_rate(handle, RATE_60);
    if (result != 0) {
        consola_log("Pantalla: 60 Hz rechazado, 0x%x", (unsigned)result);
        return -1;
    }
    struct picture list[PANTALLA_MAX] = { { 0 } };
    uint8_t attribute[80] = { 0 };
    if (count > PANTALLA_MAX)
        return -1;
    for (uint32_t i = 0; i < count; i++)
        list[i].data = pictures[i];
    consola.video_attribute(attribute, FORMAT_RGBA8, TILED, width, height, 0, 0, 0);
    result = consola.video_register(handle, 0, 0, list, (int32_t)count, attribute, 0, NULL);
    if (result < 0) {
        consola_log("Pantalla: las imagenes de %u x %u no se admiten, 0x%x", width, height, (unsigned)result);
        return -1;
    }
    registered = 1;
    return 0;
}

void pantalla_vblank(void)
{
    consola.video_wait_vblank(handle);
}

double pantalla_refresh_ns(int holding)
{
    uint64_t start = 0;
    for (int i = 0; i <= MEASURED; i++) {
        if (holding)
            pantalla_hold();
        pantalla_vblank();
        if (i == 0)
            start = consola_ns();
    }
    return (double)(consola_ns() - start) / MEASURED;
}

/* The flip before must be on the screen by now. When it is not, a refresh was missed: one more is waited for, in place of
 * letting flips queue up, which would keep every later picture a refresh late and use a picture that is still shown */
static void flip_taken(void)
{
    const uint64_t limit = consola_ns() + TAKEN_NS;
    while (consola.video_flip_pending(handle) > 0) {
        if (consola_ns() > limit) {
            pantalla_vblank();
            return;
        }
        usleep(TAKEN_US);
    }
}

static int submit(uint32_t picture, uint64_t nombre)
{
    flip_taken();
    int result = consola.video_flip(handle, (int32_t)picture, ON_VBLANK, (int64_t)nombre);
    for (int i = 0; i < MEASURED && (uint32_t)result == QUEUE_FULL; i++) {
        pantalla_vblank();
        result = consola.video_flip(handle, (int32_t)picture, ON_VBLANK, (int64_t)nombre);
    }
    return result;
}

int pantalla_flip(uint32_t picture, uint64_t nombre)
{
    const int result = submit(picture, nombre);
    if (result != 0) {
        consola_log("Pantalla: sceVideoOutSubmitFlip devuelve 0x%x", (unsigned)result);
        return result;
    }
    last.sent = 1, last.picture = picture, last.nombre = nombre;
    return 0;
}

#ifdef PROTOTIPO_VRR
#define FULL_TRIES 8    /* as core/pace.c: a millisecond later, eight times */
#define FULL_US    1000

int pantalla_lanza(uint32_t picture, uint64_t nombre)
{
    int result = consola.video_flip(handle, (int32_t)picture, ON_VBLANK, (int64_t)nombre);
    for (int i = 0; i < FULL_TRIES && (uint32_t)result == QUEUE_FULL; i++) {
        usleep(FULL_US);
        result = consola.video_flip(handle, (int32_t)picture, ON_VBLANK, (int64_t)nombre);
    }
    if (result != 0) {
        consola_log("Pantalla: sceVideoOutSubmitFlip devuelve 0x%x", (unsigned)result);
        return result;
    }
    last.sent = 1, last.picture = picture, last.nombre = nombre;
    return 0;
}

int pantalla_cada(uint32_t refreshes)
{
    const int result = consola.video_set_flip_rate(handle, (int32_t)refreshes - 1);
    if (result != 0)
        consola_log("Pantalla: sceVideoOutSetFlipRate devuelve 0x%x", (unsigned)result);
    return result;
}

uint64_t pantalla_a_la_vista(void)
{
    uint64_t status[STATUS_WORDS] = { 0 };
    return consola.video_flip_status(handle, status) == 0 ? status[STATUS_NAME] : 0;
}
#endif

/* a refusal is no failure: the picture stays on the screen, which only goes at its own pace */
void pantalla_hold(void)
{
    if (!last.sent || last.refused)
        return;
    const int result = submit(last.picture, last.nombre);
    if (result == 0)
        return;
    last.refused = 1;
    consola_log("Pantalla: no admite repetir una imagen, 0x%x", (unsigned)result);
}

void pantalla_settle(void)
{
    for (int i = 0; i < MEASURED && consola.video_flip_pending(handle) > 0; i++)
        pantalla_vblank();
    pantalla_vblank(); /* and the picture before the last is off the screen */
}

static void *watch(void *unused)
{
    uint64_t last = 0;
    while (atomic_load(&watching)) {
        uint64_t status[STATUS_WORDS] = { 0 };
        const uint32_t n = atomic_load(&sample_count);
        if (consola.video_flip_status(handle, status) == 0 && status[STATUS_NAME] != last && n < SAMPLES) {
            last = status[STATUS_NAME];
            samples[n] = (struct cuenta_muestra){ consola_ns(), status[STATUS_TIME_US], last };
            atomic_store(&sample_count, n + 1u);
        }
        usleep(WATCH_US);
    }
    return unused;
}

int pantalla_watch(void)
{
    atomic_store(&watching, 1);
    if (pthread_create(&watcher, NULL, watch, NULL) == 0)
        return 0;
    atomic_store(&watching, 0);
    consola_log("Pantalla: no se puede crear el hilo que cuenta las imagenes");
    return -1;
}

uint32_t pantalla_samples(const struct cuenta_muestra **list)
{
    *list = samples;
    return atomic_load(&sample_count);
}

/* called with the picture standing still: the watcher adds nothing meanwhile */
void pantalla_watch_clear(void)
{
    atomic_store(&sample_count, 0);
}

void pantalla_watch_end(void)
{
    if (atomic_exchange(&watching, 0))
        pthread_join(watcher, NULL);
}

void pantalla_close(void)
{
    pantalla_watch_end();
    if (registered)
        consola.video_unregister(handle, 0);
    if (handle >= 0)
        consola.video_close(handle);
    registered = 0, handle = -1;
    last.sent = 0, last.refused = 0;
}
