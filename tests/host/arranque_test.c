/* arranque_test.c - la prueba de arranque contra un juego simulado. La pieza es la de verdad (arranque/pieza.c),
 * compilada para este ordenador; el juego simulado la llama por sus punteros, como haria el juego.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "../../arranque/arranque.h"
#include "../../sonda/posiciones.h"

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            fallos++; \
        } \
    } while (0)

#define RESERVA (6236 * ARR_MIB)
#define E_AMPR  ENLACE_AMPR_GIVE

uint64_t arr_pieza(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
struct arr_gancho *arr_gancho_de_prueba;

/* --- el sistema simulado --- */
static struct {
    uint64_t libre, visto[6], fisica;
    unsigned allocs, maps, unmaps, releases, niega_map;
    uint64_t niega_mayor_que; /* las peticiones de esa cantidad o menos se conceden, las mayores no */
} so;

static uint64_t concede(uint64_t bytes, uint64_t salida)
{
    if (bytes > so.libre || bytes > so.niega_mayor_que)
        return 0x80020023u;
    so.libre -= bytes;
    so.fisica += 0x200000;
    *(uint64_t *)(uintptr_t)salida = so.fisica;
    return 0;
}
static void ve(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    const uint64_t v[6] = { a, b, c, d, e, f };
    memcpy(so.visto, v, sizeof v);
}
static uint64_t f_alloc(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    so.allocs++;
    if (c != ARR_BLOQUE_BYTES)
        ve(a, b, c, d, e, f);
    return concede(c, f);
}
static uint64_t f_main(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    ve(a, b, c, d, e, f);
    return concede(a, d);
}
static uint64_t f_ampr(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    ve(a, b, c, d, e, f);
    return concede(c, f);
}
static uint64_t f_map(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    if (b != ARR_BLOQUE_BYTES)
        ve(a, b, c, d, e, f);
    if (++so.maps == so.niega_map)
        return 0x80020016u;
    void *en = mmap(NULL, b, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    *(void **)(uintptr_t)a = en;
    return en == MAP_FAILED;
}
static uint64_t f_unmap(uint64_t a, uint64_t b)
{
    so.unmaps++;
    return (uint64_t)munmap((void *)(uintptr_t)a, b);
}
static uint64_t f_release(uint64_t a, uint64_t b)
{
    (void)a;
    so.releases++;
    so.libre += b;
    return 0;
}
static void sistema_nuevo(void)
{
    memset(&so, 0, sizeof so);
    so.libre = RESERVA + (27 + 5) * ARR_MIB; /* lo que el juego pide antes, su reserva, y los 5 MiB que sobran */
    so.niega_mayor_que = UINT64_MAX;
}

/* --- el juego simulado: ocupa lo mismo que el de verdad; hasta los enlaces (su codigo) no se puede ni leer --- */
#define MARCA_EN    10u
static uint8_t pieza[64]; /* lo que se escribe en el juego: solo importa donde lleva la marca */

struct juego {
    uint8_t *datos;
    uint64_t base;
    int parado, muerto, ejecutable, no_para;
    unsigned ms, escrituras, falla_escritura, sigue_fallando, falla_permiso, fuera_de_sitio, sin_parar;
    unsigned pide_ms, cierra_ms, avisos;
    int por; /* por que funcion pide su reserva: un arr_ganchos, -1 = por ninguna */
    char texto[16384];
};

static uint8_t *en(struct juego *j, uint32_t p)
{
    return j->datos + (p - RELRO_DESDE);
}
static void pon64(struct juego *j, uint32_t p, uint64_t v)
{
    memcpy(en(j, p), &v, 8);
}
static uint64_t ve64(struct juego *j, uint32_t p)
{
    uint64_t v;
    memcpy(&v, en(j, p), 8);
    return v;
}
#define DIR(f) ((uint64_t)(uintptr_t)(f))

static const uint32_t enlace_de[ARR_GANCHOS] = { ENLACE_ALLOC_DIRECT, ENLACE_ALLOC_MAIN, E_AMPR, ENLACE_MAP_DIRECT };

/* el juego llama a una funcion por su puntero: a la del sistema, o a la pieza que haya ahi */
static uint64_t llama(struct juego *j, uint32_t enlace, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    const uint64_t destino = ve64(j, enlace);
    if (destino < j->base || destino >= j->base + FIN_PAGINA)
        return ((uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))(uintptr_t)destino)(a, b, c, d, e, f);
    EXPECT(j->ejecutable && !memcmp((void *)(uintptr_t)destino, pieza, MARCA_EN));
    uint64_t g;
    memcpy(&g, (void *)(uintptr_t)(destino + MARCA_EN), 8);
    arr_gancho_de_prueba = (struct arr_gancho *)(uintptr_t)g;
    return arr_pieza(a, b, c, d, e, f);
}

