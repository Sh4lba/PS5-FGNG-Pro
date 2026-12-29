/* seguimiento_test.c - el seguimiento contra un juego simulado. Las notas las escribe la pieza de verdad (lectura/pieza.c).
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <string.h>

#include "../../seguimiento/seguimiento.h"

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            fallos++; \
        } \
    } while (0)

uint64_t lec_pieza(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
struct lec_gancho *lec_gancho_de_prueba;
uint64_t lec_contexto_de_prueba;
#define DIR(f) ((uint64_t)(uintptr_t)(f))
#define TICS   3
#define LEE_US 120u /* lo que tarda una lectura en la consola */

static struct juego {
    struct lec_bloque b;
    uint8_t contexto[2][0x12700];
    uint64_t us, siguiente, fotogramas;
    uint64_t cierra_us, pide_us, falla_us;
    unsigned fps, fps_sin_leer, tarde_cada, mala_cada, sin_mirar_cada, reserva;
    unsigned lecturas, fuera, filas, por_medio;
    uint64_t ultima_lectura;
    char texto[65536], fila[200], primera[200];
} j;

uint64_t lec_reloj_de_prueba(void) { return 999 + j.us * TICS; }
static uint64_t escala(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h)
{
    j.us += 28; /* lo medido en la consola */
    return a ^ b ^ c ^ d ^ e ^ f ^ g ^ h;
}
static void fotograma(void)
{
    const uint64_t n = ++j.fotogramas;
    uint64_t *l = (uint64_t *)(void *)(j.contexto[n & 1] + LEC_LISTA_EN);
    const uint64_t buena[7] = { 0x200000, 0x210000, 0x200100, 0x20ff00, 5, 6, j.reserva }, cerrada[7] = { 0 };
    memcpy(l, j.mala_cada && n % j.mala_cada == 0 ? cerrada : buena, sizeof buena);
    lec_gancho_de_prueba = &j.b.gancho[LEC_PSSR];
    lec_contexto_de_prueba = j.sin_mirar_cada && n % j.sin_mirar_cada == 0 ? 0x7000 : DIR(j.contexto[n & 1]);
    lec_pieza(1, 2, 0, 4, 5, 6, 7, 8);
    j.b.gancho[LEC_CAMBIO].llamadas++;
}
/* pasa el tiempo; los fotogramas caen cuando tocan, tambien en medio de una lectura */
static void pasa(uint64_t us)
{
    const uint64_t hasta = j.us + us;
    while (j.fps && j.siguiente <= hasta) {
        j.us = j.siguiente > j.us ? j.siguiente : j.us;
        fotograma();
        const unsigned fps = j.fps_sin_leer && j.us - j.ultima_lectura > 200000 ? j.fps_sin_leer : j.fps;
        const uint64_t paso = 1000000u / fps;
        j.siguiente += j.tarde_cada && j.fotogramas % j.tarde_cada == 0 ? paso + paso / 2 : paso;
    }
    j.us = j.us > hasta ? j.us : hasta;
}
static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    (void)ctx;
    j.lecturas++, j.ultima_lectura = j.us;
    if (dir != DIR(&j.b) || n != sizeof j.b) {
        j.fuera++;
        return -1;
    }
    if (j.falla_us && j.us >= j.falla_us)
        return -1;
    const uint64_t antes = j.fotogramas;
    const size_t corte = j.lecturas * 104u % n; /* cada vez por un sitio, y el final antes: una nota nueva con datos viejos */
    memcpy((uint8_t *)a + corte, (uint8_t *)&j.b + corte, n - corte);
    pasa(LEE_US);
    memcpy(a, &j.b, corte);
    j.por_medio += j.fotogramas != antes;
    return 0;
}
static int abierto(void *ctx) { (void)ctx; return !(j.cierra_us && j.us >= j.cierra_us); }
static int basta(void *ctx) { (void)ctx; return j.pide_us && j.us >= j.pide_us; }
static uint64_t ahora(void *ctx) { (void)ctx; return 5000 + j.us; }
static uint64_t reloj(void *ctx) { (void)ctx; return lec_reloj_de_prueba(); }
static void espera(void *ctx, uint32_t us) { (void)ctx; pasa(us); }
static void linea(void *ctx, const char *t)
{
    (void)ctx;
    const size_t n = strlen(j.texto);
    EXPECT(n + strlen(t) + 2 < sizeof j.texto && strlen(t) < 255);
    snprintf(j.texto + n, sizeof j.texto - n, "%s\n", t);
}
static void fila(void *ctx, const char *t)
{
    unsigned comas = 0;
    (void)ctx;
    for (const char *p = t; *p; p++)
        comas += *p == ',';
    EXPECT(comas == 6);
    snprintf(j.filas++ ? j.fila : j.primera, sizeof j.fila, "%s", t);
}

static void nuevo(void)
{
    memset(&j, 0, sizeof j);
    j.fps = 30, j.siguiente = 1000, j.pide_us = 60000000;
    j.b.magia = LEC_MAGIA;
    struct lec_gancho *g = &j.b.gancho[LEC_PSSR];
    g->original = DIR(escala), g->notas = DIR(&j.b.nota[0]), g->mascara = LEC_NOTAS_ESCALADOR - 1, g->contexto = 1;
    g->comprobado[0] = DIR(j.contexto[0]), g->comprobado[1] = DIR(j.contexto[1]);
    for (unsigned i = 0; i < 500; i++) /* lo que ya habia contado */
        fotograma();
    j.siguiente = j.us + 1000;
}
static enum seg_final sigue(struct seg_cuenta *c)
{
    struct seg_sistema s = { leer, abierto, basta, ahora, reloj, espera, linea, fila, &j, 0 };
    s.base = DIR(lec_gancho_de_prueba) - offsetof(struct lec_bloque, gancho) - LEC_BLOQUE_EN; /* no como constante: el enlazador de macOS la estropea */
    const enum seg_final f = seg_sigue(&s, c);
    EXPECT(!j.fuera && strstr(j.texto, seg_texto(f)));
    return f;
}
#define DICE(t) (strstr(j.texto, t) != NULL)

