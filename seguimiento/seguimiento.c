/* seguimiento.c - ver seguimiento.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "seguimiento.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define CADA_US     40000u           /* la pieza guarda cuatro fotogramas, 133 ms a 30 FPS */
#define AFINA_US    500000u
#define PREGUNTA    25u              /* cada cuantas vueltas se mira si el juego sigue abierto y si piden parar */
#define VENTANA_US  5000000u
#define PARTE_US    30000000u
#define MAXIMO_US   (30ull * 60 * 1000000)
#define FALLOS_MAX  25u              /* lecturas seguidas que fallan: un segundo */
#define LENTO       20.0             /* fotogramas por segundo; con dos ventanas seguidas por debajo, se deja de leer */
#define PAUSA_US    10000000u
#define MEJORA      1.25             /* cuanto mas rapido sin leer para sospechar de la lectura */
#define PAUSAS_MAX  2u               /* con tantas sospechas, se para */
#define REFRESCO_US 16666.7

struct estado {
    struct seg_cuenta *c;
    uint64_t inicio;
    double por_us;
    uint64_t numero, reloj; /* el ultimo fotograma visto */
    struct lec_gancho primero, parte;
    uint32_t cambio_parte;
    uint64_t parte_t;
    uint32_t tarde_parte;
};

static void di(const struct seg_sistema *s, const char *f, ...) __attribute__((format(printf, 2, 3)));
static void di(const struct seg_sistema *s, const char *f, ...)
{
    char t[256];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    s->linea(s->ctx, t);
}

const char *seg_texto(enum seg_final f)
{
    static const char *const t[] = { "el juego no lleva dentro la lectura: no hay nada que seguir",
                                     "el juego ha dejado de poderse leer", "el juego se ha cerrado",
                                     "el juego va mas rapido cuando no se lee: parado por prudencia", "parado porque lo has pedido",
                                     "treinta minutos, el maximo" };
    return t[f];
}

/* 0 = el bloque, y es el de esta lectura en este juego */
static int mira_bloque(const struct seg_sistema *s, struct lec_bloque *b)
{
    const uint64_t en = s->base + LEC_BLOQUE_EN;
    if (s->leer(s->ctx, en, b, sizeof *b) != 0)
        return -1;
    const struct lec_gancho *g = &b->gancho[LEC_PSSR];
    return b->magia == LEC_MAGIA && g->notas == en + offsetof(struct lec_bloque, nota) && g->mascara == LEC_NOTAS_ESCALADOR - 1 &&
                   g->contexto == 1 ? 0 : 1;
}

static double por_segundo(uint32_t n, uint64_t us)
{
    return us ? n * 1e6 / (double)us : 0;
}

static unsigned tiempo_de(double us)
{
    if (us > 1e6)
        return SEG_PAUSA;
    const unsigned r = (unsigned)(us / REFRESCO_US + 0.5);
    return r <= 1 ? SEG_UNO : r == 2 ? SEG_DOS : r == 3 ? SEG_TRES : r == 4 ? SEG_CUATRO : SEG_MAS;
}

/* un fotograma nuevo: cuanto ha pasado desde el anterior, y como dejo el escalador la lista */
static void fotograma(const struct seg_sistema *s, struct estado *e, const struct lec_nota *n)
{
    struct seg_cuenta *c = e->c;
    struct lec_lista l;
    char f[200], intervalo[24] = "";
    memcpy(&l, (const void *)n->lista[LEC_DESPUES], sizeof l);
    const int mirada = n->mirada[LEC_DESPUES] != 0, bien = l.fondo && l.fondo <= l.sube && l.sube <= l.baja;
    const uint64_t libres = bien ? (l.baja - l.sube) / 4 : 0, reserva = (uint32_t)l.reserva;
    const uint64_t hueco = libres > reserva ? libres - reserva : 0;
    if (e->numero && n->numero == e->numero + 1) {
        const double us = (double)(n->reloj[LEC_ANTES] - e->reloj) / e->por_us;
        const unsigned t = tiempo_de(us);
        c->tiempo[t]++;
        e->tarde_parte += t >= SEG_TRES && t <= SEG_MAS;
        snprintf(intervalo, sizeof intervalo, "%.2f", us / 1000);
    } else if (e->numero) {
        c->perdidos += (uint32_t)(n->numero - e->numero - 1);
    }
    e->numero = n->numero, e->reloj = n->reloj[LEC_ANTES];
    c->vistos++;
    c->malas += mirada && !bien;
    if (mirada && bien && hueco < c->hueco_min)
        c->hueco_min = hueco;
    snprintf(f, sizeof f, "%" PRIu64 ",%" PRIu64 ",%s,%.3f,%#" PRIx64 ",%s,%" PRIu64, n->numero, (s->ahora_us(s->ctx) - e->inicio) / 1000,
             intervalo, (double)(n->reloj[LEC_DESPUES] - n->reloj[LEC_ANTES]) / e->por_us / 1000, n->contexto[LEC_DESPUES],
             !mirada ? "sin mirar" : bien ? "bien" : "no vale", hueco);
    s->fila(s->ctx, f);
}