static uint64_t pide(struct juego *j, int por, uint64_t bytes, uint64_t *fisica)
{
    return por == ARR_ALLOC_MAIN ? llama(j, enlace_de[por], bytes, 0x200000, 3, DIR(fisica), 0, 0)
                                 : llama(j, enlace_de[por], 1, 2, bytes, 4, 5, DIR(fisica));
}

static int permitido(uint64_t p, size_t n)
{
    for (unsigned i = 0; i < ARR_GANCHOS; i++)
        if (p == enlace_de[i] && n == 8)
            return 1;
    return p >= FIN_DATOS && p + n <= FIN_PAGINA;
}

static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    struct juego *j = ctx;
    const uint64_t p = dir - j->base;
    if (p < RELRO_DESDE || p + n > FIN_PAGINA) {
        j->fuera_de_sitio++;
        return -1;
    }
    if (j->muerto)
        return -1;
    memcpy(a, en(j, (uint32_t)p), n);
    return 0;
}
static int escribir(void *ctx, uint64_t dir, const void *de, size_t n)
{
    struct juego *j = ctx;
    const uint64_t p = dir - j->base;
    j->sin_parar += !j->parado;
    if (!permitido(p, n)) {
        j->fuera_de_sitio++;
        return -1;
    }
    j->escrituras++;
    if (j->falla_escritura && (j->escrituras == j->falla_escritura ||
                               (j->sigue_fallando && j->escrituras > j->falla_escritura))) {
        if (!j->sigue_fallando)
            memcpy(en(j, (uint32_t)p), de, n); /* entro, pero no se pudo comprobar */
        return -1;
    }
    memcpy(en(j, (uint32_t)p), de, n);
    return 0;
}
static uint64_t funcion(void *ctx, const char *biblioteca, const char *nombre)
{
    struct juego *j = ctx;
    static const struct { const char *nombre; uint64_t (*f)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t); } l[] = {
        { "sceKernelAllocateDirectMemory", f_alloc }, { "sceKernelAllocateMainDirectMemory", f_main },
        { "sceKernelMapDirectMemory", f_map } };
    j->sin_parar += !j->parado;
    if (strcmp(biblioteca, "libkernel.sprx")) /* como en la consola: la otra no se encuentra por su nombre */
        return 0;
    if (!strcmp(nombre, "sceKernelMunmap"))
        return DIR(f_unmap);
    if (!strcmp(nombre, "sceKernelReleaseDirectMemory"))
        return DIR(f_release);
    for (unsigned i = 0; i < sizeof l / sizeof l[0]; i++)
        if (!strcmp(nombre, l[i].nombre))
            return DIR(l[i].f);
    return 0;
}
static int parar(void *ctx)
{
    struct juego *j = ctx;
    j->parado = !j->no_para;
    return j->no_para ? -1 : 0;
}
static void seguir(void *ctx)
{
    ((struct juego *)ctx)->parado = 0;
}
static int ejecutable(void *ctx, uint64_t dir, size_t n, int si)
{
    struct juego *j = ctx;
    j->sin_parar += !j->parado;
    j->fuera_de_sitio += dir != j->base + FIN_DATOS || n != FIN_PAGINA - FIN_DATOS;
    if (si && j->falla_permiso)
        return -1;
    j->ejecutable = si;
    return 0;
}
static int abierto(void *ctx)
{
    return !((struct juego *)ctx)->muerto;
}
static void esperar(void *ctx, unsigned ms)
{
    struct juego *j = ctx;
    uint64_t fisica = 0;
    const unsigned antes = j->ms;
    j->ms += ms;
    EXPECT(!j->parado);
    if (j->pide_ms && antes < j->pide_ms && j->ms >= j->pide_ms) {
        EXPECT(pide(j, ARR_ALLOC_DIRECT, 27 * ARR_MIB, &fisica) == 0);
        if (j->por >= 0)
            EXPECT(pide(j, j->por, RESERVA, &fisica) == 0 && fisica);
    }
    if (j->cierra_ms && j->ms >= j->cierra_ms)
        j->muerto = 1;
}
static void linea(void *ctx, const char *t)
{
    struct juego *j = ctx;
    const size_t n = strlen(j->texto);
    snprintf(j->texto + n, sizeof j->texto - n, "%s\n", t);
}
static void aviso(void *ctx, const char *t)
{
    (void)t;
    ((struct juego *)ctx)->avisos++;
}

