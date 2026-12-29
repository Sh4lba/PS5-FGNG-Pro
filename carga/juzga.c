/* juzga.c - de las filas de la pieza a la respuesta. SPDX-License-Identifier: GPL-3.0-or-later */
#include "carga.h"

#define ACOMODA     8u     /* las primeras imagenes de cada tramo arrastran la carga del anterior */
#define REFRESCO_MS 16.683
#define REFRESCOS   2      /* lo que dura cada imagen a 30 por segundo */
#define PARON_MS    250.0  /* una carga o una transicion del juego: no dice nada de la GPU */
#define POCAS       300u   /* imagenes para dar una respuesta */
#define PRONTO      100u   /* y para dejar de pedir una carga que estropea el juego */
#define TARDE_MAS   0.01   /* cuantas mas puede retrasar una carga que se da por buena */
#define TARDE_MUCHO 0.30

static double parte(const struct car_cuenta *c)
{
    return c->imagenes ? (double)c->tarde / c->imagenes : 0;
}

/* `antes` y `esta`: dos filas seguidas. El tiempo entre las dos ultimas imagenes mostradas es de cuando la pieza lo miro */
void car_suma(struct car_medida *m, const struct car_fila *antes, const struct car_fila *esta, uint32_t en_tramo, double ticks_ms)
{
    if (en_tramo < ACOMODA || esta->nivel >= CAR_NIVELES || esta->numero != antes->numero + 1 || esta->tramo != antes->tramo)
        return;
    struct car_cuenta *const c = &m->nivel[esta->nivel];
    if (m->gpu_por_ms > 0 && esta->gpu_despues >= esta->gpu_antes && esta->gpu_antes) {
        const double ms = (double)(esta->gpu_despues - esta->gpu_antes) / m->gpu_por_ms;
        c->medidas++, c->carga_ms += ms;
        c->carga_max_ms = ms > c->carga_max_ms ? ms : c->carga_max_ms;
    }
    if (esta->mostradas <= antes->mostradas || esta->mostrada_reloj <= antes->mostrada_reloj)
        return; /* ninguna nueva desde la anterior */
    const double ms = (double)(esta->mostrada_reloj - antes->mostrada_reloj) / ticks_ms;
    const uint64_t cuantas = esta->mostradas - antes->mostradas;
    if (ms > PARON_MS)
        return;
    c->imagenes += (uint32_t)cuantas, c->suma_ms += ms;
    const int64_t de_mas = (int64_t)(ms / REFRESCO_MS + 0.5) - (int64_t)(REFRESCOS * cuantas);
    c->tarde += de_mas <= 0 ? 0 : de_mas < (int64_t)cuantas ? (uint32_t)de_mas : (uint32_t)cuantas;
}

int car_sobra(const struct car_cuenta *sin, const struct car_cuenta *con)
{
    return con->imagenes >= PRONTO && parte(con) > parte(sin) + TARDE_MUCHO;
}

int car_mayor_libre(const struct car_medida *m)
{
    int mayor = 0;
    if (m->nivel[0].imagenes < POCAS)
        return -1;
    for (unsigned i = 1; i < CAR_NIVELES; i++) {
        if (car_sobra(&m->nivel[0], &m->nivel[i])) /* se dejo de pedir: por eso tiene pocas */
            return mayor;
        if (m->nivel[i].imagenes < POCAS)
            return mayor ? mayor : -1;
        if (parte(&m->nivel[i]) > parte(&m->nivel[0]) + TARDE_MAS)
            return mayor;
        mayor = (int)i;
    }
    return mayor;
}
