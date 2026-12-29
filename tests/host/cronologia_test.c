/* cronologia_test.c - la medicion desde fuera contra un juego simulado cuyo estado depende solo de la hora. Cada lectura
 * cuesta tiempo, como en la consola. SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cronologia/busca.h"
#include "sonda/posiciones.h"

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d (%s): %s\n", __FILE__, __LINE__, caso, #c); \
            fallos++; \
        } \
    } while (0)
static const char *caso = "";

#define BASE       0x400000ull
#define DATOS_EN   (BASE + 0x0b32a000u)
#define DATOS_N    0x2000u
#define MONTON_EN  0x200000000ull
#define MONTON_N   0x90000u
#define CTX_EN     0x1040000000ull
#define GRANDE_EN  0x700000000ull
#define DIRECTA_EN 0x1080000000ull
#define GRANDE_N   0x80000000ull
#define REGISTROS  0xfe003c000ull /* de la GPU: no se tocan nunca */
#define DE_LA_GPU  0xf000000000ull
#define CTX_PASO   0x13000u
#define CTX_N      6u
#define FOTO_US    33333u
#define PRIMERO    0x4fef0u /* el bloque del primer hilo: a caballo entre dos trozos de la busqueda */
#define ESCALA_US  12000u /* dentro del fotograma, cuando trabaja el escalador */
#define ABRE_US    6000u
#define JITTER     0xe0u
#define FICHAS     0x80000u /* las fichas de los hilos, dentro del monton */
#define TRAMPA_US  7000000u

struct juego {
    uint64_t us, coste, para_us, para_cada; /* para_us: de vez en cuando el sistema quita el procesador a la medicion */
    unsigned uno_de_cada, hilos, tras_us, falsos;
    int falta_de_cuatro, sin_marca, sin_lista, otra_version, otro_escalador, partidas, cerrado_se_lee;
    uint64_t cierra_us, lento_desde, lento_hasta, menu_desde, menu_hasta, quita_us, atras_us, mapa_falla_us;
    unsigned lento_us, coste_grande;
    int sin_numero, sin_ficha, sin_aviso, contexto_cambia, todos_a_la_vista, trampa, sin_contador;
    int otro;      /* otro hilo con la lista siempre abierta: 1 = vacia; 2 = escribe en ella */
    int solo_otro; /* y el del escalador no esta */
    int calla;     /* al empezar a medir, los hilos dejan de escribir en su lista */
    unsigned puestos, ociosos;
    uint64_t en_grande, en_directa;
    uint64_t lecturas, prohibidas, filas_foto, filas_mirada;
    int mal_origen;
    char texto[65536];
};
static struct juego j;
static uint64_t datos[DATOS_N / 8], monton[MONTON_N / 8];

static const struct cro_zona zonas[] = {
    { BASE, BASE + FIN_CODIGO, 0, 0, 1, 0 },                 /* el codigo: ni leer */
    { DATOS_EN, DATOS_EN + DATOS_N, 1, 1, 0, 0 },
    { MONTON_EN - 0x4000, MONTON_EN, 0, 0, 0, 0 },           /* pagina de guarda */
    { MONTON_EN, MONTON_EN + MONTON_N, 1, 1, 0, 0 },         /* junto a las bibliotecas: aqui estan los hilos */
    { MONTON_EN + MONTON_N, MONTON_EN + 2 * MONTON_N, 1, 1, 1, 0 }, /* se lee pero es codigo */
    { GRANDE_EN, GRANDE_EN + GRANDE_N, 1, 1, 0, 0 },         /* solo con coste_grande: la busqueda dura */
    { REGISTROS, 0xfe0200000ull, 1, 1, 0, 1 },
    { CTX_EN, CTX_EN + CTX_N * CTX_PASO, 1, 1, 0, 1 },
    { DIRECTA_EN, DIRECTA_EN + 0x10000000u, 1, 1, 0, 1 },    /* la directa no se recorre */
    { DE_LA_GPU, DE_LA_GPU + 0x10000000u, 1, 1, 0, 1 },
};
#define ZONAS (int)(sizeof zonas / sizeof zonas[0])

