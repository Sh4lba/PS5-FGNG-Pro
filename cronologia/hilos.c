/* hilos.c - los bloques de los hilos del juego. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * El bloque de un hilo empieza con su propia direccion (lo que da %fs:0); detras van la de su tabla y la de su ficha. Los
 * juegos los reparten en su memoria directa: la primera medicion (29-dic) solo miro la corriente y no encontro ninguno.
 * Muchas otras cosas empiezan con su propia direccion (las listas vacias, por ejemplo), asi que cada una se comprueba: el
 * primer numero de la ficha es el del hilo, y el sistema dice cuales tiene el juego. Si no, vale que la ficha senale al
 * bloque. No se exige que el hilo tenga contexto en ese momento: puede tenerlo solo mientras dibuja.
 */
#include "busca.h"

#include <inttypes.h>
#include <string.h>

#define TROZO          0x10000u /* pequeno: aunque leer sea lento, la marca se mira varias veces por fotograma */
#define SOLAPE         0x40u
#define PAUSA_TROZO_US 100u
#define ESPERA_PARTE_US 4000u
#define BUSCA_MAX_US   180000000ull
#define MAPA_NUEVO_US  2000000u
#define FICHA_BYTES    0x800u
#define COMPROBAR_MAX  30000u

struct busqueda {
    struct cro_hilo_sistema sistema[CRO_HILOS_MAX];
    int del_sistema;
    uint32_t comprobados;
    uint64_t leidos, sin_leer;
};

static const struct cro_hilo_sistema *numero_de(const struct busqueda *b, uint64_t v)
{
    for (int i = 0; i < b->del_sistema; i++)
        if (b->sistema[i].numero == (uint32_t)v && v)
            return &b->sistema[i];
    return 0;
}

static int senala_al_bloque(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t ficha, uint64_t bloque)
{
    uint64_t f[FICHA_BYTES / 8];
    size_t n = sizeof f;
    while (n > 0x100 && !cro_permitido(m, ficha, n))
        n /= 2;
    if (cro_lee(s, m, ficha, f, n) != 0)
        return 0;
    for (size_t i = 0; i < n / 8; i++)
        if (f[i] == bloque)
            return 1;
    return 0;
}

static void comprueba(const struct cro_sistema *s, const struct cro_mapa *m, struct busqueda *b, struct cro_hilos *h, uint64_t bloque,
                      uint64_t tabla, uint64_t ficha)
{
    uint64_t numero = 0;
    if (tabla == bloque || ficha == bloque || (tabla & 7) || (ficha & 7) || !cro_permitido(m, tabla, 16) ||
        !cro_permitido(m, ficha, 0x100) || b->comprobados >= COMPROBAR_MAX)
        return;
    b->comprobados++;
    if (cro_lee(s, m, ficha, &numero, 8) != 0)
        return;
    const struct cro_hilo_sistema *del = numero_de(b, (uint32_t)numero);
    if (!del && !senala_al_bloque(s, m, ficha, bloque))
        return;
    for (uint32_t i = 0; i < h->n; i++)
        if (h->h[i].bloque == bloque)
            return;
    if (h->n == CRO_HILOS_MAX) {
        h->sobran++;
        return;
    }
    struct cro_hilo *n = &h->h[h->n++];
    *n = (struct cro_hilo){ bloque, del ? del->numero : 0, "" };
    if (del)
        memcpy(n->nombre, del->nombre, sizeof n->nombre), h->numerados++;
}

static void mira_trozo(const struct cro_sistema *s, const struct cro_mapa *m, struct busqueda *b, struct cro_hilos *h, uint64_t en, size_t n)
{
    static uint64_t t[TROZO / 8];
    if (cro_lee(s, m, en, t, n) != 0) {
        b->sin_leer += n;
        return;
    }
    b->leidos += n;
    for (size_t i = LEC_CONTEXTO / 8; i + 2 < n / 8; i++)
        if (t[i] == en + i * 8)
            comprueba(s, m, b, h, t[i], t[i + 1], t[i + 2]);
}

