/* elige.c - de todos los hilos, los que dibujan cuando cambia el fotograma. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mirar todos a la vez costaria demasiado (cada lectura, unos 0,12 ms), asi que en cada fotograma se prueban unos pocos:
 * justo despues de la marca, que es cuando trabaja el escalador, y otra vez mas tarde en el mismo fotograma. En unas
 * vueltas, con el orden barajado, cada hilo tiene su parte de las veces.
 */
#include "busca.h"

#include <stdlib.h>
#include <string.h>

#define GRUPO        3u
#define VUELTAS      12u
#define VUELTAS_FINAS 40u /* despues, solo con los que dibujan */
#define FINOS_MAX    30u
#define VUELTAS_MIN  4u
#define SONDEO_US    700u
#define TARDE_MIN_US 4000u
#define TARDE_MAX_US 32000u
#define ELIGE_US     75000000ull
#define DESPACIO     10u /* la primera linea de cada hilo; los demas solo se cuentan */

struct cuenta {
    struct cro_hilo hilo;
    uint32_t veces, marca, tarde, aviso; /* con la lista escrita: al cambiar, mas tarde; y al cambiar, con el aviso */
    uint32_t contextos;                  /* cambios de contexto vistos */
    uint64_t contexto;
};

static uint32_t siguiente(uint32_t *azar)
{
    *azar = *azar * 1664525u + 1013904223u;
    return *azar >> 8;
}

static void baraja(uint32_t *orden, uint32_t n, uint32_t *azar)
{
    for (uint32_t i = n; i > 1; i--) {
        const uint32_t k = siguiente(azar) % i, t = orden[i - 1];
        orden[i - 1] = orden[k], orden[k] = t;
    }
}

static void prueba(const struct cro_sistema *s, const struct cro_mapa *m, struct cuenta *c, int al_cambiar)
{
    const struct cro_vista v = cro_mira(s, m, c->hilo.bloque);
    const int escrita = v.estado == CRO_BIEN && v.bytes;
    if (v.contexto && v.contexto != c->contexto)
        c->contexto = v.contexto, c->contextos++;
    c->tarde += escrita && !al_cambiar;
    if (!al_cambiar)
        return;
    c->veces++;
    c->marca += escrita;
    c->aviso += escrita && v.aviso;
}

/* espera a que cambie la marca, y a verlo nada mas ocurrir: un cambio de antes de llamar no cuenta. 1 = ha cambiado; 0 = el juego se ha cerrado o se acaba el tiempo; -1 = va mas lento */
static int espera_marca(const struct cro_sistema *s, const struct cro_mapa *m, const struct cro_marca *marca, struct cro_guardia *g,
                        uint64_t hasta)
{
    uint32_t valor = 0;
    for (int primera = 1;; primera = 0) {
        if (s->ahora_us(s->ctx) >= hasta || !s->abierto(s->ctx))
            return 0;
        if (cro_vigila(s, m, marca, g) != 0)
            return -1;
        if (!primera && g->valor != valor)
            return 1;
        valor = g->valor;
        s->esperar_us(s->ctx, SONDEO_US);
    }
}

static uint64_t puntos(const struct cuenta *c)
{
    return c->veces ? ((uint64_t)c->aviso * 1000000u + c->marca * 1000u + c->tarde) * 100u / c->veces : 0;
}

static int mejor(const void *a, const void *b)
{
    const uint64_t x = puntos(a), y = puntos(b);
    return x != y ? (x < y ? 1 : -1) : 0;
}

static int vueltas(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, struct cro_guardia *g, struct cuenta *c,
                   uint32_t n, uint32_t cuantas)
{
    static uint32_t orden[CRO_HILOS_MAX];
    const uint64_t hasta = s->ahora_us(s->ctx) + ELIGE_US;
    uint32_t azar = 1;
    for (uint32_t i = 0; i < n; i++)
        orden[i] = i;
    for (uint32_t v = 0; v < cuantas; v++) {
        baraja(orden, n, &azar);
        for (uint32_t i = 0; i < n; i += GRUPO) {
            int e = espera_marca(s, m, marca, g, hasta);
            if (e > 0 && siguiente(&azar) % 2) /* si no, un hilo que dibuja uno de cada dos podria caer siempre en el otro */
                e = espera_marca(s, m, marca, g, hasta);
            if (e <= 0)
                return e;
            for (uint32_t k = i; k < i + GRUPO && k < n; k++)
                prueba(s, m, &c[orden[k]], 1);
            s->esperar_us(s->ctx, TARDE_MIN_US + siguiente(&azar) % (TARDE_MAX_US - TARDE_MIN_US));
            for (uint32_t k = i; k < i + GRUPO && k < n; k++)
                prueba(s, m, &c[orden[k]], 0);
        }
        if (cro_actualiza_mapa(s, m) != 0)
            return 0;
    }
    return 0;
}

int cro_elige(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, struct cro_hilos *h,
              uint64_t bloque[CRO_CONTEXTOS], double *al_cambiar)
{
    static struct cuenta c[CRO_HILOS_MAX];
    memset(c, 0, sizeof c);
    for (uint32_t i = 0; i < h->n; i++)
        c[i].hilo = h->h[i];
    struct cro_guardia g = { 0 };
    if (vueltas(s, m, marca, &g, c, h->n, VUELTAS) != 0)
        return -1;
    qsort(c, h->n, sizeof c[0], mejor);
    uint32_t dibujan = 0, finos = 0, menos = h->n ? c[0].veces : 0;
    while (finos < h->n && finos < FINOS_MAX && puntos(&c[finos]))
        finos++;
    if (vueltas(s, m, marca, &g, c, finos, VUELTAS_FINAS) != 0)
        return -1;
    qsort(c, finos, sizeof c[0], mejor);
    int n = 0;
    *al_cambiar = 0;
    for (uint32_t i = 0; i < h->n; i++) {
        menos = c[i].veces < menos ? c[i].veces : menos;
        if (!puntos(&c[i]))
            continue;
        *al_cambiar += c[i].veces ? (double)c[i].aviso / c[i].veces : 0.0;
        if (n < (int)CRO_CONTEXTOS)
            bloque[n++] = c[i].hilo.bloque;
        if (dibujan++ < DESPACIO)
            cro_di(s, "  hilo %u \"%.19s\": lista escrita al cambiar de fotograma %u de %u veces, con el aviso %u; mas tarde %u; contextos %u",
                   dibujan, c[i].hilo.nombre, c[i].marca, c[i].veces, c[i].aviso, c[i].tarde, c[i].contextos);
    }
    cro_di(s, "hilos probados: %u, al menos %u veces cada uno; dibujan %u; con lista y aviso al cambiar, %.2f de media", h->n, menos,
           dibujan, *al_cambiar);
    if (menos < VUELTAS_MIN)
        cro_di(s, "  pocas veces: puede faltar algun hilo");
    return n;
}
