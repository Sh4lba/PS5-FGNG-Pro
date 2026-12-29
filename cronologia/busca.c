/* busca.c - ver busca.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Los hilos se encuentran leyendo la memoria de datos del juego, corriente y directa: el bloque de cada hilo empieza con
 * su propia direccion (lo que da %fs:0), y LEC_CONTEXTO bytes antes guarda la de su contexto (core/applystub.c). La
 * primera medicion (29-dic) solo miro la corriente, 166 MiB, y no encontro ninguno. Muchas otras cosas empiezan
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

#define TROZO          0x10000u /* pequeno: aunque leer sea lento, la marca se mira varias veces por fotograma */
#define PAUSA_TROZO_US 100u
#define ESPERA_PARTE_US 4000u
#define CANDIDATOS     16384u
#define CONJUNTO       131072u
#define SOLAPE         0x40u
#define DIRECTA_DESDE  0x1000000000ull /* antes hay registros de la GPU (0xfe0000000): leerlos puede tener efectos */
#define DIRECTA_FIN    0xf000000000ull /* desde aqui, solo memoria de la GPU */
#define BUSCA_MAX_US   180000000ull
#define MAPA_NUEVO_US  2000000u
#define GUARDIA_US     5000000u
#define GUARDIA_PARTE  0.93
#define FUNCION_LISTA  0x6fbc10u /* la que tenia la lista en la primera lectura, contada desde la base */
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
struct grupo {
    struct candidato c[CANDIDATOS];
    uint32_t n, sobran;
};
/* `hilos`: lo que ademas tiene las otras dos direcciones del bloque de un hilo (su tabla y su ficha). `otros`: el resto,
 * casi todo listas vacias del juego; solo se miran si entre los primeros no hay ninguna lista */
struct busqueda {
    struct grupo hilos, otros;
    uint64_t visto[CONJUNTO]; /* los contextos ya apuntados */
    uint64_t leidos, sin_leer;
    uint32_t funciones; /* veces que aparece la funcion de la lista del 29-dic: solo para el informe */
};

/* 1 = es nuevo */
static int estrena(struct busqueda *b, uint64_t contexto)
{
    uint32_t i = (uint32_t)((contexto >> 3) * 0x9e3779b97f4a7c15ull >> 40) % CONJUNTO;
    for (uint32_t k = 0; k < 64; k++, i = (i + 1) % CONJUNTO) {
        if (b->visto[i] == contexto)
            return 0;
        if (!b->visto[i]) {
            b->visto[i] = contexto;
            return 1;
        }
    }
    return 1; /* lleno por aqui: mejor dos veces que ninguna */
}

static int direccion(const struct cro_mapa *m, uint64_t v, size_t n)
{
    return v >= PUNTERO_MIN && v < PUNTERO_MAX && !(v & 7) && cro_permitido(m, v, n);
}

static void apunta(struct busqueda *b, const struct cro_mapa *m, uint64_t contexto, uint64_t tabla, uint64_t ficha)
{
    if (contexto < PUNTERO_MIN || contexto >= PUNTERO_MAX || (contexto & 7) ||
        !cro_permitido(m, contexto + LEC_LISTA_EN, sizeof(struct lec_lista)))
        return;
    struct grupo *g = direccion(m, tabla, 16) && direccion(m, ficha, 16) ? &b->hilos : &b->otros;
    if (g->n == CANDIDATOS)
        g->sobran++;
    else if (estrena(b, contexto ^ (g == &b->hilos ? 0 : 1)))
        g->c[g->n++] = (struct candidato){ contexto, 0, 0 };
}

static void mira_trozo(const struct cro_sistema *s, const struct cro_mapa *m, struct busqueda *b, uint64_t en, size_t n)
{
    static uint64_t t[TROZO / 8];
    if (cro_lee(s, m, en, t, n) != 0) {
        b->sin_leer += n;
        return;
    }
    b->leidos += n;
    const uint64_t funcion = s->base + FUNCION_LISTA;
    for (size_t i = 0; i < n / 8; i++) {
        b->funciones += t[i] == funcion;
        if (t[i] == en + i * 8 && i >= LEC_CONTEXTO / 8 && i + 2 < n / 8)
            apunta(b, m, t[i - LEC_CONTEXTO / 8], t[i + 1], t[i + 2]);
    }
}