static const struct cro_zona *zona_desde(const struct cro_mapa *m, uint64_t en, int directa)
{
    for (int z = 0; z < m->zonas; z++) {
        const struct cro_zona *q = &m->zona[z];
        if (q->hasta > en && q->escribe && (directa ? q->directa : q->propia) && cro_permitido(m, q->desde, 8))
            return q;
    }
    return 0;
}

static int todos(const struct busqueda *b, const struct cro_hilos *h)
{
    return b->del_sistema > 0 && h->numerados >= (uint32_t)b->del_sistema;
}

/* una clase de memoria entera, por orden, hasta tener todos los hilos. El mapa se renueva a menudo: el juego pone y quita
 * memoria mientras tanto. -1 = el juego va mas lento */
static int recorre(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, struct cro_guardia *g,
                   struct busqueda *b, struct cro_hilos *h, int directa)
{
    const uint64_t empieza = s->ahora_us(s->ctx);
    uint64_t en = 0, mapa_en = empieza;
    const struct cro_zona *q;
    while (!todos(b, h) && (q = zona_desde(m, en, directa)) && s->abierto(s->ctx)) {
        if (en < q->desde)
            en = q->desde;
        const uint64_t t = s->ahora_us(s->ctx), queda = q->hasta - en;
        if (t - empieza > BUSCA_MAX_US) {
            cro_di(s, "  se acaba el tiempo de buscar en %#" PRIx64, en);
            break;
        }
        const size_t n = queda < TROZO ? (size_t)queda : TROZO;
        mira_trozo(s, m, b, h, en, n);
        uint64_t espera = (s->ahora_us(s->ctx) - t) * (g->lentas ? 4 : 1);
        if (cro_vigila(s, m, marca, g) != 0)
            return -1;
        for (espera = espera > PAUSA_TROZO_US ? espera : PAUSA_TROZO_US; espera;) { /* sin dejar de mirar la marca */
            const uint32_t us = espera < ESPERA_PARTE_US ? (uint32_t)espera : ESPERA_PARTE_US;
            s->esperar_us(s->ctx, us);
            espera -= us;
            if (espera && cro_vigila(s, m, marca, g) != 0)
                return -1;
        }
        en += n == queda ? n : n - SOLAPE; /* un bloque a caballo entre dos trozos sale entero en el segundo */
        if (t - mapa_en > MAPA_NUEVO_US) {
            mapa_en = t;
            if (cro_actualiza_mapa(s, m) != 0)
                return 0;
        }
    }
    return 0;
}

int cro_busca_hilos(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, struct cro_hilos *h)
{
    static struct busqueda b;
    struct cro_guardia g = { 0 };
    memset(&b, 0, sizeof b);
    memset(h, 0, sizeof *h);
    b.del_sistema = s->hilos(s->ctx, b.sistema, CRO_HILOS_MAX);
    cro_di(s, "hilos del juego segun el sistema: %d", b.del_sistema);
    for (int directa = 0; directa < 2; directa++) {
        const uint64_t t = s->ahora_us(s->ctx);
        if (recorre(s, m, marca, &g, &b, h, directa) != 0)
            return -1;
        cro_di(s, "busqueda, memoria %s: en total %" PRIu64 " MiB leidos y %" PRIu64 " sin poder leer, %.1f s; %u bloques de hilo, %u con numero",
               directa ? "directa" : "corriente", b.leidos >> 20, b.sin_leer >> 20, (double)(s->ahora_us(s->ctx) - t) / 1e6, h->n, h->numerados);
    }
    if (h->sobran || b.comprobados >= COMPROBAR_MAX)
        cro_di(s, "  sin sitio: %u bloques; comprobados %u", h->sobran, b.comprobados);
    return 0;
}