/* las notas nuevas, por orden. Solo valen las que salen iguales en dos lecturas: el juego escribe mientras se lee */
static void notas_nuevas(const struct seg_sistema *s, struct estado *e, const struct lec_bloque *a, const struct lec_bloque *b)
{
    for (;;) {
        const struct lec_nota *n = NULL;
        for (unsigned i = 0; i < LEC_NOTAS_ESCALADOR; i++) {
            const struct lec_nota *x = &b->nota[i];
            if (x->numero > e->numero && (!n || x->numero < n->numero) &&
                !memcmp((const void *)&a->nota[i], (const void *)x, sizeof *x))
                n = x;
        }
        if (!n)
            return;
        fotograma(s, e, n);
    }
}

static void cuentas(struct estado *e, const struct lec_bloque *b)
{
    const struct lec_gancho *g = &b->gancho[LEC_PSSR];
    struct seg_cuenta *c = e->c;
    c->total_llamadas = g->llamadas, c->total_miradas = g->miradas[LEC_DESPUES], c->total_bien = g->bien[LEC_DESPUES];
    c->llamadas = c->total_llamadas - e->primero.llamadas;
    c->miradas = c->total_miradas - e->primero.miradas[LEC_DESPUES];
    c->bien = c->total_bien - e->primero.bien[LEC_DESPUES];
}

static void parte(const struct seg_sistema *s, struct estado *e, const struct lec_bloque *b, uint64_t ahora)
{
    const struct lec_gancho *g = &b->gancho[LEC_PSSR];
    const uint32_t cambios = b->gancho[LEC_CAMBIO].llamadas, miradas = g->miradas[LEC_DESPUES] - e->parte.miradas[LEC_DESPUES];
    const uint64_t t = ahora - e->parte_t;
    di(s, "  %4u s: fotogramas reales %.1f por segundo, cambios de imagen %.1f, tarde %u; lista valida en %u de %u, sitio minimo %" PRIu64,
       (unsigned)((ahora - e->inicio) / 1000000), por_segundo(g->llamadas - e->parte.llamadas, t),
       por_segundo(cambios - e->cambio_parte, t), e->tarde_parte, g->bien[LEC_DESPUES] - e->parte.bien[LEC_DESPUES], miradas,
       e->c->hueco_min == UINT64_MAX ? 0 : e->c->hueco_min);
    memcpy(&e->parte, g, sizeof e->parte);
    e->cambio_parte = cambios, e->parte_t = ahora, e->tarde_parte = 0;
}

/* Lento dos ventanas seguidas: puede ser la escena, un menu o esta lectura. Se deja de leer un rato y se compara: la
 * pieza sigue contando. 1 = sin leer va claramente mejor */
static int mejora_sin_leer(const struct seg_sistema *s, struct lec_bloque *b, double antes)
{
    const uint32_t n = b->gancho[LEC_PSSR].llamadas;
    const uint64_t t = s->ahora_us(s->ctx);
    s->esperar_us(s->ctx, PAUSA_US);
    if (mira_bloque(s, b) != 0)
        return 0;
    const double sin = por_segundo(b->gancho[LEC_PSSR].llamadas - n, s->ahora_us(s->ctx) - t);
    const int mejor = sin > antes * MEJORA && sin > LENTO;
    di(s, "  lento: %.1f fotogramas por segundo leyendo, %.1f en 10 s sin leer%s", antes, sin, mejor ? "  <- sospechoso" : "");
    return mejor;
}

