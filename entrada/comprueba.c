/* comprueba.c - mirar las comprobaciones que hace el nucleo de FGNG, juzgarlas y sacarlo.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "entrada.h"

#include <inttypes.h>
#include <stddef.h>
#include <string.h>

#define DIBUJOS       100u    /* los de core/core.h, NG_PROBE_RUNS */
#define COMPRUEBA_MS  120000u /* a 30 imagenes por segundo, los cien dibujos son unos diez segundos */
#define MIRA_CADA     100u
#define SALIDA_MS     30000u  /* el nucleo espera como mucho 600 cambios de imagen a la GPU antes de darse por vencido */
#define SALIDA_CADA   20u
#define INTENTOS      3u

/* algo que solo pasa cuando FGNG genera o prepara la generacion */
static int genera(const struct ng_shared *n)
{
    return n->copy == NG_COPY_SHOWING || n->copy == NG_COPY_PAUSED || n->copy == NG_COPY_DONE || n->show_flips || n->extra_flips ||
           n->warp_frames || n->mix_frames || n->real_frames || n->fsr3_generated || n->motion_base || n->mode_live;
}

/* Se lee con el juego en marcha: los contadores pueden ir uno por delante de otro, asi que no se comparan entre si hasta
 * que el nucleo ha acabado */
enum ent_veredicto ent_juzga(const struct ng_shared *n, const char **por_que)
{
    *por_que = "";
    if (n->magic != NG_SHARED_MAGIC || n->abi != NG_ABI_VERSION || n->fg_hold != 1)
        *por_que = "los datos compartidos no son los que se escribieron";
    else if (genera(n))
        *por_que = "el nucleo ha empezado a generar, y no debia";
    else if (n->state == NG_ST_FAILED)
        *por_que = "el nucleo se ha negado a seguir";
    else if (n->state != NG_ST_READY && n->state != NG_ST_RUNNING)
        *por_que = "el nucleo se ha retirado solo";
    else if (n->probe_wrong_pixels)
        *por_que = "un dibujo de prueba no ha salido como debia";
    else if (n->probe == NG_PROBE_TIMEOUT || n->copy == NG_COPY_STALLED)
        *por_que = "la GPU no ha contestado";
    else if (n->copy == NG_COPY_TEST_WRONG)
        *por_que = "la copia de un bloque a otro no ha salido igual";
    else if (n->copy == NG_COPY_UNFIT)
        *por_que = "las pantallas del juego no son como las espera el nucleo";
    else if (n->copy == NG_COPY_REFUSED)
        *por_que = "el sistema ha negado un cambio de imagen";
    else if (n->copy == NG_COPY_HELD && (n->probe_runs != DIBUJOS || n->probe_pass != DIBUJOS || !n->tile_tested))
        *por_que = "el nucleo espera sin haber acabado sus comprobaciones";
    else if (n->copy == NG_COPY_HELD && (n->tile_wrong || n->tile_stray))
        *por_que = "el reparto de la imagen en memoria no es el que espera el nucleo";
    else
        return n->copy == NG_COPY_HELD ? ENT_BIEN : ENT_SIGUE;
    return ENT_MAL;
}

static int mira(const struct arr_sistema *s, struct ng_shared *n)
{
    static struct ng_shared nuevo;
    if (s->leer(s->ctx, s->base + ENT_DATOS_EN, &nuevo, sizeof nuevo) != 0)
        return -1;
    memcpy(n, &nuevo, sizeof *n);
    return 0;
}

#ifndef ENT_SOLO_SALIDA /* carga/salida.c solo necesita sacar la pieza */
static void cuenta(const struct arr_sistema *s, const struct ng_shared *n)
{
    ent_di(s, "  estado %u, fallo %u (%" PRId64 "), cambios de imagen %" PRIu64, n->state, n->fail, n->detail, n->flips);
    ent_di(s, "  memoria de GPU: %" PRIu64 " KiB, peticion %u; sitio en la lista: %d palabras de diferencia", n->gpu_bytes >> 10,
           n->gpu_alloc_step, n->nop_delta);
    ent_di(s, "  dibujos: %u bien de %u, diferencia maxima %u, puntos mal %u; respuesta en %u cambios de imagen", n->probe_pass,
           n->probe_runs, n->probe_max_diff, n->probe_wrong_pixels, n->probe_wait_flips);
    ent_di(s, "  copia: estado %u (%d), palabras mal %u, respuesta en %u cambios de imagen", n->copy, n->copy_detail, n->copy_wrong,
           n->copy_test_flips);
    ent_di(s, "  reparto en pantalla: %s, puntos mal %u, palabras ajenas cambiadas %u", n->tile_tested ? "probado" : "sin probar",
           n->tile_wrong, n->tile_stray);
    if (n->direct_free_rc == 0)
        ent_di(s, "  hueco libre mas grande al entrar: %" PRIu64 " MiB; para generar harian falta %u", n->direct_free >> 20,
               ENT_MOVIMIENTO_MIB);
    else
        ent_di(s, "  hueco libre: sin respuesta (%" PRId64 ")", n->direct_free_rc);
    ent_di(s, "  fotogramas generados: %u; mostrados desde memoria de FGNG: %u", n->extra_flips, n->show_flips);
}
#endif

