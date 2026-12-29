/* busca.c - ver busca.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Los hilos se encuentran leyendo la memoria corriente del juego: el bloque de cada hilo empieza con su propia direccion
 * (lo que da %fs:0), y LEC_CONTEXTO bytes antes guarda la de su contexto (core/applystub.c). Muchas otras cosas empiezan
 * con su propia direccion, asi que solo cuenta un contexto cuya lista se ha visto abierta varias veces, con su funcion
 * dentro del codigo del juego.
 */
#include "busca.h"
#include "../sonda/posiciones.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TROZO          0x40000u
#define PAUSA_TROZO_US 300u
#define CANDIDATOS     4096u
#define PASADAS        240u
#define PASADA_MIN_US  30000u /* la espera entre pasadas va de aqui al triple, sin orden: con una fija se podria mirar */
#define PASADA_MAS_US  60000u /* siempre en el mismo punto del fotograma y no ver nunca la lista */
#define PASADAS_US     40000000ull
#define VECES_MIN      3u
#define AJENO_MAX      3u
#define LISTA_MAX      (64ull << 20)
#define PUNTERO_MIN    0x10000ull
#define PUNTERO_MAX    0x800000000000ull

#define PSSR_BYTES     0x240u
#define PALABRAS       (PSSR_BYTES / 4)
#define MARCA_MIRADAS  2500u
#define MARCA_CADA_US  2000u
#define MARCA_POR_S_MIN 15.0 /* un juego a 20 FPS o menos no sirve para 30 -> 60 */
#define MARCA_POR_S_MAX 70.0
#define MARCA_SEPARADA_US 8000u

const char *const cro_nombre_estado[CRO_ESTADOS] = { "abierta", "cerrada", "en desorden", "funcion ajena", "sin leer" };

void cro_di(const struct cro_sistema *s, const char *f, ...)
{
    char t[256];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    s->linea(s->ctx, t);
}

int cro_actualiza_mapa(const struct cro_sistema *s, struct cro_mapa *m)
{
    m->zonas = s->mapa(s->ctx, m->zona, CRO_ZONAS_MAX);
    return m->zonas > 0 ? 0 : -1;
}

int cro_permitido(const struct cro_mapa *m, uint64_t en, size_t n)
{
    int lo = 0, hi = m->zonas;
    while (lo < hi) { /* la primera zona que acaba despues de `en` */
        const int k = (lo + hi) / 2;
        if (m->zona[k].hasta <= en)
            lo = k + 1;
        else
            hi = k;
    }
    if (!n || en + n < en)
        return 0;
    for (uint64_t p = en; p < en + n; p = m->zona[lo++].hasta)
        if (lo >= m->zonas || p < m->zona[lo].desde || !m->zona[lo].lee || m->zona[lo].ejecuta)
            return 0;
    return 1;
}

int cro_lee(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t en, void *a, size_t n)
{
    return cro_permitido(m, en, n) ? s->leer(s->ctx, en, a, n) : -1;
}

/* las mismas comprobaciones que hizo la sonda: los dos escaladores tienen la tabla de la 01.003.000, y se usa PSSR */
int cro_version(const struct cro_sistema *s, const struct cro_mapa *m)
{
    uint64_t pssr = 0, taa2u = 0, activo = 0;
    return cro_lee(s, m, s->base + PSSR_OBJETO, &pssr, 8) == 0 && pssr == s->base + PSSR_TABLA &&
           cro_lee(s, m, s->base + TAA2U_OBJETO, &taa2u, 8) == 0 && taa2u == s->base + TAA2U_TABLA &&
           cro_lee(s, m, s->base + ESCALADOR_ACTIVO, &activo, 8) == 0 && activo == s->base + PSSR_OBJETO;
}