static void resume(const struct seg_sistema *s, const struct seg_cuenta *c, enum seg_final f)
{
    const uint32_t *t = c->tiempo, juego = t[SEG_UNO] + t[SEG_DOS] + t[SEG_TRES] + t[SEG_CUATRO] + t[SEG_MAS];
    const uint32_t tarde = t[SEG_TRES] + t[SEG_CUATRO] + t[SEG_MAS];
    di(s, "seguimiento: %u llamadas del escalador, lista mirada en %u, valida para FGNG en %u", c->llamadas, c->miradas, c->bien);
    di(s, "desde que se abrio el juego: %u llamadas, mirada en %u, valida en %u", c->total_llamadas, c->total_miradas, c->total_bien);
    di(s, "fotogramas vistos uno a uno %u, sin ver %u, con la lista mal %u, sitio minimo %" PRIu64 " palabras", c->vistos, c->perdidos,
       c->malas, c->hueco_min == UINT64_MAX ? 0 : c->hueco_min);
    di(s, "tiempo de fotograma en refrescos de 60 Hz: 1 o menos %u, 2 %u, 3 %u, 4 %u, mas %u; pausas %u", t[SEG_UNO], t[SEG_DOS],
       t[SEG_TRES], t[SEG_CUATRO], t[SEG_MAS], t[SEG_PAUSA]);
    di(s, "tarde sin FGNG: %u de %u (%.2f %%)", tarde, juego, juego ? 100.0 * tarde / juego : 0);
    di(s, "FIN: %s", seg_texto(f));
}

static double afina(const struct seg_sistema *s)
{
    const uint64_t t = s->ahora_us(s->ctx), k = s->reloj(s->ctx);
    s->esperar_us(s->ctx, AFINA_US);
    const uint64_t dt = s->ahora_us(s->ctx) - t, dk = s->reloj(s->ctx) - k;
    return dt && dk ? (double)dk / (double)dt : 1;
}

static enum seg_final vueltas(const struct seg_sistema *s, struct estado *e)
{
    static struct lec_bloque a, b;
    unsigned fallos = 0, lentas = 0, sospechas = 0;
    uint32_t ventana_n = e->primero.llamadas;
    uint64_t ventana_t = e->inicio;
    for (unsigned v = 0;; v++) {
        const uint64_t ahora = s->ahora_us(s->ctx);
        if (v % PREGUNTA == 0 || fallos) {
            if (!s->abierto(s->ctx))
                return SEG_CERRADO;
            if (s->basta(s->ctx))
                return SEG_PEDIDO;
        }
        if (ahora - e->inicio >= MAXIMO_US)
            return SEG_TIEMPO;
        if (mira_bloque(s, &a) != 0 || mira_bloque(s, &b) != 0) {
            if (++fallos >= FALLOS_MAX)
                return SEG_NO_SE_LEE;
            s->esperar_us(s->ctx, CADA_US);
            continue;
        }
        fallos = 0;
        notas_nuevas(s, e, &a, &b);
        cuentas(e, &b);
        if (ahora - e->parte_t >= PARTE_US)
            parte(s, e, &b, ahora);
        if (ahora - ventana_t >= VENTANA_US) {
            const uint32_t n = b.gancho[LEC_PSSR].llamadas;
            const double fps = por_segundo(n - ventana_n, ahora - ventana_t);
            lentas = fps > 0 && fps < LENTO ? lentas + 1 : 0; /* cero no es lento: es un menu o una carga */
            if (lentas == 2) {
                lentas = 0, e->c->pausas++;
                sospechas += (unsigned)mejora_sin_leer(s, &b, fps);
                if (sospechas >= PAUSAS_MAX)
                    return SEG_FRENA;
            }
            ventana_n = b.gancho[LEC_PSSR].llamadas, ventana_t = s->ahora_us(s->ctx);
        }
        s->esperar_us(s->ctx, CADA_US);
    }
}

enum seg_final seg_sigue(const struct seg_sistema *s, struct seg_cuenta *c)
{
    static struct lec_bloque b;
    struct estado e;
    memset(&e, 0, sizeof e), memset(c, 0, sizeof *c);
    c->hueco_min = UINT64_MAX;
    e.c = c;
    di(s, "seguimiento: solo lee lo que ya cuentan las piezas; no escribe en el juego ni genera fotogramas");
    e.por_us = afina(s);
    if (!s->abierto(s->ctx) || mira_bloque(s, &b) != 0) {
        di(s, "FIN: %s", seg_texto(SEG_SIN_PIEZAS));
        return SEG_SIN_PIEZAS;
    }
    memcpy(&e.primero, &b.gancho[LEC_PSSR], sizeof e.primero);
    memcpy(&e.parte, &e.primero, sizeof e.parte);
    e.cambio_parte = b.gancho[LEC_CAMBIO].llamadas;
    e.inicio = e.parte_t = s->ahora_us(s->ctx);
    di(s, "antes de empezar: %u llamadas, lista mirada en %u, valida en %u", e.primero.llamadas, e.primero.miradas[LEC_DESPUES],
       e.primero.bien[LEC_DESPUES]);
    const enum seg_final f = vueltas(s, &e);
    resume(s, c, f);
    return f;
}
