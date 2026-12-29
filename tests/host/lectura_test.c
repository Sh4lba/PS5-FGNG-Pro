/* lectura_test.c - la lectura de imagenes contra un juego simulado. La pieza es la de verdad (lectura/pieza.c), compilada
 * para este ordenador; el juego simulado la llama por sus punteros, como haria el juego.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "../../lectura/lectura.h"
#include "../../sonda/posiciones.h"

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
uint64_t lec_reloj_de_prueba(void);

#define DIR(f) ((uint64_t)(uintptr_t)(f))
#define E_PSSR  (PSSR_TABLA + ENTRADA_EJECUTAR * 8)
#define E_TAA2U (TAA2U_TABLA + ENTRADA_EJECUTAR * 8)
#define MARCA_EN 10u
#define FOTOGRAMA_US 33333u

static const uint32_t puntero_de[LEC_GANCHOS] = { E_PSSR, E_TAA2U, ENLACE_REGISTRO, ENLACE_CAMBIO };
static const uint32_t video[] = VIDEO_FUNCIONES, cambio[] = CAMBIO_FUNCIONES;
#define TICS 3 /* lo que cuenta el contador simulado por microsegundo */
static uint8_t pieza[64]; /* lo que se escribe en el juego: solo importa donde lleva la marca */

/* --- lo que el juego tiene en su memoria propia: entrada del escalador, objetos, fichas y contexto --- */
#define HILOS   24u /* mas de los que admite la pieza */
#define OBJETOS 4u /* color, profundidad, movimiento, y otro que no es una imagen */
struct mundo {
    uint64_t entrada[12];
    uint64_t objeto[OBJETOS][8], medio[OBJETOS][8], final[OBJETOS][8];
    uint32_t ficha[OBJETOS][8];
    uint64_t lista[12], atributo[8];
    uint8_t contexto[HILOS][0x12700];
    uint64_t lista_abierta[7]; /* lo que hay en el contexto mientras el hilo de dibujo trabaja */
};

struct juego {
    uint8_t *datos;
    uint64_t base;
    struct mundo m;
    int parado, muerto, ejecutable, no_para, sin_escalador, usa, rompe, mezcla;
    unsigned ms, fotogramas, escrituras, falla_escritura, sigue_fallando, falla_permiso, fuera_de_sitio, sin_parar;
    unsigned enlaza_ms, dibuja_ms, cierra_ms, cambia_ms, avisos;
    uint64_t contexto_raro;
    uint64_t entrada_en; /* lo que el juego pasa como entrada; 0 = la suya */
    /* la lista de ordenes: el juego la tiene abierta desde que empieza a dibujar hasta abierta_us despues de escalar */
    unsigned abierta_us, hilos, cierra_dentro, no_para_luego, falla_contexto, sin_contexto, solo_ultima, muda, registros;
    uint64_t us, siguiente_us; /* el tiempo simulado, y cuando toca el siguiente fotograma */
    uint64_t escalo_us;        /* cuando acabo la ultima llamada del escalador */
    unsigned hilo;     /* el que dibujo el ultimo fotograma */
    unsigned filas, cerrada;
    char fila[300];
    char texto[32768];
};
static struct juego *actual;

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

static void pon_lista(struct juego *j, int abierta)
{
    static const uint64_t cerrada[7];
    memcpy(j->m.contexto[j->hilo] + LEC_LISTA_EN, abierta ? j->m.lista_abierta : cerrada, sizeof cerrada);
}
uint64_t lec_reloj_de_prueba(void)
{
    return actual ? 777 + actual->us * TICS : 0; /* sin juego: la prueba de la pieza sola */
}

/* --- las funciones originales: apuntan lo que reciben --- */
static struct {
    unsigned veces[LEC_GANCHOS];
    uint64_t arg[LEC_GANCHOS][8];
} vio;
static const struct lec_nota *en_curso; /* la nota de la llamada que esta pasando, si la prueba la mira */
static uint64_t numero_en_curso;
static uint64_t recibe(unsigned i, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h)
{
    const uint64_t v[8] = { a, b, c, d, e, f, g, h };
    memcpy(vio.arg[i], v, sizeof v);
    numero_en_curso = en_curso ? en_curso->numero : 0;
    if (i <= LEC_TAA2U && actual) { /* el escalador del juego: tarda, escribe sus ordenes y a veces cierra la lista */
        actual->us += 200, actual->escalo_us = actual->us;
        uint64_t *sube = (uint64_t *)(void *)(actual->m.contexto[actual->hilo] + LEC_LISTA_EN + 16);
        *sube += *sube ? 0x40 : 0;
        if (actual->cierra_dentro)
            pon_lista(actual, 0);
        if (actual->muda) { /* el hilo pasa a otro contexto dentro de la funcion: el de antes queda cerrado */
            pon_lista(actual, 0);
            actual->hilo = 1;
            pon_lista(actual, actual->muda == 1);
            lec_contexto_de_prueba = DIR(actual->m.contexto[1]);
        }
    }
    return 1000 + i + ++vio.veces[i] * 16;
}
#define ORIGINAL(nombre, i) \
    static uint64_t nombre(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h) \
    { \
        return recibe(i, a, b, c, d, e, f, g, h); \
    }
