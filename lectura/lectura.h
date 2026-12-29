/* lectura.h - lee como describe GTA VI 01.003.000 su color, su profundidad, su movimiento y sus pantallas.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * No genera fotogramas, no cambia la imagen y no lee sus pixeles: lee la ficha de cada una (direccion, tamano, formato),
 * que es lo que FGNG necesita encontrar. Aqui no hay nada del sistema de la consola: todo pasa por struct arr_sistema.
 *
 * Del juego solo se tocan datos, nunca su codigo: la cola que no usa (piezas y bloque) y cuatro punteros. Se escribe
 * con el juego parado y recien abierto, y solo si todo lo comprobado coincide. Despues solo se escribe en el propio bloque:
 * la direccion de cada contexto ya comprobado (como mucho LEC_CONTEXTOS veces).
 */
#ifndef LECTURA_LECTURA_H
#define LECTURA_LECTURA_H

#include "../arranque/sistema.h"
#include "bloque.h"

enum lec_final {
    LEC_NADA_ESCRITO,  /* algo no coincidia: el juego sigue como estaba */
    LEC_DESHECHO,      /* fallo una escritura y se devolvio todo */
    LEC_A_MEDIAS,      /* fallo una escritura y no se pudo devolver todo */
    LEC_CERRADO,       /* el juego se cerro antes de acabar */
    LEC_SIN_LLAMADAS,  /* el juego no ha usado ninguno de los dos escaladores */
    LEC_DISTINTO,      /* los usa, pero las imagenes no estan donde FGNG las busca */
    LEC_SIN_CONTEXTO,  /* las imagenes si estan; la lista de ordenes no vale dentro de la llamada */
    LEC_PARCIAL,       /* la lista vale, pero no se ha mirado en bastantes llamadas para asegurarlo */
    LEC_CONFIRMADO     /* todo esta donde FGNG lo busca */
};

struct lec_medida {
    uint64_t (*ahora_us)(void); /* un reloj que no se para, en microsegundos */
    uint64_t (*reloj)(void);    /* el contador del procesador, el mismo que anota la pieza */
    void (*dato)(void *ctx, const char *fila); /* una fila del CSV: una por muestra */
};
enum lec_final lec_lectura(const struct arr_sistema *s, const struct lec_medida *m);

#endif
