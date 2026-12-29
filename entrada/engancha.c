/* engancha.c - el juego recien abierto: comprobarlo, parar, meter las piezas y soltarlo. Ver entrada.h.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Los pasos de arranque/arranque.c, que ya funcionaron en la consola, con otras piezas. Aquel archivo no se comparte para
 * que el programa que se probo siga saliendo igual byte a byte. */
#include "entrada.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define LISTO_MS    15000u /* lo que se espera a que el juego quede enlazado */
#define LISTO_CADA  10u
#define PARADAS     3u
#define PARADA_CADA 100u

#define COLA_BYTES  (FIN_PAGINA - FIN_DATOS)
#define VECINAS_MAX 8u

#define RESERVA_MIN (6000 * ENT_MIB) /* la reserva se reconoce por su tamano, como en arranque/bloque.h */
#define RESERVA_MAX (6400 * ENT_MIB)
#define PANTALLAS_DE_FGNG 4u

static const uint32_t ampr[] = AMPR_FUNCIONES, video[] = VIDEO_FUNCIONES, cambio[] = CAMBIO_FUNCIONES;
#define CUANTAS(t) (sizeof t / sizeof t[0])
_Static_assert(CUANTAS(ampr) <= VECINAS_MAX && CUANTAS(video) <= VECINAS_MAX && CUANTAS(cambio) <= VECINAS_MAX, "vecinas");

/* los tres punteros, cada uno entre los de su misma biblioteca: se da por bueno si todos guardan sus distancias */
static const struct gancho {
    const char *nombre;
    uint32_t puntero, primero;
    const uint32_t *distancias;
    uint32_t cuantas;
    uint32_t pieza; /* a donde lleva cuando entra */
} ganchos[ENT_GANCHOS] = {
    [ENT_RESERVA] = { "reserva de video", ENLACE_AMPR_GIVE, ENLACES_AMPR, ampr, CUANTAS(ampr), ENT_LANZA_EN + CP_ENTRADA_RESERVA },
    [ENT_REGISTRO] = { "registro de pantallas", ENLACE_REGISTRO, ENLACES_VIDEO, video, CUANTAS(video),
                       ENT_LANZA_EN + CP_ENTRADA_REGISTRO },
    [ENT_CAMBIO] = { "cambio de imagen", ENLACE_CAMBIO, ENLACES_CAMBIO, cambio, CUANTAS(cambio), ENT_GIRO_EN },
};
#define AL_ARRANCAR 2u /* los dos primeros entran con el juego recien abierto; el ultimo, con el nucleo */

void ent_di(const struct arr_sistema *s, const char *f, ...)
{
    char t[256];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    s->linea(s->ctx, t);
}

uint32_t ent_puntero(enum ent_ganchos g)
{
    return ganchos[g].puntero;
}

static int lee64(const struct arr_sistema *s, uint32_t en, uint64_t *v)
{
    return s->leer(s->ctx, s->base + en, v, 8);
}

static int de_fuera(const struct arr_sistema *s, uint64_t v)
{
    return v && (v < s->base || v >= s->base + FIN_PAGINA);
}

uint64_t ent_reconoce(const struct arr_sistema *s, enum ent_ganchos cual)
{
    const struct gancho *g = &ganchos[cual];
    uint64_t v[VECINAS_MAX];
    if (s->leer(s->ctx, s->base + g->primero, v, g->cuantas * 8) != 0)
        return 0;
    for (uint32_t i = 0; i < g->cuantas; i++)
        if (!de_fuera(s, v[i]) || v[i] - v[0] != (uint64_t)g->distancias[i] - g->distancias[0])
            return 0;
    return v[(g->puntero - g->primero) / 8];
}

/* lo primero que no esta como en la 01.003.000 ya enlazada; NULL = todo esta */
static const char *falta(const struct arr_sistema *s)
{
    static const uint32_t tablas[][2] = { { PSSR_TABLA, PSSR_FUNCION }, { TAA2U_TABLA, TAA2U_FUNCION } };
    uint64_t v = 0;
    for (unsigned i = 0; i < CUANTAS(tablas); i++)
        if (lee64(s, tablas[i][0] + ENTRADA_EJECUTAR * 8, &v) != 0 || v != s->base + tablas[i][1])
            return "la version del juego";
    for (unsigned i = 0; i < ENT_GANCHOS; i++)
        if (!ent_reconoce(s, (enum ent_ganchos)i))
            return ganchos[i].nombre;
    static const uint32_t memoria[] = { ENLACE_ALLOC_DIRECT, ENLACE_MAP_DIRECT };
    for (unsigned i = 0; i < CUANTAS(memoria); i++)
        if (lee64(s, memoria[i], &v) != 0 || !de_fuera(s, v))
            return "las funciones de memoria";
    return NULL;
}