/* que fotograma es, y cuanto lleva: fuera del tramo lento todos duran lo mismo */
static uint64_t foto(uint64_t t, uint64_t *dentro)
{
    if (j.menu_desde && t >= j.menu_desde)
        t = t < j.menu_hasta ? j.menu_desde : t - (j.menu_hasta - j.menu_desde);
    uint64_t n = 0;
    if (j.lento_desde && t > j.lento_desde) {
        const uint64_t fin = t < j.lento_hasta ? t : j.lento_hasta, l = fin - j.lento_desde;
        n = l / j.lento_us;
        if (t < j.lento_hasta) {
            *dentro = l % j.lento_us;
            return j.lento_desde / FOTO_US + n;
        }
        t -= l;
    }
    *dentro = t % FOTO_US;
    return t / FOTO_US + n;
}

static int en_menu(void)
{
    return j.menu_desde && j.us >= j.menu_desde && j.us < j.menu_hasta;
}

static void pon_lista(unsigned c, struct lec_lista *l, uint8_t *aviso)
{
    uint64_t d;
    const uint64_t n = foto(j.us, &d);
    memset(l, 0, sizeof *l);
    const int toca = j.uno_de_cada && n % j.uno_de_cada == 0 && c == n % j.hilos && !en_menu() && !(j.falta_de_cuatro && n % 4 == 3);
    const uint64_t cierra = ESCALA_US + j.tras_us;
    *aviso = c == CTX_N - 1;
    if (c == CTX_N - 1) { /* algo que no es una lista: su funcion no es del juego */
        *l = (struct lec_lista){ 0x20000, 0x90000, 0x20010 + d, 0x90000, 0x5a5a5a5a5a5aull, 1, 16 };
        return;
    }
    if (c == CTX_N - 2 && j.otro) {
        *l = (struct lec_lista){ 0x104bd20080ull, 0x104bd36570ull, 0x104bd20080ull, 0x104bd36570ull, BASE + 0x6fbc10, 1, 16 };
        l->sube += j.otro == 2 ? 16 + (j.calla && j.filas_mirada ? 0 : d / 8) : 0;
        return;
    }
    if (c >= j.hilos || !toca || d < ESCALA_US - ABRE_US || d >= cierra || j.sin_lista)
        return;
    *aviso = !j.sin_aviso && d + 1000 >= ESCALA_US;
    l->fondo = 0x104bc20080ull, l->techo = l->baja = 0x104bc36570ull;
    l->sube = l->fondo + (d - (ESCALA_US - ABRE_US)) * 4;
    l->crece = BASE + 0x6fbc10, l->crece_arg = 0x1234, l->reserva = 16;
    if (j.partidas && j.lecturas % 97 == 0)
        l->sube = 8; /* a medio escribir */
}

