/* ritmo.h - cuando se ensena cada imagen con VRR: la regla de FGNG (common/ng_pace.h) para un fotograma generado por cada real.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * El generado sale en cuanto la GPU acaba, y el real medio intervalo despues. FGNG solo lo hace si ese medio intervalo pasa de 1,10
 * refrescos (18,35 ms, mas de lo que duran a 56 por segundo); si no, pide los dos a la vez y es la pantalla la que los separa. Aqui el
 * umbral se elige, para comparar los dos ritmos. El intervalo se mide y se suaviza con sus mismas funciones.
 * No es core/pace.c: alli el generado lo ensena la propia GPU y el real un hilo aparte; aqui, los dos el bucle del prototipo. */
#ifndef PROTOTIPO_VRR_RITMO_H
#define PROTOTIPO_VRR_RITMO_H

#include "../../common/ng_pace.h"

#define RITMO_FGNG    110u /* en centesimas de refresco: como es */
#define RITMO_REGULAR 102u /* para una pantalla de 60 Hz */
#define RITMO_CAMBIOS 2u   /* por fotograma real */

struct ritmo {
    uint32_t umbral;
    uint64_t refresco;           /* el mas corto de la pantalla, en ns */
    uint64_t intervalo, ultimo;  /* suavizado; cuando acabo la GPU el fotograma anterior */
};

/* la GPU ha acabado un fotograma en `fin`. Cuanto despues se ensena el real; 0 = a la vez que el generado */
static inline uint64_t ritmo_hueco(struct ritmo *r, uint64_t fin)
{
    const uint64_t base = r->refresco * RITMO_CAMBIOS;
    if (r->ultimo)
        r->intervalo = ng_pace_interval(r->intervalo, fin - r->ultimo, base);
    r->ultimo = fin;
    const uint64_t hueco = ng_pace_held(r->intervalo, base) / RITMO_CAMBIOS;
    return hueco * 100u >= r->refresco * r->umbral ? hueco : 0;
}

#endif
