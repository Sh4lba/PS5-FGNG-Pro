/* bucle.h - un tramo de la prueba: dibujar, generar y ensenar cada imagen a su hora en una pantalla con VRR.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Como en el juego cuando no llega a 30: la GPU nunca descansa. En cuanto acaba un fotograma se le pide el siguiente (sin pasar de 30
 * por segundo), y mientras lo hace se ensenan el generado y el real de antes. */
#ifndef PROTOTIPO_VRR_BUCLE_H
#define PROTOTIPO_VRR_BUCLE_H

#include "../ps5/taller.h"
#include "cargas.h"
#include "medida.h"
#include "movimiento.h"
#include "ritmo.h"

struct reloj_gpu {          /* lo que se aprende de la GPU antes de empezar */
    double tics_por_ms;
    double vueltas_por_ms;  /* de la carga inutil; se corrige con cada fotograma */
    double escena_ms;       /* lo que tarda la escena; se corrige con cada fotograma */
};

struct tramo {
    const char *nombre;
    int genera, barata;           /* barata: la version optimizada de FGNG */
    uint32_t umbral;              /* RITMO_FGNG o RITMO_REGULAR */
    const struct movimiento *mueve;
    const float *juego_ms;        /* CARGAS_N: lo que tarda la GPU en cada fotograma, sin contar FGNG */
    double de_mas_ms;             /* que se suma a todos */
};

enum bucle_fin { BUCLE_BIEN, BUCLE_RECHAZA, BUCLE_ATASCO }; /* la pantalla rechaza una imagen; o no suelta ninguna */

struct bucle_datos {
    struct medida_fotograma fotograma[CARGAS_N];
    uint32_t hechos;
    uint32_t tirados;    /* reales que ya no se ensenan: el siguiente estaba acabado */
    uint32_t esperas;    /* veces que hubo que esperar a que una imagen dejara de verse para dibujar en ella */
    double tarde_ms;     /* lo mas tarde que se ha pedido un cambio */
};

/* mide el reloj de la GPU, la escena y la carga. 0, o -1 */
int bucle_calibra(struct taller *t, struct reloj_gpu *g);
/* el tramo numero `n`, con los fotogramas que tiene la carga. refresco_ns: el mas corto de la pantalla */
enum bucle_fin bucle_tramo(struct taller *t, struct reloj_gpu *g, const struct tramo *s, uint32_t n, uint64_t refresco_ns, struct bucle_datos *d);

#endif
