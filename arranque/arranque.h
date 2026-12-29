/* arranque.h - la prueba de arranque: pone las piezas en el juego recien abierto y cuenta lo que pasa.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Aqui no hay nada del sistema de la consola: todo pasa por struct arr_sistema (ps5.c en la consola, un juego simulado
 * en tests/host/arranque_test.c).
 *
 * Del juego solo se tocan datos, nunca su codigo: la cola que no usa (piezas y bloque) y cuatro punteros. Se
 * escribe una sola vez, con el juego parado, y solo si todo lo comprobado coincide; si una escritura falla se deshace.
 */
#ifndef ARRANQUE_ARRANQUE_H
#define ARRANQUE_ARRANQUE_H

#include "bloque.h"
#include "sistema.h"

enum arr_final {
    ARR_NADA_ESCRITO,   /* algo no coincidia: el juego sigue como estaba */
    ARR_DESHECHO,       /* fallo una escritura y se devolvio todo */
    ARR_A_MEDIAS,       /* fallo una escritura y no se pudo devolver todo */
    ARR_CERRADO,        /* el juego se cerro durante la prueba */
    ARR_SIN_RESERVA,    /* el juego no pidio su reserva por ninguna de las funciones interceptadas */
    ARR_SIN_MEMORIA,    /* la pidio, pero no quedo sitio para los bloques de FGNG */
    ARR_CONSEGUIDO      /* memoria tomada, y el juego siguio abierto hasta el final de la prueba */
};

enum arr_final arr_prueba(const struct arr_sistema *s);

#endif