static struct juego *juego_nuevo(void)
{
    static struct juego j;
    if (j.base)
        munmap((void *)(uintptr_t)j.base, FIN_PAGINA);
    memset(&j, 0, sizeof j);
    uint8_t *todo = mmap(NULL, FIN_PAGINA, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (todo == MAP_FAILED || mprotect(todo + RELRO_DESDE, FIN_PAGINA - RELRO_DESDE, PROT_READ | PROT_WRITE) != 0)
        exit(2);
    j.base = DIR(todo);
    j.datos = todo + RELRO_DESDE;
    pon64(&j, PSSR_TABLA + 13 * 8, j.base + PSSR_FUNCION);
    pon64(&j, TAA2U_TABLA + 13 * 8, j.base + TAA2U_FUNCION);
    pon64(&j, ENLACE_ALLOC_DIRECT, DIR(f_alloc));
    pon64(&j, ENLACE_ALLOC_MAIN, DIR(f_main));
    pon64(&j, ENLACE_MAP_DIRECT, DIR(f_map));
    static const uint32_t ampr[] = AMPR_FUNCIONES;
    for (unsigned i = 0; i < sizeof ampr / sizeof ampr[0]; i++) /* solo se llama a f_ampr; las demas son sus vecinas */
        pon64(&j, ENLACES_AMPR + i * 8, DIR(f_ampr) + ampr[i] - ampr[6]);
    pon64(&j, EN_USO, 3000 * ARR_MIB);
    pon64(&j, MAXIMO, 4545 * ARR_MIB);
    j.pide_ms = 700;
    j.por = ARR_AMPR_GIVE;
    sistema_nuevo();
    return &j;
}
static enum arr_final prueba(struct juego *j)
{
    const struct arr_sistema s = { leer, escribir, funcion, parar, seguir, ejecutable, abierto, esperar, linea, aviso,
                                   j, j->base, 13654 * ARR_MIB, pieza, sizeof pieza };
    const enum arr_final f = arr_prueba(&s);
    EXPECT(!j->fuera_de_sitio && !j->sin_parar && !j->parado);
    return f;
}
static const struct arr_bloque *bloque(struct juego *j)
{
    return (const struct arr_bloque *)(const void *)en(j, ARR_BLOQUE_EN);
}
/* el juego como antes de la prueba: sus punteros, su cola vacia y sin permiso */
static int intacto(struct juego *j)
{
    int bien = !j->ejecutable && ve64(j, ENLACE_ALLOC_DIRECT) == DIR(f_alloc) && ve64(j, ENLACE_ALLOC_MAIN) == DIR(f_main) &&
               ve64(j, ENLACE_MAP_DIRECT) == DIR(f_map) && ve64(j, E_AMPR) == DIR(f_ampr);
    for (uint32_t p = FIN_DATOS; p < FIN_PAGINA; p++)
        bien = bien && *en(j, p) == 0;
    return bien;
}

static void prueba_normal(void)
{
    static const int por[] = { ARR_AMPR_GIVE, ARR_ALLOC_DIRECT, ARR_ALLOC_MAIN };
    for (unsigned i = 0; i < 3; i++) {
        struct juego *j = juego_nuevo();
        j->por = por[i];
        EXPECT(prueba(j) == ARR_CONSEGUIDO && j->avisos == 1);
        const struct arr_bloque *b = bloque(j);
        EXPECT(b->reservas == 1 && b->recortadas == 1 && b->bloques == ARR_BLOQUES && b->recorte_rc == 0);
        /* lo que el sistema ve: 256 MiB menos, y los demas argumentos como los puso el juego */
        const int m = por[i] == ARR_ALLOC_MAIN;
        EXPECT(so.visto[m ? 0 : 2] == RESERVA - ARR_RECORTE);
        EXPECT(m ? so.visto[1] == 0x200000 && so.visto[2] == 3 : so.visto[0] == 1 && so.visto[1] == 2 && so.visto[3] == 4 && so.visto[4] == 5);
        EXPECT(b->anotadas == 1 && b->peticion[0].pedido == RESERVA && b->peticion[0].dado == RESERVA - ARR_RECORTE &&
               b->peticion[0].resultado && b->peticion[0].gancho == (uint32_t)por[i]);
        EXPECT(strstr(j->texto, "minuto 9") && strstr(j->texto, "se piden 5980.0"));
        /* otra reserva: tambien recortada, sin tomar mas bloques */
        const unsigned maps = so.maps;
        uint64_t f = 0;
        so.libre = 2 * RESERVA;
        EXPECT(pide(j, por[i], RESERVA, &f) == 0 && b->recortadas == 2 && so.maps == maps && b->bloques == ARR_BLOQUES);
        /* puesta a la vista: tambien recortada; una zona de 3.116 MiB, entera */
        void *donde = 0;
        EXPECT(llama(j, ENLACE_MAP_DIRECT, DIR(&donde), 3116 * ARR_MIB, 7, 8, 9, 10) == 0 && so.visto[1] == 3116 * ARR_MIB && so.visto[5] == 10);
        EXPECT(llama(j, ENLACE_MAP_DIRECT, DIR(&donde), RESERVA, 7, 8, 9, 10) == 0 && so.visto[1] == RESERVA - ARR_RECORTE);
    }
}

static void prueba_negativas(void)
{
    /* el sistema niega la recortada: se pide la entera y no se toma nada */
    struct juego *j = juego_nuevo();
    so.niega_mayor_que = 0;
    j->por = -1;
    j->pide_ms = 0;
    j->cierra_ms = 1000;
    EXPECT(prueba(j) == ARR_CERRADO && strstr(j->texto, "ninguna pieza llego a funcionar"));
    uint64_t f = 0;
    j->muerto = 0;
    EXPECT(pide(j, ARR_AMPR_GIVE, RESERVA, &f) == 0x80020023u && so.visto[2] == RESERVA);
    EXPECT(bloque(j)->reservas == 1 && !bloque(j)->recortadas && bloque(j)->recorte_rc == (int32_t)0x80020023 && !so.maps);
    /* sin recorte concedido, ponerla a la vista no se recorta */
    void *donde = 0;
    EXPECT(llama(j, ENLACE_MAP_DIRECT, DIR(&donde), RESERVA, 0, 0, 0, 0) == 0 && so.visto[1] == RESERVA);

    /* no hay sitio para todos los bloques: ninguno, y todo devuelto */
    j = juego_nuevo();
    so.libre = RESERVA - ARR_RECORTE + 27 * ARR_MIB + 3 * ARR_BLOQUE_BYTES;
    EXPECT(prueba(j) == ARR_SIN_MEMORIA && strstr(j->texto, "peticion 1: sceAmprAmmGiveDirectMemory") && so.unmaps == 3 && so.releases == 3 && so.libre == 3 * ARR_BLOQUE_BYTES);
    EXPECT(bloque(j)->bloques_rc == (int32_t)0x80020023 && !bloque(j)->bloque_en[0] && bloque(j)->recortadas == 1);
    j = juego_nuevo();
    so.niega_map = 5;
    EXPECT(prueba(j) == ARR_SIN_MEMORIA && so.unmaps == 4 && so.releases == 5 && bloque(j)->bloques_rc == (int32_t)0x80020016);

    /* mas peticiones de las que caben en la lista */
    j = juego_nuevo();
    EXPECT(prueba(j) == ARR_CONSEGUIDO);
    so.libre = UINT64_MAX;
    for (unsigned i = 0; i < 2 * ARR_PETICIONES; i++)
        EXPECT(pide(j, ARR_AMPR_GIVE, 2 * ARR_MIB, &f) == 0 && so.visto[2] == 2 * ARR_MIB);
    EXPECT(bloque(j)->peticion[ARR_PETICIONES - 1].pedido == 2 * ARR_MIB && bloque(j)->anotadas == 1 + 2 * ARR_PETICIONES);
}

static void prueba_no_escribe(void)
{
    struct juego *j = juego_nuevo(); /* otra version */
    pon64(j, PSSR_TABLA + 13 * 8, j->base + PSSR_FUNCION + 0x100);
    EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras);
    j = juego_nuevo(); /* aun sin enlazar del todo */
    pon64(j, ENLACE_MAP_DIRECT, 0);
    EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras && j->ms >= 15000);
    j = juego_nuevo(); /* otro programa ha cambiado un puntero, hacia dentro y hacia fuera del juego */
    pon64(j, ENLACE_ALLOC_DIRECT, j->base + FIN_DATOS);
    j->pide_ms = 0;
    EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras);
    j = juego_nuevo();
    pon64(j, ENLACE_ALLOC_DIRECT, DIR(f_ampr) - 0x4000);
    j->pide_ms = 0;
    EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras);
    j = juego_nuevo(); /* la cola en uso */
    *en(j, FIN_PAGINA - 1) = 1;
    EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras);
    for (unsigned i = 0; i < 8; i++) { /* una vecina cambiada: no es la biblioteca conocida */
        j = juego_nuevo();
        pon64(j, ENLACES_AMPR + i * 8, ve64(j, ENLACES_AMPR + i * 8) + 0x10);
        j->pide_ms = 0;
        EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras && strstr(j->texto, "sceAmprAmmGiveDirectMemory no esta en su sitio"));
    }
    for (unsigned i = 0; i < ARR_GANCHOS; i++) { /* el mismo puntero dos veces en la tabla: no se sabe cual usa el juego */
        static const uint32_t en[ARR_GANCHOS] = { ENLACE_ALLOC_DIRECT, ENLACE_ALLOC_MAIN, E_AMPR, ENLACE_MAP_DIRECT };
        j = juego_nuevo();
        pon64(j, 0x0a338100u, ve64(j, en[i]));
        j->pide_ms = 0;
        EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras);
    }
    j = juego_nuevo(); /* no se deja parar */
    j->no_para = 1;
    EXPECT(prueba(j) == ARR_NADA_ESCRITO && !j->escrituras);
}

