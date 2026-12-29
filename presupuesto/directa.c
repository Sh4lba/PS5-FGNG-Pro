/* directa.c - ver directa.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "directa.h"

#include <string.h>
#include <sys/mman.h>

struct directa directa;
#define D (&directa)

void dir_termina(void)
{
    for (unsigned i = 0; i < D->n; i++)
        if (D->t[i].a_la_vista)
            munmap(D->t[i].a_la_vista, D->t[i].bytes);
}

void dir_empieza(void)
{
    dir_termina();
    memset(D, 0, sizeof *D);
}

static uint64_t sube(uint64_t v, uint64_t a)
{
    return a ? (v + a - 1) / a * a : v;
}

/* el hueco i va antes del trozo i; el ultimo, hasta el final */
static void hueco(unsigned i, uint64_t *desde, uint64_t *hasta)
{
    *desde = i ? D->t[i - 1].en + D->t[i - 1].bytes : 0;
    *hasta = i < D->n ? D->t[i].en : DIR_TODO;
}

static int32_t coloca(uint64_t bytes, uint64_t alineado, int de_fgng, uint64_t *en)
{
    if (!bytes || bytes % 0x4000 || D->n == DIR_TROZOS)
        return (int32_t)0x80020016;
    for (unsigned k = 0; k <= D->n; k++) {
        const unsigned i = D->ultimo_hueco ? D->n - k : k;
        uint64_t desde, hasta;
        hueco(i, &desde, &hasta);
        const uint64_t a = sube(desde, alineado);
        if (a >= hasta || hasta - a < bytes)
            continue;
        memmove(&D->t[i + 1], &D->t[i], (D->n - i) * sizeof D->t[0]);
        D->t[i] = (struct dir_trozo){ a, bytes, de_fgng, 0 };
        D->n++;
        *en = a;
        if (de_fgng && (D->fgng += bytes) > D->fgng_max)
            D->fgng_max = D->fgng;
        const uint64_t tomada = DIR_TODO - dir_suma_libre();
        if (tomada > D->fisica_max)
            D->fisica_max = tomada;
        return 0;
    }
    return DIR_NO_HAY;
}

int32_t dir_juego(uint64_t bytes, uint64_t alineado, uint64_t *en)
{
    return coloca(bytes, alineado, 0, en);
}

int32_t dir_pide(int64_t desde, int64_t hasta, uint64_t bytes, uint64_t alineado, int32_t tipo, int64_t *fisica)
{
    uint64_t en = 0;
    (void)tipo;
    const unsigned esta = ++D->pedidas;
    if (desde != 0 || (uint64_t)hasta != DIR_TODO || esta == D->niega_pedir || (D->niega_desde && esta >= D->niega_desde))
        return DIR_NO_HAY;
    const int32_t rc = coloca(bytes, alineado, 1, &en);
    if (rc == 0)
        *fisica = (int64_t)en;
    return rc;
}

static struct dir_trozo *de(uint64_t fisica, uint64_t bytes)
{
    for (unsigned i = 0; i < D->n; i++)
        if (D->t[i].en == fisica && D->t[i].bytes == bytes)
            return &D->t[i];
    return 0;
}

int32_t dir_pon(void **en, uint64_t bytes, int32_t permiso, int32_t modo, int64_t fisica, uint64_t alineado)
{
    (void)permiso, (void)modo, (void)alineado;
    struct dir_trozo *t = de((uint64_t)fisica, bytes);
    const unsigned esta = ++D->puestas;
    if (!t || t->a_la_vista || esta == D->niega_poner)
        return (int32_t)0x80020016;
    if (esta == D->sin_direccion) {
        *en = 0;
        return 0;
    }
    void *a = mmap(0, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (a == MAP_FAILED)
        return (int32_t)0x8002000c;
    *en = t->a_la_vista = a;
    return 0;
}

int32_t dir_quita(void *en, uint64_t bytes)
{
    for (unsigned i = 0; i < D->n; i++)
        if (en && D->t[i].a_la_vista == en && D->t[i].bytes == bytes) {
            D->t[i].a_la_vista = 0;
            return munmap(en, bytes);
        }
    D->malas++;
    return (int32_t)0x80020016;
}

int32_t dir_devuelve(int64_t fisica, uint64_t bytes)
{
    struct dir_trozo *t = de((uint64_t)fisica, bytes);
    if (!t || t->a_la_vista || !t->de_fgng) {
        D->malas++;
        return (int32_t)0x80020016;
    }
    D->fgng -= bytes;
    D->n--;
    memmove(t, t + 1, (size_t)(&D->t[D->n] - t) * sizeof *t);
    return 0;
}

int32_t dir_libre(int64_t desde, int64_t hasta, uint64_t alineado, int64_t *en, uint64_t *bytes)
{
    (void)desde, (void)hasta;
    *bytes = 0;
    for (unsigned i = 0; i <= D->n; i++) {
        uint64_t a, b;
        hueco(i, &a, &b);
        a = sube(a, alineado);
        if (a < b && b - a > *bytes)
            *bytes = b - a, *en = (int64_t)a;
    }
    return *bytes ? 0 : (int32_t)0x8002000c;
}

uint64_t dir_mayor(uint64_t alineado)
{
    int64_t en;
    uint64_t bytes;
    dir_libre(0, 0, alineado, &en, &bytes);
    return bytes;
}

uint64_t dir_suma_libre(void)
{
    uint64_t s = DIR_TODO;
    for (unsigned i = 0; i < D->n; i++)
        s -= D->t[i].bytes;
    return s;
}
