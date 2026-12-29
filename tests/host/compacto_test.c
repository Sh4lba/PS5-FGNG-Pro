/* compacto_test.c - la pieza unica (compacto/lanza.c) contra la de FGNG (core/regstub.c) y contra un sistema simulado.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 1. Las dos reciben las mismas llamadas, elegidas al azar, y el mismo sistema, que a veces se niega. Tienen que dejar el
 *    mismo bloque, pedir lo mismo al sistema en el mismo orden y dar al juego la misma respuesta.
 * 2. Lo que la de FGNG no hace: el recorte de la reserva de video y la memoria del nucleo.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../compacto/bloque.h"

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            if (++fallos > 20) \
                exit(1); \
        } \
    } while (0)

uint64_t cp_registro(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t cp_reserva(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t ng_regstub(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t); /* la de FGNG */
struct cp_bloque *cp_bloque_de_prueba;
struct ng_launch *ng_bloque_de_prueba;

#define DIR(f) ((uint64_t)(uintptr_t)(f))
#define MIB (1ull << 20)

/* --- el sistema simulado: apunta lo que se le pide y se niega cuando toca --- */
#define APUNTES 512u
static struct sistema {
    uint64_t pedido[APUNTES];
    unsigned apuntes, asignadas, puestas, registros;
    int64_t fuera; /* bytes tomados y sin devolver */
    unsigned niega_asignar, niega_poner, sin_direccion, niega_registros; /* un bit por vez */
    int64_t niega_reserva_mayor;
} s;
static void apunta(uint64_t v)
{
    EXPECT(s.apuntes < APUNTES);
    s.pedido[s.apuntes++ % APUNTES] = v;
}
static int toca(unsigned bits, unsigned n)
{
    return n < 32 && (bits >> n & 1);
}
static int32_t asigna(int64_t desde, int64_t hasta, uint64_t bytes, uint64_t alineado, int32_t tipo, int64_t *f)
{
    apunta(1), apunta((uint64_t)desde), apunta((uint64_t)hasta), apunta(bytes), apunta(alineado), apunta((uint64_t)tipo);
    if (toca(s.niega_asignar, s.asignadas++))
        return (int32_t)0x80020023;
    s.fuera += (int64_t)bytes;
    *f = 0x100000000ll * s.asignadas;
    return 0;
}
static int32_t pone(void **en, uint64_t bytes, int32_t permiso, int32_t modo, int64_t f, uint64_t alineado)
{
    apunta(2), apunta(bytes), apunta((uint64_t)permiso), apunta((uint64_t)modo), apunta((uint64_t)f), apunta(alineado);
    EXPECT(*en == NULL);
    if (toca(s.niega_poner, s.puestas++))
        return (int32_t)0x80020016;
    *en = toca(s.sin_direccion, s.puestas - 1) ? NULL : (void *)(uintptr_t)(0x200000000ull + (uint64_t)f / 16);
    return 0;
}
static int32_t quita(void *en, uint64_t bytes)
{
    apunta(3), apunta(DIR(en)), apunta(bytes);
    return 0;
}
static int32_t devuelve(int64_t f, uint64_t bytes)
{
    apunta(4), apunta((uint64_t)f), apunta(bytes);
    s.fuera -= (int64_t)bytes;
    return 0;
}
static int32_t registra(int32_t a, int32_t b, int32_t c, const uint64_t *lista, int32_t n, const void *atributo, int32_t g, void *h)
{
    apunta(5), apunta((uint64_t)a), apunta((uint64_t)b), apunta((uint64_t)c), apunta((uint64_t)n), apunta(DIR(atributo));
    apunta((uint64_t)g), apunta(DIR(h));
    for (int i = 0; lista && i < 4 * n; i++)
        apunta(lista[i]);
    return toca(s.niega_registros, s.registros++) ? (int32_t)0x8029000a : 0;
}

static void prepara(struct ng_launch *l, unsigned quiere, unsigned ensena)
{
    memset(l, 0, sizeof *l);
    l->magic = NG_LAUNCH_MAGIC;
    l->fn_register = DIR(registra), l->fn_alloc_direct = DIR(asigna), l->fn_map_direct = DIR(pone);
    l->fn_munmap = DIR(quita), l->fn_release_direct = DIR(devuelve);
    l->direct_end = 0x380000000ull, l->block_bytes = 33423360, l->blocks_want = quiere, l->display_want = ensena;
}