static void prueba_deshace(void)
{
    struct juego *j = juego_nuevo();
    prueba(j);
    const unsigned todas = j->escrituras;
    EXPECT(todas == 1 + 4 + 4); /* el bloque, cuatro piezas y cuatro punteros */
    for (unsigned k = 1; k <= todas; k++) {
        j = juego_nuevo();
        j->falla_escritura = k;
        EXPECT(prueba(j) == ARR_DESHECHO && intacto(j));
        j = juego_nuevo(); /* y desde ahi no entra ninguna mas */
        j->falla_escritura = k, j->sigue_fallando = 1;
        EXPECT(prueba(j) == (k > 6 ? ARR_A_MEDIAS : ARR_DESHECHO));
        if (k > 6) { /* un puntero sigue en su pieza: la pieza sigue ahi y deja pasar */
            uint64_t f = 0;
            EXPECT(j->ejecutable && pide(j, ARR_ALLOC_DIRECT, 27 * ARR_MIB, &f) == 0 && f);
        }
    }
    j = juego_nuevo();
    j->falla_permiso = 1;
    EXPECT(prueba(j) == ARR_DESHECHO && intacto(j));
}

static void prueba_cierres(void)
{
    struct juego *j = juego_nuevo();
    j->por = -1, j->cierra_ms = 900;
    EXPECT(prueba(j) == ARR_CERRADO && strstr(j->texto, "antes de recortar"));
    j = juego_nuevo();
    j->cierra_ms = 60000;
    EXPECT(prueba(j) == ARR_CERRADO && strstr(j->texto, "ya recortada"));
    j = juego_nuevo(); /* la pide por otro camino */
    j->por = -1;
    EXPECT(prueba(j) == ARR_SIN_RESERVA);
}

int main(void)
{
    const uint64_t marca = ARR_MARCA;
    memset(pieza, 0x90, sizeof pieza);
    memcpy(pieza + MARCA_EN, &marca, 8);
    prueba_normal();
    prueba_negativas();
    prueba_no_escribe();
    prueba_deshace();
    prueba_cierres();
    printf("arranque_test: %s\n", fallos ? "MAL" : "bien");
    return fallos != 0;
}
