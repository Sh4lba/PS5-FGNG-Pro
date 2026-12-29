/* bucle.c - ver bucle.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "bucle.h"

#include <emmintrin.h>
#include <string.h>
#include <unistd.h>

#include "../ps5/pantalla.h"

#define TOPE_NS       33400000ull  /* no mas de 30 reales por segundo, como el juego */
#define ATASCO_NS     300000000ull /* tanto sin que la pantalla suelte una imagen: algo va mal */
#define RESPUESTA_NS  2000000000ull
#define DESPIERTO_NS  700000ull    /* con menos que esto por delante no se duerme (core/pace.c) */
#define ANTES_NS      500000ull
#define SIESTA_US     2000u
#define TROZO_MS      4.0          /* la carga va en trozos: ninguno ocupa la GPU mucho rato seguido */
#define CARGA_MAX_MS  60.0
#define VUELTAS_MAX   65536.0      /* el tope de carga/carga.comp */
#define SUAVE         0.125
#define ULTIMAS       8u
#define PRIMER_US     1000000u     /* el tiempo de la escena en el primer fotograma: los nombres empiezan lejos del cero */
#define US            1e-6
#define HUD_FPS       28u

_Static_assert(MEDIDA_GRUPOS == GPU_GROUPS, "medida.h y gpu.h cuentan los mismos grupos");

struct cambio { int hay; uint32_t imagen; uint64_t nombre, cuando; };

struct bucle { /* lo que esta a medias */
    struct cambio falta;                                  /* el real que espera su hora */
    struct { uint32_t imagen; uint64_t nombre; } ultimas[ULTIMAS]; /* lo pedido a la pantalla */
    uint32_t pedidas;
    struct bucle_datos *datos;
};

/* --- la pantalla --- */

static int ensena(struct bucle *b, uint32_t imagen, uint64_t nombre)
{
    if (pantalla_lanza(imagen, nombre) != 0)
        return -1;
    b->ultimas[b->pedidas % ULTIMAS].imagen = imagen, b->ultimas[b->pedidas % ULTIMAS].nombre = nombre;
    b->pedidas++;
    return 0;
}

static int ensena_lo_que_falta(struct bucle *b, uint64_t ahora)
{
    const double tarde = (double)(ahora - b->falta.cuando) / 1e6;
    if (tarde > b->datos->tarde_ms)
        b->datos->tarde_ms = tarde;
    b->falta.hay = 0;
    return ensena(b, b->falta.imagen, b->falta.nombre);
}

/* se ve, o la pantalla aun tiene que ensenarla */
static int ocupada(const struct bucle *b, uint32_t imagen)
{
    const uint64_t vista = pantalla_a_la_vista();
    for (uint32_t i = b->pedidas; i > 0 && b->pedidas - i < ULTIMAS; i--) {
        if (b->ultimas[(i - 1u) % ULTIMAS].imagen == imagen)
            return 1;
        if (b->ultimas[(i - 1u) % ULTIMAS].nombre == vista)
            return 0;
    }
    return 0;
}

/* --- esperar, sin que se pase la hora de lo que falta por ensenar --- */

static void descansa(uint64_t falta_ns, int mira_gpu)
{
    if (mira_gpu || falta_ns <= DESPIERTO_NS) {
        for (int i = 0; i < 32; i++)
            _mm_pause();
        return;
    }
    const uint64_t us = (falta_ns - ANTES_NS) / 1000u;
    usleep(us > SIESTA_US ? SIESTA_US : (useconds_t)us);
}

/* hasta `hasta`, o hasta que la GPU acabe `fotograma` (0 = no se mira). 0, o -1 si la pantalla rechaza una imagen */
static int espera(struct bucle *b, uint64_t hasta, uint32_t fotograma)
{
    for (;;) {
        if (fotograma && gpu_done(fotograma))
            return 0;
        const uint64_t ahora = consola_ns();
        if (b->falta.hay && ahora >= b->falta.cuando) {
            if (ensena_lo_que_falta(b, ahora) != 0)
                return -1;
            continue;
        }
        if (ahora >= hasta) {
            if (fotograma)
                consola_gpu_lost("fotograma sin terminar en 2 s");
            return 0;
        }
        descansa((b->falta.hay && b->falta.cuando < hasta ? b->falta.cuando : hasta) - ahora, fotograma != 0);
    }
}

