/* bloque.h - lo que comparten el cargador y la unica pieza que FGNG necesita en el hueco del juego para 30 -> 60.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * FGNG 1.0.0 pone cuatro piezas en el hueco del codigo del juego: la de arranque, la del cambio de imagen, la del
 * escalador y la del mando. Solo la de arranque tiene que correr antes de que FGNG tenga memoria suya. Si esa misma
 * pieza toma tambien la memoria del nucleo, las otras pueden vivir alli: el cargador copia el nucleo, lo hace ejecutable
 * y despues apunta a el los punteros del cambio de imagen y del escalador. Hasta ese momento el juego los llama como
 * siempre, sin pasar por FGNG.
 *
 * El bloque empieza por el de FGNG (common/ng_launch.h), sin cambiarlo y en su sitio de siempre: su nucleo lo lee como
 * hasta ahora. Detras vienen otros bloques de FGNG (el primero, el del mando, a 24 bytes), que no se tocan; lo propio de
 * esta pieza va despues de los 4 KiB de datos compartidos.
 */
#ifndef COMPACTO_BLOQUE_H
#define COMPACTO_BLOQUE_H

#include <stddef.h>

#include "../common/ng_launch.h"

#define CP_MARCA 0x5a5a4f544341505aull /* la pieza lleva este numero donde el cargador pone la direccion del bloque */

/* las dos entradas de la pieza, desde su principio */
#define CP_ENTRADA_REGISTRO 0u /* por donde el juego registra sus pantallas */
#define CP_ENTRADA_RESERVA  8u /* por donde entrega su reserva de video (sceAmprAmmGiveDirectMemory) */

/* Lo que se pide de menos en la reserva de video de 6.236 MiB. FGNG necesita, con el juego a 2560 x 1440: sus seis bloques
 * (191,25 MiB), el nucleo (0,625), su memoria de GPU (2), la de trabajo del movimiento (180, core/motion.c, work_take), las
 * mascaras de la interfaz (8, core/ui.c, ui_take) y 64 que ese mismo codigo exige que queden libres, todo seguido: 446 en la
 * simulacion (tests/host/presupuesto_test.c). Con los 448 que se propusieron antes cabe si FGNG empieza ya a 2560 x 1440; si
 * empieza a menos, las mascaras le cierran el paso al subir. 592 es el menor probado en el que eso no pasa, y le deja al juego
 * 5.644 MiB, 754 mas que el maximo medido en la consola. En las versiones que admite, FGNG libera 1.024 (games/gta6/game.c) */
#define CP_RECORTE (592ull << 20)

#define CP_COMPARTIDO 0x1000u /* lo que ocupan los datos compartidos de FGNG (loader/games.c, shared_bytes) */

struct cp_bloque {
    struct ng_launch l; /* a NG_LAUNCH_OFFSET del principio de los datos compartidos */
    uint8_t de_fgng[CP_COMPARTIDO - NG_LAUNCH_OFFSET - sizeof(struct ng_launch)]; /* de otros: la pieza no lo toca */
    /* del cargador */
    uint64_t fn_reserva;               /* la funcion del sistema */
    uint64_t reserva_min, reserva_max; /* se reconoce por su tamano */
    uint64_t recorte;                  /* lo que se pide de menos: es de donde sale la memoria de FGNG */
    uint64_t nucleo_bytes;             /* memoria para el nucleo de FGNG; 0 = no se toma */
    /* de la pieza */
    volatile uint32_t reservas, recortadas;
    volatile int32_t recorte_rc;       /* por que se nego la recortada; entonces se pide la entera */
    volatile int32_t nucleo_rc;
    volatile uint64_t nucleo_en, nucleo_fisica; /* 0 = no se tomo */
};
_Static_assert(NG_LAUNCH_OFFSET + offsetof(struct cp_bloque, fn_reserva) == CP_COMPARTIDO, "lo propio pisa los datos de FGNG");

#define CP_DATOS (NG_LAUNCH_OFFSET + sizeof(struct cp_bloque)) /* los datos compartidos de FGNG y lo propio */

#endif
