/* engancha.c - ver engancha.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Los mismos pasos que la prueba de arranque (arranque/arranque.c), que ya funciono en la consola: esperar a que el
 * juego quede enlazado, pararlo, comprobarlo todo, escribir los punteros lo ultimo y soltarlo. */
#include "engancha.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../sonda/posiciones.h"

#define LISTO_MS    15000u /* lo que se espera a que el juego quede enlazado */
#define LISTO_CADA  10u
#define PARADAS     3u
#define PARADA_CADA 100u

#define COLA_BYTES (FIN_PAGINA - FIN_DATOS)
#define VECINAS_MAX 8u

_Static_assert(LEC_PIEZAS_EN >= FIN_DATOS && LEC_BLOQUE_EN + LEC_BLOQUE_MAX <= FIN_PAGINA, "fuera de la cola de datos");
static const uint32_t video_funciones[] = VIDEO_FUNCIONES, cambio_funciones[] = CAMBIO_FUNCIONES;
#define CUANTAS(t) (sizeof t / sizeof t[0])
_Static_assert(CUANTAS(video_funciones) <= VECINAS_MAX && CUANTAS(cambio_funciones) <= VECINAS_MAX, "vecinas");

static const struct interceptada {
    const char *nombre;
    uint32_t puntero;  /* donde esta, desde el principio del juego */
    uint32_t funcion;  /* la funcion del juego que contiene; 0 = es del sistema, y se reconoce por sus vecinas */
    uint32_t grupo;    /* el primer enlace de su grupo, y las distancias entre sus funciones */
    const uint32_t *vecinas;
    uint32_t cuantas;
    uint32_t notas, contexto;
    uint32_t copia[LEC_COPIAS][2]; /* argumento, bytes */
} interceptadas[LEC_GANCHOS] = {
    [LEC_PSSR] = { "escalador PSSR", PSSR_TABLA + ENTRADA_EJECUTAR * 8, PSSR_FUNCION, 0, 0, 0,
                   LEC_NOTAS_ESCALADOR, 1, { { 2, 0x50 }, { 0, 0 } } },
    [LEC_TAA2U] = { "escalador TAA2U", TAA2U_TABLA + ENTRADA_EJECUTAR * 8, TAA2U_FUNCION, 0, 0, 0,
                    LEC_NOTAS_ESCALADOR, 1, { { 2, 0x50 }, { 0, 0 } } },
    [LEC_REGISTRO] = { "registro de pantallas", ENLACE_REGISTRO, 0, ENLACES_VIDEO, video_funciones, CUANTAS(video_funciones),
                       LEC_NOTAS_OTRAS, 0, { { 3, 0x60 }, { 5, 0x40 } } },
    [LEC_CAMBIO] = { "cambio de imagen", ENLACE_CAMBIO, 0, ENLACES_CAMBIO, cambio_funciones, CUANTAS(cambio_funciones),
                     LEC_NOTAS_OTRAS, 0, { { 0, 0 }, { 0, 0 } } },
};

void lec_di(const struct arr_sistema *s, const char *f, ...)
{
    char t[256];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    s->linea(s->ctx, t);
}

/* la funcion original de ese puntero si el puntero es el esperado; 0 = no lo es (o aun no esta enlazado) */
static uint64_t reconoce(const struct arr_sistema *s, const struct interceptada *f)
{
    uint64_t v[VECINAS_MAX];
    if (f->funcion) {
        const uint64_t original = s->base + f->funcion;
        return s->leer(s->ctx, s->base + f->puntero, v, 8) == 0 && v[0] == original ? original : 0;
    }
    if (s->leer(s->ctx, s->base + f->grupo, v, f->cuantas * 8) != 0)
        return 0;
    for (uint32_t i = 0; i < f->cuantas; i++)
        if (!v[i] || (v[i] >= s->base && v[i] < s->base + FIN_PAGINA) || v[i] - v[0] != (uint64_t)f->vecinas[i] - f->vecinas[0])
            return 0;
    return v[(f->puntero - f->grupo) / 8];
}

/* el primero que no se reconoce; NULL = estan todos */
static const struct interceptada *falta(const struct arr_sistema *s)
{
    for (unsigned i = 0; i < LEC_GANCHOS; i++)
        if (!reconoce(s, &interceptadas[i]))
            return &interceptadas[i];
    return NULL;
}

static int espera_enlazado(const struct arr_sistema *s)
{
    const struct interceptada *f = NULL;
    for (unsigned t = 0; t < LISTO_MS && s->abierto(s->ctx); t += LISTO_CADA) {
        if (!(f = falta(s)))
            return 1;
        s->esperar(s->ctx, LISTO_CADA);
    }
    if (!s->abierto(s->ctx))
        lec_di(s, "el juego se cerro mientras cargaba");
    else
        lec_di(s, "%s: no esta en su sitio (%#x). El juego no es la 01.003.000, u otro programa lo ha cambiado",
               f ? f->nombre : "?", f ? f->puntero : 0);
    return 0;
}

static int cola_vacia(const struct arr_sistema *s)
{
    static uint8_t cola[COLA_BYTES];
    if (s->leer(s->ctx, s->base + FIN_DATOS, cola, sizeof cola) != 0)
        return 0;
    for (uint32_t i = 0; i < sizeof cola; i++)
        if (cola[i])
            return 0;
    return 1;
}