static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    (void)ctx;
    j.lecturas++;
    j.us += j.coste;
    if (j.para_cada && j.lecturas % j.para_cada == 0)
        j.us += j.para_us;
    int permitida = 0;
    for (int i = 0; i < ZONAS; i++)
        permitida |= zonas[i].lee && !zonas[i].ejecuta && zonas[i].desde != REGISTROS && zonas[i].desde != DE_LA_GPU &&
                     dir >= zonas[i].desde && dir + n <= zonas[i].hasta;
    if (!permitida) {
        j.prohibidas++;
        return -1;
    }
    if ((j.cierra_us && j.us >= j.cierra_us && !j.cerrado_se_lee) || (j.quita_us && j.us >= j.quita_us && dir >= MONTON_EN && dir < GRANDE_EN))
        return -1;
    if (dir >= DATOS_EN && dir < DATOS_EN + DATOS_N) {
        uint64_t d, f = foto(j.us, &d);
        f += d >= ESCALA_US;
        uint32_t *jitter = (uint32_t *)((uint8_t *)datos + PSSR_OBJETO - 0x0b32a000u + JITTER);
        jitter[0] = j.sin_marca ? 5 : (uint32_t)(f % 32) * (j.sin_contador ? 3 : 1) + 1;
        jitter[-1] = j.trampa ? (j.us < TRAMPA_US ? (uint32_t)(f & 1) : 1) : 0; /* cambia igual que la marca, y un dia deja de hacerlo */
        jitter[4] = (uint32_t)(j.us / 3000);     /* cambia, pero demasiado para ser la marca */
        jitter[5] = (uint32_t)(j.us / 2000000);  /* y esta, demasiado poco */
        jitter[6] = (uint32_t)(j.us / 10000);    /* bien separada, pero cien veces por segundo */
        jitter[7] = (uint32_t)(f * 2 + (d >= ESCALA_US + 4000 || d < ESCALA_US)); /* dos veces por fotograma, seguidas */
        memcpy(a, (uint8_t *)datos + (dir - DATOS_EN), n);
    } else if (dir >= MONTON_EN && dir < GRANDE_EN) {
        if (j.contexto_cambia) { /* el hilo solo tiene contexto mientras dibuja, y cada vez es otro */
            uint64_t d;
            const uint64_t f = foto(j.us, &d);
            const int dibuja = d >= ESCALA_US - ABRE_US && d < ESCALA_US + j.tras_us;
            monton[(PRIMERO - LEC_CONTEXTO) / 8] = dibuja ? CTX_EN + f % j.hilos * CTX_PASO : 0;
        }
        memcpy(a, (uint8_t *)monton + (dir - MONTON_EN), n);
    } else if (dir >= DIRECTA_EN) {
        memset(a, 0, n);
        j.en_directa++;
    } else if (dir >= GRANDE_EN && dir < REGISTROS) {
        memset(a, 0, n);
        j.en_grande++;
        j.us += j.coste_grande;
    } else {
        struct lec_lista l;
        const unsigned c = (unsigned)((dir - CTX_EN) / CTX_PASO);
        if (n != CRO_VISTA_N || (dir - CTX_EN) % CTX_PASO != CRO_VISTA_EN)
            return -1;
        memset(a, 0, n);
        pon_lista(c, &l, (uint8_t *)a + (CRO_AVISO_EN - CRO_VISTA_EN));
        memcpy((uint8_t *)a + (LEC_LISTA_EN - CRO_VISTA_EN), &l, sizeof l);
    }
    return 0;
}

static int mapa(void *ctx, struct cro_zona *z, int max)
{
    (void)ctx;
    if (max < ZONAS || (j.mapa_falla_us && j.us >= j.mapa_falla_us))
        return -1;
    memcpy(z, zonas, sizeof zonas);
    for (int i = 0; i < ZONAS; i++)
        if (z[i].desde == GRANDE_EN)
            z[i].lee = j.coste_grande != 0;
    return ZONAS;
}
static int hilos(void *ctx, struct cro_hilo_sistema *h, int max)
{
    (void)ctx, (void)max;
    unsigned n = 0;
    for (; n < j.puestos; n++) {
        h[n].numero = 100 + n;
        snprintf(h[n].nombre, sizeof h[n].nombre, "Hilo %u", n);
    }
    if (!j.todos_a_la_vista) /* uno que no se encuentra: hay que buscar hasta el final */
        h[n++] = (struct cro_hilo_sistema){ 77, "Escondido" };
    return j.sin_numero ? -1 : (int)n;
}
static int abierto(void *ctx)
{
    (void)ctx;
    return !j.cierra_us || j.us < j.cierra_us;
}
static uint64_t ahora(void *ctx)
{
    (void)ctx;
    return j.atras_us && j.us >= j.atras_us ? j.us - 5000000u : j.us;
}
static void esperar(void *ctx, uint32_t us)
{
    (void)ctx;
    j.us += us + 7;
}
static void linea(void *ctx, const char *t)
{
    (void)ctx;
    const size_t n = strlen(j.texto);
    snprintf(j.texto + n, sizeof j.texto - n, "%s\n", t);
}
static unsigned comas(const char *t)
{
    unsigned n = 0;
    for (; *t; t++)
        n += *t == ',';
    return n;
}
static void fila_foto(void *ctx, const char *t)
{
    (void)ctx;
    j.filas_foto++;
    j.mal_origen += strncmp(t, "simulado,", 9) != 0 || comas(t) != comas(CRO_COLUMNAS_FOTOGRAMA);
}
static void fila_mirada(void *ctx, const char *t)
{
    (void)ctx;
    j.filas_mirada++;
    j.mal_origen += strncmp(t, "simulado,", 9) != 0 || comas(t) != comas(CRO_COLUMNAS_MIRADA);
}

