/* informe.h - la sonda de solo lectura: que hay en los DATOS de GTA VI 01.003.000 que FGNG necesitaria.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Todo lo que se mira esta por encima del final del codigo del juego. La sonda no lee el codigo, no escribe en el
 * juego, no lo detiene y no le envia ninguna senal: `struct sonda_sistema` no tiene ninguna funcion para hacerlo.
 */
#ifndef SONDA_INFORME_H
#define SONDA_INFORME_H

#include <stddef.h>
#include <stdint.h>

struct sonda_sistema {
    /* lee n bytes del juego en la posicion `en` (desde donde esta cargado): 0 = leidos */
    int (*leer)(void *ctx, uint64_t en, void *a, size_t n);
    /* la direccion de una funcion del sistema dentro del juego, 0 = no encontrada */
    uint64_t (*funcion)(void *ctx, const char *biblioteca, const char *nombre);
    int (*sigue)(void *ctx);                       /* 1 = el juego sigue abierto */
    void (*esperar)(void *ctx, unsigned ms);
    void (*linea)(void *ctx, const char *texto);   /* una linea del informe */
    void *ctx;
    uint64_t base;                                 /* donde esta cargado el juego */
};

/* lo que FGNG necesitaria de los datos: 1 = confirmado, 0 = no */
struct sonda_resultado {
    int version, registro, imagen, cola_libre, escalador, presupuesto;
};

/* 1 = [en, en + n) son datos del programa del juego, nunca su codigo */
int sonda_es_dato(uint64_t en, size_t n);
int sonda_informe(const struct sonda_sistema *s, struct sonda_resultado *r);

/* las zonas de datos que se guardan tal cual, para reconocer en el Mac lo que aqui no salga como se esperaba */
#define SONDA_ZONAS 4u
#define SONDA_ZONA_MAX 0x10000u
extern const struct sonda_zona {
    uint32_t en, bytes;
} sonda_zonas[SONDA_ZONAS];

#endif
