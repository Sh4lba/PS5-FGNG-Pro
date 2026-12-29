/* ritmo_vrr_test.c - 28 -> 56 en una pantalla con VRR: el ritmo y la espera. SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   ritmo_vrr_test <ritmo_traza.csv> [salida.csv]
 *
 * Lo medido: los tiempos de cada fotograma de GTA VI en la consola con una carga del tamano de FGNG (ritmo_traza.csv). Lo de FGNG:
 * core/pace.c, su codigo de reparto con VRR, tal cual (UMBRAL 110) o con un numero cambiado (el Makefile). Lo simulado: la pantalla
 * (pantalla_vrr.h, comprobada antes contra lo que se vio en la consola), el hilo y que haya dos imagenes por fotograma real. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "../common/ng_pace.h"
#include "../common/ng_spare.h"
#include "pantalla_vrr.h"

#ifndef UMBRAL
#error "UMBRAL: a partir de cuanto reparte FGNG, en centesimas de refresco"
#endif
#define MS 1000000.0
#define FOTOGRAMAS 160
#define BLOQUES 128
#define ASIENTA 30 /* fotogramas que no cuentan al empezar un bloque: el juego aun lleva uno de adelanto */
#define VISTAS 65536

int pace_ready(void);
int pace_even(uint32_t flips, uint64_t slot);
int pace_give(uint32_t mark, uint64_t handle, const uint32_t *index, uint32_t n, uint32_t flips, uint64_t mode, uint64_t arg, uint64_t slot);
void pace_reset(void);

/* --- lo que core/pace.c pide al resto del nucleo --- */
static _Alignas(16) uint8_t bloque_comun[0x4000], bloque_gpu[0x1000];
struct ng_shared *g = (struct ng_shared *)(void *)bloque_comun;
uint8_t *gpu = bloque_gpu;
static uint64_t ahora;
void flush(const void *at, uint64_t n) { (void)at, (void)n; }
uint64_t ticks(void) { return ahora; }

struct bloque { int carga_us, minuto, n; double pide[FOTOGRAMAS], fin[FOTOGRAMAS], visto[FOTOGRAMAS]; };
static struct bloque bloques[BLOQUES];
static int bloques_n, fallos;
#define ESPERA(x) do { if (!(x)) { printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #x); fallos++; } } while (0)

static void lee(const char *archivo)
{
    FILE *f = fopen(archivo, "r");
    char l[256];
    int antes = -1;
    bloques_n = 0;
    if (!f || !fgets(l, sizeof l, f))
        exit(2);
    while (fgets(l, sizeof l, f)) {
        int b, carga, minuto, medida;
        double pide, fin, visto = NAN;
        if (sscanf(l, "%d,%d,%d,%lf,%lf,%d,%lf", &b, &carga, &minuto, &pide, &fin, &medida, &visto) < 6 || bloques_n > BLOQUES)
            exit(2);
        if (b != antes)
            bloques[bloques_n++] = (struct bloque){ .carga_us = carga, .minuto = minuto }, antes = b;
        struct bloque *const k = &bloques[bloques_n - 1];
        if (k->n < FOTOGRAMAS)
            k->pide[k->n] = pide / 1000, k->fin[k->n] = fin / 1000, k->visto[k->n++] = visto / 1000;
    }
    fclose(f);
}

/* --- una partida simulada: los fotogramas del juego, el hilo de FGNG y la pantalla --- */
enum modo { JUNTOS, REPARTE };
struct vista { double cuando; uint32_t fotograma; int real; };
static struct vista vistas[VISTAS];
static int vistas_n;
static struct pantalla tele;
static uint32_t azar = 1;
static double suerte(void) { return (double)((azar = azar * 1664525u + 1013904223u) >> 8) / 16777216.0; }