static void pon64(uint32_t en, uint64_t v)
{
    memcpy((uint8_t *)datos + (en - 0x0b32a000u), &v, 8);
}

/* algo que empieza por su direccion y no es un hilo: una lista vacia, o con dos direcciones detras que no son las suyas */
static void pon_falso(uint32_t en, unsigned clase)
{
    monton[en / 8] = MONTON_EN + en;
    monton[(en - LEC_CONTEXTO) / 8] = CTX_EN + (CTX_N - 2) * CTX_PASO;
    monton[en / 8 + 1] = clase == 0 ? MONTON_EN + en : clase == 1 ? MONTON_EN + 0x100 : 0;
    monton[en / 8 + 2] = clase <= 1 ? MONTON_EN + 0x300 : 0;
}

/* un hilo: detras van su tabla y su ficha, y la ficha tiene su numero y senala al bloque */
static void pon_hilo(uint32_t en, uint64_t contexto)
{
    const uint32_t ficha = FICHAS + j.puestos * 0x100;
    monton[en / 8] = MONTON_EN + en;
    monton[(en - LEC_CONTEXTO) / 8] = contexto;
    monton[en / 8 + 1] = MONTON_EN + 0x100;
    monton[en / 8 + 2] = MONTON_EN + ficha;
    if (!j.sin_ficha) {
        monton[ficha / 8] = 100 + j.puestos;
        monton[ficha / 8 + 10] = MONTON_EN + en;
    }
    j.puestos++;
}

static struct juego nuevo(void)
{
    return (struct juego){ .us = 1000000, .coste = 120, .uno_de_cada = 1, .hilos = 1, .tras_us = 4700, .falsos = 2000 };
}

static enum cro_final corre(const char *nombre, struct juego como, struct cro_resultado *r)
{
    caso = nombre;
    j = como;
    memset(datos, 0, sizeof datos);
    memset(monton, 0, sizeof monton);
    pon64(PSSR_OBJETO, BASE + PSSR_TABLA + (j.otra_version ? 0x80 : 0));
    pon64(TAA2U_OBJETO, BASE + TAA2U_TABLA);
    pon64(ESCALADOR_ACTIVO, BASE + (j.otro_escalador ? TAA2U_OBJETO : PSSR_OBJETO));
    for (unsigned i = 0; i < j.falsos; i++)
        pon_falso(0x1000 + i * 0x40, i % 3);
    if (!j.solo_otro)
        pon_hilo(PRIMERO, CTX_EN);
    pon_hilo(0x58000, j.contexto_cambia ? 0 : CTX_EN + CTX_PASO);
    pon_hilo(0x60000, j.contexto_cambia ? 0 : CTX_EN + 2 * CTX_PASO);
    if (j.otro)
        pon_hilo(0x68000, CTX_EN + (CTX_N - 2) * CTX_PASO);
    pon_hilo(0x6c000, REGISTROS + 0x1000); /* contextos que caen donde no se puede leer */
    pon_hilo(0x6d000, DE_LA_GPU + 0x1000);
    pon_hilo(0x70000, MONTON_EN + MONTON_N);
    for (unsigned i = 0; i < (j.ociosos ? j.ociosos : 30); i++) /* y los demas del juego, que no dibujan */
        pon_hilo(0x71000 + i * 0x100, i % 2 ? 0 : CTX_EN + (CTX_N - 1) * CTX_PASO);
    const struct cro_sistema s = { leer, mapa, hilos, abierto, ahora, esperar, linea, fila_foto, fila_mirada, NULL, BASE, "simulado" };
    const enum cro_final f = cro_mide(&s, r);
    EXPECT(j.prohibidas == 0 && j.en_directa == 0);
    EXPECT(j.mal_origen == 0);
    EXPECT(strstr(j.texto, cro_texto(f)) && strstr(j.texto, "(simulado)"));
    if (getenv("CRO_TEXTO"))
        printf("--- %s\n%s", nombre, j.texto);
    return f;
}