ORIGINAL(f_pssr, LEC_PSSR)
ORIGINAL(f_taa2u, LEC_TAA2U)
ORIGINAL(f_registro, LEC_REGISTRO)
ORIGINAL(f_cambio, LEC_CAMBIO)

/* El juego llama a una de sus funciones por su puntero: a la original, o a la pieza que haya ahi. Las del escalador son
 * del codigo del juego, que aqui no existe: se cambian por las de arriba al llegar */
static void llama(struct juego *j, unsigned i, const uint64_t a[8])
{
    static uint64_t (*const original[LEC_GANCHOS])(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t) = {
        f_pssr, f_taa2u, f_registro, f_cambio };
    static const uint32_t en_codigo[LEC_GANCHOS] = { PSSR_FUNCION, TAA2U_FUNCION, 0, 0 };
    const uint64_t destino = ve64(j, puntero_de[i]);
    const unsigned antes = vio.veces[i];
    uint64_t r;
    if (destino >= j->base + FIN_DATOS && destino < j->base + FIN_PAGINA) {
        uint64_t g;
        EXPECT(j->ejecutable && !memcmp((void *)(uintptr_t)destino, pieza, MARCA_EN));
        memcpy(&g, (void *)(uintptr_t)(destino + MARCA_EN), 8);
        struct lec_gancho copia = *(struct lec_gancho *)(uintptr_t)g;
        if (en_codigo[i]) {
            EXPECT(copia.original == j->base + en_codigo[i]);
            ((struct lec_gancho *)(uintptr_t)g)->original = DIR(original[i]);
        }
        lec_gancho_de_prueba = (struct lec_gancho *)(uintptr_t)g;
        lec_contexto_de_prueba = j->sin_contexto ? (j->contexto_raro ? j->contexto_raro : 0x7000000000) : DIR(j->m.contexto[j->hilo]);
        r = lec_pieza(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
        ((struct lec_gancho *)(uintptr_t)g)->original = copia.original;
    } else {
        EXPECT(destino == (en_codigo[i] ? j->base + en_codigo[i] : DIR(original[i])));
        r = original[i](a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    }
    EXPECT(vio.veces[i] == antes + 1 && !memcmp(vio.arg[i], a, sizeof vio.arg[i]) && r == 1000 + i + vio.veces[i] * 16);
}

static void ficha(uint32_t *w, uint64_t direccion, uint32_t ancho, uint32_t alto, uint32_t formato)
{
    memset(w, 0, 32);
    w[0] = (uint32_t)(direccion >> 8);
    w[1] = formato << 20 | (ancho - 1) << 30 | (uint32_t)(direccion >> 40);
    w[2] = (ancho - 1) >> 2 | (alto - 1) << 14 | 0x80000000u;
    w[3] = 0x91b00facu;
}

static void fotograma(struct juego *j)
{
    const uint64_t entrada = j->entrada_en ? j->entrada_en : DIR(j->m.entrada);
    if (!j->fotogramas++) {
        const uint64_t a[8] = { 7, 0, 0, DIR(j->m.lista), 3, DIR(j->m.atributo), 21, 22 };
        llama(j, LEC_REGISTRO, a);
    }
    if (j->ms >= j->dibuja_ms && !j->sin_escalador) {
        j->hilo = j->hilos ? j->fotogramas % j->hilos : 0;
        pon_lista(j, !j->cerrada);
        const uint64_t a[8] = { 11, 12, entrada, 14, 15, 16, 17, 18 };
        llama(j, (unsigned)j->usa, a);
        if (j->rompe) { /* a medias: la nota mas nueva, con basura, como si se leyera mientras se escribe */
            struct lec_bloque *b = (struct lec_bloque *)(void *)en(j, LEC_BLOQUE_EN);
            struct lec_nota *n = &b->nota[(b->gancho[LEC_PSSR].llamadas - 1) & b->gancho[LEC_PSSR].mascara];
            n->numero = 0, n->copia[0][0] = 0x123456;
        }
    }
    const uint64_t a[8] = { 31, 7, j->fotogramas % 3, 1, 35, 36, 37, 38 };
    llama(j, LEC_CAMBIO, a);
}

/* --- la consola simulada --- */
static int mio(const struct juego *j, uint64_t d, size_t n) /* la memoria propia del juego que se puede leer desde fuera */
{
    return d >= DIR(&j->m) && d + n <= DIR(&j->m) + sizeof j->m;
}
static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    struct juego *j = ctx;
    const uint64_t p = dir - j->base;
    j->registros += dir + n > 0xfe0000000ull && dir < 0xff0000000ull;
    if (j->muerto)
        return -1;
    if (mio(j, dir, n)) {
        memcpy(a, (void *)(uintptr_t)dir, n);
        return 0;
    }
    if (p < RELRO_DESDE || p + n > FIN_PAGINA) {
        j->fuera_de_sitio += p < RELRO_DESDE; /* el codigo del juego no se lee nunca */
        return -1;
    }
    memcpy(a, en(j, (uint32_t)p), n);
    if (j->mezcla && p == LEC_BLOQUE_EN && !(j->mezcla++ & 1)) { /* la segunda lectura coge la nota nueva a medio escribir */
        struct lec_bloque *b = a;
        const struct lec_gancho *g = &b->gancho[LEC_PSSR];
        b->nota[(g->llamadas - 1) & g->mascara].copia[0][5] = DIR(j->m.objeto[3]);
    }
    return 0;
}
static int permitido(uint64_t p, size_t n)
{
    for (unsigned i = 0; i < LEC_GANCHOS; i++)
        if (p == puntero_de[i] && n == 8)
            return 1;
    return p >= FIN_DATOS && p + n <= FIN_PAGINA;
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
    if (j->falla_contexto && j->filas)
        return -1;
    if (j->falla_escritura && (j->escrituras == j->falla_escritura || (j->sigue_fallando && j->escrituras > j->falla_escritura))) {
        if (!j->sigue_fallando)
            memcpy(en(j, (uint32_t)p), de, n); /* entro, pero no se pudo comprobar */
        return -1;
    }
    memcpy(en(j, (uint32_t)p), de, n);
    return 0;
}
static int parar(void *ctx)
{
    struct juego *j = ctx;
    const int no = j->no_para || (j->no_para_luego && j->filas);
    j->parado = !no;
    return no ? -1 : 0;
}
static void seguir(void *ctx)
{
    ((struct juego *)ctx)->parado = 0;
}
static int ejecutable(void *ctx, uint64_t dir, size_t n, int si)
{
    struct juego *j = ctx;
    j->sin_parar += !j->parado;
    EXPECT(dir == j->base + FIN_DATOS && n == FIN_PAGINA - FIN_DATOS);
    if (j->falla_permiso && si)
        return -1;
    j->ejecutable = si;
    return 0;
}
static int abierto(void *ctx)
{
    return !((struct juego *)ctx)->muerto;
}
static void enlaza(struct juego *j)
{
    for (unsigned i = 0; i < sizeof video / sizeof video[0]; i++)
        pon64(j, ENLACES_VIDEO + i * 8, DIR(f_registro) + video[i] - video[2]);
    for (unsigned i = 0; i < sizeof cambio / sizeof cambio[0]; i++)
        pon64(j, ENLACES_CAMBIO + i * 8, DIR(f_cambio) + cambio[i] - cambio[4]);
}
static void esperar(void *ctx, unsigned ms)
{
    struct juego *j = ctx;
    EXPECT(!j->parado);
    if (j->enlaza_ms && j->ms < j->enlaza_ms && j->ms + ms >= j->enlaza_ms)
        enlaza(j);
    const uint64_t hasta = j->us + ms * 1000ull;
    j->ms += ms;
    if (j->cierra_ms && j->ms >= j->cierra_ms)
        j->muerto = 1;
    if (j->cambia_ms && j->ms >= j->cambia_ms)
        ficha(j->m.ficha[1], 0x2222000000, 1920, 1080, 22), ficha(j->m.ficha[2], 0x3333000000, 1920, 1080, 29);
    for (; j->siguiente_us <= hasta; j->siguiente_us += FOTOGRAMA_US) {
        j->us = j->siguiente_us;
        j->cerrada = j->solo_ultima && j->siguiente_us + FOTOGRAMA_US <= hasta;
        if (!j->muerto && j->ms > j->enlaza_ms + 500)
            fotograma(j);
    }
    j->us = j->us > hasta ? j->us : hasta;
    if (j->abierta_us && j->us - j->escalo_us >= j->abierta_us) /* ya habia entregado sus ordenes a la GPU */
        pon_lista(j, 0);
}
static void linea(void *ctx, const char *t)
{
    struct juego *j = ctx;
    const size_t n = strlen(j->texto);
    EXPECT(n + strlen(t) + 2 < sizeof j->texto && strlen(t) < 255);
    snprintf(j->texto + n, sizeof j->texto - n, "%s\n", t);
}
static void aviso(void *ctx, const char *t)
{
    (void)t;
    ((struct juego *)ctx)->avisos++;
}
static uint64_t ahora_us(void)
{
    return 5000000 + actual->us;
}
static uint64_t (*reloj_del_programa)(void) = lec_reloj_de_prueba;
static void dato(void *ctx, const char *fila)
{
    struct juego *j = ctx;
    unsigned comas = 0;
    for (const char *p = fila; *p; p++)
        comas += *p == ',';
    EXPECT(comas == 20 && strlen(fila) < sizeof j->fila); /* todas las filas, las mismas columnas que la cabecera */
    double edad, dentro;
    if (j->filas && !j->rompe && !j->mezcla && reloj_del_programa == lec_reloj_de_prueba) /* desde que ACABO el escalador */
        EXPECT(sscanf(fila, "%*u,%*u,%*u,%lf,%lf,", &edad, &dentro) == 2 && dentro > 0.199 && dentro < 0.201 &&
               (edad - (double)(j->us - j->escalo_us) / 1000) * (edad - (double)(j->us - j->escalo_us) / 1000) < 0.0001);
    snprintf(j->fila, sizeof j->fila, "%s", fila);
    j->filas++;
}
static uint64_t otro_reloj(void) /* el de otra maquina: no se puede comparar con el de la pieza */
{
    return 5;
}

static struct juego *juego_nuevo(void)
{
    static struct juego j;
    if (!j.datos) {
        const size_t todo = FIN_PAGINA;
        uint8_t *b = mmap(NULL, todo, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
        if (b == MAP_FAILED || mprotect(b + RELRO_DESDE, todo - RELRO_DESDE, PROT_READ | PROT_WRITE) != 0)
            abort();
        j.base = DIR(b), j.datos = b + RELRO_DESDE;
    }
    uint8_t *datos = j.datos;
    const uint64_t base = j.base;
    memset(&j, 0, sizeof j);
    j.datos = datos, j.base = base, j.dibuja_ms = 5000, j.abierta_us = 4700;
    actual = &j;
    memset(&vio, 0, sizeof vio);
    memset(en(&j, FIN_DATOS), 0, FIN_PAGINA - FIN_DATOS);
    pon64(&j, E_PSSR, base + PSSR_FUNCION);
    pon64(&j, E_TAA2U, base + TAA2U_FUNCION);
    enlaza(&j);
    struct mundo *m = &j.m;
    static const uint32_t formato[OBJETOS] = { 36, 22, 29, 0 };
    for (unsigned i = 0; i < OBJETOS; i++) {
        m->objeto[i][1] = DIR(m->medio[i]);     /* +0x08 */
        m->medio[i][5] = DIR(m->final[i]);      /* +0x28 */
        m->final[i][3] = DIR(m->ficha[i]);      /* +0x18 */
        if (formato[i])
            ficha(m->ficha[i], 0x1111000000ull * (i + 1), 2560, 1440, formato[i]);
    }
    m->entrada[0] = DIR(m->objeto[0]), m->entrada[1] = DIR(m->objeto[1]), m->entrada[5] = DIR(m->objeto[2]);
    m->entrada[6] = DIR(m->objeto[3]);
    const float vista = 0.875f;
    memcpy((uint8_t *)m->entrada + 0x48, &vista, 4);
    const uint64_t cb[6] = { 0x200000, 0x210000, 0x200100, 0x20ff00, base + 0x1234560, 9 };
    memcpy(m->lista_abierta, cb, sizeof cb);
    m->lista[0] = 0x90000000, m->lista[4] = 0x92000000, m->lista[8] = 0x94000000;
    m->atributo[1] = 3840ull << 32, m->atributo[2] = 2160, m->atributo[4] = 0x8100000000000000ull;
    return &j;
}

static enum lec_final prueba(struct juego *j)
{
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .parar = parar, .seguir = seguir, .ejecutable = ejecutable,
                                   .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso, .ctx = j,
                                   .base = j->base, .pieza = pieza, .pieza_bytes = sizeof pieza };
    const enum lec_final f = lec_lectura(&s, &(struct lec_medida){ ahora_us, reloj_del_programa, dato });
    EXPECT(!j->parado && !j->sin_parar && !j->fuera_de_sitio && !j->registros && strstr(j->texto, "RESULTADO"));
    return f;
}
static int intacto(struct juego *j)
{
    int bien = ve64(j, E_PSSR) == j->base + PSSR_FUNCION && ve64(j, E_TAA2U) == j->base + TAA2U_FUNCION &&
               ve64(j, ENLACE_REGISTRO) == DIR(f_registro) && ve64(j, ENLACE_CAMBIO) == DIR(f_cambio) && !j->ejecutable;
    for (uint32_t p = FIN_DATOS; p < FIN_PAGINA; p++)
        bien = bien && !*en(j, p);
    return bien;
}
#define DICE(t) (strstr(j->texto, t) != NULL)

static void prueba_normal(void)
{
    struct juego *j = juego_nuevo();
    EXPECT(prueba(j) == LEC_CONFIRMADO);
    EXPECT(DICE("el juego usa el escalador PSSR") && DICE("color: 2560 x 1440, formato 36 (RGB11/10 flotante)"));
    EXPECT(DICE("profundidad: 2560 x 1440, formato 22 (R32 flotante), tipo 9, teselado 27, en 0x2222000000"));
    EXPECT(DICE("movimiento: 2560 x 1440, formato 29 (RG16 flotante)") && DICE("(vista 0.875)") && !DICE("NO es lo esperado"));
    EXPECT(DICE("pantallas: 3840 x 2160, formato 0x81 (10 bits), 3 imagenes desde la 0, conjunto 0"));
    EXPECT(DICE("cambio de imagen: pantalla 7, imagen") && DICE("funcion 0x1234560, reserva 0") && DICE("formas distintas 1,"));
    EXPECT(DICE("trabaja 30.") && j->avisos == 1 && j->escrituras == 2 + LEC_GANCHOS + LEC_GANCHOS); /* la ultima, el contexto */
    EXPECT(j->ms >= 180000 && j->ms < 200000);
    EXPECT(DICE("sin hora 0)") && DICE("contextos 1;") && !DICE("alguno mas") && j->filas > 600);
    EXPECT(DICE("sitios distintos en memoria: color 1, profundidad 1, movimiento 1"));

    j = juego_nuevo(); /* el otro escalador */
    j->usa = LEC_TAA2U;
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("el juego usa el escalador TAA2U"));

    j = juego_nuevo(); /* los enlaces tardan en estar */
    memset(en(j, ENLACES_VIDEO), 0, 48), memset(en(j, ENLACES_CAMBIO), 0, 64);
    j->enlaza_ms = 2000;
    EXPECT(prueba(j) == LEC_CONFIRMADO);

    j = juego_nuevo(); /* cambia la resolucion mientras se juega */
    j->cambia_ms = 60000;
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("formas distintas 2,") && DICE("profundidad: 1920 x 1080"));

    j = juego_nuevo(); /* la nota mas nueva cambia entre las dos lecturas: vale la anterior */
    j->mezcla = 1;
    EXPECT(prueba(j) == LEC_CONFIRMADO && !DICE("NO es lo esperado"));

    j = juego_nuevo(); /* cada nota se lee una vez a medias: esas no cuentan */
    j->rompe = 1;
    EXPECT(prueba(j) != LEC_CONFIRMADO && DICE("no ha usado ningun escalador"));
}

