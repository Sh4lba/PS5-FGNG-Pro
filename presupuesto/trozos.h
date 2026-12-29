/* trozos.h - las partes de FGNG que piden memoria directa, sacadas de su codigo por tools/trozos_memoria.py.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PRESUPUESTO_TROZOS_H
#define PRESUPUESTO_TROZOS_H

#include <stdint.h>

struct ng_shared;
int trozo_nucleo(struct ng_shared *s);                /* la memoria de GPU del nucleo; 0 = tomada */
int trozo_movimiento(uint32_t w, uint32_t h);         /* el generador MOTION; 1 = tomada */
void trozo_movimiento_suelta(void);
void trozo_movimiento_olvida(void);                   /* otro arranque: como recien cargado */
uint64_t trozo_movimiento_fin(void);                  /* hasta donde usa lo tomado */
int trozo_interfaz(void);                             /* las mascaras de la interfaz del juego; 1 = tomada */
void trozo_interfaz_olvida(void);
int trozo_fsr3(uint32_t fotogramas);                  /* el generador FSR3; 0 = tomada */
void trozo_fsr3_olvida(void);
int trozo_efectos(uint64_t bytes, int64_t *fisica);   /* el efecto L3+R3, solo con otra resolucion; 0 = tomada */

#endif