static int espera_enlazado(const struct arr_sistema *s)
{
    const char *f = NULL;
    for (unsigned t = 0; t < LISTO_MS && s->abierto(s->ctx); t += LISTO_CADA) {
        if (!(f = falta(s)))
            return 1;
        s->esperar(s->ctx, LISTO_CADA);
    }
    if (!s->abierto(s->ctx))
        ent_di(s, "el juego se cerro mientras cargaba");
    else
        ent_di(s, "%s: no esta en su sitio. El juego no es la 01.003.000, u otro programa lo ha cambiado", f ? f : "?");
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

/* la funcion del sistema si el puntero del juego lleva a ella; 0 = no se encuentra, u otro programa la ha cambiado */
static uint64_t memoria(const struct arr_sistema *s, const char *nombre, uint32_t puntero)
{
    uint64_t v = 0;
    const uint64_t f = s->funcion(s->ctx, "libkernel.sprx", nombre);
    if (f && puntero && (lee64(s, puntero, &v) != 0 || v != f))
        return 0;
    return f;
}

/* cabecera del nucleo: 1 = es la imagen de FGNG, y su memoria cabe en lo que se le va a dar */
static int nucleo_bueno(const struct ent_piezas *p, uint32_t *region)
{
    struct ng_core_head h;
    if (p->nucleo_bytes < sizeof h)
        return 0;
    memcpy(&h, p->nucleo, sizeof h);
    if (h.magic != NG_CORE_MAGIC || h.image_bytes != p->nucleo_bytes || h.memory_bytes < h.image_bytes ||
        h.memory_bytes > 16 * ENT_MIB || h.entry_offset < sizeof h || h.entry_offset >= h.image_bytes)
        return 0;
    *region = (uint32_t)((h.memory_bytes + ENT_NUCLEO_ALIN - 1) & ~(uint64_t)(ENT_NUCLEO_ALIN - 1));
    return 1;
}

/* Con el juego parado y sin escribir nada: lo que va dentro. 1 = todo coincide */
static int planea(const struct arr_sistema *s, const struct ent_piezas *p, struct ent_plan *plan)
{
    memset(plan, 0, sizeof *plan);
    const char *f = falta(s);
    if (f || !cola_vacia(s)) {
        ent_di(s, "%s%s", f ? f : "la cola de datos no esta vacia: hay otro programa metido en el juego",
               f ? ": ha cambiado mientras se paraba el juego" : "");
        return 0;
    }
    if (!nucleo_bueno(p, &plan->region_bytes)) {
        ent_di(s, "la imagen del nucleo que lleva este programa no vale");
        return 0;
    }
    for (unsigned i = 0; i < ENT_GANCHOS; i++)
        plan->original[i] = ent_reconoce(s, (enum ent_ganchos)i);
    struct cp_bloque *b = &plan->bloque;
    b->l.magic = NG_LAUNCH_MAGIC;
    b->l.fn_register = plan->original[ENT_REGISTRO];
    b->l.fn_alloc_direct = memoria(s, "sceKernelAllocateDirectMemory", ENLACE_ALLOC_DIRECT);
    b->l.fn_map_direct = memoria(s, "sceKernelMapDirectMemory", ENLACE_MAP_DIRECT);
    b->l.fn_munmap = memoria(s, "sceKernelMunmap", 0);
    b->l.fn_release_direct = memoria(s, "sceKernelReleaseDirectMemory", 0);
    b->l.direct_end = s->memoria_fin;
    b->l.block_bytes = ENT_BLOQUE_BYTES;
    b->l.blocks_want = NG_LAUNCH_BLOCKS, b->l.display_want = PANTALLAS_DE_FGNG;
    b->fn_reserva = plan->original[ENT_RESERVA];
    b->reserva_min = RESERVA_MIN, b->reserva_max = RESERVA_MAX, b->recorte = CP_RECORTE;
    b->nucleo_bytes = plan->region_bytes;
    if (!b->l.fn_alloc_direct || !b->l.fn_map_direct || !b->l.fn_munmap || !b->l.fn_release_direct || !s->memoria_fin) {
        ent_di(s, "las funciones de memoria del sistema no estan en su sitio");
        return 0;
    }
    return 1;
}

/* las dos piezas: donde van, su marca y a que datos lleva la direccion que la sustituye */
struct sitio {
    uint32_t en, max, datos, marcas;
    uint64_t marca;
};
static const struct sitio de_lanza = { ENT_LANZA_EN, ENT_LANZA_MAX, ENT_LANZAMIENTO_EN, ENT_LANZA_MARCAS, CP_MARCA };
static const struct sitio de_giro = { ENT_GIRO_EN, ENT_GIRO_MAX, ENT_DATOS_EN, 1, NG_STUB_PLACEHOLDER };

/* una pieza con la direccion de sus datos dentro. 1 = escrita */
static int mete_pieza(const struct arr_sistema *s, const uint8_t *de, uint32_t bytes, const struct sitio *t)
{
    uint8_t a[ENT_GIRO_MAX];
    const uint64_t direccion = s->base + t->datos;
    uint32_t puestas = 0;
    if (bytes < 8 || bytes > t->max || bytes > sizeof a)
        return 0;
    memcpy(a, de, bytes);
    for (uint32_t k = 0; k + 8 <= bytes; k++)
        if (!memcmp(a + k, &t->marca, 8)) {
            memcpy(a + k, &direccion, 8);
            puestas++;
        }
    return puestas == t->marcas && s->escribir(s->ctx, s->base + t->en, a, bytes) == 0;
}

/* Los punteros a sus funciones, y la cola vacia y sin permiso de ejecucion, como estaban. Un puntero que no se puede
 * devolver sigue llevando a su pieza: entonces las piezas se quedan */
static enum ent_final deshace(const struct arr_sistema *s, const struct ent_plan *plan, unsigned tocados)
{
    static const uint8_t ceros[COLA_BYTES];
    unsigned sin_volver = 0;
    for (unsigned i = 0; i < tocados; i++) {
        uint64_t ahora = 0;
        if (s->escribir(s->ctx, s->base + ganchos[i].puntero, &plan->original[i], 8) != 0 &&
            (lee64(s, ganchos[i].puntero, &ahora) != 0 || ahora != plan->original[i]))
            sin_volver++;
    }
    if (sin_volver) {
        ent_di(s, "una escritura ha fallado y %u punteros no se han podido devolver: cierra el juego", sin_volver);
        return ENT_A_MEDIAS;
    }
    const int limpia = s->escribir(s->ctx, s->base + FIN_DATOS, ceros, sizeof ceros) == 0;
    const int permiso = s->ejecutable(s->ctx, s->base + FIN_DATOS, COLA_BYTES, 0) == 0;
    ent_di(s, "una escritura ha fallado: punteros devueltos%s%s", limpia ? ", cola vacia" : ", la cola NO se ha vaciado",
           permiso ? "" : ", el permiso NO se ha devuelto");
    return ENT_DESHECHO;
}

/* 0 = todo dentro. Los punteros van lo ultimo: hasta entonces nada del juego lleva a las piezas */
static int mete(const struct arr_sistema *s, const struct ent_piezas *p, const struct ent_plan *plan, enum ent_final *final)
{
    int bien = s->escribir(s->ctx, s->base + ENT_LANZAMIENTO_EN, &plan->bloque, sizeof plan->bloque) == 0;
    bien = bien && mete_pieza(s, p->lanza, p->lanza_bytes, &de_lanza);
    bien = bien && mete_pieza(s, p->giro, p->giro_bytes, &de_giro);
    bien = bien && s->ejecutable(s->ctx, s->base + FIN_DATOS, COLA_BYTES, 1) == 0;
    unsigned i = 0;
    for (; bien && i < AL_ARRANCAR; i++) {
        const uint64_t en = s->base + ganchos[i].pieza;
        bien = s->escribir(s->ctx, s->base + ganchos[i].puntero, &en, 8) == 0;
    }
    if (!bien)
        *final = deshace(s, plan, i);
    return bien ? 0 : -1;
}

int ent_para(const struct arr_sistema *s)
{
    for (unsigned i = 0; i < PARADAS; i++) {
        if (s->parar(s->ctx) == 0)
            return 0;
        s->esperar(s->ctx, PARADA_CADA);
    }
    ent_di(s, "el juego no se ha dejado parar en %u intentos: puede que otro programa lo este sujetando", PARADAS);
    return -1;
}

int ent_engancha(const struct arr_sistema *s, const struct ent_piezas *p, struct ent_plan *plan, enum ent_final *final)
{
    *final = ENT_NADA_ESCRITO;
    if (!espera_enlazado(s) || ent_para(s) != 0)
        return -1;
    const int rc = planea(s, p, plan) ? mete(s, p, plan, final) : -1;
    s->seguir(s->ctx);
    return rc;
}