static enum bucle_fin espera_imagen(struct bucle *b, uint32_t imagen)
{
    const uint64_t limite = consola_ns() + ATASCO_NS;
    if (!ocupada(b, imagen))
        return BUCLE_BIEN;
    b->datos->esperas++;
    while (ocupada(b, imagen)) {
        if (consola_ns() > limite)
            return BUCLE_ATASCO;
        if (espera(b, consola_ns() + ANTES_NS / 5u, 0) != 0)
            return BUCLE_RECHAZA;
    }
    return BUCLE_BIEN;
}

/* --- la GPU --- */

static void pon_carga(struct encargo *e, const struct reloj_gpu *g, double juego_ms)
{
    const double ms = fmin(juego_ms - g->escena_ms, CARGA_MAX_MS);
    if (ms <= 0.0)
        return;
    e->load_parts = (uint32_t)ceil(ms / TROZO_MS);
    e->load_turns = (uint32_t)fmin(ms / e->load_parts * g->vueltas_por_ms, VUELTAS_MAX);
}

/* los tiempos de un fotograma acabado, y lo que ensenan de la escena y de la carga */
static void apunta(struct medida_fotograma *f, struct reloj_gpu *g, uint32_t fotograma, const struct encargo *e)
{
    const struct gpu_ticks t = gpu_ticks(fotograma);
    uint64_t antes = t.start;
    for (int i = 0; i < GPU_GROUPS; i++) {
        f->gpu_ms[i] = t.end[i] > antes ? (float)((double)(t.end[i] - antes) / g->tics_por_ms) : 0.0f;
        antes = t.end[i] > antes ? t.end[i] : antes;
    }
    if (f->gpu_ms[GPU_SCENE] > 0.0f)
        g->escena_ms += SUAVE * (f->gpu_ms[GPU_SCENE] - g->escena_ms);
    if (e->load_parts && f->gpu_ms[GPU_LOAD] > 0.0f)
        g->vueltas_por_ms += SUAVE * (e->load_parts * e->load_turns / (double)f->gpu_ms[GPU_LOAD] - g->vueltas_por_ms);
}

int bucle_calibra(struct taller *t, struct reloj_gpu *g)
{
    enum { VECES = 16, POCAS = 1500, MUCHAS = 6000 };
    struct encargo e = { .now = 1.0, .before = 0.9, .real = 0, .load_parts = 1 };
    double tics[2] = { 0.0, 0.0 }, escena = 0.0;
    uint64_t primer_ns = 0, primer_tic = 0, ns = 0, tic = 0;
    for (int i = 0; i < 2 * VECES; i++) {
        e.load_turns = i % 2 ? MUCHAS : POCAS;
        const uint32_t n = taller_frame(t, &e);
        gpu_wait(n);
        ns = consola_ns();
        const struct gpu_ticks k = gpu_ticks(n);
        if (!k.start || k.end[GPU_LOAD] <= k.end[GPU_SCENE] || k.end[GPU_SCENE] <= k.start)
            return -1;
        tic = k.end[GPU_LOAD];
        if (!primer_ns)
            primer_ns = ns, primer_tic = tic;
        if (i < VECES) /* la primera mitad es para que la GPU se ponga en marcha */
            continue;
        tics[i % 2] += (double)(k.end[GPU_LOAD] - k.end[GPU_SCENE]) / (VECES / 2);
        escena += (double)(k.end[GPU_SCENE] - k.start) / VECES;
    }
    if (ns <= primer_ns || tics[1] <= tics[0])
        return -1;
    g->tics_por_ms = (double)(tic - primer_tic) / ((double)(ns - primer_ns) / 1e6);
    g->vueltas_por_ms = (MUCHAS - POCAS) / (tics[1] - tics[0]) * g->tics_por_ms;
    g->escena_ms = escena / g->tics_por_ms;
    return 0;
}

/* --- un tramo --- */