static void prueba_sin_tocar(void)
{
    struct juego *j;
    for (unsigned i = 0; i < 2; i++) { /* otra version, o un escalador ya cambiado */
        j = juego_nuevo();
        pon64(j, puntero_de[i], j->base + PSSR_FUNCION + 0x10);
        j->enlaza_ms = 1000000; /* que no dibuje: la funcion cambiada no existe */
        EXPECT(prueba(j) == LEC_NADA_ESCRITO && !j->escrituras && DICE(i ? "TAA2U: no esta en su sitio" : "PSSR: no esta en su sitio"));
    }
    for (unsigned i = 0; i < 14; i++) { /* un enlace o un vecino cambiado */
        const uint32_t p = i < 6 ? ENLACES_VIDEO + i * 8 : ENLACES_CAMBIO + (i - 6) * 8;
        for (unsigned k = 0; k < 2; k++) {
            j = juego_nuevo();
            pon64(j, p, k ? 0 : ve64(j, p) + 0x10);
            const uint64_t puesto = ve64(j, ENLACE_REGISTRO), otro = ve64(j, ENLACE_CAMBIO);
            j->enlaza_ms = 1000000;
            EXPECT(prueba(j) == LEC_NADA_ESCRITO && !j->escrituras && DICE("no esta en su sitio"));
            EXPECT(ve64(j, ENLACE_REGISTRO) == puesto && ve64(j, ENLACE_CAMBIO) == otro);
        }
    }
    static const uint32_t sitios[] = { FIN_DATOS, LEC_PIEZAS_EN, LEC_BLOQUE_EN + 100, FIN_PAGINA - 1 };
    for (unsigned i = 0; i < 4; i++) {
        j = juego_nuevo();
        *en(j, sitios[i]) = 1;
        EXPECT(prueba(j) == LEC_NADA_ESCRITO && !j->escrituras && DICE("no esta vacia"));
    }
    j = juego_nuevo();
    j->no_para = 1;
    EXPECT(prueba(j) == LEC_NADA_ESCRITO && !j->escrituras && DICE("no se ha dejado parar"));
    j = juego_nuevo();
    j->muerto = 1;
    EXPECT(prueba(j) == LEC_NADA_ESCRITO && DICE("se cerro mientras cargaba"));
}

