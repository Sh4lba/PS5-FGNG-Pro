/* engancha.h - poner las piezas en el juego recien abierto. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LECTURA_ENGANCHA_H
#define LECTURA_ENGANCHA_H

#include "lectura.h"

void lec_di(const struct arr_sistema *s, const char *f, ...) __attribute__((format(printf, 2, 3)));

/* 0 = las piezas estan dentro y el juego sigue; si no, *final dice como ha quedado */
int lec_engancha(const struct arr_sistema *s, enum lec_final *final);

#endif
