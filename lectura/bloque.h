/* bloque.h - lo que comparten el programa que lee las imagenes y su pieza dentro del juego.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La lectura no genera fotogramas ni cambia lo que se ve. Averigua si el escalador de GTA VI 01.003.000 recibe el color,
 * la profundidad y el movimiento donde FGNG los busca (core/applystub.c), y como describe el juego sus pantallas.
 *
 * Todo va en la cola de datos del juego (9.432 bytes que el juego no usa, sonda/posiciones.h): cuatro copias de la
 * pieza, una por cada funcion interceptada, y despues este bloque.
 */
#ifndef LECTURA_BLOQUE_H
#define LECTURA_BLOQUE_H

#include <stdint.h>

#define LEC_MAGIA     0x314152555443454cull /* "LECTURA1" */
#define LEC_MARCA     0x5a5a4543544c415aull /* la pieza lleva este numero donde el programa pone su gancho */
#define LEC_PIEZA_MAX 0x200u

/* donde va cada cosa, desde donde esta cargado el juego */
#define LEC_PIEZAS_EN 0x0e6ddc00u
#define LEC_BLOQUE_EN 0x0e6de400u
#define LEC_BLOQUE_MAX 0x1c00u

#define LEC_ARGUMENTOS 8u  /* el registro de pantallas tiene ocho; los demas, seis o menos */
#define LEC_COPIAS     2u
#define LEC_COPIA_MAX  0x60u

/* el hilo de dibujo guarda la direccion de su contexto a esta distancia de su puntero de hilo (core/applystub.c) */
#define LEC_CONTEXTO 0x28u

enum lec_ganchos {
    LEC_PSSR,      /* el escalador PSSR: (?, objeto, ENTRADA, ...) una vez por fotograma */
    LEC_TAA2U,     /* el otro escalador, por si es el que se usa */
    LEC_REGISTRO,  /* el registro de pantallas: (pantalla, conjunto, primera, LISTA, cuantas, ATRIBUTO, ?, ?) */
    LEC_CAMBIO,    /* el cambio de imagen */
    LEC_GANCHOS
};

/* una llamada del juego. numero: 0 = se esta escribiendo, si no, que llamada es (la primera es la 1) */
struct lec_nota {
    volatile uint64_t numero;
    volatile uint64_t contexto; /* del hilo, solo si el gancho lo pide */
    volatile uint64_t arg[LEC_ARGUMENTOS];
    volatile uint64_t copia[LEC_COPIAS][LEC_COPIA_MAX / 8];
};

struct lec_gancho {
    /* del programa */
    uint64_t original; /* la funcion del juego o del sistema */
    uint64_t notas;    /* la direccion de su primera nota en el juego */
    uint32_t mascara;  /* cuantas notas tiene, menos una (potencia de dos): se reescriben por turno */
    uint32_t contexto; /* 1 = anota tambien el contexto del hilo */
    struct {
        uint32_t arg, bytes; /* copia tantos bytes de donde apunta ese argumento; 0 = ninguno */
    } copia[LEC_COPIAS];
    /* de la pieza */
    volatile uint32_t llamadas;
    uint32_t hueco;
};

#define LEC_NOTAS_ESCALADOR 8u
#define LEC_NOTAS_OTRAS     4u
#define LEC_NOTAS           (2 * LEC_NOTAS_ESCALADOR + 2 * LEC_NOTAS_OTRAS)

struct lec_bloque {
    uint64_t magia;
    struct lec_gancho gancho[LEC_GANCHOS];
    struct lec_nota nota[LEC_NOTAS];
};

_Static_assert(sizeof(struct lec_bloque) <= LEC_BLOQUE_MAX, "el bloque no cabe en la cola de datos");
_Static_assert(LEC_PIEZAS_EN + LEC_GANCHOS * LEC_PIEZA_MAX <= LEC_BLOQUE_EN, "las piezas pisan el bloque");
_Static_assert(LEC_BLOQUE_EN + LEC_BLOQUE_MAX <= 0x0e6e0000u, "el bloque se sale de la cola de datos");

#endif