static double parte(uint32_t a, uint32_t b)
{
    return b ? (double)a / b : 0.0;
}

static void prueba_juicio(void)
{
    struct cro_resultado r;
    EXPECT(corre("siempre", nuevo(), &r) == CRO_SIEMPRE);
    EXPECT(r.fotogramas > 5390 && r.fotogramas < 5410 && r.juzgados >= r.fotogramas - 1 && r.vistos == r.juzgados);
    EXPECT(r.en_la_marca == r.juzgados && r.contextos == 1 && r.fps > 29.9 && r.fps < 30.1);
    EXPECT(r.tras_la_marca_ms > 2.5 && r.tras_la_marca_ms <= 4.75 && r.abierta > 0.29 && r.abierta < 0.35);
    EXPECT(j.filas_foto == r.fotogramas && j.filas_mirada == 30000 && r.medido_s >= 179.9 && r.medido_s < 180.2);

    struct juego g = nuevo();
    g.uno_de_cada = 7;
    EXPECT(corre("una de cada siete", g, &r) == CRO_A_VECES);
    EXPECT(parte(r.vistos, r.juzgados) > 0.14 && parte(r.vistos, r.juzgados) < 0.146);

    g = nuevo(), g.hilos = 3;
    EXPECT(corre("tres hilos por turno", g, &r) == CRO_REPARTIDA); /* se siguen dos: lo dice la prueba de todos */
    EXPECT(r.contextos == 2 && r.vistos_en_alguno < r.juzgados && r.al_cambiar >= 0.9 && parte(r.vistos, r.juzgados) < 0.34);

    g = nuevo(), g.hilos = 2;
    EXPECT(corre("dos hilos por turno", g, &r) == CRO_REPARTIDA && r.contextos == 2 && r.vistos_en_alguno == r.juzgados);

    g.sin_aviso = 1; /* y sin el aviso, solo queda lo visto en los dos */
    EXPECT(corre("dos hilos por turno, sin el aviso", g, &r) == CRO_REPARTIDA && !r.con_aviso);

    g = nuevo(), g.partidas = 1;
    EXPECT(corre("lecturas partidas", g, &r) == CRO_SIEMPRE);
    EXPECT(r.partidas > 100 && r.vistos == r.juzgados);

    g = nuevo(), g.uno_de_cada = 2; /* abierta al cambiar de fotograma: no puede contar en los dos */
    EXPECT(corre("una de cada dos", g, &r) == CRO_A_VECES);
    EXPECT(parte(r.vistos, r.juzgados) > 0.49 && parte(r.vistos, r.juzgados) < 0.51);
    g = nuevo(), g.falta_de_cuatro = 1;
    EXPECT(corre("falta una de cada cuatro", g, &r) == CRO_DUDOSA && parte(r.vistos, r.juzgados) > 0.74 && parte(r.vistos, r.juzgados) < 0.76);
    g = nuevo(), g.uno_de_cada = 2, g.tras_us = 0; /* y si se cierra antes de la marca, tampoco se pierde */
    EXPECT(corre("cierra antes de la marca", g, &r) == CRO_A_VECES);
    EXPECT(parte(r.vistos, r.juzgados) > 0.49 && parte(r.vistos, r.juzgados) < 0.51 && !r.en_la_marca);
    g = nuevo(), g.tras_us = 0;
    EXPECT(corre("siempre, antes de la marca", g, &r) == CRO_SIEMPRE && !r.en_la_marca && r.vistos == r.juzgados);
}

