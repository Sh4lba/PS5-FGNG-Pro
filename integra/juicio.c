/* juicio.c - cuando hay que retirarse mientras FGNG genera dentro del juego. Ver integra.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "integra.h"

#include <string.h>

#define QUIETO_S    10u  /* el juego no cambia de imagen */
#define LENTO_S     8u
#define LENTO_FPS   26.0 /* por debajo, un fotograma pasa de los 37,5 ms con que la pantalla de 48 a 60 Hz deja de verse fluida */
#define MEZCLA_S    3u
#define MEZCLA_FPS  10.0 /* mezclar dos fotogramas deja sombras dobles: no es lo que se quiere probar */
#define PARADO_S    10u
#define EMPIEZA_S   15u  /* desde que se suelta la espera, con el juego llamando a su escalador */
#define LLAMADAS_MIN (EMPIEZA_S * 20u)

/* 1 = `pasa` lleva asi al menos esos segundos */
static int dura(uint64_t *desde, int pasa, uint64_t ahora, uint64_t ticks)
{
    if (!pasa) {
        *desde = 0;
        return 0;
    }
    if (!*desde)
        *desde = ahora;
    return ahora - *desde >= ticks;
}

/* lo que no se perdona en ningun momento */
static const char *roto(const struct int_muestra *a)
{
    const struct ng_shared *n = &a->n;
    if (n->abi != NG_ABI_VERSION || n->fail || n->state != NG_ST_RUNNING)
        return "el nucleo ha fallado o se ha retirado solo";
    if (a->rechazado)
        return "el juego se ha quedado sin memoria de video";
    switch (n->copy) {
    case NG_COPY_STALLED:    return "la GPU ha dejado de contestar a FGNG";
    case NG_COPY_REFUSED:    return "el sistema no admite dos cambios de imagen por fotograma";
    case NG_COPY_UNFIT:      return "la pantalla no es como la necesita FGNG";
    case NG_COPY_TEST_WRONG: return "la copia de prueba no salio igual";
    case NG_COPY_DONE:       return "FGNG ha dejado de generar por su cuenta";
    default:                 break;
    }
    if (!a->hay_ritmo)
        return NULL;
    switch (a->ritmo.r.state) {
    case NG_PACE_NO_FN:
    case NG_PACE_NO_THREAD: return "el hilo que reparte los fotogramas no ha podido empezar";
    case NG_PACE_REFUSED:   return "el sistema niega los cambios de imagen del reparto";
    case NG_PACE_ORDER:     return "el sistema no ensena los fotogramas en el orden que necesita el reparto";
    default:                return NULL;
    }
}

const char *int_juzga(struct int_vigila *v, const struct int_muestra *a, const struct int_cifras *c, int en_pausa, uint64_t ticks_por_segundo)
{
    const uint64_t t = ticks_por_segundo, ahora = a->reloj;
    const char *const por_que = roto(a);
    if (!v->desde)
        v->desde = ahora, v->warp = a->n.warp_frames, v->llamadas = (uint32_t)a->escala.calls;
    if (por_que)
        return por_que;
    if (a->n.flips != v->giros || !v->giro_desde)
        v->giros = a->n.flips, v->giro_desde = ahora;
    if (ahora - v->giro_desde >= QUIETO_S * t)
        return "el juego lleva diez segundos sin cambiar de imagen";
    const int quieto = c->reales < 1; /* de eso se encarga lo de arriba: una carga no es un juego lento */
    if (dura(&v->lento_desde, !quieto && c->reales < LENTO_FPS, ahora, LENTO_S * t))
        return "el juego lleva ocho segundos por debajo de 26 fotogramas reales";
    if (en_pausa)
        return NULL;
    /* las pantallas son de 10 bits (integra.c no llega aqui con otras): tratarlas como de 8 estropearia los colores */
    if (a->n.warp_frames != v->warp && !a->n.hdr_on)
        return "FGNG toma por imagenes de 8 bits las del juego, que son de 10";
    if (dura(&v->mezcla_desde, c->mezclas > MEZCLA_FPS, ahora, MEZCLA_S * t))
        return "FGNG mezcla fotogramas en vez de seguir el movimiento";
    if (dura(&v->parado_desde, a->n.copy == NG_COPY_PAUSED, ahora, PARADO_S * t))
        return "FGNG se ha puesto en pausa por su cuenta";
    v->empezado |= a->n.warp_frames != v->warp;
    if (!v->empezado && ahora - v->desde >= EMPIEZA_S * t && (uint32_t)a->escala.calls - v->llamadas >= LLAMADAS_MIN)
        return "quince segundos con movimiento del juego y ningun fotograma interpolado";
    return NULL;
}
