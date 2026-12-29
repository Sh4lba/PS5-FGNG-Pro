/* informe.c - ver informe.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * De donde sale cada posicion: posiciones.h. La primera version suponia el escalador y la cuenta de memoria 0x4280 antes
 * que en la 01.003.001; estan 0x4100 y 0x42a0 antes.
 * Cada una se vuelve a comprobar aqui por lo que contiene.
 */
#include "informe.h"
#include "posiciones.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOQUE      0x10000u
#define HALLADOS    8u
#define MUESTRAS    30u
#define CADA_MS     2000u
#define ESPERA_ESCALADOR_MS 180000u

static const struct escalador {
    const char *nombre;
    uint32_t objeto, tabla, funcion;
} escaladores[] = {
    { "PSSR", PSSR_OBJETO, PSSR_TABLA, PSSR_FUNCION },
    { "TAA2U", TAA2U_OBJETO, TAA2U_TABLA, TAA2U_FUNCION },
};

static const struct enlace {
    const char *biblioteca, *nombre;
} enlaces[] = {
    { "libSceVideoOut.sprx", "sceVideoOutRegisterBuffers2" },
    { "libSceAgc.sprx", "sceAgcDcbSetFlip" },
    { "libSceVideoOut.sprx", "sceVideoOutRegisterBuffers" },
    { "libSceVideoOut.sprx", "sceVideoOutSubmitFlip" },
    { "libSceVideoOut.sprx", "sceVideoOutSetFlipRate" },
    { "libScePad.sprx", "scePadReadState" },
    { "libkernel.sprx", "sceKernelAllocateDirectMemory" },
    { "libkernel.sprx", "sceKernelAllocateMainDirectMemory" },
    { "libkernel.sprx", "sceKernelMapNamedDirectMemory" },
    { "libkernel.sprx", "sceKernelMapDirectMemory" },
    { "libkernel.sprx", "sceKernelGetDirectMemorySize" },
    { "libkernel.sprx", "sceKernelAvailableDirectMemorySize" },
};
#define ENLACES (sizeof enlaces / sizeof enlaces[0])

int sonda_es_dato(uint64_t en, size_t n)
{
    return n && en >= FIN_CODIGO && en < FIN_PAGINA && n <= FIN_PAGINA - en;
}

const struct sonda_zona sonda_zonas[SONDA_ZONAS] = {
    { RELRO_HASTA - SONDA_ZONA_MAX, SONDA_ZONA_MAX }, /* el final de la zona de enlaces */
    { 0x0b32a000u, 0x2000 },                          /* los escaladores */
    { 0x0e2d5000u, 0x3000 },                          /* el maximo de memoria y el intervalo */
    { 0x0e475000u, 0x1000 },                          /* la cuenta de memoria */
};

static void __attribute__((format(printf, 2, 3))) di(const struct sonda_sistema *s, const char *f, ...)
{
    char t[256];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    s->linea(s->ctx, t);
}

static int lee(const struct sonda_sistema *s, uint64_t en, void *a, size_t n)
{
    return sonda_es_dato(en, n) ? s->leer(s->ctx, en, a, n) : -1;
}

static int mira_version(const struct sonda_sistema *s)
{
    int iguales = 0;
    for (unsigned i = 0; i < 2; i++) {
        uint64_t v = 0;
        const int rc = lee(s, escaladores[i].tabla + ENTRADA_EJECUTAR * 8, &v, 8);
        iguales += rc == 0 && v == s->base + escaladores[i].funcion;
    }
    di(s, "version: %d de 2 tablas como en la 01.003.000", iguales);
    return iguales == 2;
}

/* los punteros a cada funcion en la zona de enlaces: por su valor, sin mirar el codigo que salta por ellos */
static int busca_enlaces(const struct sonda_sistema *s, struct sonda_resultado *r)
{
    static uint64_t trozo[BLOQUE / 8];
    uint64_t valor[ENLACES];
    uint32_t en[ENLACES][HALLADOS];
    unsigned n[ENLACES] = { 0 }, sin_leer = 0;
    for (unsigned i = 0; i < ENLACES; i++)
        valor[i] = s->funcion(s->ctx, enlaces[i].biblioteca, enlaces[i].nombre);
    for (uint32_t p = RELRO_DESDE; p < RELRO_HASTA; p += BLOQUE) {
        const uint32_t bytes = RELRO_HASTA - p < BLOQUE ? RELRO_HASTA - p : BLOQUE;
        if (lee(s, p, trozo, bytes) != 0) {
            sin_leer++;
            continue;
        }
        for (uint32_t k = 0; k < bytes / 8; k++)
            for (unsigned i = 0; i < ENLACES; i++)
                if (valor[i] && trozo[k] == valor[i]) {
                    if (n[i] < HALLADOS)
                        en[i][n[i]] = p + k * 8;
                    n[i]++;
                }
    }
    di(s, "enlaces: zona %#x-%#x, %u trozos sin leer", RELRO_DESDE, RELRO_HASTA, sin_leer);
    for (unsigned i = 0; i < ENLACES; i++) {
        char lugares[128] = "";
        for (unsigned k = 0, c = 0; k < n[i] && k < HALLADOS; k++)
            c += (unsigned)snprintf(lugares + c, sizeof lugares - c, " %#x", en[i][k]);
        di(s, "  %s: %s, %u enlaces%s", enlaces[i].nombre, valor[i] ? "funcion encontrada" : "funcion NO encontrada", n[i],
           lugares);
    }
    r->registro = n[0] == 1;
    r->imagen = n[1] == 1;
    return sin_leer == 0;
}

