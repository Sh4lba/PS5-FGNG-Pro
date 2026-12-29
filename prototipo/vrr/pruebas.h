/* pruebas.h - lo que mide el prototipo de 28 a 56: los tramos y las parejas de fotogramas. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Tablas nada mas, para que el programa de la consola, sus pruebas y el banco del Mac hablen de lo mismo. */
#ifndef PROTOTIPO_VRR_PRUEBAS_H
#define PROTOTIPO_VRR_PRUEBAS_H

#include "bucle.h"

#define GRADOS (3.14159265358979323846 / 180.0)

/* --- los tramos: unos ocho segundos y medio cada uno, siempre los mismos fotogramas para las versiones que se comparan --- */

static const struct movimiento SEGUIDO = { .velocidad = 1.0, .sitio = 1.0, .giro = 0.0, .vaiven = 0.0, .ritmo = 0.0 }; /* 61 km/h */
static const struct movimiento DEPRISA = { .velocidad = 2.0, .sitio = 1.0, .giro = 0.0, .vaiven = 0.0, .ritmo = 0.0 }; /* 122 km/h */
static const struct movimiento GIROS = { .velocidad = 1.0, .sitio = 1.0, .giro = 0.0, .vaiven = 82.0 * GRADOS, .ritmo = 2.2 }; /* hasta 180 grados por segundo */

static const struct tramo TRAMOS[] = {
    { "escena intensa, sin FGNG", 0, 0, RITMO_FGNG, &SEGUIDO, CARGA_INTENSA, 0.0 },
    { "escena intensa, FGNG tal cual con su ritmo", 1, 0, RITMO_FGNG, &SEGUIDO, CARGA_INTENSA, 0.0 },
    { "escena intensa, FGNG tal cual con ritmo regular", 1, 0, RITMO_REGULAR, &SEGUIDO, CARGA_INTENSA, 0.0 },
    { "escena intensa, FGNG optimizado con ritmo regular", 1, 1, RITMO_REGULAR, &SEGUIDO, CARGA_INTENSA, 0.0 },
    { "carga con sacudidas, sin FGNG", 0, 0, RITMO_FGNG, &SEGUIDO, CARGA_SACUDIDAS, 0.0 },
    { "carga con sacudidas, FGNG tal cual con su ritmo", 1, 0, RITMO_FGNG, &SEGUIDO, CARGA_SACUDIDAS, 0.0 },
    { "carga con sacudidas, FGNG tal cual con ritmo regular", 1, 0, RITMO_REGULAR, &SEGUIDO, CARGA_SACUDIDAS, 0.0 },
    { "carga con sacudidas, FGNG optimizado con ritmo regular", 1, 1, RITMO_REGULAR, &SEGUIDO, CARGA_SACUDIDAS, 0.0 },
    { "giros rapidos, FGNG tal cual con ritmo regular", 1, 0, RITMO_REGULAR, &GIROS, CARGA_INTENSA, 0.0 },
    { "giros rapidos, FGNG optimizado con ritmo regular", 1, 1, RITMO_REGULAR, &GIROS, CARGA_INTENSA, 0.0 },
    { "conduccion rapida, FGNG tal cual con ritmo regular", 1, 0, RITMO_REGULAR, &DEPRISA, CARGA_INTENSA, 0.0 },
    { "conduccion rapida, FGNG optimizado con ritmo regular", 1, 1, RITMO_REGULAR, &DEPRISA, CARGA_INTENSA, 0.0 },
};
#define TRAMOS_N (sizeof TRAMOS / sizeof TRAMOS[0])

/* --- las parejas: dos fotogramas reales, el que FGNG pone en medio y el de verdad para comparar --- */

struct pareja {
    const char *nombre;
    double fps, centro;      /* fotogramas reales por segundo; el centro, en fotogramas de 30 por segundo desde el principio de la calle */
    double velocidad, giro;  /* veces 61 km/h; grados por segundo */
};
static const struct pareja PAREJAS[] = {
    { "la de la version 3", 30.0, 20.5, 1.0, 0.0 }, /* fotogramas 20 y 21: para comparar con lo que ya se midio */
    { "61 km/h", 28.06, 29.5, 1.0, 0.0 },
    { "122 km/h", 28.06, 14.5, 2.0, 0.0 },
    { "183 km/h", 28.06, 9.5, 3.0, 0.0 },
    { "61 km/h y giro de 45 grados/s", 28.06, 29.5, 1.0, 45.0 },
    { "61 km/h y giro de 90 grados/s", 28.06, 29.5, 1.0, 90.0 },
    { "61 km/h y giro de 180 grados/s", 28.06, 29.5, 1.0, 180.0 },
    { "61 km/h y giro de 360 grados/s", 28.06, 29.5, 1.0, 360.0 },
};
#define PAREJAS_N (sizeof PAREJAS / sizeof PAREJAS[0])

static inline struct movimiento pareja_movimiento(const struct pareja *p)
{
    const struct movimiento m = { .velocidad = p->velocidad, .sitio = p->centro / 30.0, .giro = p->giro * GRADOS, .vaiven = 0.0, .ritmo = 0.0 };
    return m;
}

/* el suelo alrededor de la sombra del coche del jugador, que se mueve con el y no con la calle (prototipo/mac/metal.mm sombra) */
static inline struct medida_zona zona_sombra(uint32_t w, uint32_t h)
{
    const struct medida_zona z = { w * 37u / 100u, h * 63u / 100u, w * 57u / 100u, h * 70u / 100u };
    return z;
}

#endif
