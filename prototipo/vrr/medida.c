/* medida.c - ver medida.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "medida.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define VISTAS_MAX 1024u
#define CUADRO     32u
#define MAL_DB     20.0
#define MARGEN     1.02 /* una imagen que dura el refresco mas largo aun no es una repetida */
#define NADA_DB    99.0

static int compara(const void *a, const void *b)
{
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

double medida_percentil(double *v, uint32_t n, double p)
{
    if (!n)
        return -1.0;
    qsort(v, n, sizeof *v, compara);
    return v[(uint32_t)(p * (n - 1u) + 0.5)];
}

/* la pantalla da la hora de cada cambio por su reloj; esto es lo que hay que sumarle para tener la del programa. Cada cambio se ve un
 * poco tarde, unos mas que otros: el que menos es el que vale */
static double desfase(const struct cuenta_vista *v, uint32_t n)
{
    double menor = INFINITY;
    for (uint32_t i = 0; i < n; i++)
        menor = fmin(menor, (double)v[i].seen_ns - (double)v[i].ns);
    return menor;
}

static const struct medida_fotograma *busca(const struct medida_fotograma *f, uint32_t n, uint32_t momento)
{
    for (uint32_t i = 0; i < n; i++)
        if (f[i].momento == momento)
            return &f[i];
    return NULL;
}

static void pasos(struct medida *m, const struct cuenta_vista *v, uint32_t n, double largo_ms)
{
    static double paso[VISTAS_MAX], aparte[VISTAS_MAX];
    double generado = 0.0, real = 0.0, cuadrados = 0.0;
    uint32_t generados = 0;
    m->media = (double)(v[n - 1].ns - v[0].ns) / 1e6 / (n - 1u);
    for (uint32_t i = 1; i < n; i++) {
        const double ms = (double)(v[i].ns - v[i - 1].ns) / 1e6, escena = ((double)v[i].momento - (double)v[i - 1].momento) / 1e3;
        paso[i - 1] = ms, aparte[i - 1] = fabs(ms - escena);
        m->tiron += aparte[i - 1] / (n - 1u);
        cuadrados += (ms - m->media) * (ms - m->media);
        m->repetidas += ms > largo_ms * MARGEN;
        m->desorden += v[i].momento <= v[i - 1].momento;
        generados += v[i].generado != 0;
        *(v[i].generado ? &generado : &real) += ms;
    }
    m->cambios = n - 1u, m->segundos = m->media * m->cambios / 1e3;
    m->mostrados = m->cambios / m->segundos, m->generados = generados / m->segundos, m->reales = (m->cambios - generados) / m->segundos;
    m->antes_generado = generados ? generado / generados : 0.0, m->antes_real = real / (m->cambios - generados);
    m->desvio = sqrt(cuadrados / m->cambios);
    m->minimo = medida_percentil(paso, m->cambios, 0.0), m->p99 = medida_percentil(paso, m->cambios, 0.99);
    m->maximo = medida_percentil(paso, m->cambios, 1.0), m->tiron95 = medida_percentil(aparte, m->cambios, 0.95);
}

static void esperas(struct medida *m, const struct cuenta_vista *v, uint32_t n, const struct medida_fotograma *f, uint32_t fotogramas)
{
    static double ms[VISTAS_MAX];
    const double suma = desfase(v, n);
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        const struct medida_fotograma *const suyo = v[i].generado ? NULL : busca(f, fotogramas, v[i].momento);
        if (suyo)
            ms[k++] = ((double)v[i].ns + suma - (double)suyo->empieza) / 1e6;
    }
    m->espera = medida_percentil(ms, k, 0.5), m->espera95 = medida_percentil(ms, k, 0.95);
}

static void trabajo(struct medida *m, const struct medida_fotograma *f, uint32_t n)
{
    static double total[VISTAS_MAX];
    for (uint32_t i = 0; i < n && i < VISTAS_MAX; i++) {
        total[i] = 0.0;
        for (uint32_t g = 0; g < MEDIDA_GRUPOS; g++)
            total[i] += f[i].gpu_ms[g], m->gpu[g] += f[i].gpu_ms[g] / n;
        m->gpu_total += total[i] / n;
    }
    m->gpu_total95 = medida_percentil(total, n < VISTAS_MAX ? n : VISTAS_MAX, 0.95);
}

int medida_tramo(struct medida *m, const struct cuenta_muestra *muestras, uint32_t cuantas, uint32_t tramo, const struct medida_fotograma *f,
                 uint32_t fotogramas, double largo_ms)
{
    static struct cuenta_vista todas[VISTAS_MAX];
    memset(m, 0, sizeof *m);
    uint32_t n = cuenta_tramo(todas, VISTAS_MAX, muestras, cuantas, tramo, &m->propia), sobran = 0;
    if (fotogramas <= MEDIDA_ARRANQUE)
        return -1;
    while (sobran < n && todas[sobran].momento < f[MEDIDA_ARRANQUE].momento)
        sobran++;
    const struct cuenta_vista *const vistas = todas + sobran;
    n -= sobran;
    if (n < 4 || vistas[n - 1].ns <= vistas[0].ns)
        return -1;
    pasos(m, vistas, n, largo_ms);
    esperas(m, vistas, n, f, fotogramas);
    trabajo(m, f + MEDIDA_ARRANQUE, fotogramas - MEDIDA_ARRANQUE);
    return 0;
}

static double suma_de(const uint8_t *x, const uint8_t *real, uint32_t w, struct medida_zona z, cuenta_lugar lugar)
{
    uint64_t suma = 0;
    for (uint32_t y = z.y0; y < z.y1; y++)
        for (uint32_t a = z.x0; a < z.x1; a++) {
            const uint64_t i = lugar(w, a, y);
            for (uint64_t c = 0; c < 3; c++) {
                const int d = (int)x[i + c] - real[i + c];
                suma += (uint64_t)(d * d);
            }
        }
    return (double)suma / (3.0 * (z.x1 - z.x0) * (z.y1 - z.y0));
}

double medida_zona_db(const uint8_t *x, const uint8_t *real, uint32_t w, struct medida_zona z, cuenta_lugar lugar)
{
    const double error = suma_de(x, real, w, z, lugar);
    return error > 0.0 ? 10.0 * log10(255.0 * 255.0 / error) : NADA_DB;
}

double medida_mal(const uint8_t *x, const uint8_t *real, uint32_t w, uint32_t h, cuenta_lugar lugar)
{
    const double limite = 255.0 * 255.0 / pow(10.0, MAL_DB / 10.0);
    uint32_t mal = 0, todos = 0;
    for (uint32_t y = 0; y + CUADRO <= h; y += CUADRO)
        for (uint32_t a = 0; a + CUADRO <= w; a += CUADRO, todos++)
            mal += suma_de(x, real, w, (struct medida_zona){ a, y, a + CUADRO, y + CUADRO }, lugar) > limite;
    return todos ? 100.0 * mal / todos : 0.0;
}
