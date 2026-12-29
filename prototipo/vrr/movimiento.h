/* movimiento.h - como se mueve la camara de la escena: seguir recto, conducir deprisa o girar. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Lo usan el prototipo de la consola y el banco del Mac (prototipo/mac/medir.cpp), para que midan la misma imagen. Encima de
 * prototipo/escena.h: el tiempo de la escena va `velocidad` veces mas deprisa desde `sitio`, y la camara gira ademas lo que se diga.
 * Los tiempos, en segundos desde el centro del movimiento. */
#ifndef PROTOTIPO_VRR_MOVIMIENTO_H
#define PROTOTIPO_VRR_MOVIMIENTO_H

#include "../escena.h"

struct movimiento {
    double velocidad; /* 1 = 61 km/h */
    double sitio;     /* donde esta la camara en el centro, en segundos de la escena a velocidad 1 */
    double giro;      /* radianes por segundo, siempre hacia el mismo lado */
    double vaiven;    /* giro a un lado y a otro: hasta tantos radianes */
    double ritmo;     /* ... a tantos radianes por segundo de fase: el giro mas rapido es vaiven * ritmo */
};

static inline double movimiento_angulo(const struct movimiento *m, double t)
{
    return m->giro * t + (m->vaiven != 0.0 ? m->vaiven * sin(m->ritmo * t) : 0.0);
}

static inline void movimiento_gira(float direccion[2], double angulo)
{
    const double s = direccion[0], c = direccion[1];
    if (angulo == 0.0)
        return;
    direccion[0] = (float)(s * cos(angulo) + c * sin(angulo));
    direccion[1] = (float)(c * cos(angulo) - s * sin(angulo));
}

/* tam: ancho y alto de la imagen, ancho y alto del dibujo, puntos por fila de los vectores */
static inline struct escena_bloque movimiento_en(const struct movimiento *m, double ahora, double antes, const int32_t tam[5],
                                                 uint32_t de_fps, uint32_t a_fps)
{
    struct escena_bloque b = escena_en(m->velocidad * (ahora + m->sitio), m->velocidad * (antes + m->sitio), tam[0], tam[1], tam[2],
                                       tam[3], (uint32_t)tam[4], de_fps, a_fps);
    movimiento_gira(&b.turn[0], movimiento_angulo(m, ahora));
    movimiento_gira(&b.turn[2], movimiento_angulo(m, antes));
    return b;
}

#endif