/* el error de muestreo no puede pasar por un problema del juego */
static void prueba_muestreo(void)
{
    struct cro_resultado r;
    struct juego g = nuevo();
    g.coste = 1500;
    EXPECT(corre("leer cuesta mucho", g, &r) == CRO_MUESTREO);
    EXPECT(r.juzgados < 10 && j.us < 50000000 && strstr(j.texto, "vigilar el ritmo"));
    g = nuevo(), g.para_cada = 160, g.para_us = 9000; /* quita el procesador, a veces justo con la lista abierta */
    EXPECT(corre("con interrupciones", g, &r) == CRO_SIEMPRE);
    EXPECT(r.juzgados < r.fotogramas && r.juzgados > r.fotogramas / 3 && r.vistos == r.juzgados);
    g.para_cada = 120; /* tantas que se juzga uno de cada varios: esos podrian no ser como los demas */
    EXPECT(corre("con muchas interrupciones", g, &r) == CRO_MUESTREO);
    EXPECT(r.juzgados > 300 && r.juzgados * 3 < r.fotogramas && r.medido_s > 170);
}

static void prueba_sin_medida(void)
{
    struct cro_resultado r;
    struct juego g = nuevo();
    g.sin_lista = 1;
    EXPECT(corre("sin lista", g, &r) == CRO_SIN_LISTA && !r.miradas);
    g = nuevo(), g.sin_marca = 1;
    EXPECT(corre("sin marca", g, &r) == CRO_SIN_MARCA && !r.miradas);
    g = nuevo(), g.otra_version = 1;
    EXPECT(corre("otra version", g, &r) == CRO_OTRA_VERSION && j.lecturas <= 3);
    g = nuevo(), g.otro_escalador = 1;
    EXPECT(corre("con el otro escalador", g, &r) == CRO_OTRA_VERSION && !r.miradas);
}

/* encontrar el hilo del escalador, y no tomar otro por el */
static void prueba_hilos(void)
{
    struct cro_resultado r;
    struct juego g = nuevo();
    g.sin_numero = 1; /* el sistema no da los hilos: valen las fichas que senalan a su bloque */
    EXPECT(corre("sin la lista del sistema", g, &r) == CRO_SIEMPRE && r.hilos == j.puestos && !r.numerados);
    g = nuevo();
    EXPECT(corre("los hilos, uno a uno", g, &r) == CRO_SIEMPRE && r.hilos == j.puestos && r.numerados == r.hilos && r.con_aviso);
    EXPECT(r.contextos == 1 && r.al_cambiar > 0.95 && r.al_cambiar < 1.05);
    g = nuevo(), g.sin_ficha = 1;
    EXPECT(corre("nada que los confirme", g, &r) == CRO_SIN_LISTA && !r.hilos && !r.miradas);
    g = nuevo(), g.contexto_cambia = 1, g.hilos = 3;
    EXPECT(corre("un hilo que cambia de contexto", g, &r) == CRO_SIEMPRE && r.vistos == r.juzgados && r.contextos == 1);
    g = nuevo(), g.trampa = 1; /* lo que engano a la segunda medicion */
    EXPECT(corre("un valor que deja de cambiar", g, &r) == CRO_SIEMPRE && r.fps > 29.9 && r.fotogramas > 5390);
    EXPECT(strstr(j.texto, "un contador"));
    g = nuevo(), g.otro = 1, g.solo_otro = 1; /* y esto tambien: una lista abierta en la que nadie escribe */
    EXPECT(corre("solo una lista vacia", g, &r) == CRO_SIN_LISTA && !r.miradas);
}