/* El ritmo del juego mientras se busca: son miles de lecturas grandes. La primera ventana lenta alarga las esperas, la
 * segunda seguida para. Con la marca quieta (un menu, una carga) no se juzga */
struct guardia {
    const struct cro_marca *marca;
    uint64_t desde;
    uint32_t valor, cambios, lentas;
};
static int vigila(const struct cro_sistema *s, const struct cro_mapa *m, struct guardia *g)
{
    uint32_t v = 0;
    const uint64_t t = s->ahora_us(s->ctx);
    if (cro_lee(s, m, g->marca->dir, &v, 4) != 0)
        return 0;
    g->cambios += v != g->valor;
    g->valor = v;
    if (t - g->desde < GUARDIA_US)
        return 0;
    const double fps = g->cambios * 1e6 / (double)(t - g->desde);
    g->desde = t, g->cambios = 0;
    if (fps < 2.0 || fps >= g->marca->por_s * GUARDIA_PARTE) {
        g->lentas = 0;
        return 0;
    }
    cro_di(s, "  buscando: %.1f fotogramas por segundo, antes %.1f", fps, g->marca->por_s);
    return ++g->lentas >= 2 ? -1 : 0;
}

static const struct cro_zona *zona_desde(const struct cro_mapa *m, uint64_t en, int directa)
{
    for (int z = 0; z < m->zonas; z++) {
        const struct cro_zona *q = &m->zona[z];
        if (q->hasta > en && q->escribe && se_lee(q) && (directa ? q->directa : q->propia))
            return q;
    }
    return 0;
}

/* toda la memoria de datos del juego, por orden; primero la corriente y despues la directa. El mapa se renueva a menudo,
 * porque el juego pone y quita memoria mientras tanto. -1 = el juego va mas lento */
static int busca_hilos(const struct cro_sistema *s, struct cro_mapa *m, struct guardia *g, struct busqueda *b, int directa)
{
    const uint64_t empieza = s->ahora_us(s->ctx);
    uint64_t en = 0, mapa_en = empieza;
    const struct cro_zona *q;
    while ((q = zona_desde(m, en, directa)) && s->abierto(s->ctx)) {
        if (en < q->desde)
            en = q->desde;
        const uint64_t t = s->ahora_us(s->ctx), queda = q->hasta - en;
        if (t - empieza > BUSCA_MAX_US) {
            cro_di(s, "  se acaba el tiempo de buscar en %#" PRIx64, en);
            break;
        }
        const size_t n = queda < TROZO ? (size_t)queda : TROZO;
        mira_trozo(s, m, b, en, n);
        const uint64_t coste = s->ahora_us(s->ctx) - t;
        if (vigila(s, m, g) != 0)
            return -1;
        uint64_t espera = coste * (g->lentas ? 4 : 1);
        for (espera = espera > PAUSA_TROZO_US ? espera : PAUSA_TROZO_US; espera;) { /* sin dejar de mirar la marca */
            const uint32_t us = espera < ESPERA_PARTE_US ? (uint32_t)espera : ESPERA_PARTE_US;
            s->esperar_us(s->ctx, us);
            espera -= us;
            if (espera && vigila(s, m, g) != 0)
                return -1;
        }
        en += n == queda ? n : n - SOLAPE; /* un hilo a caballo entre dos trozos sale entero en el segundo */
        if (t - mapa_en > MAPA_NUEVO_US) {
            mapa_en = t;
            if (cro_actualiza_mapa(s, m) != 0)
                return 0;
        }
    }
    return 0;
}

static int mas_visto(const void *a, const void *b)
{
    const struct candidato *x = a, *y = b;
    return x->veces != y->veces ? (x->veces < y->veces ? 1 : -1) : (x->contexto > y->contexto) - (x->contexto < y->contexto);
}