int main(void)
{
    struct seg_cuenta c;
    nuevo(); /* un minuto a 30: se ven todos los fotogramas, uno a uno */
    EXPECT(sigue(&c) == SEG_PEDIDO && !c.perdidos && c.llamadas > 1780 && c.llamadas < 1820 && c.vistos >= c.llamadas);
    EXPECT(c.miradas == c.llamadas && c.bien == c.llamadas && !c.malas && c.hueco_min == (0x20ff00 - 0x200100) / 4);
    EXPECT(c.tiempo[SEG_DOS] == c.vistos - 1 && c.total_llamadas == c.llamadas + 500 + 15 && !c.pausas); /* 15, mientras afina */
    EXPECT(DICE("30 s: fotogramas reales 30.0 por segundo, cambios de imagen 30.0, tarde 0;") && DICE("tarde sin FGNG: 0 de"));
    EXPECT(strstr(j.fila, ",33.33,0.028,") && strstr(j.fila, ",bien,16256"));
    EXPECT(j.filas == c.vistos && strstr(j.primera, ",,0.028,")); /* el primero no tiene anterior */

    nuevo(); /* uno de cada diez tarda tres refrescos */
    j.tarde_cada = 10;
    EXPECT(sigue(&c) == SEG_PEDIDO && c.tiempo[SEG_TRES] * 10 >= c.vistos - 20 && c.tiempo[SEG_TRES] * 10 <= c.vistos + 10 && !c.perdidos);
    nuevo(); /* la lista no vale en una de cada siete llamadas, y en una de cada cinco no se puede mirar */
    j.mala_cada = 7;
    EXPECT(sigue(&c) == SEG_PEDIDO && c.malas * 7 > c.vistos - 14 && c.bien * 7 < c.miradas * 6 + 14 && c.bien * 7 > c.miradas * 6 - 14);
    nuevo();
    j.sin_mirar_cada = 5;
    EXPECT(sigue(&c) == SEG_PEDIDO && !c.malas && c.miradas * 5 < c.llamadas * 4 + 10 && c.bien == c.miradas && c.hueco_min > 1000);
    nuevo(); /* con reserva */
    j.reserva = 16000;
    EXPECT(sigue(&c) == SEG_PEDIDO && c.hueco_min == 256);
    nuevo(); /* a 60 tambien da tiempo; a 200 se pierden, y se dice */
    j.fps = 60;
    EXPECT(sigue(&c) == SEG_PEDIDO && !c.perdidos && c.tiempo[SEG_UNO] == c.vistos - 1);
    nuevo();
    j.fps = 200;
    EXPECT(sigue(&c) == SEG_PEDIDO && c.perdidos > 1000 && c.perdidos + c.vistos + 8 > c.llamadas);

    nuevo(); /* va lento, leyendo o no: es la escena. Se comprueba y se sigue */
    j.fps = 15, j.pide_us = 100000000;
    EXPECT(sigue(&c) == SEG_PEDIDO && c.pausas >= 3 && DICE("en 10 s sin leer\n") && !DICE("sospechoso"));
    nuevo(); /* va mejor sin leer: se para */
    j.fps = 15, j.fps_sin_leer = 30;
    EXPECT(sigue(&c) == SEG_FRENA && c.pausas == 2 && DICE("sospechoso"));
    nuevo(); /* en un menu el escalador no trabaja: no es lento */
    j.fps = 0;
    EXPECT(sigue(&c) == SEG_PEDIDO && !c.pausas && c.vistos && !c.llamadas);

    nuevo();
    j.cierra_us = 30000000;
    EXPECT(sigue(&c) == SEG_CERRADO && j.us < 32500000 && c.vistos > 800);
    nuevo(); /* deja de leerse sin cerrarse */
    j.falla_us = 30000000;
    EXPECT(sigue(&c) == SEG_NO_SE_LEE && j.us < 32500000);
    nuevo();
    j.pide_us = 0;
    EXPECT(sigue(&c) == SEG_TIEMPO && j.us > 1800000000ull && j.us < 1802000000ull && c.vistos > 53000 && !c.perdidos && j.por_medio > 50);
    EXPECT(c.tiempo[SEG_DOS] == c.vistos - 1 && !c.malas); /* ninguna lectura partida ha colado datos viejos */

    for (unsigned i = 0; i < 5; i++) { /* no es el bloque de esta lectura, o no hay juego: no se sigue */
        nuevo();
        struct lec_gancho *g = &j.b.gancho[LEC_PSSR];
        i == 0 ? (void)(j.b.magia++) : i == 1 ? (void)(g->notas += 8) : i == 2 ? (void)(g->mascara = 1) : i == 3 ? (void)(g->contexto = 0)
                                                                                                           : (void)(j.cierra_us = 1);
        j.fps = 0;
        EXPECT(sigue(&c) == SEG_SIN_PIEZAS && !j.filas && j.lecturas <= 1);
    }
    printf("seguimiento_test: %s\n", fallos ? "FALLOS" : "bien");
    return fallos != 0;
}