/* la condicion de FGNG (core/motion.c, after_apply), y ademas que su funcion sea del juego */
enum cro_estado cro_mira_lista(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t contexto, struct lec_lista *l)
{
    memset(l, 0, sizeof *l);
    if (cro_lee(s, m, contexto + LEC_LISTA_EN, l, sizeof *l) != 0)
        return CRO_SIN_LEER;
    if (!l->fondo)
        return CRO_CERRADA;
    if (l->fondo > l->sube || l->sube > l->baja || l->baja - l->fondo > LISTA_MAX)
        return CRO_DESORDEN;
    return l->crece >= s->base && l->crece < s->base + FIN_CODIGO ? CRO_BIEN : CRO_FUNCION;
}

struct candidato {
    uint64_t contexto;
    uint32_t veces, ajeno; /* con la lista abierta; con algo que no puede ser una lista */
};
struct busqueda {
    struct candidato c[CANDIDATOS];
    uint32_t n, sobran;
    uint64_t leidos;
};

static void apunta(struct busqueda *b, const struct cro_mapa *m, uint64_t contexto)
{
    if (contexto < PUNTERO_MIN || contexto >= PUNTERO_MAX || (contexto & 7) ||
        !cro_permitido(m, contexto + LEC_LISTA_EN, sizeof(struct lec_lista)))
        return;
    for (uint32_t i = 0; i < b->n; i++)
        if (b->c[i].contexto == contexto)
            return;
    if (b->n == CANDIDATOS)
        b->sobran++;
    else
        b->c[b->n++] = (struct candidato){ contexto, 0, 0 };
}

static void mira_trozo(const struct cro_sistema *s, const struct cro_mapa *m, struct busqueda *b, uint64_t en, size_t n)
{
    static uint64_t t[TROZO / 8];
    if (cro_lee(s, m, en, t, n) != 0)
        return;
    b->leidos += n;
    for (size_t i = LEC_CONTEXTO / 8; i < n / 8; i++)
        if (t[i] == en + i * 8)
            apunta(b, m, t[i - LEC_CONTEXTO / 8]);
}

static void busca_hilos(const struct cro_sistema *s, const struct cro_mapa *m, struct busqueda *b)
{
    for (int z = 0; z < m->zonas && s->abierto(s->ctx); z++) {
        const struct cro_zona *q = &m->zona[z];
        if (!q->propia || !q->lee || !q->escribe || q->ejecuta)
            continue;
        for (uint64_t en = q->desde; en + LEC_CONTEXTO < q->hasta;) {
            const uint64_t queda = q->hasta - en;
            const size_t n = queda < TROZO ? (size_t)queda : TROZO;
            mira_trozo(s, m, b, en, n);
            s->esperar_us(s->ctx, PAUSA_TROZO_US);
            if (n == queda)
                break;
            en += n - LEC_CONTEXTO; /* un hilo a caballo entre dos trozos sale entero en el segundo */
        }
    }
}

static int mas_visto(const void *a, const void *b)
{
    const struct candidato *x = a, *y = b;
    return x->veces != y->veces ? (x->veces < y->veces ? 1 : -1) : (x->contexto > y->contexto) - (x->contexto < y->contexto);
}

/* una pasada por los candidatos; los que nunca han sido una lista y contienen otra cosa se dejan */
static void una_pasada(const struct cro_sistema *s, const struct cro_mapa *m, struct busqueda *b)
{
    uint32_t quedan = 0;
    for (uint32_t i = 0; i < b->n; i++) {
        struct candidato c = b->c[i];
        struct lec_lista l;
        const enum cro_estado e = cro_mira_lista(s, m, c.contexto, &l);
        const int del_juego = !l.crece || (l.crece >= s->base && l.crece < s->base + FIN_CODIGO);
        c.veces += e == CRO_BIEN;
        c.ajeno += e == CRO_SIN_LEER || !del_juego;
        if (c.veces || c.ajeno < AJENO_MAX)
            b->c[quedan++] = c;
    }
    b->n = quedan;
}