static void apunta(uint64_t t, const struct pv_cambio *c)
{
    if (vistas_n < VISTAS)
        vistas[vistas_n++] = (struct vista){ (double)t / MS, c->fotograma, c->real };
}
static int32_t estado(int32_t h, uint64_t *s)
{
    (void)h;
    pv_hasta(&tele, ahora);
    uint32_t en_gpu = 0;
    for (unsigned i = 0; i < tele.n; i++)
        en_gpu += tele.cola[i].listo > ahora;
    s[0] = tele.vistas, s[2] = tele.desde, s[6] = (uint64_t)tele.n << 32 | en_gpu;
    return 0;
}
static uint32_t pedido_fotograma[8];
static int32_t cambia(int32_t h, int32_t indice, int32_t modo, int64_t arg)
{
    (void)h, (void)modo, (void)arg;
    pv_hasta(&tele, ahora);
    return pv_pide(&tele, ahora, (struct pv_cambio){ ahora, pedido_fotograma[indice & 7], 1, 1 });
}
static int32_t hilo(void **t, const void *a, void *(*f)(void *), void *b, const char *n) { (void)a, (void)f, (void)b, (void)n; *t = &tele; return 0; }
static int32_t duerme(uint32_t us) { (void)us; return 0; }

static struct ng_pace_report *informe(void) { return (struct ng_pace_report *)(uintptr_t)((struct ng_pace *)(void *)(bloque_comun + NG_PACE_OFFSET))->report; }

static void enciende(int vrr, int estricta)
{
    static int hecho;
    struct ng_pace *const b = (struct ng_pace *)(void *)(bloque_comun + NG_PACE_OFFSET);
    tele = (struct pantalla){ .vrr = vrr, .cada = 1, .estricta = estricta, .ve = apunta };
    vistas_n = 0;
    pace_reset();
    if (hecho++)
        return;
    g->magic = NG_SHARED_MAGIC, g->tsc_hz = 1000000000ull;
    g->fn_flip_status = (uint64_t)(uintptr_t)estado, g->fn_usleep = (uint64_t)(uintptr_t)duerme;
    b->magic = NG_PACE_MAGIC, b->fn_submit_flip = (uint64_t)(uintptr_t)cambia;
    b->fn_thread_create = b->fn_thread_join = (uint64_t)(uintptr_t)hilo;
    ahora = 1000000000ull;
    ESPERA(pace_ready() == 1);
}

/* un bloque desde `t0`: pide[], fin[] en ms. tarda_ms: lo mas que el hilo se despierta tarde */
static void juega(const struct bloque *b, uint64_t t0, enum modo modo, double tarda_ms)
{
    typedef uint64_t (*paso_fn)(uint64_t);
    static uint32_t cuenta; /* la marca de fin de la GPU, que sigue de un bloque a otro */
    const uint32_t primera = cuenta;
    int pedidos = 0, acabados = 0;
    uint64_t paso = t0;
    const double aparte = b->pide[0] < b->fin[0] ? b->pide[0] : b->fin[0];
    const uint64_t final = t0 + (uint64_t)((b->fin[b->n - 1] - aparte + 60) * MS);
#define EN(ms) (t0 + (uint64_t)(((ms) - aparte) * MS))
    for (;;) {
        const uint64_t a = pedidos < b->n ? EN(b->pide[pedidos]) : ~0ull, c = acabados < b->n ? EN(b->fin[acabados]) : ~0ull;
        const uint64_t h = modo == REPARTE ? paso & ~1ull : ~0ull, m = a < c ? a : c;
        ahora = h < m ? (h > ahora ? h : ahora) : m;
        if (ahora >= final || (m == ~0ull && modo == JUNTOS))
            break;
        if (h < m) {
            paso = ((paso_fn)(uintptr_t)informe()->fn_step)(ahora);
            if ((paso & ~1ull) > ahora) /* duerme hasta medio ms antes de la hora de un cambio y lo demas lo espera despierto */
                paso += (uint64_t)((paso & 1 ? fmax(0, suerte() * tarda_ms - 0.5) : suerte() * tarda_ms) * MS) & ~1ull;
        } else if (c <= a) { /* la GPU acaba un fotograma: sus cambios ya estaban en la cola con esta hora */
            const uint32_t marca = primera + (uint32_t)++acabados;
            memcpy(gpu + OFF_DONE2, &marca, 4);
            pv_hasta(&tele, ahora);
        } else {
            const int i = pedidos++;
            const uint64_t listo = EN(b->fin[i]);
            const uint32_t indice = (uint32_t)i & 7, f = primera + (uint32_t)i;
            int reparte = 0;
            pedido_fotograma[indice] = f;
            if (modo == REPARTE && pace_ready()) { /* como core/show.c show() */
                if (pace_even(2, PV_CORTO))
                    reparte = pace_give(f + 1, 1, &indice, 1, 2, 1, 0, PV_CORTO);
                if (!reparte)
                    pace_give(f + 1, 1, &indice, 0, 2, 1, 0, PV_CORTO);
            }
            ESPERA(pv_pide(&tele, ahora, (struct pv_cambio){ listo, f, 0, 0 }) == 0);
            if (!reparte)
                ESPERA(pv_pide(&tele, ahora, (struct pv_cambio){ listo, f, 1, 0 }) == 0);
        }
    }
    ahora = final;
    pv_hasta(&tele, ahora);
    cuenta = primera + (uint32_t)b->n;
#undef EN
}