/* el fotograma n, pedido en `ahora`: el generado va entre el anterior y el */
static struct encargo encarga(const struct tramo *s, const struct reloj_gpu *g, uint32_t n)
{
    struct encargo e = {
        .real = n % TALLER_REAL, .vectors = s->genera, .slot = n % PLAN_SLOTS, .make = s->genera && n > 0,
        .older = (n + TALLER_REAL - 1u) % TALLER_REAL, .older_slot = (n + PLAN_SLOTS - 1u) % PLAN_SLOTS,
        .made = TALLER_REAL + n % TALLER_MADE, .cheap = s->barata,
    };
    pon_carga(&e, g, (double)s->juego_ms[n] + s->de_mas_ms);
    return e;
}

/* la GPU ha acabado el fotograma: el generado se ensena ya, el real ahora o a su hora */
static int reparte(struct bucle *b, struct ritmo *r, const struct encargo *e, uint32_t tramo, uint64_t fin, uint32_t antes, uint32_t momento)
{
    if (b->falta.hay) { /* el real de antes no llego a verse: ya no se ensena uno viejo detras de uno nuevo (core/pace.c) */
        b->falta.hay = 0;
        b->datos->tirados++;
    }
    const uint64_t hueco = ritmo_hueco(r, fin), nombre = cuenta_nombre(tramo, momento, 0);
    if (!e->make)
        return ensena(b, e->real, nombre);
    if (ensena(b, e->made, cuenta_nombre(tramo, antes + (momento - antes) / 2u, 1)) != 0)
        return -1;
    if (hueco == 0)
        return ensena(b, e->real, nombre);
    b->falta = (struct cambio){ 1, e->real, nombre, fin + hueco };
    return 0;
}

enum bucle_fin bucle_tramo(struct taller *t, struct reloj_gpu *g, const struct tramo *s, uint32_t n, uint64_t refresco_ns, struct bucle_datos *d)
{
    const struct plan_sizes *const z = &t->sizes;
    const int32_t tam[5] = { z->w, z->h, z->rw, z->rh, (int32_t)t->links.motion.pitch };
    struct bucle b = { .datos = d };
    struct ritmo r = { .umbral = s->umbral, .refresco = refresco_ns };
    uint32_t antes = PRIMER_US - (uint32_t)(TOPE_NS / 1000u);
    uint64_t primero = 0, anterior = 0;
    memset(d, 0, sizeof *d);
    for (uint32_t i = 0; i < CARGAS_N; i++) {
        struct encargo e = encarga(s, g, i);
        enum bucle_fin fin = espera_imagen(&b, e.real);
        if (fin == BUCLE_BIEN && e.make)
            fin = espera_imagen(&b, e.made);
        if (fin != BUCLE_BIEN)
            return fin;
        if (i > 0 && espera(&b, anterior + TOPE_NS, 0) != 0)
            return BUCLE_RECHAZA;
        struct medida_fotograma *const f = &d->fotograma[i];
        f->empieza = anterior = consola_ns();
        if (i == 0)
            primero = f->empieza;
        f->momento = PRIMER_US + (uint32_t)((f->empieza - primero) / 1000u);
        const struct escena_bloque escena = movimiento_en(s->mueve, (f->momento - (double)PRIMER_US) * US, ((double)antes - PRIMER_US) * US, tam,
                                                          HUD_FPS, s->genera ? 2u * HUD_FPS : HUD_FPS);
        e.scene = &escena;
        const uint32_t pedido = taller_frame(t, &e);
        if (espera(&b, f->empieza + RESPUESTA_NS, pedido) != 0)
            return BUCLE_RECHAZA;
        f->acaba = consola_ns();
        d->hechos = i + 1u;
        if (reparte(&b, &r, &e, n, f->acaba, antes, f->momento) != 0)
            return BUCLE_RECHAZA;
        apunta(f, g, pedido, &e);
        antes = f->momento;
    }
    if (b.falta.hay && espera(&b, b.falta.cuando + 1u, 0) != 0)
        return BUCLE_RECHAZA;
    pantalla_settle();
    return BUCLE_BIEN;
}
