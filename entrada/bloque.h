/* bloque.h - donde va cada cosa en la cola de datos del juego (9.432 bytes que no usa) durante la prueba de entrada.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Dos piezas y los datos de FGNG con el orden de siempre (common/ng_spare.h): su nucleo los busca por su distancia al
 * principio. Entre las piezas y los datos quedan 768 bytes libres para la del escalador, que esta prueba no necesita.
 */
#ifndef ENTRADA_BLOQUE_H
#define ENTRADA_BLOQUE_H

#include "../common/ng_abi.h"
#include "../common/ng_inject.h"
#include "../compacto/bloque.h"
#include "../sonda/posiciones.h"

/* desde donde esta cargado el juego */
#define ENT_LANZA_EN  0x0e6ddb40u /* la pieza unica de arranque (compacto/lanza.c) */
#define ENT_LANZA_MAX 0x500u
#define ENT_LANZA_MARCAS 2u /* lleva la direccion de sus datos dos veces, una por entrada; la del cambio de imagen, una */
#define ENT_GIRO_EN   0x0e6de040u /* la del cambio de imagen de FGNG (core/stub.c), sin cambios */
#define ENT_GIRO_MAX  0x840u
#define ENT_DATOS_EN  0x0e6deb80u /* struct ng_shared, struct ng_launch y lo de compacto/bloque.h */
#define ENT_LANZAMIENTO_EN (ENT_DATOS_EN + NG_LAUNCH_OFFSET)

_Static_assert(ENT_LANZA_EN >= FIN_DATOS && ENT_LANZA_EN + ENT_LANZA_MAX <= ENT_GIRO_EN, "la primera pieza");
_Static_assert(ENT_GIRO_EN + ENT_GIRO_MAX <= ENT_DATOS_EN, "la segunda pieza");
_Static_assert(ENT_DATOS_EN + CP_DATOS <= FIN_PAGINA && ENT_DATOS_EN % 8 == 0, "los datos");

#define ENT_MIB          0x100000ull
#define ENT_RESERVA_MIB  6236u
#define ENT_BLOQUE_BYTES 33423360ull /* una pantalla de 3840 x 2160 (games/gta6: display_bytes) */
#define ENT_NUCLEO_ALIN  0x20000u    /* como la pide compacto/lanza.c */
#define ENT_FORMATO_10   0x81u       /* pantallas de 10 bits, las que registra este juego en esta consola */

/* Lo que FGNG necesitaria libre y seguido para el movimiento a 2560 x 1440: su zona de trabajo, las mascaras y el margen
 * que exige dejar (compacto/bloque.h) */
#define ENT_MOVIMIENTO_MIB (180u + 8u + 64u)

#endif
