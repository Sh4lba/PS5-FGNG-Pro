/* bloque.h - lo que comparten la pieza que mide la GPU (pieza.c, dentro del juego) y el programa que la maneja (carga.c).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Esta en la memoria de la propia pieza. P = lo escribe el programa, con el juego parado; D = lo escribe la pieza. */
#ifndef CARGA_BLOQUE_H
#define CARGA_BLOQUE_H

#include <stdint.h>

#define CAR_MAGIA       0x31304752414347ffull
#define CAR_FILAS       4096u  /* a 30 imagenes por segundo, mas de dos minutos */
#define CAR_NIVELES     6u     /* el 0, sin carga */
#define CAR_VUELTAS_MAX 65536u
/* cambios de imagen seguidos con la misma carga: cuatro segundos. Con menos, el fotograma que el juego lleva de adelanto tapa una
 * carga que pasa de lo que hay libre (con 60, hasta 0,56 ms; lo ensena tests/host/carga_test.c) */
#define CAR_TRAMO       120u
#define CAR_LADO        512u   /* la imagen propia donde trabaja la carga */

enum car_fase { CAR_QUIETA, CAR_FIJA, CAR_MIDE };
enum car_error { CAR_BIEN, CAR_SIN_SITIO, CAR_GPU_CALLADA, CAR_LISTA_RARA };

/* un cambio de imagen del juego */
struct car_fila {
    volatile uint64_t numero;  /* 1, 2, 3...; se escribe lo ultimo */
    uint64_t reloj;            /* el contador del procesador al pedirlo */
    uint64_t gpu_antes;        /* el reloj de la GPU al acabar lo del juego */
    uint64_t gpu_despues;      /* y al acabar la carga */
    uint64_t mostradas;        /* imagenes que la consola ha mostrado hasta entonces */
    uint64_t mostrada_reloj;   /* y cuando fue la ultima */
    uint32_t tramo, nivel, vueltas, sin_hacer; /* sin_hacer: puntos de la muestra que la GPU no ha escrito */
};

struct car_datos {
    uint64_t magia;                          /* D */
    volatile uint32_t fase;                  /* P  enum car_fase */
    volatile uint32_t fija;                  /* P  vueltas con CAR_FIJA */
    volatile uint32_t vueltas[CAR_NIVELES];  /* P  las de cada nivel con CAR_MIDE */
    volatile uint32_t permitidos;            /* P  un bit por nivel: los que se quitan van sin carga */
    volatile uint32_t error;                 /* D  enum car_error: no se manda nada mas a la GPU */
    volatile uint64_t enviadas, hechas, saltadas; /* D  saltadas: la GPU tenia demasiadas pendientes */
    struct car_fila fila[CAR_FILAS];         /* D  la fila n esta en (n - 1) % CAR_FILAS */
};

/* El nivel de cada tramo: uno si y otro no van sin carga, para comparar cada carga con lo que tiene al lado; los demas se
 * turnan en un orden que cambia en cada ronda, para que no coincidan siempre con lo mismo del juego */
static inline uint32_t car_horario(uint32_t tramo)
{
    const uint32_t cargados = CAR_NIVELES - 1, q = tramo / 2, ronda = q / cargados, i = q % cargados;
    return tramo % 2 ? 1 + (i * (1 + ronda % (cargados - 1)) + ronda) % cargados : 0;
}

#endif