/* Con el juego parado y sin escribir nada: el bloque que va dentro. 1 = todo coincide */
static int planea(const struct arr_sistema *s, struct lec_bloque *b)
{
    uint64_t nota = s->base + LEC_BLOQUE_EN + offsetof(struct lec_bloque, nota);
    memset(b, 0, sizeof *b);
    b->magia = LEC_MAGIA;
    if (!cola_vacia(s)) {
        lec_di(s, "la cola de datos no esta vacia: hay otro programa metido en el juego");
        return 0;
    }
    for (unsigned i = 0; i < LEC_GANCHOS; i++) {
        const struct interceptada *f = &interceptadas[i];
        struct lec_gancho *g = &b->gancho[i];
        g->original = reconoce(s, f);
        if (!g->original) {
            lec_di(s, "%s: ha cambiado mientras se paraba el juego", f->nombre);
            return 0;
        }
        g->notas = nota, g->mascara = f->notas - 1, g->contexto = f->contexto;
        for (unsigned k = 0; k < LEC_COPIAS; k++)
            g->copia[k].arg = f->copia[k][0], g->copia[k].bytes = f->copia[k][1];
        nota += f->notas * sizeof(struct lec_nota);
        lec_di(s, "  %s: puntero en %#x", f->nombre, f->puntero);
    }
    return 1;
}

/* la pieza numero i, con la direccion de su gancho dentro. 1 = lista */
static int prepara_pieza(const struct arr_sistema *s, unsigned i, uint8_t *a)
{
    const uint64_t marca = LEC_MARCA;
    const uint64_t gancho = s->base + LEC_BLOQUE_EN + offsetof(struct lec_bloque, gancho) + i * sizeof(struct lec_gancho);
    unsigned puestas = 0;
    if (s->pieza_bytes < 8 || s->pieza_bytes > LEC_PIEZA_MAX)
        return 0;
    memcpy(a, s->pieza, s->pieza_bytes);
    for (uint32_t k = 0; k + 8 <= s->pieza_bytes; k++)
        if (!memcmp(a + k, &marca, 8)) {
            memcpy(a + k, &gancho, 8);
            puestas++;
        }
    return puestas == 1;
}

static uint64_t pieza_en(const struct arr_sistema *s, unsigned i)
{
    return s->base + LEC_PIEZAS_EN + i * LEC_PIEZA_MAX;
}

/* Los punteros a sus funciones, y la cola vacia y sin permiso de ejecucion, como estaban. Un puntero que no se puede
 * devolver sigue llevando a su pieza: entonces las piezas se quedan, que solo anotan y dejan pasar */
static enum lec_final deshace(const struct arr_sistema *s, const struct lec_bloque *b, unsigned tocados)
{
    static const uint8_t ceros[COLA_BYTES];
    unsigned sin_volver = 0;
    for (unsigned i = 0; i < tocados; i++) {
        uint64_t ahora = 0;
        const uint64_t en = s->base + interceptadas[i].puntero, original = b->gancho[i].original;
        if (s->escribir(s->ctx, en, &original, 8) != 0 && (s->leer(s->ctx, en, &ahora, 8) != 0 || ahora != original))
            sin_volver++;
    }
    if (sin_volver) {
        lec_di(s, "una escritura ha fallado y %u punteros no se han podido devolver: cierra el juego", sin_volver);
        return LEC_A_MEDIAS;
    }
    const int limpia = s->escribir(s->ctx, s->base + FIN_DATOS, ceros, sizeof ceros) == 0;
    const int permiso = s->ejecutable(s->ctx, s->base + FIN_DATOS, COLA_BYTES, 0) == 0;
    lec_di(s, "una escritura ha fallado: punteros devueltos%s%s", limpia ? ", cola vacia" : ", la cola NO se ha vaciado",
           permiso ? "" : ", el permiso NO se ha devuelto");
    return LEC_DESHECHO;
}

/* 0 = todo dentro. Los punteros van lo ultimo: hasta entonces nada del juego lleva a las piezas */
static int mete(const struct arr_sistema *s, const struct lec_bloque *b, enum lec_final *final)
{
    static uint8_t pieza[LEC_PIEZA_MAX];
    int bien = s->escribir(s->ctx, s->base + LEC_BLOQUE_EN, b, sizeof *b) == 0;
    for (unsigned i = 0; bien && i < LEC_GANCHOS; i++)
        bien = prepara_pieza(s, i, pieza) && s->escribir(s->ctx, pieza_en(s, i), pieza, s->pieza_bytes) == 0;
    bien = bien && s->ejecutable(s->ctx, s->base + FIN_DATOS, COLA_BYTES, 1) == 0;
    unsigned i = 0;
    for (; bien && i < LEC_GANCHOS; i++) {
        const uint64_t en = pieza_en(s, i);
        bien = s->escribir(s->ctx, s->base + interceptadas[i].puntero, &en, 8) == 0;
    }
    if (!bien)
        *final = deshace(s, b, i);
    return bien ? 0 : -1;
}

int lec_engancha(const struct arr_sistema *s, enum lec_final *final)
{
    static struct lec_bloque b;
    *final = LEC_NADA_ESCRITO;
    for (unsigned i = 0; i < PARADAS; i++) {
        if (!espera_enlazado(s))
            return -1;
        if (s->parar(s->ctx) == 0) {
            const int rc = planea(s, &b) ? mete(s, &b, final) : -1;
            s->seguir(s->ctx);
            return rc;
        }
        s->esperar(s->ctx, PARADA_CADA);
    }
    lec_di(s, "el juego no se ha dejado parar en %u intentos: puede que otro programa lo este sujetando", PARADAS);
    return -1;
}
