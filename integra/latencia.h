/* latencia.h - lo que tarda un fotograma del juego desde que lo entrega (su cambio de imagen) hasta que se ve, medido por el nucleo
 * integrado. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * tools/nucleo_integrado.py lo pone al final de struct ng_pace_report, en la memoria del nucleo; el cargador lo lee ahi. No dice nada de lo
 * que pasa antes de la entrega: del mando a la imagen hay mas. Sirve para comparar, en la misma partida, con y sin generacion. Tiempos en
 * microsegundos. Un escritor por campo: T el hilo del reparto, C el nucleo en el cambio de imagen */
#ifndef INTEGRA_LATENCIA_H
#define INTEGRA_LATENCIA_H

#include <stdint.h>

struct int_latencia {
    volatile uint64_t con_us;   /* T  generando, con los cambios repartidos: la suma */
    volatile uint64_t lista_us; /* C  generando, con los dos cambios en la lista del juego (cuando va justo a 30) */
    volatile uint64_t sin_us;   /* C  en pausa */
    volatile uint32_t con_n, con_max_us;     /* T */
    volatile uint32_t lista_n, lista_max_us; /* C */
    volatile uint32_t sin_n, sin_max_us;     /* C */
    volatile uint32_t dudas; /* C  cambios vistos cuya pantalla no era la del fotograma que tocaba: no se cuentan */
    volatile uint32_t nada;
};

#endif
