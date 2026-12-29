/* arranque.c - ver arranque.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "arranque.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../sonda/posiciones.h"

#define LISTO_MS     15000u /* lo que se espera a que el juego quede enlazado */
#define LISTO_CADA   10u
#define PARADAS      3u
#define RESERVA_MS   180000u /* lo que se espera a que pida su reserva */
#define RESERVA_CADA 50u
#define VIGILA_MS    600000u
#define VIGILA_CADA  2000u
#define PARTE_CADA   60000u /* una linea del informe */

/* la tabla de enlaces del juego va de 0xa33ced8 a 0xa3437a8 (registros/consola-20261229-sonda) */
#define ENLACES_DESDE 0x0a338000u
#define ENLACES_BYTES 0x10000u

#define COLA_BYTES (FIN_PAGINA - FIN_DATOS)
#define ENTRADA_EJECUTAR 13u

static const uint32_t ampr_funciones[] = AMPR_FUNCIONES;
#define AMPR_ENLACES (sizeof ampr_funciones / sizeof ampr_funciones[0])
#define AMPR_GIVE    ((ENLACE_AMPR_GIVE - ENLACES_AMPR) / 8)

static const struct interceptada {
    const char *biblioteca, *nombre;
    uint32_t enlace; /* donde esta su puntero */
    uint32_t arg_bytes, arg_salida, mapea;
    uint64_t anota_min;
} interceptadas[ARR_GANCHOS] = {
    [ARR_ALLOC_DIRECT] = { "libkernel.sprx", "sceKernelAllocateDirectMemory", ENLACE_ALLOC_DIRECT, 2, 5, 0, 64 * ARR_MIB },
    [ARR_ALLOC_MAIN] = { "libkernel.sprx", "sceKernelAllocateMainDirectMemory", ENLACE_ALLOC_MAIN, 0, 3, 0, 64 * ARR_MIB },
    [ARR_AMPR_GIVE] = { "libSceAmpr.sprx", "sceAmprAmmGiveDirectMemory", ENLACE_AMPR_GIVE, 2, 5, 0, 1 },
    [ARR_MAP_DIRECT] = { "libkernel.sprx", "sceKernelMapDirectMemory", ENLACE_MAP_DIRECT, 1, 0, 1, 1024 * ARR_MIB },
};

struct plan {
    struct arr_bloque bloque;
};

static void __attribute__((format(printf, 2, 3))) di(const struct arr_sistema *s, const char *f, ...)
{
    char t[256];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    s->linea(s->ctx, t);
}

static int lee64(const struct arr_sistema *s, uint32_t en, uint64_t *v)
{
    return s->leer(s->ctx, s->base + en, v, 8);
}

static int de_fuera(const struct arr_sistema *s, uint64_t v)
{
    return v && (v < s->base || v >= s->base + FIN_PAGINA);
}

/* la version por sus dos tablas, y los cuatro punteros ya enlazados: 1 = listo para parar el juego */
static int enlazado(const struct arr_sistema *s)
{
    static const uint32_t tablas[][2] = { { PSSR_TABLA, PSSR_FUNCION }, { TAA2U_TABLA, TAA2U_FUNCION } };
    for (unsigned i = 0; i < 2; i++) {
        uint64_t v = 0;
        if (lee64(s, tablas[i][0] + ENTRADA_EJECUTAR * 8, &v) != 0 || v != s->base + tablas[i][1])
            return 0;
    }
    for (unsigned i = 0; i < ARR_GANCHOS; i++) {
        uint64_t v = 0;
        if (lee64(s, interceptadas[i].enlace, &v) != 0 || !de_fuera(s, v))
            return 0;
    }
    return 1;
}

static int espera_enlazado(const struct arr_sistema *s)
{
    for (unsigned t = 0; t < LISTO_MS && s->abierto(s->ctx); t += LISTO_CADA) {
        if (enlazado(s))
            return 1;
        s->esperar(s->ctx, LISTO_CADA);
    }
    di(s, "%s", s->abierto(s->ctx) ? "el juego no es la 01.003.000, o no se enlazo en 15 s" : "el juego se cerro mientras cargaba");
    return 0;
}

/* el unico puntero de la tabla con ese valor; 0 = ninguno o mas de uno */
static uint32_t busca_enlace(const uint64_t *tabla, uint64_t valor)
{
    uint32_t en = 0, n = 0;
    for (uint32_t i = 0; i < ENLACES_BYTES / 8; i++)
        if (tabla[i] == valor)
            en = ENLACES_DESDE + i * 8, n++;
    return n == 1 ? en : 0;
}

/* La biblioteca de la reserva no se deja encontrar por su nombre mientras el juego arranca (visto el 29 de diciembre):
 * su funcion se da por buena si las ocho del grupo guardan entre si las distancias de la biblioteca. 0 = no */
