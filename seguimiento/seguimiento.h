/* seguimiento.h - sigue desde fuera lo que cuentan las piezas de la lectura (lectura/) que ya estan en el juego.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Solo lee: el bloque de la lectura, unos 6 KB en la cola de datos del juego, donde la pieza anota cada llamada del
 * escalador hasta que el juego se cierra. No escribe en el, no lo para y no pone nada. No genera fotogramas.
 * El tiempo entre dos llamadas del escalador es el de un fotograma real del juego, visto en la CPU. Dice que fotogramas
 * llegan tarde sin FGNG; no dice cuanto le sobra a la GPU en los que llegan a tiempo.
 */
#ifndef SEGUIMIENTO_SEGUIMIENTO_H
#define SEGUIMIENTO_SEGUIMIENTO_H

#include <stddef.h>

#include "../lectura/bloque.h"

struct seg_sistema {
    int (*leer)(void *ctx, uint64_t dir, void *a, size_t n); /* 0 = leido */
    int (*abierto)(void *ctx);
    int (*basta)(void *ctx);                                 /* 1 = han pedido parar */
    uint64_t (*ahora_us)(void *ctx);
    uint64_t (*reloj)(void *ctx);                            /* el contador del procesador, el que anota la pieza */
    void (*esperar_us)(void *ctx, uint32_t us);
    void (*linea)(void *ctx, const char *texto);
    void (*fila)(void *ctx, const char *texto);              /* una por fotograma visto */
    void *ctx;
    uint64_t base;
};

enum seg_final {
    SEG_SIN_PIEZAS, /* el juego no lleva la lectura dentro: se cerro, o no es esta version */
    SEG_NO_SE_LEE,
    SEG_CERRADO,
    SEG_FRENA,      /* el juego va mas rapido cuando no se lee: se para */
    SEG_PEDIDO,
    SEG_TIEMPO
};

/* tiempos de fotograma, en refrescos de 60 Hz: 1 o menos, 2 (a tiempo a 30 FPS), 3, 4, mas, y pausas de mas de 1 s */
enum { SEG_UNO, SEG_DOS, SEG_TRES, SEG_CUATRO, SEG_MAS, SEG_PAUSA, SEG_TIEMPOS };
struct seg_cuenta {
    uint32_t vistos, perdidos;           /* fotogramas leidos, y los que se reescribieron antes de leerlos */
    uint32_t tiempo[SEG_TIEMPOS];
    uint32_t llamadas, miradas, bien;    /* de la pieza, en TODAS las llamadas desde que empezo el seguimiento */
    uint32_t total_llamadas, total_miradas, total_bien; /* y desde que se abrio el juego */
    uint32_t malas;                      /* de los vistos con la lista mirada, los que no valen para FGNG */
    uint64_t hueco_min;
    uint32_t pausas;                     /* veces que se dejo de leer para ver si el juego iba mejor */
};

#define SEG_COLUMNAS "llamada,ms,intervalo_ms,dentro_ms,contexto,lista_al_salir,palabras_libres"

enum seg_final seg_sigue(const struct seg_sistema *s, struct seg_cuenta *c);
const char *seg_texto(enum seg_final f);

#endif
