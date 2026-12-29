/* sistema.h - lo que las herramientas de arranque piden a la consola (consola.h) o al juego simulado de las pruebas.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ARRANQUE_SISTEMA_H
#define ARRANQUE_SISTEMA_H

#include <stddef.h>
#include <stdint.h>

struct arr_sistema {
    int (*leer)(void *ctx, uint64_t dir, void *a, size_t n);           /* 0 = leidos todos */
    int (*escribir)(void *ctx, uint64_t dir, const void *de, size_t n); /* 0 = escritos y vueltos a leer iguales */
    uint64_t (*funcion)(void *ctx, const char *biblioteca, const char *nombre); /* solo con el juego parado */
    int (*parar)(void *ctx);                                            /* 0 = parado del todo */
    void (*seguir)(void *ctx);
    int (*ejecutable)(void *ctx, uint64_t dir, size_t n, int si);       /* 0 = cambiado y comprobado */
    int (*abierto)(void *ctx);
    void (*esperar)(void *ctx, unsigned ms);
    void (*linea)(void *ctx, const char *texto);
    void (*aviso)(void *ctx, const char *texto);
    void *ctx;
    uint64_t base;         /* donde esta cargado el juego */
    uint64_t memoria_fin;  /* toda la memoria directa de la consola */
    const uint8_t *pieza;
    uint32_t pieza_bytes;
};

#endif
