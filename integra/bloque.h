/* bloque.h - lo que la integracion anade a la cola de datos del juego sobre lo de entrada/bloque.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La pieza del escalador va en los 768 bytes que la prueba de entrada dejo libres entre sus piezas y sus datos; sus datos y los del reparto
 * regular, donde los busca el nucleo (common/ng_spare.h). */
#ifndef INTEGRA_BLOQUE_H
#define INTEGRA_BLOQUE_H

#include "../common/ng_apply.h"
#include "../common/ng_pace.h"
#include "../entrada/bloque.h"
#include "latencia.h"

#define INT_ESCALA_EN  (ENT_GIRO_EN + ENT_GIRO_MAX) /* core/applystub.c, sin cambios */
#define INT_ESCALA_MAX (ENT_DATOS_EN - INT_ESCALA_EN)
#define INT_RITMO_EN   (ENT_DATOS_EN + NG_PACE_OFFSET)
#define INT_APLICA_EN  (ENT_DATOS_EN + NG_APPLY_OFFSET)
#define INT_PUNTERO_ESCALA (PSSR_TABLA + ENTRADA_EJECUTAR * 8u) /* la entrada de ejecutar en la tabla de PSSR */

_Static_assert(INT_ESCALA_MAX == 0x300u && INT_ESCALA_EN % 16 == 0, "la pieza del escalador");
_Static_assert(INT_APLICA_EN + sizeof(struct ng_apply) <= ENT_DATOS_EN + 0x1000u, "sus datos no llegan a los de compacto/bloque.h");

/* lo que publica el nucleo integrado en su memoria: la cuenta del reparto de FGNG y, detras, la latencia (tools/nucleo_integrado.py) */
struct int_ritmo {
    struct ng_pace_report r;
    struct int_latencia latencia;
};

#define INT_PASO_DE_30 0x3d088889u /* 1/30 de segundo, en los bytes de un float: el paso del juego como viene de fabrica */

#endif