static uint64_t ampr_por_vecinas(const uint64_t *tabla)
{
    const uint64_t *grupo = &tabla[(ENLACES_AMPR - ENLACES_DESDE) / 8];
    for (unsigned i = 0; i < AMPR_ENLACES; i++)
        if (grupo[i] - grupo[0] != ampr_funciones[i] - ampr_funciones[0])
            return 0;
    return grupo[AMPR_GIVE];
}

static int cola_vacia(const struct arr_sistema *s)
{
    static uint8_t cola[COLA_BYTES];
    if (s->leer(s->ctx, s->base + FIN_DATOS, cola, sizeof cola) != 0)
        return 0;
    for (uint32_t i = 0; i < sizeof cola; i++)
        if (cola[i])
            return 0;
    return 1;
}

/* Con el juego parado y sin escribir nada: que se intercepta y con que. 1 = todo coincide */
static int planea(const struct arr_sistema *s, struct plan *p)
{
    static uint64_t tabla[ENLACES_BYTES / 8];
    memset(p, 0, sizeof *p);
    if (!enlazado(s) || s->leer(s->ctx, s->base + ENLACES_DESDE, tabla, sizeof tabla) != 0) {
        di(s, "la tabla de enlaces no se puede leer");
        return 0;
    }
    if (!cola_vacia(s)) {
        di(s, "la cola de datos no esta vacia: hay otro programa metido en el juego");
        return 0;
    }
    struct arr_bloque *b = &p->bloque;
    for (unsigned i = 0; i < ARR_GANCHOS; i++) {
        const struct interceptada *f = &interceptadas[i];
        const uint64_t funcion = i == ARR_AMPR_GIVE ? ampr_por_vecinas(tabla) : s->funcion(s->ctx, f->biblioteca, f->nombre);
        if (!funcion || busca_enlace(tabla, funcion) != f->enlace) {
            di(s, "%s no esta en su sitio (%#x): otro programa puede haberla cambiado", f->nombre, f->enlace);
            return 0;
        }
        b->gancho[i] = (struct arr_gancho){ .bloque = s->base + ARR_BLOQUE_EN, .original = funcion,
                                            .anota_min = f->anota_min, .arg_bytes = f->arg_bytes,
                                            .arg_salida = f->arg_salida, .mapea = f->mapea };
        di(s, "  %s: puntero en %#x", f->nombre, f->enlace);
    }
    b->magia = ARR_MAGIA;
    b->reserva_min = ARR_RESERVA_MIN, b->reserva_max = ARR_RESERVA_MAX, b->recorte = ARR_RECORTE;
    b->memoria_fin = s->memoria_fin, b->bloque_bytes = ARR_BLOQUE_BYTES;
    b->fn_alloc = b->gancho[ARR_ALLOC_DIRECT].original;
    b->fn_map = b->gancho[ARR_MAP_DIRECT].original;
    b->fn_unmap = s->funcion(s->ctx, "libkernel.sprx", "sceKernelMunmap");
    b->fn_release = s->funcion(s->ctx, "libkernel.sprx", "sceKernelReleaseDirectMemory");
    if (!b->fn_unmap || !b->fn_release || !b->memoria_fin) {
        di(s, "faltan funciones de memoria del sistema");
        return 0;
    }
    return 1;
}

/* la pieza numero i, con la direccion de su gancho dentro. 1 = lista */
static int prepara_pieza(const struct arr_sistema *s, unsigned i, uint8_t *a)
{
    const uint64_t marca = ARR_MARCA;
    const uint64_t gancho = s->base + ARR_BLOQUE_EN + offsetof(struct arr_bloque, gancho) + i * sizeof(struct arr_gancho);
    unsigned puestas = 0;
    if (s->pieza_bytes < 8 || s->pieza_bytes > ARR_PIEZA_MAX)
        return 0;
    memcpy(a, s->pieza, s->pieza_bytes);
    for (uint32_t k = 0; k + 8 <= s->pieza_bytes; k++)
        if (!memcmp(a + k, &marca, 8)) {
            memcpy(a + k, &gancho, 8);
            puestas++;
        }
    return puestas == 1;
}

static uint64_t pieza_en(const struct arr_sistema *s, unsigned i)
{
    return s->base + ARR_PIEZAS_EN + i * ARR_PIEZA_MAX;
}

/* Los punteros a sus funciones del sistema, y la cola vacia y sin permiso de ejecucion, como estaban. Un puntero que
 * no se puede devolver sigue llevando a su pieza: entonces las piezas se quedan, que solo dejan pasar */