static void prueba_fallos(void)
{
    struct juego *j;
    const unsigned todas = 1 + LEC_GANCHOS + LEC_GANCHOS;
    for (unsigned k = 1; k <= todas; k++) {
        j = juego_nuevo(); /* una escritura falla: todo como estaba */
        j->falla_escritura = k;
        EXPECT(prueba(j) == LEC_DESHECHO && intacto(j));
        j = juego_nuevo(); /* falla y siguen fallando: si algun puntero quedo cambiado, su pieza sigue ahi */
        j->falla_escritura = k, j->sigue_fallando = 1;
        const enum lec_final f = prueba(j);
        EXPECT(f == (k > 2 + LEC_GANCHOS ? LEC_A_MEDIAS : LEC_DESHECHO));
        EXPECT(f != LEC_A_MEDIAS || (j->ejecutable && ve64(j, LEC_BLOQUE_EN) == LEC_MAGIA && DICE("cierra el juego")));
        for (unsigned i = 0; i < 40; i++)
            esperar(j, 100); /* el juego sigue funcionando (llama comprueba cada funcion) */
    }
    j = juego_nuevo();
    j->falla_permiso = 1;
    EXPECT(prueba(j) == LEC_DESHECHO && intacto(j));
}

static void prueba_distinto(void)
{
    struct juego *j = juego_nuevo(); /* el movimiento, en otro sitio de la entrada */
    j->m.entrada[7] = j->m.entrada[5], j->m.entrada[5] = 0;
    EXPECT(prueba(j) == LEC_DISTINTO && DICE("sin poder leerlas") && DICE("entrada +00:") && DICE("objeto +38:"));
    j = juego_nuevo(); /* donde deberia estar hay otra cosa */
    j->m.entrada[5] = j->m.entrada[6];
    EXPECT(prueba(j) == LEC_DISTINTO && DICE("movimiento: 1 x 1, formato 0 (desconocido)") && DICE("NO es lo esperado"));
    j = juego_nuevo(); /* cambiadas de orden */
    j->m.entrada[1] = DIR(j->m.objeto[2]), j->m.entrada[5] = DIR(j->m.objeto[1]);
    EXPECT(prueba(j) == LEC_DISTINTO && DICE("NO es lo esperado"));
    j = juego_nuevo(); /* movimiento y profundidad de tamano distinto */
    ficha(j->m.ficha[2], 0x3333000000, 1280, 720, 29);
    EXPECT(prueba(j) == LEC_DISTINTO && !DICE("NO es lo esperado"));
    j = juego_nuevo(); /* y con solo el alto distinto */
    ficha(j->m.ficha[2], 0x3333000000, 2560, 1088, 29);
    EXPECT(prueba(j) == LEC_DISTINTO && !DICE("NO es lo esperado"));
    j = juego_nuevo(); /* un puntero de la cadena que no lleva a ningun sitio */
    j->m.medio[2][5] = 0x7000000000;
    EXPECT(prueba(j) == LEC_DISTINTO && DICE("imagenes validas 0,"));
    static const uint64_t raras[] = { 8, 0xffff, 0xffff800000000000ull, 0x800000000000ull };
    for (unsigned i = 0; i < 4; i++) { /* el argumento no es un puntero: la pieza no lo sigue */
        j = juego_nuevo();
        j->entrada_en = raras[i];
        EXPECT(prueba(j) == LEC_DISTINTO && DICE("entrada +00: 0000000000000000 0000000000000000"));
    }
    j = juego_nuevo();
    j->entrada_en = DIR(j->m.entrada) + 4;
    EXPECT(prueba(j) == LEC_DISTINTO);

}

