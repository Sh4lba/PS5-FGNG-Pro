/* principal.c - the console's prototype: FGNG's frame generation, 30 to 60 on a 60 Hz screen, on a scene of its own.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * NOT an adaptation to a game: it draws its own street and never touches another process. First it makes one frame and
 * compares it with the real one (as the Mac's measurement does); then it shows, ten seconds each, 30 frames a second,
 * 30 to 60 with FGNG, and 60 real ones, and counts what the screen showed. Then it ends, or stays (consola_stay).
 *
 * Started as the application on the screen: by websrv (/data/homebrew/<name>/eboot.elf) or, built with PROTOTIPO_APP, from
 * its own icon; a payload sent to elfldr gets no picture. The results go to log.txt in consola_folder().
 */
#include <stdio.h>
#include <string.h>

#include "pantalla.h"
#include "taller.h"

#ifndef PROTOTIPO_VERSION
#define PROTOTIPO_VERSION "sin version"
#endif

#define REFRESH_MS   16.683
#define FITS         0.75 /* of a refresh: a frame's work must end this early to be shown at the next one */
#define FITS_TWO     1.70 /* more than this many refreshes: a smaller picture */
#define BETTER_DB    3.0  /* the generated frame against showing the older one again */
#define TICKS        600u /* refreshes a stretch lasts */
#define TAIL         4u
#define CARD_TICKS   60
#define DUE          8u
#define VIEWS        (TICKS + 64u)
#define FIRST_MOMENT 2u
#define CARD_NAME    100u
#define LATE_SHARE   0.01
#define HZ_LOW       14e6 /* a refresh of a 60 Hz screen, in ns */
#define HZ_HIGH      19e6

struct size {
    int32_t w, h, rw, rh;
    double mac_fgng_db, mac_repeat_db; /* the same pair on the Mac (resultados/prototipo-mac) */
};
static const struct size sizes[] = {
    { 3840, 2160, 2560, 1440, 27.83, 17.54 },
    { 1920, 1080, 1280, 720, 28.36, 17.69 },
};

struct tramo {
    const char *name;
    uint32_t pace; /* refreshes from one real frame to the next */
    int make;
    uint32_t from_fps, to_fps;
};
static const struct tramo tramos[] = {
    { "30 FPS sin generar", 2, 0, 30, 30 },
    { "30 -> 60 con FGNG", 2, 1, 30, 60 },
    { "60 FPS reales (referencia)", 1, 0, 60, 60 },
};
#define TRAMOS (sizeof tramos / sizeof tramos[0])
#define FGNG_TRAMO 1u

struct due { /* a picture to show at a tick */
    int set;
    uint32_t picture, frame;
    uint64_t nombre;
};

static uint64_t starts[TICKS + FIRST_MOMENT + 2u]; /* when each real frame's work began, by its moment */
static struct cuenta_vista views[VIEWS];

/* --- a stretch --- */

/* the real frame of this tick, and with it the generated one that is shown before it */
static void frame_of(struct taller *t, uint32_t index, uint32_t tick, uint32_t delay, struct due list[DUE])
{
    const struct tramo *const s = &tramos[index];
    const uint32_t n = tick / s->pace, moment = tick + FIRST_MOMENT, ring = s->make ? TALLER_REAL : TALLER_FREE;
    const int make = s->make && n > 0;
    const struct encargo work = {
        .now = moment / 60.0, .before = (double)(moment - s->pace) / 60.0, .from_fps = s->from_fps, .to_fps = s->to_fps,
        .real = n % ring, .vectors = s->make, .slot = n % PLAN_SLOTS, .make = make,
        .older = (n + ring - 1u) % ring, .older_slot = (n + PLAN_SLOTS - 1u) % PLAN_SLOTS, .made = TALLER_REAL + n % TALLER_MADE,
    };
    starts[moment] = consola_ns();
    const uint32_t frame = taller_frame(t, &work);
    if (make)
        list[(tick + delay) % DUE] = (struct due){ 1, work.made, frame, cuenta_nombre(index, moment - 1u, 1) };
    list[(tick + delay + (s->make ? 1u : 0u)) % DUE] = (struct due){ 1, work.real, frame, cuenta_nombre(index, moment, 0) };
}

/* a loop's turn is a refresh: this refresh's work goes to the GPU, the picture due is shown from the next one on */
static int stretch(struct taller *t, uint32_t index, uint32_t delay)
{
    struct due list[DUE] = { { 0 } };
    memset(starts, 0, sizeof starts);
    for (uint32_t tick = 0; tick < TICKS + TAIL; tick++) {
        if (tick < TICKS && tick % tramos[index].pace == 0)
            frame_of(t, index, tick, delay, list);
        struct due *const due = &list[tick % DUE];
        if (due->set) {
            gpu_wait(due->frame);
            if (pantalla_flip(due->picture, due->nombre) != 0)
                return -1;
            due->set = 0;
        } else {
            pantalla_hold();
        }
        pantalla_vblank();
    }
    pantalla_settle();
    return 0;
}