static enum arr_final deshace(const struct arr_sistema *s, const struct plan *p, unsigned tocados)
{
    static const uint8_t ceros[COLA_BYTES];
    unsigned sin_volver = 0;
    for (unsigned i = 0; i < tocados; i++) {
        uint64_t ahora = 0;
        const uint32_t en = interceptadas[i].enlace;
        const uint64_t original = p->bloque.gancho[i].original;
        if (s->escribir(s->ctx, s->base + en, &original, 8) != 0 &&
            (lee64(s, en, &ahora) != 0 || ahora != original))
            sin_volver++;
    }
    if (sin_volver) {
        di(s, "una escritura ha fallado y %u punteros no se han podido devolver: cierra el juego", sin_volver);
        return ARR_A_MEDIAS;
    }
    const int limpia = s->escribir(s->ctx, s->base + FIN_DATOS, ceros, sizeof ceros) == 0;
    const int permiso = s->ejecutable(s->ctx, s->base + FIN_DATOS, COLA_BYTES, 0) == 0;
    di(s, "una escritura ha fallado: punteros devueltos%s%s", limpia ? ", cola vacia" : ", la cola NO se ha vaciado",
       permiso ? "" : ", el permiso NO se ha devuelto");
    return ARR_DESHECHO;
}

/* 0 = todo dentro. Los punteros van lo ultimo: hasta entonces nada del juego lleva a las piezas */
static int mete(const struct arr_sistema *s, const struct plan *p, enum arr_final *final)
{
    static uint8_t pieza[ARR_PIEZA_MAX];
    int bien = s->escribir(s->ctx, s->base + ARR_BLOQUE_EN, &p->bloque, sizeof p->bloque) == 0;
    for (unsigned i = 0; bien && i < ARR_GANCHOS; i++)
        bien = prepara_pieza(s, i, pieza) && s->escribir(s->ctx, pieza_en(s, i), pieza, s->pieza_bytes) == 0;
    bien = bien && s->ejecutable(s->ctx, s->base + FIN_DATOS, COLA_BYTES, 1) == 0;
    unsigned i = 0;
    for (; bien && i < ARR_GANCHOS; i++) {
        const uint64_t en = pieza_en(s, i);
        bien = s->escribir(s->ctx, s->base + interceptadas[i].enlace, &en, 8) == 0;
    }
    if (!bien)
        *final = deshace(s, p, i);
    return bien ? 0 : -1;
}

/* 0 = las piezas estan dentro y el juego sigue */
static int engancha(const struct arr_sistema *s, struct plan *p, enum arr_final *final)
{
    *final = ARR_NADA_ESCRITO;
    for (unsigned i = 0; i < PARADAS; i++) {
        if (!espera_enlazado(s))
            return -1;
        if (s->parar(s->ctx) == 0) {
            const int rc = planea(s, p) ? mete(s, p, final) : -1;
            s->seguir(s->ctx);
            return rc;
        }
        s->esperar(s->ctx, 100);
    }
    di(s, "el juego no se ha dejado parar en %u intentos: puede que otro programa lo este sujetando", PARADAS);
    return -1;
}

static unsigned llamadas(const struct arr_bloque *b)
{
    unsigned n = 0;
    for (unsigned i = 0; i < ARR_GANCHOS; i++)
        n += b->gancho[i].llamadas;
    return n;
}

/* una lectura del bloque; la anterior se conserva si esta falla o sale rota */
static int mira(const struct arr_sistema *s, struct arr_bloque *b)
{
    static struct arr_bloque nuevo;
    if (s->leer(s->ctx, s->base + ARR_BLOQUE_EN, &nuevo, sizeof nuevo) != 0 || nuevo.magia != ARR_MAGIA)
        return -1;
    *b = nuevo;
    return 0;
}

static void cuenta_peticiones(const struct arr_sistema *s, const struct arr_bloque *b, uint32_t *contadas)
{
    for (; *contadas < b->anotadas && *contadas < ARR_PETICIONES; ++*contadas) {
        const struct arr_peticion *p = &b->peticion[*contadas];
        if (!p->pedido || p->gancho >= ARR_GANCHOS)
            return; /* aun se esta anotando */
        di(s, "  peticion %u: %s, pide %.1f MiB, se piden %.1f, respuesta %#x, en %#" PRIx64, *contadas + 1,
           interceptadas[p->gancho].nombre, (double)p->pedido / (double)ARR_MIB, (double)p->dado / (double)ARR_MIB,
           (unsigned)p->rc, p->resultado);
    }
}

