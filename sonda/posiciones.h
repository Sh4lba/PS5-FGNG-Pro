/* posiciones.h - lo que se sabe de los datos de GTA VI 01.003.000 (PPSA01547), desde donde esta cargado el juego.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   [C] la cabecera sin cifrar del eboot.bin original de la 01.003.000 (registros/paquete-original-cabeceras.log)
 *   [V] el ViceTuner del dueno, leidas en su consola
 *   [L] leidas en la consola por la sonda (registros/consola-20261229-sonda y -sonda2)
 * Todas son de datos: ninguna es del codigo del juego. Quien las use comprueba antes lo que contienen.
 */
#ifndef SONDA_POSICIONES_H
#define SONDA_POSICIONES_H

#define FIN_CODIGO   0x08ec8000u /* [C] */
#define RELRO_DESDE  0x09e24000u /* [C] */
#define RELRO_HASTA  0x0a348000u /* [C] */
#define FIN_DATOS    0x0e6ddb28u /* [C] */
#define FIN_PAGINA   0x0e6e0000u /* [C] redondeado a 16 KiB */

#define ESCALADOR_ACTIVO 0x0b32ac18u /* [L] */
#define ENTRADA_EJECUTAR 13u
#define EN_USO     0x0e4757d0u /* [L] */
#define MAXIMO     0x0e2d57f8u /* [L] */
#define ENCENDIDO  0x0e4757c8u /* [L] */
#define RECHAZADO  0x0e4757c0u /* [L] */
#define PRESUPUESTO 0x185c00000ull /* el de las otras dos versiones */
#define INTERVALO  0x0e2d76d4u /* [V] */
#define PASO       0x0aafdfe0u /* [V] */

/* los dos escaladores: su tabla de funciones y lo que tiene en la entrada de ejecutar (asi se reconoce la version) */
#define PSSR_OBJETO  0x0b32b650u /* [L] */
#define PSSR_TABLA   0x0a2a44f0u /* [V] */
#define PSSR_FUNCION 0x061f4d40u /* [V] */
#define TAA2U_OBJETO  0x0b32b890u /* [L] */
#define TAA2U_TABLA   0x0a2a4590u /* [V] */
#define TAA2U_FUNCION 0x061f8f40u /* [V] */

/* los punteros por los que el juego llama a las funciones de memoria del sistema */
#define ENLACE_ALLOC_MAIN   0x0a342338u /* [L] sceKernelAllocateMainDirectMemory */
#define ENLACE_ALLOC_DIRECT 0x0a342360u /* [L] sceKernelAllocateDirectMemory */
#define ENLACE_MAP_DIRECT   0x0a342370u /* [L] sceKernelMapDirectMemory */

/* libSceAmpr, por donde el juego entrega su reserva de video. Sus ocho enlaces de memoria van seguidos; se reconocen por
 * la distancia entre las funciones, sacada de la lista de funciones de la biblioteca en el firmware 14.23 de esta
 * consola. En el volcado de la sonda coinciden las 20 funciones de la biblioteca que usa el juego */
#define ENLACES_AMPR     0x0a343480u /* [L] el primero de los ocho */
#define ENLACE_AMPR_GIVE 0x0a3434b0u /* [L] sceAmprAmmGiveDirectMemory, el septimo */
#define AMPR_FUNCIONES   { 0x530, 0x540, 0x11f0, 0x12b0, 0x1490, 0x1530, 0x15c0, 0x15d0 }

/* El registro de pantallas y el cambio de imagen, cada uno entre los enlaces vecinos de su misma biblioteca. Se
 * reconocen como los de libSceAmpr, por la distancia entre las funciones; estas salen del volcado de la sonda, y valen
 * para el firmware 14.23 */
#define ENLACES_VIDEO    0x0a342ac8u /* [L] el primero de seis */
#define ENLACE_REGISTRO  0x0a342ad8u /* [L] el tercero */
#define VIDEO_FUNCIONES  { 0x121d0, 0x2bf0, 0x11630, 0x7340, 0x6200, 0x11110 }
#define ENLACES_CAMBIO   0x0a343750u /* [L] el primero de ocho */
#define ENLACE_CAMBIO    0x0a343770u /* [L] el quinto */
#define CAMBIO_FUNCIONES { 0x6ce0, 0x6d70, 0x70b0, 0x7bb0, 0x7af0, 0xd710, 0xd740, 0xd750 }

#endif
