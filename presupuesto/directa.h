/* directa.h - la memoria directa de la consola, simulada: 13.654 MiB repartidos por orden, el primer hueco que valga desde
 * abajo. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Lo que se le exige antes de creerlo: colocar las peticiones del juego en las mismas direcciones que la consola en las
 * dos pruebas de arranque del 29-dic (tests/host/presupuesto_test.c). Lo que no sabe: si el sistema real tiene mas
 * reglas de las que se vieron ese dia. */
#ifndef PRESUPUESTO_DIRECTA_H
#define PRESUPUESTO_DIRECTA_H

#include <stddef.h>
#include <stdint.h>

#define DIR_MIB   (1ull << 20)
#define DIR_TODO  (13654 * DIR_MIB)
#define DIR_NO_HAY ((int32_t)0x80020023) /* lo que la consola respondio al faltar sitio */
#define DIR_TROZOS 256u

struct dir_trozo {
    uint64_t en, bytes;
    int de_fgng;
    void *a_la_vista; /* en este ordenador */
};
struct directa {
    struct dir_trozo t[DIR_TROZOS]; /* por orden */
    unsigned n;
    uint64_t fgng, fgng_max, fisica_max;
    unsigned pedidas, puestas, malas; /* malas: devoluciones de algo que no estaba tomado asi */
    unsigned niega_pedir, niega_poner, sin_direccion; /* que peticion se niega, contando desde 1; 0 = ninguna */
    unsigned niega_desde; /* y todas a partir de esta */
    int ultimo_hueco; /* busca desde el ultimo hueco: en la consola solo se vio colocar en el del final, no cual elige */
};
extern struct directa directa;

void dir_empieza(void);
void dir_termina(void); /* quita lo que siga a la vista */
/* las del juego y las de sus gestores */
int32_t dir_juego(uint64_t bytes, uint64_t alineado, uint64_t *en);
/* las que FGNG llama, con sus argumentos */
int32_t dir_pide(int64_t desde, int64_t hasta, uint64_t bytes, uint64_t alineado, int32_t tipo, int64_t *fisica);
int32_t dir_pon(void **en, uint64_t bytes, int32_t permiso, int32_t modo, int64_t fisica, uint64_t alineado);
int32_t dir_quita(void *en, uint64_t bytes);
int32_t dir_devuelve(int64_t fisica, uint64_t bytes);
int32_t dir_libre(int64_t desde, int64_t hasta, uint64_t alineado, int64_t *en, uint64_t *bytes);
uint64_t dir_mayor(uint64_t alineado);
uint64_t dir_suma_libre(void);

#endif