static enum arr_final cerrado(const struct arr_sistema *s, const struct arr_bloque *b, unsigned ms)
{
    di(s, "el juego se cerro a los %u s: %u llamadas por las piezas, %u reservas, %u recortadas, %u bloques", ms / 1000,
       llamadas(b), b->reservas, b->recortadas, b->bloques);
    if (!llamadas(b))
        di(s, "ninguna pieza llego a funcionar: lo mas probable es que la consola no deje ejecutar la cola de datos");
    else if (!b->recortadas)
        di(s, "las piezas funcionan; se cerro antes de recortar la reserva");
    else
        di(s, "se cerro con la reserva ya recortada: el juego usa ese tamano en otro sitio, o lo cerraste tu");
    return ARR_CERRADO;
}

/* hasta que el juego pide su reserva y la pieza acaba con los bloques. 1 = acabado, 0 = no la pidio, -1 = cerrado */
static int espera_reserva(const struct arr_sistema *s, struct arr_bloque *b, uint32_t *contadas, unsigned *ms)
{
    for (*ms = 0; *ms < RESERVA_MS; *ms += RESERVA_CADA) {
        if (!s->abierto(s->ctx))
            return -1;
        if (mira(s, b) == 0) {
            cuenta_peticiones(s, b, contadas);
            if (b->terminado || b->reservas > b->recortadas)
                return 1;
        }
        s->esperar(s->ctx, RESERVA_CADA);
    }
    return 0;
}

/* el juego en marcha con la reserva recortada: que siga abierto y cuanta memoria de video usa. 0 = cerrado */
static int vigila(const struct arr_sistema *s, struct arr_bloque *b, uint32_t *contadas, unsigned *ms)
{
    const uint64_t limite = (6236 * ARR_MIB) - b->recorte;
    unsigned rechazos = 0;
    for (unsigned t = 0; t < VIGILA_MS; t += VIGILA_CADA, *ms += VIGILA_CADA) {
        if (!s->abierto(s->ctx))
            return 0;
        uint64_t uso = 0, maximo = 0;
        uint8_t rechazado = 0;
        const int leido = lee64(s, EN_USO, &uso) == 0 && lee64(s, MAXIMO, &maximo) == 0 &&
                          s->leer(s->ctx, s->base + RECHAZADO, &rechazado, 1) == 0;
        rechazos += leido && rechazado;
        if (mira(s, b) == 0)
            cuenta_peticiones(s, b, contadas);
        if (leido && t % PARTE_CADA == 0)
            di(s, "  minuto %u: en uso %" PRIu64 " MiB, maximo %" PRIu64 " de %" PRIu64 ", rechazos %u%s", t / 60000,
               uso >> 20, maximo >> 20, limite >> 20, rechazos, maximo > limite ? ", POR ENCIMA DEL LIMITE" : "");
        s->esperar(s->ctx, VIGILA_CADA);
    }
    return 1;
}

enum arr_final arr_prueba(const struct arr_sistema *s)
{
    static struct plan plan;
    static struct arr_bloque b;
    enum arr_final final;
    uint32_t contadas = 0;
    unsigned ms = 0;
    memset(&b, 0, sizeof b);
    di(s, "prueba de arranque: solo memoria, no genera fotogramas");
    if (engancha(s, &plan, &final) != 0) {
        di(s, "RESULTADO: %s", final == ARR_NADA_ESCRITO ? "no se ha escrito nada en el juego" :
           final == ARR_DESHECHO ? "deshecho, el juego sigue como estaba" : "a medias: cierra el juego");
        return final;
    }
    di(s, "piezas dentro; esperando a que el juego pida su reserva");
    const int visto = espera_reserva(s, &b, &contadas, &ms);
    if (visto < 0)
        return cerrado(s, &b, ms);
    if (!visto) {
        di(s, "RESULTADO: %u llamadas por las piezas y ninguna pide entre 6000 y 6400 MiB", llamadas(&b));
        return ARR_SIN_RESERVA;
    }
    s->esperar(s->ctx, 200); /* la pieza anota la peticion despues de tomar los bloques */
    if (mira(s, &b) == 0)
        cuenta_peticiones(s, &b, &contadas);
    di(s, "reserva a los %u s: recortadas %u de %u (negativa %#x); bloques de FGNG %u de %u (respuesta %#x)", ms / 1000,
       b.recortadas, b.reservas, (unsigned)b.recorte_rc, b.bloques, ARR_BLOQUES, (unsigned)b.bloques_rc);
    if (b.bloques != ARR_BLOQUES) {
        di(s, "RESULTADO: sin sitio para los bloques de FGNG");
        return ARR_SIN_MEMORIA;
    }
    s->aviso(s->ctx, "Prueba FGNG: memoria conseguida. Juega 10 minutos con normalidad");
    if (!vigila(s, &b, &contadas, &ms))
        return cerrado(s, &b, ms);
    di(s, "RESULTADO: el juego funciona con 256 MiB menos y FGNG tendria su memoria");
    return ARR_CONSEGUIDO;
}