static void prueba_otro_hilo(void)
{
    struct cro_resultado r;
    struct juego g = nuevo();
    g.otro = 2, g.uno_de_cada = 7; /* el otro dibuja siempre: no puede tapar que a este le falta */
    EXPECT(corre("con otro que dibuja siempre", g, &r) == CRO_A_VECES && r.contextos == 2 && r.posibles == 1);
    EXPECT(parte(r.vistos, r.juzgados) > 0.14 && parte(r.vistos, r.juzgados) < 0.146 && r.vistos_en_alguno == r.vistos);
    g = nuevo(), g.otro = 2, g.solo_otro = 1;
    EXPECT(corre("solo el otro", g, &r) == CRO_SIEMPRE && !r.con_aviso && strstr(j.texto, "sin confirmar"));
    g.calla = 1;
    EXPECT(corre("el otro, y deja de dibujar", g, &r) == CRO_OTRO_HILO && r.contextos == 1 && !r.posibles && r.miradas);
    g = nuevo(), g.sin_aviso = 1;
    EXPECT(corre("sin el aviso", g, &r) == CRO_SIEMPRE && !r.con_aviso && strstr(j.texto, "sin confirmar"));
}

static void prueba_busqueda_larga(void)
{
    struct cro_resultado r;
    struct juego g = nuevo();
    g.coste_grande = 600;
    EXPECT(corre("busqueda larga", g, &r) == CRO_SIEMPRE && !strstr(j.texto, "buscando:") && j.en_grande > 30000);
    g.todos_a_la_vista = 1; /* con todos los del sistema encontrados no hace falta leer mas */
    EXPECT(corre("ya estan todos", g, &r) == CRO_SIEMPRE && !j.en_grande);
    g = nuevo(), g.coste_grande = 9000; /* no da tiempo a verlo todo: se dice, y lo visto vale */
    EXPECT(corre("busqueda sin tiempo", g, &r) == CRO_SIEMPRE && strstr(j.texto, "se acaba el tiempo") && !strstr(j.texto, "buscando:"));
    g.coste_grande = 20000; /* tan lento que hay que mirar la marca tambien durante las esperas: el juego va bien */
    EXPECT(corre("busqueda muy lenta", g, &r) == CRO_SIEMPRE && !strstr(j.texto, "buscando:"));
    g.sin_contador = 1; /* y entonces, si la marca no cuenta, cada cambio que no se mira se pierde */
    EXPECT(corre("busqueda muy lenta sin contador", g, &r) == CRO_SIEMPRE && !strstr(j.texto, "buscando:") && strstr(j.texto, "NO es un contador"));
    g.sin_contador = 0, g.coste_grande = 600, g.lento_desde = 12000000, g.lento_hasta = 400000000, g.lento_us = 40000;
    EXPECT(corre("va lento al buscar", g, &r) == CRO_ANOMALIA && !r.miradas && strstr(j.texto, "mientras se busca"));
    EXPECT(j.us < 12000000 + 16000000);
    g = nuevo(), g.ociosos = 200, g.lento_desde = 7500000, g.lento_hasta = 400000000, g.lento_us = 40000;
    EXPECT(corre("va lento al elegir", g, &r) == CRO_ANOMALIA && !r.miradas && strstr(j.texto, "mientras se busca"));
}