unsigned cro_contextos(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t contexto[CRO_CONTEXTOS])
{
    static struct busqueda b;
    memset(&b, 0, sizeof b);
    busca_hilos(s, m, &b);
    cro_di(s, "busqueda: %" PRIu64 " MiB leidos, %u direcciones por comprobar, %u de mas", b.leidos >> 20, b.n, b.sobran);
    const uint64_t desde = s->ahora_us(s->ctx);
    uint32_t p = 0, azar = 1;
    for (; p < PASADAS && b.n && s->abierto(s->ctx) && s->ahora_us(s->ctx) - desde < PASADAS_US; p++) {
        const uint64_t t = s->ahora_us(s->ctx);
        una_pasada(s, m, &b);
        const uint64_t coste = (s->ahora_us(s->ctx) - t) * (CRO_CARGA - 1);
        azar = azar * 1664525u + 1013904223u;
        s->esperar_us(s->ctx, (uint32_t)(coste > PASADA_MIN_US ? coste : PASADA_MIN_US) + (azar >> 8) % PASADA_MAS_US);
    }
    qsort(b.c, b.n, sizeof b.c[0], mas_visto);
    unsigned n = 0, hay = 0;
    for (; hay < b.n && b.c[hay].veces >= VECES_MIN; hay++)
        if (n < CRO_CONTEXTOS) {
            contexto[n++] = b.c[hay].contexto;
            cro_di(s, "  hilo de dibujo %u: su lista estaba abierta en %u de %u pasadas", n, b.c[hay].veces, p);
        }
    if (hay > n)
        cro_di(s, "  y %u hilos mas, que no se siguen", hay - n);
    return n;
}

struct palabra {
    uint32_t valor, cambios;
    uint64_t ultimo, menor;
};

static double por_segundo(const struct palabra *p, uint64_t us)
{
    return us ? p->cambios * 1e6 / (double)us : 0.0;
}

int cro_busca_marca(const struct cro_sistema *s, const struct cro_mapa *m, struct cro_marca *marca)
{
    static struct palabra p[PALABRAS];
    uint32_t v[PALABRAS];
    memset(p, 0, sizeof p);
    const uint64_t desde = s->ahora_us(s->ctx);
    for (uint32_t i = 0; i < MARCA_MIRADAS; i++) {
        if (cro_lee(s, m, s->base + PSSR_OBJETO, v, sizeof v) != 0)
            return -1;
        const uint64_t t = s->ahora_us(s->ctx);
        for (uint32_t k = 0; k < PALABRAS; k++) {
            if (i && v[k] != p[k].valor) {
                if (p[k].cambios && (!p[k].menor || t - p[k].ultimo < p[k].menor))
                    p[k].menor = t - p[k].ultimo;
                p[k].cambios++, p[k].ultimo = t;
            }
            p[k].valor = v[k];
        }
        s->esperar_us(s->ctx, MARCA_CADA_US);
    }
    const uint64_t us = s->ahora_us(s->ctx) - desde;
    int mejor = -1;
    for (uint32_t k = 0; k < PALABRAS; k++) {
        const double f = por_segundo(&p[k], us);
        if (f < 1.0)
            continue;
        cro_di(s, "  escalador +%#05x: cambia %.1f veces por segundo, separadas al menos %.1f ms", k * 4, f, (double)p[k].menor / 1000);
        if (f >= MARCA_POR_S_MIN && f <= MARCA_POR_S_MAX && p[k].menor >= MARCA_SEPARADA_US &&
            (mejor < 0 || p[k].cambios > p[mejor].cambios))
            mejor = (int)k;
    }
    if (mejor < 0)
        return -1;
    *marca = (struct cro_marca){ s->base + PSSR_OBJETO + (uint32_t)mejor * 4, por_segundo(&p[mejor], us) };
    cro_di(s, "marca de fotograma: escalador +%#05x, %.1f por segundo", (unsigned)mejor * 4, marca->por_s);
    return 0;
}
