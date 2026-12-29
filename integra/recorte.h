/* recorte.h - lo que la integracion pide de menos en la reserva de video del juego. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * compacto/bloque.h quita 592 MiB, pensados para un campo de movimiento entero (180 MiB de trabajo). El nucleo integrado lo lleva a la mitad y
 * gasta 46 (consola, 29 de diciembre), y al juego le faltaba lo que sobraba: llego a 5.605 de sus 5.644 MiB. Con 448 le quedan 5.788, 144 mas.
 * Lo de FGNG cabe con 312 (tests/host/presupuesto_test.c); el resto hasta 448 es para lo que el juego pida despues por su cuenta: 136 MiB, lo
 * mismo que antes con 592 y el campo entero (146).
 *
 * Se incluye delante de todo (-include, en el Makefile): asi cambia para este programa y los anteriores se quedan con el suyo. */
#ifndef INTEGRA_RECORTE_H
#define INTEGRA_RECORTE_H

#include "../compacto/bloque.h"
#undef CP_RECORTE
#define CP_RECORTE (448ull << 20)

#endif