static uint32_t azar_en = 1;
static uint32_t azar(uint32_t n)
{
    azar_en = azar_en * 1664525u + 1013904223u;
    return (azar_en >> 8) % n;
}

#define LLAMADAS 6u
static uint64_t listas[2][16][4], atributos[8];

struct salida {
    struct sistema s;
    struct ng_launch l;
    uint64_t rc[LLAMADAS];
};
static void secuencia(uint32_t semilla, int nuestra, struct salida *o)
{
    static struct cp_bloque b;
    static struct ng_launch l;
    azar_en = semilla;
    memset(&s, 0, sizeof s), memset(&b, 0, sizeof b);
    const unsigned quiere = azar(9), ensena = azar(6);
    prepara(nuestra ? &b.l : &l, quiere, ensena);
    cp_bloque_de_prueba = &b, ng_bloque_de_prueba = &l;
    if (azar(3) == 0)
        s.niega_asignar = 1u << azar(8);
    if (azar(3) == 0)
        s.niega_poner = 1u << azar(8);
    if (azar(4) == 0)
        s.sin_direccion = 1u << azar(8);
    s.niega_registros = azar(3) == 0 ? azar(64) : 0;
    for (unsigned i = 0; i < LLAMADAS; i++) {
        /* casi siempre las mismas pantallas, y a veces otra cosa */
        const uint64_t a[8] = { azar(6) ? 7 : 8, azar(6) ? 0 : 1, azar(6) ? 0 : 1, azar(12) ? DIR(listas[azar(2)]) : 0,
                                azar(4) ? 2 : azar(11), azar(12) ? DIR(atributos) : 0, azar(3), azar(2) * 0x40ull };
        o->rc[i] = (nuestra ? cp_registro : ng_regstub)(a[0], a[1], a[2], a[3], a[3] ? a[4] : 0, a[5], a[6], a[7]);
    }
    o->s = s, o->l = nuestra ? b.l : l;
}

static void prueba_igual(void)
{
    static struct salida suya, nuestra;
    unsigned ampliadas = 0, negadas = 0, sin_memoria = 0;
    for (uint32_t i = 1; i <= 200000; i++) {
        secuencia(i * 2654435761u, 0, &suya);
        secuencia(i * 2654435761u, 1, &nuestra);
        if (memcmp(&suya.s, &nuestra.s, sizeof suya.s) || memcmp(&suya.l, &nuestra.l, sizeof suya.l) ||
            memcmp(suya.rc, nuestra.rc, sizeof suya.rc)) {
            printf("FAIL secuencia %u: la pieza unica no hace lo mismo que la de FGNG\n", i);
            fallos++;
            return;
        }
        ampliadas += suya.l.expand_calls > 0, negadas += suya.l.fallback > 0, sin_memoria += suya.l.take_rc != 0;
    }
    printf("iguales en 200000 secuencias: con pantallas de FGNG %u, con ampliaciones negadas %u, sin memoria %u\n", ampliadas,
           negadas, sin_memoria);
    EXPECT(ampliadas > 20000 && negadas > 5000 && sin_memoria > 20000);
}

/* --- lo que anade la pieza unica --- */
static uint64_t pedido_reserva[4];
static unsigned reservas;
static uint64_t reserva(uint64_t desde, uint64_t hasta, uint64_t bytes, uint64_t alineado, uint64_t uso, uint64_t salida)
{
    EXPECT(desde == 1 && hasta == 2 && alineado == 4 && uso == 5 && salida == 6);
    pedido_reserva[reservas++ % 4] = bytes;
    return (int64_t)bytes > s.niega_reserva_mayor ? 0x80020023u : 0;
}
static struct cp_bloque *nuevo(void)
{
    static struct cp_bloque b;
    memset(&b, 0, sizeof b), memset(&s, 0, sizeof s);
    prepara(&b.l, 6, 4);
    b.fn_reserva = DIR(reserva), b.reserva_min = 6000 * MIB, b.reserva_max = 6400 * MIB, b.recorte = CP_RECORTE;
    b.nucleo_bytes = 0xc0000;
    s.niega_reserva_mayor = INT64_MAX;
    reservas = 0;
    cp_bloque_de_prueba = &b;
    return &b;
}
static uint64_t pide(uint64_t mib)
{
    return cp_reserva(1, 2, mib * MIB, 4, 5, 6);
}

