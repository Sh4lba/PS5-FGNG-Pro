/* entrada_juego.h - el juego y el sistema de mentira de la prueba de entrada. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Las dos piezas y el nucleo son el codigo de verdad, compilado para este ordenador; en la memoria del juego se escriben sus
 * bytes de la consola, y se comprueba que son esos los que hay cuando el juego llega a ellos. */
#ifndef ENTRADA_JUEGO_H
#define ENTRADA_JUEGO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../entrada/entrada.h"
#ifndef OTRA_GPU /* tests/host/carga_test.c trae la suya */
#include "entrada_gpu.h"
#endif

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            fallos++; \
        } \
    } while (0)

#define DIR(f) ((uint64_t)(uintptr_t)(f))
#define RESERVA (ENT_RESERVA_MIB * ENT_MIB)
#define VENTANA 0x200000u /* la memoria de GPU que pide el nucleo */
#define PERIODO_MS 33u    /* el juego a 30 imagenes por segundo */

typedef uint64_t (*funcion6)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t cp_registro(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t cp_reserva(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t ng_stub_flip(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
int ng_core_entry(struct ng_shared *);
int entra_de_prueba(uint64_t en, struct ng_shared *s);
struct cp_bloque *cp_bloque_de_prueba;
uint64_t reloj_de_prueba, giro_datos_de_prueba;

static struct ent_piezas piezas;

struct juego {
    uint8_t *datos;
    uint64_t base, trozo_de_pantalla;
    int parado, muerto, ejecutable;
    unsigned ms, escrituras, sin_parar, fuera_de_sitio, avisos, paradas, cambios, registros;
    /* lo que se le pide que haga mal */
    unsigned falla_escritura, sigue_fallando, falla_permiso, falla_permiso_nucleo, no_para_desde, cierra_ms;
    unsigned sin_cambios_desde, sin_cambios_hasta, otro_registro_ms, rechaza_desde;
    const char *no_encuentra;
    int no_registra, no_reserva, pantallas, pantallas2, lee_la_pieza;
    unsigned reserva_ms, registro_ms; /* en la consola registra antes de pedir la reserva (29 de diciembre, 09:15) */
    unsigned a_los_ms;
    void (*a_los_20)(void); /* algo que le pasa al juego a los 20 s, con la memoria tomada y el nucleo aun fuera */
    uint64_t formato, formato2;
    uint32_t lista[4096];
    struct cb_head dcb;
    char texto[65536];
};
static struct juego *jg;

/* --- el sistema --- */
static struct {
    uint64_t libre, fisica;
    struct { uint64_t en, bytes; int ejecutable; } tomada[16];
    unsigned allocs, maps, unmaps, releases, niega_map, niega_ampliado, cambios, ritmos, esperas, registros, malos, sin_hueco;
    uint64_t niega_bytes;
} so;

static uint64_t concede(uint64_t bytes, uint64_t salida)
{
    if (bytes > so.libre || bytes == so.niega_bytes)
        return 0x80020023u;
    so.libre -= bytes, so.fisica += 0x4000000;
    *(uint64_t *)(uintptr_t)salida = so.fisica;
    return 0;
}
static uint64_t f_alloc(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    (void)a, (void)b, (void)d, (void)e;
    so.allocs++;
    return concede(c, f);
}
static uint64_t f_ampr(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    (void)a, (void)b, (void)d, (void)e;
    return concede(c, f);
}
#ifndef OTRA_GPU
/* los programas de FGNG llevan dentro en que ventana de direcciones tiene que caer su memoria: aqui, donde caiga */
static void pon_ventana(uint64_t en)
{
    const uint8_t *const todos[] = { ng_probe_fill, ng_probe_copy, ng_probe_blend, ng_probe_overlay };
    for (unsigned i = 0; i < 4; i++)
        ((struct ngs_header *)(uintptr_t)todos[i])->address32_hi = (uint32_t)(en >> 32);
    gfx.bloque = en;
}
#define F_ESTADO f_ritmo /* lo que contesta la pantalla */
#endif
static uint64_t f_map(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t alineado)
{
    (void)c, (void)d, (void)e;
    if (++so.maps == so.niega_map)
        return 0x80020016u;
    uint8_t *todo = mmap(NULL, b + alineado, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    const uint64_t en = (DIR(todo) + alineado - 1) & ~(alineado - 1);
    for (unsigned i = 0; todo != MAP_FAILED && i < 16; i++)
        if (!so.tomada[i].en) {
            so.tomada[i].en = en, so.tomada[i].bytes = b, so.tomada[i].ejecutable = 0;
            if (b == VENTANA)
                pon_ventana(en);
            *(uint64_t *)(uintptr_t)a = en;
            return 0;
        }
    exit(2);
}
static uint64_t f_unmap(uint64_t a, uint64_t b)
{
    so.unmaps++;
    for (unsigned i = 0; i < 16; i++)
        if (so.tomada[i].en == a && so.tomada[i].bytes == b) {
            so.tomada[i].en = 0;
            return (uint64_t)munmap((void *)(uintptr_t)a, b);
        }
    so.malos++;
    return 0x80020016u;
}
static uint64_t f_release(uint64_t a, uint64_t b)
{
    (void)a;
    so.releases++;
    so.libre += b;
    return 0;
}
static int32_t f_avail(int64_t desde, int64_t hasta, uint64_t alineado, int64_t *en, uint64_t *bytes)
{
    (void)desde, (void)hasta, (void)alineado;
    *en = 0, *bytes = so.libre;
    return 0;
}
static int suya(uint64_t desde, uint64_t bytes)
{
    for (unsigned i = 0; i < 16; i++)
        if (so.tomada[i].en && desde >= so.tomada[i].en && desde + bytes <= so.tomada[i].en + so.tomada[i].bytes)
            return 1;
    return 0;
}
static uint32_t *f_hueco(void *cb, uint32_t palabras)
{
    struct cb_head *c = cb;
    if (so.sin_hueco && so.cambios >= so.sin_hueco)
        return NULL;
    uint32_t *p = c->up;
    c->up += palabras;
    for (uint32_t *q = p; q < c->up; q++)
        *q = 0xffff1000u;
    return p;
}
#ifndef OTRO_CAMBIO /* tests/host/integra_test.c trae los suyos: su pantalla ensena tambien los fotogramas de FGNG */
static uint64_t f_cambio(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    so.cambios++;
    so.malos += a != DIR(&jg->dcb) || b != 77 || c != (so.cambios - 1) % 2 || d != 1 || e != 5 || f != 6;
    return 42;
}
static uint64_t f_ritmo(void)
{
    so.ritmos++;
    return 0;
}
static uint64_t f_espera(void)
{
    so.esperas++;
    return 0;
}
#endif
static uint64_t f_registro(uint64_t pantalla, uint64_t conjunto, uint64_t primera, uint64_t lista, uint64_t cuantas, uint64_t atributo,
                           uint64_t a7, uint64_t a8)
{
    so.registros++;
    so.malos += pantalla != 77 || conjunto || primera || !lista || !atributo || a7 != 7 || a8 != 8;
    return cuantas > (uint64_t)jg->pantallas && so.niega_ampliado ? 0x80290009u : 0;
}

/* --- el juego: ocupa lo mismo que el de verdad; hasta los enlaces (su codigo) no se puede ni leer --- */
static uint8_t *en(uint32_t p)
{
    return jg->datos + (p - RELRO_DESDE);
}
static void pon64(uint32_t p, uint64_t v)
{
    memcpy(en(p), &v, 8);
}
static uint64_t ve64(uint32_t p)
{
    uint64_t v;
    memcpy(&v, en(p), 8);
    return v;
}

/* los bytes de la pieza en su sitio, con la direccion dentro en vez de la marca. Devuelve esa direccion */
static uint64_t pieza_puesta(uint32_t donde, const uint8_t *de, uint32_t bytes, uint64_t marca)
{
    uint64_t direccion = 0;
    for (uint32_t k = 0; k < bytes; k++) {
        if (k + 8 <= bytes && !memcmp(de + k, &marca, 8)) {
            memcpy(&direccion, en(donde + k), 8);
            k += 7;
        } else if (*en(donde + k) != de[k]) {
            return 0;
        }
    }
    return direccion;
}

/* el juego llama por su puntero: a la funcion del sistema, o a la pieza que haya ahi */
static uint64_t llama(uint32_t enlace, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t a7, uint64_t a8)
{
    const uint64_t destino = ve64(enlace);
    if (destino < jg->base || destino >= jg->base + FIN_PAGINA) {
        typedef uint64_t (*funcion8)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
        return ((funcion8)(uintptr_t)destino)(a, b, c, d, e, f, a7, a8);
    }
    EXPECT(jg->ejecutable);
    const uint64_t desde = destino - jg->base;
#ifdef LLAMA_ESCALA
    if (desde == INT_ESCALA_EN)
        return LLAMA_ESCALA(a, b, c, d, e, f);
#endif
    if (desde == ENT_GIRO_EN) {
        giro_datos_de_prueba = pieza_puesta(ENT_GIRO_EN, piezas.giro, piezas.giro_bytes, NG_STUB_PLACEHOLDER);
        EXPECT(giro_datos_de_prueba == jg->base + ENT_DATOS_EN);
        return ng_stub_flip(a, b, c, d, e, f);
    }
    cp_bloque_de_prueba = (struct cp_bloque *)(uintptr_t)pieza_puesta(ENT_LANZA_EN, piezas.lanza, piezas.lanza_bytes, CP_MARCA);
    EXPECT(DIR(cp_bloque_de_prueba) == jg->base + ENT_LANZAMIENTO_EN);
    if (desde == ENT_LANZA_EN + CP_ENTRADA_RESERVA)
        return cp_reserva(a, b, c, d, e, f);
    EXPECT(desde == ENT_LANZA_EN + CP_ENTRADA_REGISTRO);
    return cp_registro(a, b, c, d, e, f, a7, a8);
}

/* la pieza entra en el nucleo: lo que hay en su memoria es su imagen y ceros detras, y se puede ejecutar */
int entra_de_prueba(uint64_t donde, struct ng_shared *s)
{
    const uint8_t *m = (const uint8_t *)(uintptr_t)s->region;
    int bien = 0;
    for (unsigned i = 0; i < 16; i++)
        bien |= so.tomada[i].en == s->region && so.tomada[i].bytes == s->region_bytes && so.tomada[i].ejecutable;
    EXPECT(bien && donde == s->region + s->entry_offset && !memcmp(m, piezas.nucleo, piezas.nucleo_bytes));
    for (uint64_t i = piezas.nucleo_bytes; i < s->region_bytes; i++)
        bien = bien && m[i] == 0;
    EXPECT(bien);
    return ng_core_entry(s);
}

static const struct ng_shared *datos_fgng(void)
{
    return (const struct ng_shared *)(const void *)en(ENT_DATOS_EN);
}

static void cambia_imagen(void)
{
    const int espera = datos_fgng()->copy == NG_COPY_HELD;
#ifdef ANTES_DEL_CAMBIO
    ANTES_DEL_CAMBIO();
#endif
    jg->dcb = (struct cb_head){ jg->lista, jg->lista + 4096, jg->lista + 16, jg->lista + 4096 };
    for (unsigned i = 0; i < 16; i++) /* lo que el juego ya habia puesto */
        jg->lista[i] = 0xffff1000u;
    EXPECT(llama(ENLACE_CAMBIO, DIR(&jg->dcb), 77, jg->cambios % 2, 1, 5, 6, 0, 0) == 42);
    jg->cambios++;
#ifndef OTRO_CAMBIO
    EXPECT(so.cambios == jg->cambios);
#endif
    EXPECT(!espera || datos_fgng()->copy != NG_COPY_HELD || jg->dcb.up == jg->lista + 16); /* en espera no pone nada en la lista */
    const int rc = gpu_ejecuta(jg->lista, jg->dcb.up);
    if (rc != 0)
        printf("la GPU no entiende la lista: %d\n", rc);
    EXPECT(rc == 0);
}

static void registra(uint64_t formato)
{
    struct { uint64_t datos, meta, r0, r1; } dos[4] = { { 0 } };
    uint64_t atributo[8] = { 0, (uint64_t)3840 << 32, 2160, 0, formato };
    for (int i = 0; i < jg->pantallas; i++)
        dos[i].datos = jg->trozo_de_pantalla + (uint64_t)i * 0x2000000;
    jg->registros++;
    EXPECT(llama(ENLACE_REGISTRO, 77, 0, 0, DIR(dos), (uint64_t)jg->pantallas, DIR(atributo), 7, 8) == 0);
}

#ifndef OTRA_GPU
#define TOCA_CAMBIO (jg->ms % PERIODO_MS == 0)
#endif
/* un milisegundo del juego en marcha */
static void vive(void)
{
    uint64_t fisica = 0;
    jg->ms++;
#ifdef PASA_UN_MS
    PASA_UN_MS();
#else
    reloj_de_prueba += 1000000;
#endif
    if (jg->ms == jg->reserva_ms && !jg->no_reserva) {
        EXPECT(llama(ENLACE_ALLOC_DIRECT, 0, 0, 27 * ENT_MIB, 0, 0, DIR(&fisica), 0, 0) == 0);
        const uint64_t rc = llama(ENLACE_AMPR_GIVE, 1, 2, RESERVA, 4, 5, DIR(&fisica), 0, 0);
        EXPECT(rc == 0 || so.niega_bytes);
        jg->muerto = rc != 0; /* sin su reserva el juego no puede seguir */
    }
    if (jg->ms == jg->registro_ms && !jg->no_registra)
        registra(jg->formato);
    if (jg->otro_registro_ms && jg->ms == jg->otro_registro_ms) {
        jg->pantallas = jg->pantallas2 ? jg->pantallas2 : jg->pantallas;
        registra(jg->formato2);
    }
    if (jg->a_los_20 && jg->ms == (jg->a_los_ms ? jg->a_los_ms : 20000))
        jg->a_los_20();
    const int quieto = jg->sin_cambios_desde && jg->ms >= jg->sin_cambios_desde && jg->ms < jg->sin_cambios_hasta;
    if (jg->ms > jg->registro_ms + 100 && !jg->no_registra && TOCA_CAMBIO && !quieto)
        cambia_imagen();
    if (jg->rechaza_desde && jg->ms >= jg->rechaza_desde)
        *en(RECHAZADO) = 1;
    if (jg->cierra_ms && jg->ms >= jg->cierra_ms)
        jg->muerto = 1;
}

/* --- lo que la prueba le pide a la consola (arranque/sistema.h) --- */
static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    const uint64_t p = dir - jg->base;
    (void)ctx;
    if (jg->muerto)
        return -1;
#ifdef LEE_OTRA_COSA
    if (LEE_OTRA_COSA(dir, a, n))
        return 0;
#endif
    if (jg->lee_la_pieza && suya(dir, n)) {
        memcpy(a, (const void *)(uintptr_t)dir, n);
        return 0;
    }
    if (p < RELRO_DESDE || p + n > FIN_PAGINA) {
        jg->fuera_de_sitio++;
        return -1;
    }
    memcpy(a, en((uint32_t)p), n);
#ifdef DESPUES_DE_LEER
    DESPUES_DE_LEER((uint32_t)p, a, n);
#endif
    return 0;
}
static int permitido(uint64_t dir, size_t n)
{
    const uint64_t p = dir - jg->base;
    if (n == 8 && (p == ENLACE_AMPR_GIVE || p == ENLACE_REGISTRO || p == ENLACE_CAMBIO))
        return 1;
#ifdef PUNTERO_DE_MAS
    if (n == 8 && p == PUNTERO_DE_MAS)
        return 1;
#endif
    return (p >= FIN_DATOS && p + n <= FIN_PAGINA) || suya(dir, n);
}
static int escribir(void *ctx, uint64_t dir, const void *de, size_t n)
{
    (void)ctx;
    jg->sin_parar += !jg->parado;
    if (jg->muerto)
        return -1;
    if (!permitido(dir, n)) {
        jg->fuera_de_sitio++;
        return -1;
    }
    jg->escrituras++;
    const int falla = jg->falla_escritura && (jg->escrituras == jg->falla_escritura ||
                                              (jg->sigue_fallando && jg->escrituras > jg->falla_escritura));
    if (!falla || !jg->sigue_fallando) /* una que falla sola ha entrado, pero no se pudo comprobar */
        memcpy((void *)(uintptr_t)dir, de, n);
    return falla ? -1 : 0;
}
static uint64_t funcion(void *ctx, const char *biblioteca, const char *nombre)
{
    const struct { const char *biblioteca, *nombre; uint64_t f; } l[] = {
#define F(b, n, f) { b ".sprx", n, DIR(f) }
        F("libkernel", "sceKernelAllocateDirectMemory", f_alloc), F("libkernel", "sceKernelMapDirectMemory", f_map),
        F("libkernel", "sceKernelMunmap", f_unmap), F("libkernel", "sceKernelReleaseDirectMemory", f_release),
        F("libkernel", "sceKernelAvailableDirectMemorySize", f_avail), F("libSceAgc", "sceAgcCbNop", f_hueco),
        F("libSceVideoOut", "sceVideoOutGetFlipStatus", F_ESTADO), F("libSceVideoOut", "sceVideoOutSetFlipRate", f_ritmo),
        F("libSceVideoOut", "sceVideoOutWaitVblank", f_espera),
#ifdef FUNCIONES_DE_MAS
        FUNCIONES_DE_MAS
#endif
    };
    (void)ctx;
    jg->sin_parar += !jg->parado;
    for (unsigned i = 0; i < sizeof l / sizeof l[0]; i++)
        if (!strcmp(nombre, l[i].nombre) && !strcmp(biblioteca, l[i].biblioteca) &&
            (!jg->no_encuentra || strcmp(nombre, jg->no_encuentra)))
            return l[i].f;
    return 0;
}
static int parar(void *ctx)
{
    (void)ctx;
    jg->paradas++;
#ifdef AL_PARAR
    AL_PARAR();
#endif
    jg->parado = !jg->muerto && (!jg->no_para_desde || jg->paradas < jg->no_para_desde);
    return jg->parado ? 0 : -1;
}
static void seguir(void *ctx)
{
    (void)ctx;
    jg->parado = 0;
}
static int ejecutable(void *ctx, uint64_t dir, size_t n, int si)
{
    (void)ctx;
    jg->sin_parar += !jg->parado;
    if (dir == jg->base + FIN_DATOS && n == FIN_PAGINA - FIN_DATOS) {
        if (si && jg->falla_permiso)
            return -1;
        jg->ejecutable = si;
        return 0;
    }
    for (unsigned i = 0; i < 16; i++)
        if (so.tomada[i].en == dir && so.tomada[i].bytes == n) {
            so.tomada[i].ejecutable = si && !jg->falla_permiso_nucleo;
            return jg->falla_permiso_nucleo ? -1 : 0;
        }
    jg->fuera_de_sitio++;
    return -1;
}
static int abierto(void *ctx)
{
    (void)ctx;
    return !jg->muerto;
}
static void esperar(void *ctx, unsigned ms)
{
    (void)ctx;
    EXPECT(!jg->parado);
    /* por el reloj: dentro de un cambio de imagen el nucleo tambien puede esperar */
    for (const uint64_t hasta = reloj_de_prueba + ms * 1000000ull; reloj_de_prueba < hasta && !jg->muerto;)
        vive();
}
static void linea(void *ctx, const char *t)
{
    const size_t n = strlen(jg->texto);
    (void)ctx;
    snprintf(jg->texto + n, sizeof jg->texto - n, "%s\n", t);
}
static void aviso(void *ctx, const char *t)
{
    (void)ctx, (void)t;
    jg->avisos++;
}

static void pon_grupo(uint32_t primero, const uint32_t *distancias, unsigned cuantas, uint32_t puntero, uint64_t funcion_suya)
{
    const uint64_t cero = funcion_suya - distancias[(puntero - primero) / 8];
    for (unsigned i = 0; i < cuantas; i++)
        pon64(primero + i * 8, cero + distancias[i]);
}

static void juego_nuevo(void)
{
    static const uint32_t ampr[] = AMPR_FUNCIONES, video[] = VIDEO_FUNCIONES, cambio[] = CAMBIO_FUNCIONES;
    static struct juego j;
    memset(&j, 0, sizeof j), memset(&so, 0, sizeof so), memset(&gfx, 0, sizeof gfx);
    jg = &j;
    uint8_t *todo = mmap(NULL, FIN_PAGINA, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (todo == MAP_FAILED || mprotect(todo + RELRO_DESDE, FIN_PAGINA - RELRO_DESDE, PROT_READ | PROT_WRITE) != 0)
        exit(2);
    j.base = DIR(todo), j.datos = todo + RELRO_DESDE;
    /* las dos pantallas del juego: sin permiso de nada, para que cualquier toque se note */
    j.trozo_de_pantalla = DIR(mmap(NULL, 0x8000000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
    j.pantallas = 2;
    j.registro_ms = 700, j.reserva_ms = 1500;
    j.formato = 0x8100070422000000ull;
    pon64(PSSR_TABLA + ENTRADA_EJECUTAR * 8, j.base + PSSR_FUNCION);
    pon64(TAA2U_TABLA + ENTRADA_EJECUTAR * 8, j.base + TAA2U_FUNCION);
    pon64(ENLACE_ALLOC_DIRECT, DIR(f_alloc));
    pon64(ENLACE_MAP_DIRECT, DIR(f_map));
    pon_grupo(ENLACES_AMPR, ampr, sizeof ampr / 4, ENLACE_AMPR_GIVE, DIR(f_ampr));
    pon_grupo(ENLACES_VIDEO, video, sizeof video / 4, ENLACE_REGISTRO, DIR(f_registro));
    pon_grupo(ENLACES_CAMBIO, cambio, sizeof cambio / 4, ENLACE_CAMBIO, DIR(f_cambio));
    pon64(EN_USO, 3000 * ENT_MIB);
    pon64(MAXIMO, 4890 * ENT_MIB);
    so.libre = RESERVA + (27 + 5) * ENT_MIB; /* lo que pide antes, su reserva, y los 5 MiB que sobran */
    gfx.suya = suya;
}

#ifndef OTRA_GPU
static enum ent_final prueba(void)
{
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion, .parar = parar, .seguir = seguir,
                                   .ejecutable = ejecutable, .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso,
                                   .base = jg->base, .memoria_fin = 13654 * ENT_MIB };
    const enum ent_final f = ent_prueba(&s, &piezas);
    EXPECT(!jg->fuera_de_sitio && !jg->sin_parar && !jg->parado && !so.malos && !gfx.fuera);
    EXPECT(!so.ritmos && !so.esperas); /* no toca el ritmo de la pantalla */
    return f;
}

#endif

/* cada caso en un proceso aparte: el nucleo guarda su estado en variables suyas, y en la consola nacen con cada juego */
static void aparte(const char *nombre, void (*caso)(unsigned), unsigned n)
{
    /* PARTE=0, 1 o 2: un caso de cada tres, para pasarlos en tres procesos a la vez */
    static unsigned cual;
    const char *const parte = getenv("PARTE");
    if (parte && cual++ % 3 != (unsigned)atoi(parte))
        return;
    fflush(stdout);
    const pid_t hijo = fork();
    if (hijo == 0) {
        fallos = 0;
        juego_nuevo();
        caso(n);
        if (fallos)
            printf("--- %s %u\n%s", nombre, n, jg->texto);
        fflush(stdout);
        _exit(fallos != 0);
    }
    int estado = 0;
    if (hijo < 0 || waitpid(hijo, &estado, 0) != hijo || estado != 0) {
        printf("FAIL caso %s %u (estado %#x)\n", nombre, n, (unsigned)estado);
        fallos++;
        if (getenv("AL_PRIMERO")) /* con los errores a proposito basta uno */
            exit(1);
    }
}

#endif
