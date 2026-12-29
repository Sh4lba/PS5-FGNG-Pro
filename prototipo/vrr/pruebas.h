/* pruebas.h - los tramos que ensena y mide el prototipo de 28 a 56. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PROTOTIPO_VRR_PRUEBAS_H
#define PROTOTIPO_VRR_PRUEBAS_H

#include "bucle.h"
#include "parejas.h"

/* unos ocho segundos y medio cada uno, siempre los mismos fotogramas para las versiones que se comparan */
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

#endif
