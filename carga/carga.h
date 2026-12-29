/* carga.h - cuanto tiempo de GPU deja libre GTA VI 01.003.000, sin generar ni mostrar nada.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Entra igual que la prueba de entrada (entrada/), que ya funciono en la consola, pero en lugar del nucleo de FGNG lleva una
 * pieza que solo mide (pieza.c). A ratos de dos segundos, uno si y otro no, pide a la GPU un trabajo inutil que dura lo que
 * duraria FGNG, y mas; y se mira si el juego sigue entregando a tiempo. Lo que aguante sin retrasos es lo que hay libre:
 *   1. en el menu: el reloj de la GPU, y cuantas vueltas del trabajo hacen un milisegundo
 *   2. jugando: las cargas de CAR_US, repartidas; una fila por cambio de imagen en el CSV
 *   3. si una carga retrasa demasiado el juego, se deja de pedir: la prueba no debe estropear la partida
 */
#ifndef CARGA_CARGA_H
#define CARGA_CARGA_H

#include "../entrada/entrada.h"
#include "bloque.h"

/* microsegundos de cada nivel. FGNG, medido en el prototipo a 4K: 3.150 por fotograma real (FGNG y la copia de vectores) */
#define CAR_US { 0, 2000, 3200, 4500, 6000, 8000 }

/* lo que se saca de las filas de un nivel */
struct car_cuenta {
    uint32_t imagenes, tarde;      /* tarde: la consola las mantuvo tres refrescos o mas, en vez de dos */
    double suma_ms, carga_ms, carga_max_ms;
    uint32_t medidas;              /* filas con la carga medida */
};

struct car_medida {
    double gpu_por_ms;             /* pasos del reloj de la GPU en un milisegundo */
    struct car_cuenta nivel[CAR_NIVELES];
    uint32_t perdidas;             /* filas que no se pudieron leer a tiempo */
};

typedef void (*car_dato)(void *ctx, const char *fila);

enum ent_final car_prueba(const struct arr_sistema *s, const struct ent_piezas *p, car_dato dato, struct car_medida *m);

/* salida.c */
int car_saca(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms); /* 1 = el puntero, devuelto */
void car_estado(const struct arr_sistema *s, struct ng_shared *n);

/* juzga.c */
void car_suma(struct car_medida *m, const struct car_fila *antes, const struct car_fila *esta, uint32_t en_tramo, double ticks_ms);
int car_sobra(const struct car_cuenta *sin, const struct car_cuenta *con);   /* 1 = retrasa demasiado: quitarla */
int car_mayor_libre(const struct car_medida *m);                              /* nivel mas alto que no retrasa; -1 = faltan datos */

#endif