/* escribe con el juego parado, hasta tres veces: de esto depende que el nucleo salga. 0 = escrito */
static int escribe(const struct arr_sistema *s, uint32_t en, const void *de, size_t n)
{
    int rc = -1;
    for (unsigned i = 0; rc != 0 && i < INTENTOS && s->abierto(s->ctx); i++) {
        if (ent_para(s) != 0)
            return -1;
        rc = s->escribir(s->ctx, s->base + en, de, n);
        s->seguir(s->ctx);
    }
    return rc;
}

/* El nucleo fuera: se le pide que acabe, devuelve su memoria en el siguiente cambio de imagen, y el puntero vuelve al
 * juego. Si no contesta, el puntero vuelve igual y su memoria se queda hasta que se cierre el juego. 1 = puntero devuelto */
static int saca(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms)
{
    static struct ng_shared n;
    const uint32_t acaba = 1;
    n.state = 0;
    const int pedido = escribe(s, ENT_DATOS_EN + offsetof(struct ng_shared, stop), &acaba, sizeof acaba) == 0;
    for (unsigned t = 0; pedido && t < SALIDA_MS && s->abierto(s->ctx); t += SALIDA_CADA, *ms += SALIDA_CADA) {
        if (mira(s, &n) == 0 && n.state == NG_ST_STOPPED)
            break;
        s->esperar(s->ctx, SALIDA_CADA);
    }
    if (!s->abierto(s->ctx))
        return 0;
    const int devuelto = escribe(s, ent_puntero(ENT_CAMBIO), &plan->original[ENT_CAMBIO], 8) == 0;
    ent_di(s, "nucleo %s; memoria devuelta %#x (negativa %#x); el puntero del cambio de imagen %s",
           n.state == NG_ST_STOPPED ? "retirado" : "SIN CONTESTAR: su memoria se queda hasta cerrar el juego", n.released,
           (unsigned)n.release_rc, devuelto ? "vuelve a ser el del juego" : "NO se ha devuelto");
    return devuelto;
}

#ifndef ENT_SOLO_SALIDA
enum ent_final ent_comprueba(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms)
{
    static struct ng_shared n;
    enum ent_veredicto v = ENT_SIGUE;
    const char *por_que = "";
    uint32_t estado = 0, copia = 0;
    memset(&n, 0, sizeof n);
    for (unsigned t = 0; v == ENT_SIGUE && t < COMPRUEBA_MS && s->abierto(s->ctx); t += MIRA_CADA, *ms += MIRA_CADA) {
        if (mira(s, &n) == 0) {
            v = ent_juzga(&n, &por_que);
            if (n.state != estado || n.copy != copia)
                ent_di(s, "  %u ms: estado %u, dibujos %u, copia %u", t, n.state, n.probe_runs, n.copy);
            estado = n.state, copia = n.copy;
        }
        if (v == ENT_SIGUE)
            s->esperar(s->ctx, MIRA_CADA);
    }
    if (!s->abierto(s->ctx)) {
        cuenta(s, &n);
        return ENT_CERRADO;
    }
    if (v != ENT_BIEN)
        ent_di(s, "comprobaciones: MAL: %s", v == ENT_MAL ? por_que : n.flips ? "no han acabado a tiempo" :
               "el juego no ha pasado por la pieza del cambio de imagen");
    else
        ent_di(s, "comprobaciones: todas bien");
    cuenta(s, &n);
    if (!saca(s, plan, ms))
        return s->abierto(s->ctx) ? ENT_A_MEDIAS : ENT_CERRADO;
    return v == ENT_BIEN ? ENT_CONSEGUIDO : ENT_NUCLEO_MAL;
}
#endif