static void prueba_paradas(void)
{
    struct cro_resultado r;
    struct juego g = nuevo();
    g.cierra_us = 70000000;
    EXPECT(corre("se cierra", g, &r) == CRO_CERRADO);
    EXPECT(j.us < 71000000 && r.fotogramas > 500);
    g.cerrado_se_lee = 1; /* se ha cerrado, y donde estaba hay otra cosa que se deja leer */
    EXPECT(corre("se cierra y se sigue leyendo", g, &r) == CRO_CERRADO && j.us < 71000000);

    g = nuevo(), g.lento_desde = 70000000, g.lento_hasta = 400000000, g.lento_us = 40000;
    EXPECT(corre("va lento y no se recupera", g, &r) == CRO_ANOMALIA);
    EXPECT(j.us < 70000000 + 16000000 && strstr(j.texto, "mas lento"));
    g = nuevo(), g.lento_desde = 70000000, g.lento_hasta = 74000000, g.lento_us = 40000;
    EXPECT(corre("va lento un momento", g, &r) == CRO_SIEMPRE);

    g = nuevo(), g.menu_desde = 70000000, g.menu_hasta = 100000000;
    EXPECT(corre("un menu", g, &r) == CRO_SIEMPRE);
    EXPECT(r.medido_s >= 179.9 && r.medido_s < 180.5 && r.fotogramas > 5370 && r.fps > 29.8);
    g = nuevo(), g.menu_desde = 70000000, g.menu_hasta = 5000000000ull;
    EXPECT(corre("un menu sin fin", g, &r) != CRO_ANOMALIA);
    EXPECT(j.us < 700000000ull);

    g = nuevo(), g.quita_us = 80000000;
    EXPECT(corre("la direccion desaparece", g, &r) == CRO_ANOMALIA && strstr(j.texto, "ha dejado de poderse"));
    EXPECT(j.us < 80100000);
    g = nuevo(), g.atras_us = 80000000;
    EXPECT(corre("el reloj retrocede", g, &r) == CRO_ANOMALIA && strstr(j.texto, "retrocedido"));
    g = nuevo(), g.mapa_falla_us = 80000000;
    EXPECT(corre("sin mapa", g, &r) == CRO_ANOMALIA && j.us < 91000000);
    g = nuevo(), g.para_cada = 4000, g.para_us = 25000;
    EXPECT(corre("lecturas lentas", g, &r) == CRO_ANOMALIA && strstr(j.texto, "tardan demasiado"));
}

static void prueba_mapa(void)
{
    static struct cro_mapa m;
    caso = "mapa";
    m.zonas = 5;
    m.zona[0] = (struct cro_zona){ 0x1000, 0x2000, 1, 1, 0, 0 };
    m.zona[1] = (struct cro_zona){ 0x2000, 0x3000, 1, 0, 0, 0 };
    m.zona[2] = (struct cro_zona){ 0x3000, 0x4000, 1, 0, 1, 0 };
    m.zona[3] = (struct cro_zona){ 0x8000, 0x9000, 1, 1, 0, 0 };
    m.zona[4] = (struct cro_zona){ 0xa000, 0xb000, 0, 0, 0, 0 };
    EXPECT(!cro_permitido(&m, 0xa000, 8));
    EXPECT(cro_permitido(&m, 0x1000, 0x2000) && cro_permitido(&m, 0x1ff8, 16) && cro_permitido(&m, 0x8ff8, 8));
    EXPECT(!cro_permitido(&m, 0x2ff8, 16) && !cro_permitido(&m, 0x3000, 8) && !cro_permitido(&m, 0xff8, 16));
    EXPECT(!cro_permitido(&m, 0x7ff8, 8) && !cro_permitido(&m, 0x8ff8, 16) && !cro_permitido(&m, 0x1000, 0));
    EXPECT(!cro_permitido(&m, ~0ull - 4, 16) && !cro_permitido(&m, 0x9000, 8));
}

int main(void)
{
    prueba_mapa();
    prueba_juicio();
    prueba_muestreo();
    prueba_sin_medida();
    prueba_hilos();
    prueba_otro_hilo();
    prueba_busqueda_larga();
    prueba_paradas();
    printf("cronologia_test: %s\n", fallos ? "FALLOS" : "bien");
    return fallos != 0;
}
