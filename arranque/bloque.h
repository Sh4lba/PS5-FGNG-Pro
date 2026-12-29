/* bloque.h - lo que comparten el cargador de la prueba de arranque y su pieza dentro del juego.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La prueba no genera fotogramas. Averigua si GTA VI 01.003.000 arranca y funciona con 256 MiB menos en su reserva de
 * video, que es de donde saldria la memoria de FGNG, y toma con ellos los seis bloques que FGNG necesitaria.
 *
 * Todo cabe en la cola de datos del juego (9.432 bytes que el juego no usa): cuatro copias de la pieza, una por cada
 * funcion interceptada, y despues este bloque.
 */
#ifndef ARRANQUE_BLOQUE_H
#define ARRANQUE_BLOQUE_H

#include <stdint.h>

#define ARR_MIB 0x100000ull

#define ARR_MAGIA     0x4555514e41525241ull /* "ARRANQUE" */
#define ARR_MARCA     0x5a5a41525247415aull /* la pieza lleva este numero donde el cargador pone su gancho */
#define ARR_PIEZA_MAX 0x400u

/* donde va cada cosa, desde donde esta cargado el juego */
#define ARR_PIEZAS_EN 0x0e6ddc00u
#define ARR_BLOQUE_EN 0x0e6df000u

/* La reserva de video: 6.236 MiB en las otras versiones, y un hueco de 6.241,6 MiB en el mapa de esta. Ninguna otra
 * peticion del juego se acerca: sus zonas mayores son de 3.116 MiB */
#define ARR_RESERVA_MIN (6000 * ARR_MIB)
#define ARR_RESERVA_MAX (6400 * ARR_MIB)
#define ARR_RECORTE     (256 * ARR_MIB)

/* los seis bloques de FGNG (common/ng_launch.h, games/gta6: display_bytes) */
#define ARR_BLOQUES      6u
#define ARR_BLOQUE_BYTES 33423360ull

#define ARR_ARGUMENTOS 6u
#define ARR_PETICIONES 40u

enum arr_ganchos {
    ARR_ALLOC_DIRECT, /* sceKernelAllocateDirectMemory(desde, hasta, BYTES, alineado, tipo, *fisica) */
    ARR_ALLOC_MAIN,   /* sceKernelAllocateMainDirectMemory(BYTES, alineado, tipo, *fisica) */
    ARR_AMPR_GIVE,    /* sceAmprAmmGiveDirectMemory(desde, hasta, BYTES, alineado, uso, *fisica) */
    ARR_MAP_DIRECT,   /* sceKernelMapDirectMemory(**en, BYTES, permisos, modo, fisica, alineado) */
    ARR_GANCHOS
};

struct arr_gancho {
    uint64_t bloque;    /* la direccion de struct arr_bloque en el juego */
    uint64_t original;  /* la funcion del sistema; 0 = no interceptada */
    uint64_t anota_min; /* las peticiones menores pasan sin mas */
    uint32_t arg_bytes, arg_salida; /* que argumento es el tamano y cual el puntero del resultado */
    uint32_t mapea;     /* 1 = no pide memoria, la pone a la vista */
    uint32_t llamadas;
};

struct arr_peticion {
    uint64_t pedido, dado, resultado; /* bytes pedidos, bytes dados, y lo que el sistema dejo en el puntero */
    uint32_t gancho;
    int32_t rc;
};

struct arr_bloque {
    uint64_t magia;
    /* del cargador */
    uint64_t reserva_min, reserva_max, recorte;
    uint64_t fn_alloc, fn_map, fn_unmap, fn_release;
    uint64_t memoria_fin, bloque_bytes;
    /* de la pieza */
    uint32_t reservas;    /* veces que el juego ha pedido su reserva */
    uint32_t recortadas;  /* de ellas, las concedidas con el recorte */
    int32_t recorte_rc;   /* por que se nego la recortada (se pide entonces la entera) */
    uint32_t tomando;     /* los bloques se toman una sola vez */
    uint32_t bloques;     /* tomados, a la vista y comprobados: ARR_BLOQUES o 0 */
    int32_t bloques_rc;
    uint32_t terminado;   /* 1 = se ha acabado de tomar los bloques, bien o mal */
    uint32_t anotadas;
    uint64_t bloque_en[ARR_BLOQUES], bloque_fisica[ARR_BLOQUES];
    struct arr_gancho gancho[ARR_GANCHOS];
    struct arr_peticion peticion[ARR_PETICIONES];
};

_Static_assert(sizeof(struct arr_bloque) <= 0x1000, "el bloque no cabe en la cola de datos");
_Static_assert(ARR_PIEZAS_EN + ARR_GANCHOS * ARR_PIEZA_MAX <= ARR_BLOQUE_EN, "las piezas pisan el bloque");

#endif