/* los numeros de una linea del informe: "lista vista <donde>: bien N, cerrada N, ..." */
static void cuentas(const struct juego *j, const char *donde, unsigned n[6])
{
    char buscado[64];
    snprintf(buscado, sizeof buscado, "lista vista %s: ", donde);
    const char *p = strstr(j->texto, buscado);
    memset(n, 0, 6 * sizeof n[0]);
    EXPECT(p && sscanf(p + strlen(buscado), "bien %u, cerrada %u, en desorden %u, grande %u, otra funcion %u, sin leer %u", &n[0], &n[1],
                       &n[2], &n[3], &n[4], &n[5]) == 6);
}

/* Lo que le paso a la primera lectura: la lista vale siempre dentro de la llamada, y desde fuera solo se ve abierta un
 * rato. La lectura nueva tiene que darla por buena, y ensenar que lo de fuera depende del tiempo pasado */
static void prueba_lista(void)
{
    unsigned d[6], f[6];
    struct juego *j = juego_nuevo();
    EXPECT(prueba(j) == LEC_CONFIRMADO);
    cuentas(j, "dentro, al salir", d), cuentas(j, "desde fuera, despues", f);
    EXPECT(d[0] > 600 && !d[1] && !d[2] && !d[3] && !d[4] && !d[5]);
    EXPECT(f[0] * 100 > (f[0] + f[1]) * 11 && f[0] * 100 < (f[0] + f[1]) * 20 && !f[2] && !f[5]); /* 4,7 de 33,3 ms: 14 % */
    unsigned bien = 0, todas = 0;
    const char *p;
    EXPECT((p = strstr(j->texto, "   0.0 a  3.3 ms: ")) && sscanf(p + 18, "%u/%u", &bien, &todas) == 2 && bien == todas && bien > 30);
    EXPECT((p = strstr(j->texto, "  10.0 a 13.3 ms: ")) && sscanf(p + 18, "%u/%u", &bien, &todas) == 2 && !bien && todas > 30);
    EXPECT(strstr(j->fila, ",bien,bien,cerrada,") || strstr(j->fila, ",bien,bien,bien,"));

    j = juego_nuevo(); /* siempre abierta: desde fuera tambien vale siempre */
    j->abierta_us = 0;
    EXPECT(prueba(j) == LEC_CONFIRMADO);
    cuentas(j, "desde fuera, despues", f);
    EXPECT(f[0] > 600 && !f[1]);

    j = juego_nuevo(); /* el juego la cierra dentro de su funcion: vale al entrar, pero FGNG la mira al salir */
    j->cierra_dentro = 1;
    EXPECT(prueba(j) == LEC_SIN_CONTEXTO);
    cuentas(j, "dentro, al entrar", d);
    EXPECT(d[0] > 600);
    cuentas(j, "dentro, al salir", d);
    EXPECT(!d[0] && d[1] > 600 && DICE(", al salir 0;") && !DICE("al entrar 0,"));

    j = juego_nuevo(); /* valida solo en una de cada siete llamadas, justo la que se mira: las cuentas de la pieza lo ven */
    j->solo_ultima = 1;
    EXPECT(prueba(j) == LEC_SIN_CONTEXTO);
    cuentas(j, "dentro, al salir", d);
    EXPECT(d[0] > 600 && !d[1]);

    static const struct { unsigned palabra; uint64_t v; unsigned cuenta; } raras[] = {
        { 0, 0, 1 }, { 2, 0x1fff00, 2 }, { 3, 0x200080, 2 }, { 3, 0x200000 + (65ull << 20), 3 }, { 4, 0x5000, 4 } };
    for (unsigned i = 0; i < sizeof raras / sizeof raras[0]; i++) {
        j = juego_nuevo();
        j->m.lista_abierta[raras[i].palabra] = raras[i].v;
        EXPECT(prueba(j) == LEC_SIN_CONTEXTO);
        cuentas(j, "dentro, al salir", d);
        EXPECT(!d[0] && d[raras[i].cuenta] > 600);
        EXPECT((strstr(j->texto, ", al salir 0;") != NULL) == (raras[i].cuenta <= 2)); /* las dos ultimas, FGNG las admite */
    }

    j = juego_nuevo(); /* dos hilos de dibujo que se turnan: cada uno con su contexto */
    j->hilos = 2;
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("contextos 2;"));

    j = juego_nuevo(); /* un contexto que no se puede leer: la pieza no lo sigue, y el juego no se cierra */
    j->sin_contexto = 1;
    EXPECT(prueba(j) == LEC_SIN_CONTEXTO && DICE("contextos 0;") && DICE("mirada dentro: 0,") && DICE("no se sabe nada de ella") && j->escrituras == 1 + 2 * LEC_GANCHOS);
    EXPECT(strstr(j->fila, ",sin leer,sin leer,sin leer,"));
    j = juego_nuevo(); /* el juego no se deja parar para apuntarlo: se intenta cinco veces y se deja */
    j->no_para_luego = 1;
    EXPECT(prueba(j) == LEC_SIN_CONTEXTO && DICE("contextos 0;") && j->escrituras == 1 + 2 * LEC_GANCHOS);
    j = juego_nuevo();
    j->falla_contexto = 1;
    EXPECT(prueba(j) == LEC_SIN_CONTEXTO && DICE("contextos 0;"));

    j = juego_nuevo(); /* el dibujo repartido entre doce hilos: con cuatro contextos no bastaba */
    j->hilos = 12;
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("contextos 12;") && j->escrituras == 1 + 2 * LEC_GANCHOS + 12);
    j = juego_nuevo(); /* entre mas de los que caben: donde se ha mirado vale, pero no se puede asegurar */
    j->hilos = HILOS;
    EXPECT(prueba(j) == LEC_PARCIAL && DICE("contextos 16 y alguno mas;") && j->escrituras == 1 + 2 * LEC_GANCHOS + 16);

    j = juego_nuevo(); /* cambia de contexto dentro de la llamada: vale el de despues, que es el que mira FGNG */
    j->muda = 1;
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("contextos 2;") && !DICE("; 0 cambian de contexto"));
    j = juego_nuevo(); /* lo mismo, con la lista del nuevo cerrada: la del viejo no la salva */
    j->muda = 2;
    EXPECT(prueba(j) == LEC_SIN_CONTEXTO);
    j = juego_nuevo();
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("; 0 cambian de contexto"));

    j = juego_nuevo(); /* el sitio libre se cuenta en palabras y sin la reserva: (0x20ff00 - 0x200140) / 4 */
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("palabras libres al salir: de 16240 a 16240; con menos de 64, 0 muestras"));
    j = juego_nuevo();
    j->m.lista_abierta[6] = 16200;
    EXPECT(prueba(j) == LEC_CONFIRMADO && DICE("de 40 a 40;") && !DICE("con menos de 64, 0 muestras"));

    static const uint64_t en_registros[] = { 0xfe0000000ull, 0xfe0000000ull - LEC_LISTA_EN, 0xfe0300000ull, 0xfefffff8ull << 4 };
    for (unsigned i = 0; i < sizeof en_registros / sizeof en_registros[0]; i++) { /* los registros de la GPU no se leen nunca */
        j = juego_nuevo();
        j->m.objeto[2][1] = en_registros[i];
        EXPECT(prueba(j) == LEC_DISTINTO);
        j = juego_nuevo();
        j->m.entrada[5] = en_registros[i];
        EXPECT(prueba(j) == LEC_DISTINTO);
        j = juego_nuevo();
        j->sin_contexto = 1, j->contexto_raro = en_registros[i];
        EXPECT(prueba(j) == LEC_SIN_CONTEXTO && DICE("contextos 0;"));
    }

    j = juego_nuevo(); /* los dos contadores no son el mismo: se dice, y lo de dentro vale igual */
    reloj_del_programa = otro_reloj;
    EXPECT(prueba(j) == LEC_CONFIRMADO && !DICE("sin hora 0)"));
    reloj_del_programa = lec_reloj_de_prueba;
}

