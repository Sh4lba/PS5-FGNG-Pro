/* busca.h - donde mirar: las paginas permitidas, los hilos de dibujo y la marca de cada fotograma.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CRONOLOGIA_BUSCA_H
#define CRONOLOGIA_BUSCA_H

#include "cronologia.h"
#include "../lectura/bloque.h"

enum cro_estado { CRO_BIEN, CRO_CERRADA, CRO_DESORDEN, CRO_FUNCION, CRO_SIN_LEER, CRO_ESTADOS };
extern const char *const cro_nombre_estado[CRO_ESTADOS];

struct cro_mapa {
    struct cro_zona zona[CRO_ZONAS_MAX];
    int zonas;
};

struct cro_marca {
    uint64_t dir;    /* la palabra del escalador que cambia una vez por fotograma */
    double por_s;
};

void cro_di(const struct cro_sistema *s, const char *f, ...) __attribute__((format(printf, 2, 3)));
int cro_actualiza_mapa(const struct cro_sistema *s, struct cro_mapa *m);
/* 1 = [en, en + n) se puede leer y no es codigo */
int cro_permitido(const struct cro_mapa *m, uint64_t en, size_t n);
int cro_lee(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t en, void *a, size_t n);
int cro_version(const struct cro_sistema *s, const struct cro_mapa *m);
enum cro_estado cro_mira_lista(const struct cro_sistema *s, const struct cro_mapa *m, uint64_t contexto, struct lec_lista *l);
/* los contextos con una lista de ordenes de verdad, de mas a menos vista; cuantos, o -1 si el juego va mas lento mientras
 * se busca (marca: su ritmo de antes) */
int cro_contextos(const struct cro_sistema *s, struct cro_mapa *m, const struct cro_marca *marca, uint64_t contexto[CRO_CONTEXTOS]);
int cro_busca_marca(const struct cro_sistema *s, const struct cro_mapa *m, struct cro_marca *marca);

#endif
