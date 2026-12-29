/* busca.c - ver busca.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "busca.h"
#include "../sonda/posiciones.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define LISTA_MAX      (64ull << 20)
#define DIRECTA_DESDE  0x1000000000ull /* antes hay registros de la GPU (0xfe0000000): leerlos puede tener efectos */
#define DIRECTA_FIN    0xf000000000ull /* desde aqui, solo memoria de la GPU */
#define GUARDIA_US     5000000u
#define GUARDIA_PARTE  0.93

#define PSSR_BYTES     0x240u
#define PALABRAS       (PSSR_BYTES / 4)
#define MARCA_MIRADAS  2500u
#define MARCA_CADA_US  2000u
#define MARCA_POR_S_MIN 15.0 /* un juego a 20 FPS o menos no sirve para 30 -> 60 */
#define MARCA_POR_S_MAX 70.0
#define MARCA_SEPARADA_US 8000u
#define MARCA_DE_UNO   0.9 /* parte de los cambios en que un contador suma uno */

const char *const cro_nombre_estado[CRO_ESTADOS] = { "abierta", "cerrada", "en desorden", "funcion ajena", "sin contexto", "sin leer" };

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

static int se_lee(const struct cro_zona *z)
{
    return z->lee && !z->ejecuta && (!z->directa || (z->desde >= DIRECTA_DESDE && z->hasta <= DIRECTA_FIN));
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
        if (lo >= m->zonas || p < m->zona[lo].desde || !se_lee(&m->zona[lo]))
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

/* El hilo guarda la direccion de su contexto LEC_CONTEXTO antes de su bloque (core/applystub.c). Se lee cada vez: el juego
 * puede dar otro contexto al mismo hilo. La condicion de la lista es la de FGNG (core/motion.c, after_apply), y ademas que
 * su funcion sea del juego */
struct cro_vista cro_mira(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t bloque)
{
    struct cro_vista v = { CRO_SIN_LEER, 0, 0, 0 };
    uint8_t b[CRO_VISTA_N];
    struct lec_lista l;
    if (cro_lee(s, m, bloque - LEC_CONTEXTO, &v.contexto, 8) != 0)
        return v;
    v.estado = CRO_SIN_CONTEXTO;
    if (!v.contexto || (v.contexto & 7) || cro_lee(s, m, v.contexto + CRO_VISTA_EN, b, sizeof b) != 0)
        return v;
    memcpy(&l, b + (LEC_LISTA_EN - CRO_VISTA_EN), sizeof l);
    v.aviso = b[CRO_AVISO_EN - CRO_VISTA_EN] == 1;
    if (!l.fondo)
        v.estado = CRO_CERRADA;
    else if (l.fondo > l.sube || l.sube > l.baja || l.baja - l.fondo > LISTA_MAX)
        v.estado = CRO_DESORDEN;
    else if (l.crece < s->base || l.crece >= s->base + FIN_CODIGO)
        v.estado = CRO_FUNCION;
    else
        v.estado = CRO_BIEN, v.bytes = l.sube - l.fondo;
    return v;
}

int cro_vigila(const struct cro_sistema *s, const struct cro_mapa *m, const struct cro_marca *marca, struct cro_guardia *g)
{
    uint32_t v = 0;
    const uint64_t t = s->ahora_us(s->ctx);
    if (cro_lee(s, m, marca->dir, &v, 4) != 0)
        return 0;
    if (!g->desde) {
        *g = (struct cro_guardia){ t, v, 0, 0 };
        return 0;
    }
    const uint32_t van = v - g->valor;
    g->cambios += marca->contador && van < 100 ? van : van != 0; /* con un contador no se pierde ninguno */
    g->valor = v;
    if (t - g->desde < GUARDIA_US)
        return 0;
    const double fps = g->cambios * 1e6 / (double)(t - g->desde);
    g->desde = t, g->cambios = 0;
    if (fps < 2.0 || fps >= marca->por_s * GUARDIA_PARTE) {
        g->lentas = 0;
        return 0;
    }
    cro_di(s, "  buscando: %.1f fotogramas por segundo, antes %.1f", fps, marca->por_s);
    return ++g->lentas >= 2 ? -1 : 0;
}

struct palabra {
    uint32_t valor, cambios, de_uno;
    uint64_t ultimo, menor;
};

static double por_segundo(const struct palabra *p, uint64_t us)
{
    return us ? p->cambios * 1e6 / (double)us : 0.0;
}

static int es_contador(const struct palabra *p)
{
    return p->cambios && p->de_uno >= p->cambios * MARCA_DE_UNO;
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
                p[k].de_uno += v[k] == p[k].valor + 1;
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
        const int cuenta = es_contador(&p[k]);
        cro_di(s, "  escalador +%#05x: cambia %.1f veces por segundo, separadas al menos %.1f ms%s", k * 4, f, (double)p[k].menor / 1000,
               cuenta ? ", de uno en uno" : "");
        if (f < MARCA_POR_S_MIN || f > MARCA_POR_S_MAX || p[k].menor < MARCA_SEPARADA_US)
            continue;
        /* un contador antes que nada: la segunda medicion siguio un valor que cambiaba igual de a menudo, y dejo de hacerlo */
        if (mejor < 0 || cuenta > es_contador(&p[mejor]) || (cuenta == es_contador(&p[mejor]) && p[k].menor > p[mejor].menor))
            mejor = (int)k;
    }
    if (mejor < 0)
        return -1;
    *marca = (struct cro_marca){ s->base + PSSR_OBJETO + (uint32_t)mejor * 4, por_segundo(&p[mejor], us), es_contador(&p[mejor]) };
    cro_di(s, "marca de fotograma: escalador +%#05x, %.1f por segundo, %s", (unsigned)mejor * 4, marca->por_s,
           marca->contador ? "un contador" : "NO es un contador: puede fallar");
    return 0;
}
