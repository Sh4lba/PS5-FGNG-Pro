/* cuenta.c - see cuenta.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "cuenta.h"

#include <math.h>
#include <string.h>

#define SAME_DB   99.0
#define AGREE     0.02 /* the display's clock against ours over a stretch */
#define KIND_BITS 1
#define TIME_BITS 32

uint64_t cuenta_nombre(uint32_t tramo, uint32_t momento, int generado)
{
    return (uint64_t)(tramo + 1u) << (TIME_BITS + KIND_BITS) | (uint64_t)momento << KIND_BITS | (generado != 0);
}

/* are the display's own times usable: all told, rising, and as long as ours from the first to the last? */
static int own_times(const struct cuenta_muestra *m, uint32_t n)
{
    if (n < 2)
        return 0;
    for (uint32_t i = 0; i < n; i++)
        if (m[i].own_us == 0 || (i > 0 && m[i].own_us <= m[i - 1].own_us))
            return 0;
    const double ours = (double)(m[n - 1].ns - m[0].ns), theirs = (double)(m[n - 1].own_us - m[0].own_us) * 1e3;
    return fabs(theirs - ours) <= AGREE * ours;
}

uint32_t cuenta_tramo(struct cuenta_vista *out, uint32_t max, const struct cuenta_muestra *m, uint32_t n, uint32_t tramo, int *own)
{
    uint32_t first = 0, count = 0;
    while (first < n && m[first].nombre >> (TIME_BITS + KIND_BITS) != tramo + 1u)
        first++;
    while (first + count < n && count < max && m[first + count].nombre >> (TIME_BITS + KIND_BITS) == tramo + 1u)
        count++;
    *own = own_times(m + first, count);
    for (uint32_t i = 0; i < count; i++) {
        const struct cuenta_muestra *const s = &m[first + i];
        out[i] = (struct cuenta_vista){ *own ? s->own_us * 1000u : s->ns, s->ns, (uint32_t)(s->nombre >> KIND_BITS),
                                        (uint32_t)(s->nombre & 1u) };
    }
    return count;
}

double cuenta_espera(const struct cuenta_vista *v, uint32_t n, const uint64_t *starts, uint32_t count)
{
    double sum = 0.0;
    uint32_t told = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (v[i].generado || v[i].momento >= count || !starts[v[i].momento] || v[i].seen_ns < starts[v[i].momento])
            continue;
        sum += (double)(v[i].seen_ns - starts[v[i].momento]);
        told++;
    }
    return told ? sum / told / 1e6 : -1.0;
}

int cuenta_hacer(struct cuenta *out, const struct cuenta_vista *v, uint32_t n, double refresh_ns, uint32_t expected)
{
    memset(out, 0, sizeof *out);
    if (n < 3 || refresh_ns <= 0.0 || v[n - 1].ns <= v[0].ns)
        return -1;
    const uint32_t changes = n - 1;
    const double span = (double)(v[n - 1].ns - v[0].ns);
    const double mean = span / changes;
    uint32_t generated = 0;
    double spread = 0.0, worst = 0.0;
    for (uint32_t i = 1; i < n; i++) {
        const double gap = (double)(v[i].ns - v[i - 1].ns);
        const long held = lround(gap / refresh_ns);
        const long place = held < 1 ? 1 : held > CUENTA_HOLDS ? CUENTA_HOLDS : held;
        out->holds[place - 1]++;
        out->tarde += held > (long)expected;
        out->desorden += v[i].momento <= v[i - 1].momento;
        generated += v[i].generado != 0;
        spread += (gap - mean) * (gap - mean);
        worst = gap > worst ? gap : worst;
    }
    out->cambios = changes;
    out->segundos = span / 1e9;
    out->mostrados = changes / out->segundos;
    out->generados = generated / out->segundos;
    out->reales = (changes - generated) / out->segundos;
    out->media_ms = mean / 1e6, out->desvio_ms = sqrt(spread / changes) / 1e6, out->peor_ms = worst / 1e6;
    return 0;
}

double cuenta_psnr(const uint8_t *x, const uint8_t *reference, uint32_t w, uint32_t h, uint32_t step, cuenta_lugar place)
{
    uint64_t sum = 0, n = 0;
    for (uint32_t row = 0; row < h; row += step)
        for (uint32_t column = 0; column < w; column += step) {
            const uint64_t i = place(w, column, row);
            if (reference[i + 3] == 255)
                continue;
            for (size_t c = 0; c < 3; c++) {
                const int d = (int)x[i + c] - reference[i + c];
                sum += (uint64_t)(d * d);
            }
            n += 3;
        }
    if (n == 0)
        return 0.0;
    return sum == 0 ? SAME_DB : 10.0 * log10(255.0 * 255.0 * (double)n / (double)sum);
}
