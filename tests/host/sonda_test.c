/* sonda_test.c - sonda/informe.c contra un juego simulado: confirma solo lo que esta como debe, y ninguna lectura cae
 * en el codigo del juego ni fuera de sus datos. SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../sonda/informe.h"

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            fallos++; \
        } \
    } while (0)

#define BASE    0x880000000ull
#define CODIGO  0x08ec8000u
#define FINAL   0x0e6e0000u
#define DATOS   (FINAL - CODIGO)
#define F_REGISTRO 0x8000112340ull
#define F_IMAGEN   0x8000245670ull
#define E_REGISTRO 0x0a342ae0u
#define E_IMAGEN   0x0a343778u
#define EN_USO     0x0e4757d0u
#define MAXIMO     0x0e2d57f8u

struct juego {
    uint8_t *datos;
    unsigned lecturas, prohibidas, ms, listo_ms, cierra_ms;
    int cuenta_viva, sin_funciones;
    uint32_t falla_en; /* las lecturas que la contienen fallan */
    char texto[8192];
};

static void pon(struct juego *j, uint32_t en, const void *v, size_t n)
{
    memcpy(j->datos + (en - CODIGO), v, n);
}
static void pon64(struct juego *j, uint32_t en, uint64_t v)
{
    pon(j, en, &v, 8);
}

static int leer(void *ctx, uint64_t en, void *a, size_t n)
{
    struct juego *j = ctx;
    j->lecturas++;
    if (en < CODIGO || en >= FINAL || n > FINAL - en) {
        j->prohibidas++;
        return -1;
    }
    if (j->falla_en && en <= j->falla_en && j->falla_en < en + n)
        return -1;
    if (en == 0x0b32ac18u && j->ms < j->listo_ms) {
        memset(a, 0, n);
        return 0;
    }
    memcpy(a, j->datos + (en - CODIGO), n);
    return 0;
}

static uint64_t funcion(void *ctx, const char *biblioteca, const char *nombre)
{
    const struct juego *j = ctx;
    if (j->sin_funciones)
        return 0;
    if (!strcmp(biblioteca, "libSceVideoOut.sprx") && !strcmp(nombre, "sceVideoOutRegisterBuffers2"))
        return F_REGISTRO;
    return !strcmp(biblioteca, "libSceAgc.sprx") && !strcmp(nombre, "sceAgcDcbSetFlip") ? F_IMAGEN : 0;
}

static int sigue(void *ctx)
{
    const struct juego *j = ctx;
    return !j->cierra_ms || j->ms < j->cierra_ms;
}

static void esperar(void *ctx, unsigned ms)
{
    struct juego *j = ctx;
    j->ms += ms;
    if (j->cuenta_viva) {
        const uint64_t uso = (5000ull + j->ms / 1000 % 7) << 20;
        pon64(j, EN_USO, uso);
        pon64(j, MAXIMO, 5010ull << 20);
    }
}

static void linea(void *ctx, const char *t)
{
    struct juego *j = ctx;
    const size_t n = strlen(j->texto);
    snprintf(j->texto + n, sizeof j->texto - n, "%s\n", t);
}

static struct juego nuevo(void)
{
    struct juego j = { .datos = calloc(1, DATOS), .listo_ms = 8000, .cuenta_viva = 1 };
    if (!j.datos)
        abort();
    const uint8_t uno = 1;
    const uint32_t intervalo = 2;
    const float paso = 1.0f / 30.0f;
    pon64(&j, 0x0a2a4558, BASE + 0x061f4d40);
    pon64(&j, 0x0a2a45f8, BASE + 0x061f8f40);
    pon64(&j, E_REGISTRO, F_REGISTRO);
    pon64(&j, E_IMAGEN, F_IMAGEN);
    pon64(&j, 0x0b32ac18, BASE + 0x0b32b890);
    pon64(&j, 0x0b32b890, BASE + 0x0a2a4590);
    pon64(&j, EN_USO, 5000ull << 20);
    pon64(&j, MAXIMO, 5010ull << 20);
    pon(&j, 0x0e4757c8, &uno, 1);
    pon(&j, 0x0e2d76d4, &intervalo, 4);
    pon(&j, 0x0aafdfe0, &paso, 4);
    return j;
}