static void prueba_reserva(void)
{
    struct cp_bloque *b = nuevo();
    EXPECT(pide(6236) == 0 && reservas == 1 && pedido_reserva[0] == 6236 * MIB - CP_RECORTE && b->reservas == 1 && b->recortadas == 1);
    EXPECT(pide(68) == 0 && pedido_reserva[1] == 68 * MIB && b->reservas == 1); /* las demas, tal cual */
    EXPECT(pide(5999) == 0 && pide(6401) == 0 && b->reservas == 1);
    b = nuevo(); /* la recortada se niega (aqui, todo se niega): se pide la entera, y el juego recibe la respuesta */
    s.niega_reserva_mayor = 0;
    EXPECT(pide(6236) == 0x80020023u && reservas == 2 && pedido_reserva[0] == 6236 * MIB - CP_RECORTE && pedido_reserva[1] == 6236 * MIB);
    EXPECT(b->recortadas == 0 && b->recorte_rc == (int32_t)0x80020023);
}

static uint64_t registro(void)
{
    return cp_registro(7, 0, 0, DIR(listas[0]), 2, DIR(atributos), 0, 0);
}
static void prueba_nucleo(void)
{
    struct cp_bloque *b = nuevo();
    const int64_t todo = 6ll * 33423360 + 0xc0000;
    EXPECT(registro() == 0 && b->l.blocks == 6 && b->l.expanded && b->nucleo_en && b->nucleo_fisica && !b->nucleo_rc);
    EXPECT(s.fuera == todo && registro() == 0 && s.fuera == todo && s.asignadas == 7); /* solo la primera vez */
    EXPECT(s.pedido[65] == 12); /* el sexto bloque, para la GPU; el nucleo, solo para la CPU */
    EXPECT(s.pedido[75] == 0xc0000 && s.pedido[77] == 0 && s.pedido[79] == 0xc0000 && s.pedido[80] == 3 && s.pedido[68] == 0x33);
    for (unsigned i = 0; i < sizeof b->de_fgng; i++) /* los demas bloques de FGNG, como estaban */
        EXPECT(b->de_fgng[i] == 0);
    for (unsigned i = 0; i < 7; i++) /* se niega cada una de las siete, de tres maneras: no queda nada tomado */
        for (unsigned k = 0; k < 3; k++) {
            b = nuevo();
            *(k == 0 ? &s.niega_asignar : k == 1 ? &s.niega_poner : &s.sin_direccion) = 1u << i;
            EXPECT(registro() == 0 && s.fuera == 0 && !b->l.blocks && !b->nucleo_en && !b->l.block_at[0] && b->l.take_rc);
            EXPECT(!b->l.expanded && s.registros == 1);
        }
    b = nuevo();
    b->l.blocks_want = 0; /* sin bloques no hay nucleo */
    EXPECT(registro() == 0 && !s.asignadas && !b->nucleo_en);
}

/* el recorte alcanza para todo lo que FGNG pide a la resolucion del juego; las cuentas son las de core/motion.c, work_take */
static void prueba_memoria(void)
{
    const uint64_t w = 2560, h = 1440, puntos = w * h, pagina = 2 * MIB;
    uint64_t celdas = 0;
    for (uint64_t i = 0, a = w, b = h; i < 10; i++, a = (a + 1) / 2, b = (b + 1) / 2)
        celdas += a * b;
    const uint64_t guarda = (1 + 2 * ((w + 7) / 8) * ((h + 7) / 8) + puntos) * 4;
    const uint64_t trabajo = (puntos * 8 * 3 + puntos * 4 + celdas * 8 + guarda + puntos * 8 + pagina - 1) / pagina * pagina;
    const uint64_t fijo = 6ull * 33423360 + 0xa0000 + 2 * MIB;
    EXPECT(trabajo == 180 * MIB);
    EXPECT(fijo + trabajo + 64 * MIB <= CP_RECORTE && fijo + trabajo + 64 * MIB > 256 * MIB);
}

int main(void)
{
    for (unsigned k = 0; k < 2; k++)
        for (unsigned i = 0; i < 16; i++)
            for (unsigned j = 0; j < 4; j++)
                listas[k][i][j] = 0x1000000ull * (k * 16 + i + 1) + j;
    for (unsigned i = 0; i < 8; i++)
        atributos[i] = 100 + i;
    prueba_igual();
    prueba_reserva();
    prueba_nucleo();
    prueba_memoria();
    printf("compacto_test: %s\n", fallos ? "FALLOS" : "bien");
    return fallos != 0;
}