/* a still picture with the next stretch's numbers: every other picture is then free */
static int card(struct taller *t, uint32_t index)
{
    const struct encargo work = { .now = FIRST_MOMENT / 60.0, .before = 0.0, .from_fps = tramos[index].from_fps,
                                  .to_fps = tramos[index].to_fps, .real = TALLER_CARD };
    gpu_wait(taller_frame(t, &work));
    if (pantalla_flip(TALLER_CARD, cuenta_nombre(CARD_NAME + index, 1, 0)) != 0)
        return -1;
    pantalla_settle();
    for (int i = 0; i < CARD_TICKS; i++) {
        pantalla_hold();
        pantalla_vblank();
    }
    return 0;
}

/* --- what is told --- */

struct result {
    struct cuenta count;
    double wait_ms;
    int told;
};

static struct result report(uint32_t index, double refresh_ns, double plain_wait_ms)
{
    const struct tramo *const s = &tramos[index];
    const struct cuenta_muestra *samples;
    double gpu[GPU_GROUPS];
    int own = 0;
    struct result r = { .wait_ms = -1.0 };
    const uint32_t seen = pantalla_samples(&samples);
    const uint32_t n = cuenta_tramo(views, VIEWS, samples, seen, index, &own);
    gpu_times(gpu);
    consola_log(" ");
    consola_log("Tramo %u: %s", index + 1u, s->name);
    if (cuenta_hacer(&r.count, views, n, refresh_ns, s->make ? 1u : s->pace) != 0) {
        consola_log("  La pantalla no informa de las imagenes mostradas (%u cambios): sin medida", n);
        return r;
    }
    const struct cuenta *const c = &r.count;
    r.told = 1;
    r.wait_ms = cuenta_espera(views, n, starts, sizeof starts / sizeof starts[0]);
    consola_log("  FPS reales (dibujados por la escena):   %6.2f", c->reales);
    consola_log("  FPS interpolados (generados por FGNG):  %6.2f", c->generados);
    consola_log("  FPS mostrados en pantalla:              %6.2f", c->mostrados);
    consola_log("  Entre imagenes: media %.2f ms, desviacion %.2f ms, peor %.2f ms (%s)", c->media_ms, c->desvio_ms, c->peor_ms,
                own ? "hora de la pantalla" : "hora en que se vio, +-1 ms");
    consola_log("  Mantenidas 1, 2, 3, 4, 5, 6 o mas refrescos: %u, %u, %u, %u, %u, %u. Tarde: %u. Fuera de orden: %u", c->holds[0],
                c->holds[1], c->holds[2], c->holds[3], c->holds[4], c->holds[5], c->tarde, c->desorden);
    consola_log("  Desde que empieza un fotograma real hasta que se ve: %.1f ms", r.wait_ms);
    if (s->make && plain_wait_ms > 0.0)
        consola_log("  Latencia que anade generar, frente a 30 FPS sin generar: %+.1f ms", r.wait_ms - plain_wait_ms);
    consola_log("  GPU por fotograma real: escena %.2f ms, copia de vectores %.2f ms, FGNG %.2f ms", gpu[GPU_SCENE], gpu[GPU_SNAP], gpu[GPU_MAKE]);
    return r;
}

static void verdict(const struct result *r)
{
    const struct cuenta *const c = &r->count;
    const int even = r->told && c->desorden == 0 && c->tarde <= LATE_SHARE * c->cambios;
    consola_log(" ");
    consola_log("Resultado de la prueba 30 -> 60: %s", !r->told ? "SIN MEDIDA" : even ? "REGULAR" : "IRREGULAR");
    consola_log("Es la escena del prototipo. No demuestra que FGNG funcione dentro de GTA VI.");
    if (r->told)
        consola_note("Prototipo FGNG terminado\nReales %.1f + interpolados %.1f = mostrados %.1f FPS", c->reales, c->generados, c->mostrados);
    else
        consola_note("Prototipo FGNG terminado, sin medida: la pantalla no dice que imagenes ha mostrado");
}

/* --- setting up --- */

