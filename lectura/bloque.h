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

#define LEC_MAGIA     0x324152555443454cull /* "LECTURA2" */
#define LEC_MARCA     0x5a5a4543544c415aull /* la pieza lleva este numero donde el programa pone su gancho */
#define LEC_PIEZA_MAX 0x340u

/* donde va cada cosa, desde donde esta cargado el juego */
#define LEC_PIEZAS_EN 0x0e6ddb40u
#define LEC_BLOQUE_EN 0x0e6de840u
#define LEC_BLOQUE_MAX 0x17c0u

#define LEC_ARGUMENTOS 8u  /* el registro de pantallas tiene ocho; los demas, seis o menos */
#define LEC_COPIAS     2u
#define LEC_COPIA_MAX  0x60u

/* el hilo de dibujo guarda la direccion de su contexto a esta distancia de su puntero de hilo (core/applystub.c) */
#define LEC_CONTEXTO 0x28u

/* La lista de ordenes del hilo de dibujo, en su contexto (core/motion.c, struct thread_cb y CONTEXT_CB). FGNG la mira en
 * el propio hilo, nada mas volver la funcion del escalador. La primera lectura la miraba desde fuera, hasta un fotograma
 * despues, y solo la vio valida en 95 de 679 muestras: por eso ahora la mira la pieza, antes y despues de esa funcion.
 * La pieza no sigue un contexto hasta que el programa ha comprobado desde fuera que se puede leer */
#define LEC_LISTA_EN 0x12610u
struct lec_lista {
    uint64_t fondo, techo, sube, baja, crece, crece_arg, reserva; /* reserva: 32 bits, y 32 de relleno */
};
#define LEC_LISTA_PALABRAS (sizeof(struct lec_lista) / 8)
enum { LEC_ANTES, LEC_DESPUES, LEC_VECES };
#define LEC_CONTEXTOS 16u /* contextos distintos que se admiten: el juego puede repartir el dibujo entre varios hilos */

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
    /* del hilo, solo si el gancho lo pide. FGNG lo lee despues de la funcion del juego: se lee otra vez, por si cambia */
    volatile uint64_t contexto[LEC_VECES];
    volatile uint64_t arg[LEC_ARGUMENTOS];
    volatile uint64_t copia[LEC_COPIAS][LEC_COPIA_MAX / 8];
    volatile uint64_t reloj[LEC_VECES]; /* el contador del procesador, antes y despues de la funcion del juego */
    volatile uint64_t mirada[LEC_VECES]; /* 1 = la lista se ha leido; 0 = su contexto no estaba comprobado, y va a cero */
    volatile uint64_t lista[LEC_VECES][LEC_LISTA_PALABRAS];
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
    volatile uint64_t comprobado[LEC_CONTEXTOS]; /* contextos que se pueden leer; 0 = ninguno */
    /* de la pieza */
    volatile uint32_t llamadas;
    volatile uint32_t miradas[LEC_VECES]; /* llamadas con la lista leida dentro */
    volatile uint32_t bien[LEC_VECES];    /* cuantas de ellas cumplen lo que FGNG exige (core/motion.c, after_apply) */
    volatile uint32_t cambios;            /* llamadas que acaban con otro contexto */
};

#define LEC_NOTAS_ESCALADOR 4u
#define LEC_NOTAS_OTRAS     2u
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