static struct sonda_resultado corre(struct juego *j, int espera)
{
    const struct sonda_sistema s = { leer, funcion, sigue, esperar, linea, j, BASE };
    struct sonda_resultado r;
    const int rc = sonda_informe(&s, &r);
    if (rc != espera)
        printf("FAIL: devuelve %d y se esperaba %d\n%s", rc, espera, j->texto), fallos++;
    EXPECT(j->prohibidas == 0);
    EXPECT(strstr(j->texto, "RESULTADO:"));
    free(j->datos);
    return r;
}

int main(void)
{
    struct sonda_resultado r;
    struct juego j = nuevo();
    r = corre(&j, 1);
    EXPECT(r.registro && r.imagen && r.cola_libre && r.escalador && r.presupuesto);
    EXPECT(strstr(j.texto, "sceVideoOutRegisterBuffers2: funcion encontrada, 1 enlaces 0xa342ae0"));
    fputs(j.texto, stdout);

    j = nuevo(); /* otra version: nada mas que las dos palabras */
    pon64(&j, 0x0a2a4558, BASE + 0x061f5780);
    r = corre(&j, -1);
    EXPECT(!r.version && j.lecturas == 2);

    j = nuevo(); /* el mismo valor dos veces: no se sabe cual es */
    pon64(&j, 0x09e24000, F_IMAGEN);
    r = corre(&j, 0);
    EXPECT(r.registro && !r.imagen);

    j = nuevo(); /* enlace al final justo de la zona, y al principio de un trozo */
    pon64(&j, E_REGISTRO, 0), pon64(&j, E_IMAGEN, 0);
    pon64(&j, 0x0a347ff8, F_REGISTRO), pon64(&j, 0x0a340000, F_IMAGEN);
    r = corre(&j, 1);

    j = nuevo(); /* ya enganchado por otro programa */
    pon64(&j, E_REGISTRO, BASE + 0x8ec7900);
    r = corre(&j, 0);
    EXPECT(!r.registro);

    j = nuevo(); /* sin las funciones del sistema: los ceros de la zona no cuentan como enlaces */
    j.sin_funciones = 1;
    r = corre(&j, 0);
    EXPECT(!r.registro && !r.imagen);

    j = nuevo(); /* la cola, en uso en su primer y en su ultimo byte */
    pon(&j, 0x0e6ddb28, "x", 1);
    EXPECT(!corre(&j, 0).cola_libre);
    j = nuevo();
    pon(&j, 0x0e6dffff, "x", 1);
    EXPECT(!corre(&j, 0).cola_libre);

    j = nuevo(); /* la cuenta de memoria no esta ahi: ceros, o un numero imposible */
    j.cuenta_viva = 0;
    pon64(&j, EN_USO, 0);
    EXPECT(!corre(&j, 0).presupuesto);
    j = nuevo();
    j.cuenta_viva = 0;
    pon64(&j, EN_USO, 0x8800000000ull);
    EXPECT(!corre(&j, 0).presupuesto);

    j = nuevo(); /* el escalador no es uno de los conocidos */
    pon64(&j, 0x0b32b890, BASE + 0x0a2a0000);
    EXPECT(!corre(&j, 0).escalador);
    j = nuevo(); /* su puntero sale de los datos del juego: no se sigue */
    pon64(&j, 0x0b32ac18, BASE + 0x100);
    EXPECT(!corre(&j, 0).escalador);

    j = nuevo(); /* paginas que no se dejan leer */
    j.falla_en = E_IMAGEN;
    EXPECT(!corre(&j, 0).imagen);

    j = nuevo(); /* el juego se cierra a mitad */
    j.cierra_ms = 20000;
    corre(&j, -1);

    EXPECT(!sonda_es_dato(CODIGO - 1, 1) && !sonda_es_dato(FINAL, 1) && !sonda_es_dato(FINAL - 1, 2) && !sonda_es_dato(CODIGO, 0));
    EXPECT(sonda_es_dato(CODIGO, 8) && sonda_es_dato(FINAL - 1, 1) && !sonda_es_dato(CODIGO, (size_t)-1));
    for (unsigned i = 0; i < SONDA_ZONAS; i++)
        EXPECT(sonda_es_dato(sonda_zonas[i].en, sonda_zonas[i].bytes) && sonda_zonas[i].bytes <= SONDA_ZONA_MAX);

    printf("sonda_test: %s\n", fallos ? "FALLA" : "bien");
    return fallos != 0;
}