/* una pasada por los candidatos; los que nunca han sido una lista y contienen otra cosa se dejan */
static void una_pasada(const struct cro_sistema *s, const struct cro_mapa *m, struct grupo *g)
{
    uint32_t quedan = 0;
    for (uint32_t i = 0; i < g->n; i++) {
        struct candidato c = g->c[i];
        struct lec_lista l;
        const enum cro_estado e = cro_mira_lista(s, m, c.contexto, &l);
        const int del_juego = !l.crece || (l.crece >= s->base && l.crece < s->base + FIN_CODIGO);
        c.veces += e == CRO_BIEN;
        c.ajeno += e == CRO_SIN_LEER || !del_juego;
        if (c.veces || c.ajeno < AJENO_MAX)
            g->c[quedan++] = c;
    }
    g->n = quedan;
}

/* cuantos tienen una lista que se abre; quedan los primeros, de mas a menos vista */
static uint32_t pasa_lista(const struct cro_sistema *s, const struct cro_mapa *m, struct grupo *g, uint32_t *pasadas)
{
    const uint64_t desde = s->ahora_us(s->ctx);
    uint32_t p = 0, azar = 1, hay = 0;
    for (; p < PASADAS && g->n && s->abierto(s->ctx) && s->ahora_us(s->ctx) - desde < PASADAS_US; p++) {
        const uint64_t t = s->ahora_us(s->ctx);
        una_pasada(s, m, g);
        const uint64_t coste = (s->ahora_us(s->ctx) - t) * (CRO_CARGA - 1);
        azar = azar * 1664525u + 1013904223u;
        s->esperar_us(s->ctx, (uint32_t)(coste > PASADA_MIN_US ? coste : PASADA_MIN_US) + (azar >> 8) % PASADA_MAS_US);
    }
    qsort(g->c, g->n, sizeof g->c[0], mas_visto);
    while (hay < g->n && g->c[hay].veces >= VECES_MIN)
        hay++;
    *pasadas = p;
    return hay;
}

int cro_contextos(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, uint64_t contexto[CRO_CONTEXTOS])
{
    static struct busqueda b;
    memset(&b, 0, sizeof b);
    struct guardia g = { marca, s->ahora_us(s->ctx), 0, 0, 0 };
    for (int directa = 0; directa < 2; directa++) {
        const uint64_t t = s->ahora_us(s->ctx);
        if (busca_hilos(s, m, &g, &b, directa) != 0)
            return -1;
        cro_di(s, "busqueda, memoria %s: en total %" PRIu64 " MiB leidos y %" PRIu64 " sin poder leer, %.1f s; %u parecen hilos, %u otros",
               directa ? "directa" : "corriente", b.leidos >> 20, b.sin_leer >> 20, (double)(s->ahora_us(s->ctx) - t) / 1e6, b.hilos.n,
               b.otros.n);
    }
    cro_di(s, "  la funcion de la lista del 29-dic aparece %u veces; sin sitio: %u hilos, %u otros", b.funciones, b.hilos.sobran, b.otros.sobran);
    uint32_t p = 0;
    struct grupo *de = &b.hilos;
    uint32_t hay = pasa_lista(s, m, de, &p);
    if (!hay) {
        cro_di(s, "  ningun hilo claro abre una lista en %u pasadas; se miran los otros", p);
        de = &b.otros, hay = pasa_lista(s, m, de, &p);
    }
    int n = 0;
    for (uint32_t i = 0; i < hay && n < (int)CRO_CONTEXTOS; i++) {
        contexto[n++] = de->c[i].contexto;
        cro_di(s, "  hilo %d: su lista estaba abierta en %u de %u pasadas", n, de->c[i].veces, p);
    }
    if (hay > CRO_CONTEXTOS)
        cro_di(s, "  y %u hilos mas, que no se siguen", (unsigned)(hay - CRO_CONTEXTOS));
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
