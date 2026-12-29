/* pantalla_vrr.h - la pantalla de 48 a 60 Hz con VRR, y la de 60 fijos, como se vio en la consola. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Con VRR un refresco dura de PV_CORTO a PV_LARGO: una imagen lista entre medias sale en el acto; si no llega ninguna a tiempo, la
 * pantalla repite la que tiene, y la siguiente espera a que esa repeticion dure PV_CORTO. `cada`: refrescos que una imagen esta como
 * minimo (2 en el juego a 30, 1 con FGNG). Con cada = 2 esto acierta lo que se midio en la consola (ritmo_vrr_test.c lo comprueba);
 * con cada = 1 es la misma regla, sin medir todavia. */
#ifndef PANTALLA_VRR_H
#define PANTALLA_VRR_H
#include <stdint.h>
#include <string.h>

#define PV_CORTO 16683333ull /* 59,94 Hz, en ns */
#define PV_LARGO 20860000ull /* 48 Hz: lo que mejor explica 2.937 imagenes de la consola. FGNG midio 20,87 (docs/ARCHITECTURE.md) */
#define PV_COLA  64u

struct pv_cambio { uint64_t listo; uint32_t fotograma; uint8_t real, del_hilo; };
struct pantalla {
    int vrr, cada;
    int estricta;      /* un sistema que respeta el orden en que se pidieron los cambios */
    uint64_t desde, refresco; /* cuando se vio la imagen que hay; cuando empezo su ultimo refresco */
    uint64_t vistas, repetidas; /* repetidas: refrescos hechos porque no llego otra a tiempo */
    struct pv_cambio cola[PV_COLA];
    unsigned n;
    void (*ve)(uint64_t cuando, const struct pv_cambio *c);
};

/* cuando se ve un cambio que esta listo en `listo`; *repite: refrescos repetidos mientras se espera */
static inline uint64_t pv_cuando(const struct pantalla *p, uint64_t listo, uint64_t *refresco, unsigned *repite)
{
    uint64_t r = p->desde + (uint64_t)(p->cada - 1) * PV_CORTO; /* su ultimo refresco obligado */
    if (r < p->refresco)
        r = p->refresco;
    if (!p->vistas)
        return *refresco = listo;
    if (!p->vrr) { /* solo en un refresco de los de siempre */
        const uint64_t antes = listo > r + PV_CORTO ? listo : r + PV_CORTO, k = (antes - r + PV_CORTO - 1) / PV_CORTO;
        *repite = (unsigned)k - 1;
        return *refresco = r + k * PV_CORTO;
    }
    for (; listo > r + PV_LARGO; (*repite)++)
        r += PV_LARGO;
    return *refresco = listo > r + PV_CORTO ? listo : r + PV_CORTO;
}

static inline void pv_hasta(struct pantalla *p, uint64_t ahora)
{
    while (p->n) {
        uint64_t r;
        unsigned repite = 0;
        const uint64_t t = pv_cuando(p, p->cola[0].listo, &r, &repite);
        if (t > ahora)
            return;
        const struct pv_cambio c = p->cola[0];
        memmove(p->cola, p->cola + 1, --p->n * sizeof *p->cola);
        p->desde = p->refresco = t, p->vistas++, p->repetidas += repite;
        p->ve(t, &c);
    }
}

/* un cambio del hilo sale antes que los que la GPU aun no ha alcanzado, salvo en un sistema estricto */
static inline int pv_pide(struct pantalla *p, uint64_t ahora, struct pv_cambio c)
{
    if (p->n == PV_COLA)
        return -1;
    unsigned i = p->n++;
    for (; c.del_hilo && !p->estricta && i && p->cola[i - 1].listo > ahora; i--)
        p->cola[i] = p->cola[i - 1];
    p->cola[i] = c;
    return 0;
}
#endif