/* the largest picture this console has memory and time for. 0 with its size and the delay, in refreshes, or -1 */
static int workshop(struct taller *t, uint32_t *delay)
{
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        const struct size *const s = &sizes[i];
        consola_log("Probando %d x %d desde %d x %d", s->w, s->h, s->rw, s->rh);
        if (taller_open(t, s->w, s->h, s->rw, s->rh) != 0)
            continue;
        const struct prueba p = taller_check(t);
        consola_log("  Fotograma generado frente al real: %.2f dB (en el Mac %.2f)", p.fgng_db, s->mac_fgng_db);
        consola_log("  Repetir el anterior frente al real: %.2f dB (en el Mac %.2f)", p.repeat_db, s->mac_repeat_db);
        consola_log("  Escena + FGNG: %.2f ms por fotograma", p.frame_ms);
        if (p.fgng_db < p.repeat_db + BETTER_DB) {
            consola_note("Prototipo FGNG: la GPU no genera bien el fotograma (%.1f dB). No se muestra nada.", p.fgng_db);
            taller_close(t);
            return -1;
        }
        *delay = p.frame_ms > FITS * REFRESH_MS;
        if (p.frame_ms <= FITS_TWO * REFRESH_MS)
            return 0;
        consola_log("  Demasiado lento para 60 Hz a este tamano");
        taller_close(t);
    }
    consola_note("Prototipo FGNG: sin memoria o sin tiempo de GPU suficiente. Mira %s/log.txt", consola_folder());
    return -1;
}

static int screen(const struct taller *t)
{
    void *pictures[TALLER_COUNT];
    for (uint32_t i = 0; i < TALLER_COUNT; i++)
        pictures[i] = taller_picture(t, i);
    if (pantalla_open(pictures, TALLER_COUNT, (uint32_t)t->sizes.w, (uint32_t)t->sizes.h) != 0) {
        consola_note("Prototipo FGNG: sin acceso a la pantalla.%s", CONSOLA_APP ? "" : " Hay que abrirlo desde websrv, no enviarlo a elfldr.");
        return -1;
    }
    if (pantalla_watch() != 0) {
        consola_note("Prototipo FGNG: no se puede medir la pantalla. Mira %s/log.txt", consola_folder());
        return -1;
    }
    return 0;
}

/* with a picture on the screen. A refresh with one sent for it, which is how the stretches run, must be one of 60 Hz */
static int sixty(double *refresh_ns)
{
    const double idle_ns = pantalla_refresh_ns(0);
    *refresh_ns = pantalla_refresh_ns(1);
    consola_log("Pantalla: %.2f Hz con una imagen en cada refresco, %.2f Hz sin enviar nada", 1e9 / *refresh_ns, 1e9 / idle_ns);
    if (*refresh_ns >= HZ_LOW && *refresh_ns <= HZ_HIGH)
        return 1;
    consola_note("Prototipo FGNG: la pantalla no va a 60 Hz (%.1f). Con el VRR desactivado puede ir bien.", 1e9 / *refresh_ns);
    return 0;
}

/* 0, 1 when the screen does not go at 60 Hz (told), or -1 when it takes no more pictures */
static int show(struct taller *t, uint32_t delay)
{
    double refresh_ns = 0.0;
    struct result results[TRAMOS];
    double refused[GPU_GROUPS];
    for (uint32_t i = 0; i < TRAMOS; i++) {
        if (card(t, i) != 0)
            return -1;
        if (i == 0) {
            consola.hide_splash();
            if (!sixty(&refresh_ns))
                return 1;
        }
        pantalla_watch_clear();
        gpu_times(refused); /* the card's time is not the stretch's */
        if (stretch(t, i, delay) != 0)
            return -1;
        results[i] = report(i, refresh_ns, i > 0 ? results[0].wait_ms : -1.0);
    }
    verdict(&results[FGNG_TRAMO]);
    return 0;
}

static int prototype(void)
{
    static struct taller t;
    char title[16] = "";
    uint32_t delay = 0;
    consola_log_open();
    consola_log("Prototipo FGNG 30 -> 60, %s", PROTOTIPO_VERSION);
    consola_log("Escena propia. No abre, lee ni modifica GTA VI, ViceTuner, partidas ni licencias.");
    const int game = consola_game_open(title);
    if (game != 0) {
        consola_note(game > 0 ? "Prototipo FGNG: cierra antes el juego (%s). No se ha hecho nada."
                              : "Prototipo FGNG: no se puede comprobar si hay un juego abierto%s. No se ha hecho nada.", title);
        return 1;
    }
    if (consola_libraries() != 0) {
        consola_note("Prototipo FGNG: faltan funciones del sistema. Mira %s/log.txt", consola_folder());
        return 1;
    }
    if (workshop(&t, &delay) != 0)
        return 1;
    consola_log("Los fotogramas se muestran %u refresco(s) despues de empezarlos", delay + 1u);
    const int shown = screen(&t) != 0 ? 1 : show(&t, delay);
    if (shown < 0)
        consola_note("Prototipo FGNG: la pantalla ha dejado de aceptar imagenes. Mira %s/log.txt", consola_folder());
    gpu_drain();
    pantalla_watch_end();
    if (!CONSOLA_APP) /* an application's last picture stays until the user closes it */
        pantalla_close();
    consola_log("Fin");
    return shown != 0; /* the memory goes back with the process, after the display has let go of it */
}

int main(void)
{
    const int result = prototype();
    consola_stay();
    return result;
}