/* --- que salio --- */
struct salida { int fotogramas, imagenes, repetidas, fuera, desorden; /* desorden: una imagen mas vieja que la de antes */ double ms, reales, mostrados, media, desvio, menor, mayor, salto, espera, espera95, sin_fgng; };
static int compara(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static double parte(double *v, int n, double q) { qsort(v, (size_t)n, sizeof *v, compara); return n ? v[(int)(q * (n - 1))] : NAN; }

static int zona(const struct bloque *b) { return b->minuto >= 400 && b->minuto <= 870; } /* la parte intensa de la medida */

static struct salida mide(int carga, int intensa, enum modo modo, int vrr, int estricta, double tarda)
{
    static double entre[VISTAS], salto[VISTAS], espera[VISTAS], sin[VISTAS];
    int n = 0, s = 0, e = 0, q = 0;
    double suma = 0, cuadrados = 0;
    struct salida r = { .menor = 1e9 };
    enciende(vrr, estricta);
    for (int i = 0; i < bloques_n; i++) {
        const struct bloque *const b = &bloques[i];
        if (b->carga_us != carga || zona(b) != intensa)
            continue;
        const uint64_t t0 = ahora + 300000000ull;
        const double aparte = b->pide[0] < b->fin[0] ? b->pide[0] : b->fin[0];
        const int desde = vistas_n;
        juega(b, t0, modo, tarda);
        r.fotogramas += b->n - ASIENTA - 1, r.ms += b->fin[b->n - 1] - b->fin[ASIENTA];
        double antes = 0;
        for (int k = desde + 1; k < vistas_n; k++) {
            const uint32_t f = vistas[k].fotograma - vistas[desde].fotograma;
            if ((int)f <= ASIENTA || (int)f >= b->n) {
                continue;
            }
            const double d = vistas[k].cuando - vistas[k - 1].cuando;
            r.desorden += 2 * vistas[k].fotograma + (uint32_t)vistas[k].real < 2 * vistas[k - 1].fotograma + (uint32_t)vistas[k - 1].real;
            entre[n++] = d, suma += d, cuadrados += d * d;
            r.menor = d < r.menor ? d : r.menor, r.mayor = d > r.mayor ? d : r.mayor;
            r.repetidas += d > PV_LARGO / MS + .01, r.fuera += fabs(d - (b->fin[f] - b->fin[f - 1]) / 2) > 2;
            if (antes > 0)
                salto[s++] = fabs(d - antes);
            antes = d;
            if (vistas[k].real)
                espera[e++] = vistas[k].cuando - ((double)t0 / MS + b->pide[f] - aparte);
        }
        for (int f = ASIENTA + 1; f < b->n; f++)
            if (!isnan(b->visto[f]))
                sin[q++] = b->visto[f] - b->pide[f];
    }
    r.imagenes = n, r.media = suma / n, r.desvio = sqrt(fmax(0, cuadrados / n - r.media * r.media));
    r.reales = 1000 * r.fotogramas / r.ms, r.mostrados = 1000 * n / suma;
    r.salto = parte(salto, s, .5), r.espera = parte(espera, e, .5), r.espera95 = parte(espera, e, .95), r.sin_fgng = parte(sin, q, .5);
    return r;
}

/* la pantalla con VRR contra la consola: el juego a 30, con lo que la GPU tardo de verdad */
static double espejo_visto;
static void espejo(uint64_t t, const struct pv_cambio *c) { (void)c; espejo_visto = (double)t / MS; }
static void pantalla_como_la_consola(void)
{
    static double error[VISTAS];
    int n = 0, lejos = 0, lejos_fgng = 0; /* ... con las cargas de hasta 3,2 ms */
    for (int i = 0; i < bloques_n; i++) {
        const struct bloque *const b = &bloques[i];
        if (!zona(b))
            continue;
        int f = ASIENTA;
        while (isnan(b->visto[f]))
            f++;
        struct pantalla p = { .vrr = 1, .cada = 2, .ve = espejo, .vistas = 1, .desde = (uint64_t)((b->visto[f] + 1000) * MS) };
        for (f++; f < b->n; f++) { /* seguido, sin volver a mirar la medida */
            const uint64_t listo = (uint64_t)((b->fin[f] + 1000) * MS);
            pv_pide(&p, listo, (struct pv_cambio){ listo, (uint32_t)f, 1, 0 });
            pv_hasta(&p, ~0ull);
            if (isnan(b->visto[f]))
                continue;
            const int mal = (error[n++] = fabs(espejo_visto - 1000 - b->visto[f])) > 1;
            lejos += mal, lejos_fgng += mal && b->carga_us <= 3200;
        }
    }
    const double mediana = parte(error, n, .5), casi = parte(error, n, .95);
    printf("la pantalla simulada contra la consola: %d imagenes, error mediano %.3f ms, 95 %% por debajo de %.3f, a mas de 1 ms %d (%d con cargas de hasta 3,2 ms)\n", n, mediana, casi, lejos, lejos_fgng);
    ESPERA(n > 2500 && mediana < 0.05 && casi < 0.1 && lejos * 50 < n && !lejos_fgng);
}

static void escribe(FILE *f, const char *que, const char *caso, double ms_carga, const struct salida *r)
{
    fprintf(f, "simulado,%s,%s,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.2f,%.1f,%.1f,%.1f,%d,%d\n", que, caso, ms_carga, r->reales, r->mostrados,
            r->media, r->desvio, r->menor, r->mayor, r->salto, r->repetidas, 100.0 * r->fuera / r->imagenes, r->espera, r->espera95, r->sin_fgng, r->imagenes, r->desorden);
}

/* un juego inventado que tarda siempre lo mismo, con el vaiven medido: hasta donde aguanta cada reparto */
static struct bloque inventado(double ms, double vaiven)
{
    struct bloque b = { .carga_us = 1, .n = FOTOGRAMAS };
    double t = 0;
    for (int i = 0; i < b.n; i++) {
        t += ms + (suerte() + suerte() + suerte() - 1.5) * 2 * vaiven;
        b.fin[i] = t, b.pide[i] = t - 48, b.visto[i] = NAN;
    }
    return b;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    lee(argv[1]);
    ESPERA(bloques_n > 60);
    FILE *const f = argc > 2 ? fopen(argv[2], "w") : stdout;
    if (!f)
        return 2;
    fprintf(f, "origen,cambios,caso,carga_ms,fps_reales,fps_mostrados,entre_imagenes_ms,desviacion_ms,menor_ms,mayor_ms,salto_entre_seguidas_ms,"
               "refrescos_repetidos,fuera_de_sitio_pct,de_pedir_a_ver_ms,p95_ms,sin_fgng_medido_ms,imagenes,desordenadas\n");
    pantalla_como_la_consola();
    static const int cargas[] = { 2000, 3200, 4500, 6000 };
    static const struct { const char *que; enum modo modo; int vrr, estricta; double tarda; } m[] = {
        { "juntos", JUNTOS, 1, 0, 0 }, { "reparte", REPARTE, 1, 0, 0 }, { "reparte con hilo lento", REPARTE, 1, 0, 1.5 }, { "juntos a 60 fijos", JUNTOS, 0, 0, 0 },
    };
    struct salida r[4][4];
    for (int c = 0; c < 4; c++)
        for (int k = 0; k < 4; k++) {
            r[c][k] = mide(cargas[c], 1, m[k].modo, m[k].vrr, m[k].estricta, m[k].tarda);
            escribe(f, m[k].que, "partida intensa", cargas[c] / 1000.0, &r[c][k]);
        }
    const struct salida ligera = mide(3200, 0, REPARTE, 1, 0, 0);
    escribe(f, "reparte", "resto de la partida", 3.2, &ligera);
    /* 28 -> 56 */
    ESPERA(fabs(r[1][1].reales - 28.1) < .3 && fabs(r[1][1].mostrados - 2 * r[1][1].reales) < .2);
    ESPERA(!r[1][0].repetidas && !r[1][1].repetidas && r[1][1].menor > 16.6 && r[1][1].mayor < 20.9);
    ESPERA(!r[1][0].desorden && !r[1][1].desorden && !r[1][2].desorden);
    ESPERA(r[1][3].repetidas > r[1][3].imagenes / 50); /* a 60 fijos no hay reparto que valga */
    ESPERA(r[1][1].espera - r[1][1].sin_fgng > 15 && r[1][1].espera - r[1][1].sin_fgng < 20);
    /* un sistema que no adelanta los cambios del hilo: FGNG lo ve y vuelve a mandarlos juntos (lo deja asi para siempre: al final) */
    static struct bloque *const suelto = &bloques[BLOQUES - 1];
    const int habia = bloques_n;
    for (int i = 0; i <= 26; i++) {
        *suelto = inventado(33.4 + .4 * i, .15), suelto->minuto = 500;
        bloques[0] = *suelto, bloques_n = 1;
        for (int k = 0; k < 2; k++) {
            const struct salida x = mide(1, 1, m[k].modo, 1, 0, 0);
            escribe(f, m[k].que, "inventado", NAN, &x);
            if (k == 0 && i == 5)
                ESPERA(!x.repetidas);
            if (k == 0 && i == 15)
                ESPERA(x.repetidas > x.imagenes / 10); /* 39,4 ms: juntos, la segunda imagen ya no aguanta hasta la siguiente */
        }
    }
    lee(argv[1]); /* como al principio */
    ESPERA(bloques_n == habia);
#if UMBRAL < 107
    ESPERA(r[1][1].desvio < r[1][0].desvio / 2); /* repartir es lo que lo iguala */
    ESPERA(informe()->state == NG_PACE_RUNNING && informe()->even > 1000);
    const struct salida estricto = mide(3200, 1, REPARTE, 1, 1, 0);
    escribe(f, "reparte en sistema estricto", "partida intensa", 3.2, &estricto);
    ESPERA(informe()->state == NG_PACE_ORDER && estricto.desorden < 12);
#endif
    if (f != stdout)
        fclose(f);
    printf("ritmo_vrr_test (umbral %d): %s\n", UMBRAL, fallos ? "MAL" : "bien");
    return fallos != 0;
}
