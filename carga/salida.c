/* salida.c - sacar la pieza del juego como se saca el nucleo de FGNG: es el mismo codigo (entrada/comprueba.c).
 * SPDX-License-Identifier: GPL-3.0-or-later */
#define ENT_SOLO_SALIDA
#include "carga.h"
#include "../entrada/comprueba.c"

int car_saca(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms)
{
    return saca(s, plan, ms);
}

void car_estado(const struct arr_sistema *s, struct ng_shared *n)
{
    if (mira(s, n) != 0)
        memset(n, 0, sizeof *n);
}