static int mira_cola(const struct sonda_sistema *s)
{
    static uint8_t cola[FIN_PAGINA - FIN_DATOS];
    if (lee(s, FIN_DATOS, cola, sizeof cola) != 0) {
        di(s, "cola de datos: no se puede leer");
        return 0;
    }
    unsigned usados = 0;
    uint32_t primero = 0;
    for (uint32_t i = 0; i < sizeof cola; i++)
        if (cola[i] && !usados++)
            primero = FIN_DATOS + i;
    di(s, "cola de datos: %#x-%#x, %u bytes, %u en uso (el primero en %#x)", FIN_DATOS, FIN_PAGINA, (unsigned)sizeof cola,
       usados, primero);
    return usados == 0;
}

/* el escalador en uso: un puntero a un objeto cuya primera palabra es una de las dos tablas conocidas */
static int mira_escalador(const struct sonda_sistema *s)
{
    uint64_t objeto = 0, tabla = 0;
    for (unsigned t = 0; t < ESPERA_ESCALADOR_MS && s->sigue(s->ctx); t += CADA_MS) {
        if (lee(s, ESCALADOR_ACTIVO, &objeto, 8) == 0 && objeto > s->base &&
            lee(s, objeto - s->base, &tabla, 8) == 0 && tabla)
            break;
        s->esperar(s->ctx, CADA_MS);
    }
    for (unsigned i = 0; i < 2; i++)
        if (tabla == s->base + escaladores[i].tabla) {
            di(s, "escalador en uso: %s, objeto en %#" PRIx64 " (previsto %#x)", escaladores[i].nombre, objeto - s->base,
               escaladores[i].objeto);
            return objeto - s->base == escaladores[i].objeto;
        }
    di(s, "escalador en uso: no reconocido (puntero %#" PRIx64 ", tabla %#" PRIx64 ")", objeto, tabla);
    return 0;
}

/* la cuenta de memoria de GPU del juego: solo se da por buena si se comporta como tal en todas las muestras */
static int mira_presupuesto(const struct sonda_sistema *s)
{
    uint64_t menor = UINT64_MAX, mayor = 0, max = 0;
    unsigned buenas = 0, leidas = 0, rechazos = 0, cambios = 0;
    uint64_t antes = 0;
    for (unsigned i = 0; i < MUESTRAS && s->sigue(s->ctx); i++) {
        uint64_t uso = 0;
        uint8_t encendido = 0, rechazado = 0;
        if (lee(s, EN_USO, &uso, 8) == 0 && lee(s, MAXIMO, &max, 8) == 0 && lee(s, ENCENDIDO, &encendido, 1) == 0 &&
            lee(s, RECHAZADO, &rechazado, 1) == 0) {
            leidas++;
            /* el maximo se anota despues que el uso: entre las dos lecturas el uso puede haber crecido */
            buenas += encendido == 1 && rechazado <= 1 && uso > (1ull << 30) && uso <= PRESUPUESTO && max <= PRESUPUESTO &&
                      max >= (1ull << 30);
            rechazos += rechazado == 1;
            cambios += i && uso != antes;
            menor = uso < menor ? uso : menor, mayor = uso > mayor ? uso : mayor;
            antes = uso;
        }
        s->esperar(s->ctx, CADA_MS);
    }
    di(s, "memoria de GPU: %u muestras, %u con forma de cuenta, %u cambios, %u con rechazo", leidas, buenas, cambios, rechazos);
    if (leidas)
        di(s, "  en uso %" PRIu64 "-%" PRIu64 " MiB, maximo %" PRIu64 " MiB, limite de las otras versiones %" PRIu64 " MiB",
           menor >> 20, mayor >> 20, max >> 20, (uint64_t)(PRESUPUESTO >> 20));
    return leidas == MUESTRAS && buenas == leidas && max >= mayor;
}

static void mira_ritmo(const struct sonda_sistema *s)
{
    uint32_t intervalo = 0;
    float paso = 0;
    if (lee(s, INTERVALO, &intervalo, 4) == 0 && lee(s, PASO, &paso, 4) == 0)
        di(s, "ritmo del juego: intervalo %u, paso %.3f ms", intervalo, (double)paso * 1000.0);
}

int sonda_informe(const struct sonda_sistema *s, struct sonda_resultado *r)
{
    memset(r, 0, sizeof *r);
    r->version = mira_version(s);
    if (!r->version) {
        di(s, "RESULTADO: no es la 01.003.000 o aun no ha cargado; no se mira nada mas");
        return -1;
    }
    r->escalador = mira_escalador(s); /* primero: espera a que la partida este en marcha */
    busca_enlaces(s, r);
    r->cola_libre = mira_cola(s);
    r->presupuesto = mira_presupuesto(s);
    mira_ritmo(s);
    if (!s->sigue(s->ctx)) {
        di(s, "RESULTADO: el juego se cerro a mitad; hay que repetirla");
        return -1;
    }
    const int todo = r->registro && r->imagen && r->cola_libre && r->escalador && r->presupuesto;
    di(s, "RESULTADO: registro %d, imagen %d, cola libre %d, escalador %d, memoria %d: %s", r->registro, r->imagen,
       r->cola_libre, r->escalador, r->presupuesto, todo ? "todo confirmado" : "falta algo");
    return todo;
}
