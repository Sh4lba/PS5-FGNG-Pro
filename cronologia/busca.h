/* busca.h - donde mirar: las paginas permitidas, los hilos del juego y la marca de cada fotograma.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CRONOLOGIA_BUSCA_H
#define CRONOLOGIA_BUSCA_H

#include "cronologia.h"
#include "../lectura/bloque.h"

/* del contexto se lee de una vez desde el aviso hasta el final de la lista. El aviso (core/motion.c, CONTEXT_CHANGED) es
 * un byte que el juego pone alrededor del escalador: dice de que hilo es */
#define CRO_AVISO_EN 0x12124u
#define CRO_VISTA_EN 0x12120u
#define CRO_VISTA_N  (LEC_LISTA_EN - CRO_VISTA_EN + (uint32_t)sizeof(struct lec_lista))

enum cro_estado { CRO_BIEN, CRO_CERRADA, CRO_DESORDEN, CRO_FUNCION, CRO_SIN_CONTEXTO, CRO_SIN_LEER, CRO_ESTADOS };
extern const char *const cro_nombre_estado[CRO_ESTADOS];

struct cro_mapa {
    struct cro_zona zona[CRO_ZONAS_MAX];
    int zonas;
};

struct cro_marca {
    uint64_t dir;    /* la palabra del escalador que cambia una vez por fotograma */
    double por_s;
    int contador;    /* suma uno cada vez */
};

/* el bloque de un hilo: su direccion es fija mientras el hilo vive; la de su contexto, que esta en el, puede cambiar */
struct cro_hilo {
    uint64_t bloque;
    uint32_t numero; /* el del sistema; 0 = no lo reconoce */
    char nombre[20];
};
struct cro_hilos {
    struct cro_hilo h[CRO_HILOS_MAX];
    uint32_t n, numerados, sobran;
};

/* lo que se ve de un hilo en una mirada */
struct cro_vista {
    enum cro_estado estado;
    uint64_t contexto, bytes; /* escritos en la lista */
    int aviso;
};

void cro_di(const struct cro_sistema *s, const char *f, ...) __attribute__((format(printf, 2, 3)));
int cro_actualiza_mapa(const struct cro_sistema *s, struct cro_mapa *m);
/* 1 = [en, en + n) se puede leer, y no es codigo ni de la GPU */
int cro_permitido(const struct cro_mapa *m, uint64_t en, size_t n);
int cro_lee(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t en, void *a, size_t n);
int cro_version(const struct cro_sistema *s, const struct cro_mapa *m);
struct cro_vista cro_mira(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t bloque);
int cro_busca_marca(const struct cro_sistema *s, const struct cro_mapa *m, struct cro_marca *marca);

/* hilos.c: los bloques de los hilos del juego. -1 = el juego va mas lento mientras se busca */
int cro_busca_hilos(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, struct cro_hilos *h);
/* elige.c: los que dibujan cuando cambia el fotograma, los mejores primero; cuantos, o -1 como arriba */
int cro_elige(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, struct cro_hilos *h,
              uint64_t bloque[CRO_CONTEXTOS], double *al_cambiar);

/* El ritmo del juego mientras se busca. Con la marca quieta (un menu, una carga) no se juzga. -1 = dos ventanas lentas */
struct cro_guardia {
    uint64_t desde;
    uint32_t valor, cambios, lentas;
};
int cro_vigila(const struct cro_sistema *s, const struct cro_mapa *m, const struct cro_marca *marca, struct cro_guardia *g);

#endif