static void prueba_final(void)
{
    struct juego *j = juego_nuevo();
    j->sin_escalador = 1;
    EXPECT(prueba(j) == LEC_SIN_LLAMADAS && j->ms >= 600000 && j->ms < 610000 && !j->avisos);
    static const unsigned cierres[] = { 1000, 30000, 100000 };
    for (unsigned i = 0; i < 3; i++) {
        j = juego_nuevo();
        j->cierra_ms = cierres[i];
        EXPECT(prueba(j) == LEC_CERRADO && j->ms < cierres[i] + 1000);
    }
}

/* la pieza sola: turno de las notas, y que solo copia lo que se le pide */
static void prueba_pieza(void)
{
    static struct lec_nota nota[5];
    static uint64_t datos[16];
    struct lec_gancho g = { .original = DIR(f_registro), .notas = DIR(nota), .mascara = 3, .contexto = 0,
                            .copia = { { 3, 0x60 }, { 7, 0x18 } } };
    for (unsigned i = 0; i < 16; i++)
        datos[i] = 100 + i;
    memset(&vio, 0, sizeof vio), memset(nota, 0, sizeof nota);
    lec_gancho_de_prueba = &g, lec_contexto_de_prueba = 77;
    for (unsigned i = 1; i <= 6; i++)
        EXPECT(lec_pieza(i, 2, 3, DIR(datos), 5, 6, 7, DIR(datos + 2)) == 1000 + LEC_REGISTRO + i * 16);
    EXPECT(g.llamadas == 6 && nota[0].numero == 5 && nota[1].numero == 6 && nota[2].numero == 3 && nota[3].numero == 4 && !nota[4].numero);
    EXPECT(nota[1].arg[0] == 6 && nota[1].arg[7] == DIR(datos + 2) && !nota[1].contexto[0] && !nota[1].contexto[1] && !nota[1].reloj[0]);
    EXPECT(nota[1].copia[0][0] == 100 && nota[1].copia[0][11] == 111 && nota[1].copia[1][2] == 104 && !nota[1].copia[1][3]);
    g.contexto = 1;
    lec_pieza(0, 0, 0, 0, 0, 0, 0, 0);
    EXPECT(nota[2].contexto[0] == 77 && nota[2].contexto[1] == 77 && !nota[2].copia[0][0] && nota[2].numero == 7);
    EXPECT(!nota[2].mirada[0] && !nota[2].mirada[1] && !g.miradas[0] && !g.miradas[1] && !g.cambios);
    nota[3].numero = 99, en_curso = &nota[3]; /* una vieja que se reescribe: mientras tanto no vale */
    lec_pieza(0, 0, 0, DIR(datos) + 4, 0, 0, 0, 0xffff800000000008ull); /* sin alinear, y del nucleo: no se siguen */
    en_curso = NULL;
    EXPECT(!numero_en_curso && nota[3].numero == 8 && !nota[3].copia[0][0] && !nota[3].copia[1][0]);
}

int main(void)
{
    const uint64_t marca = LEC_MARCA;
    memset(pieza, 0x90, sizeof pieza);
    memcpy(pieza + MARCA_EN, &marca, 8);
    prueba_pieza();
    prueba_normal();
    prueba_sin_tocar();
    prueba_fallos();
    prueba_distinto();
    prueba_lista();
    prueba_final();
    printf("lectura_test: %s\n", fallos ? "FALLOS" : "bien");
    return fallos != 0;
}
