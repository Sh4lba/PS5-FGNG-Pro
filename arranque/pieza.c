/* pieza.c - va entre el juego y cuatro funciones de memoria del sistema mientras el juego arranca.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Las reglas de core/stub.c: sin datos, sin textos, sin llamadas que ponga el compilador; su unica direccion es una
 * constante dentro de una instruccion. El juego recibe siempre la respuesta del sistema.
 *
 * Solo cambia una cosa: la peticion de la reserva de video pide `recorte` bytes menos. Si el sistema niega la
 * recortada, se pide la entera, como hace el juego. Con la recortada concedida toma los bloques de FGNG, todos o
 * ninguno, los pone a la vista y comprueba que se puede escribir y leer en ellos.
 */
#include "bloque.h"

typedef uint64_t (*sistema_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef int32_t (*alloc_fn)(int64_t, int64_t, uint64_t, uint64_t, int32_t, int64_t *);
typedef int32_t (*map_fn)(void **, uint64_t, int32_t, int32_t, int64_t, uint64_t);
typedef int32_t (*unmap_fn)(void *, uint64_t);
typedef int32_t (*release_fn)(int64_t, uint64_t);

#define EN_LINEA static inline __attribute__((always_inline))

/* como en core/regstub.c */
#define ALINEADO 0x20000u
#define TIPO     12
#define PERMISO  0x33 /* CPU y GPU, leer y escribir */

#define RC_SIN_DIRECCION (-1)
#define RC_NO_SE_LEE     (-2)

#ifdef ARR_EN_EL_MAC
#define PRINCIPIO
uint64_t arr_pieza(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
extern struct arr_gancho *arr_gancho_de_prueba;
EN_LINEA struct arr_gancho *mi_gancho(void) { return arr_gancho_de_prueba; }
#else
#define PRINCIPIO __attribute__((section(".text.entry"), used))
EN_LINEA struct arr_gancho *mi_gancho(void)
{
    uint64_t p;
    __asm__ volatile("movabsq $0x5a5a41525247415a, %0" : "=r"(p)); /* ARR_MARCA */
    return (struct arr_gancho *)(uintptr_t)p;
}
#endif

/* la primera y la ultima palabra del bloque se escriben y se leen */
EN_LINEA int responde(uint64_t en, uint64_t bytes)
{
    volatile uint64_t *primera = (volatile uint64_t *)(uintptr_t)en;
    volatile uint64_t *ultima = (volatile uint64_t *)(uintptr_t)(en + bytes - 8);
    *primera = ARR_MAGIA;
    *ultima = ~ARR_MAGIA;
    return *primera == ARR_MAGIA && *ultima == ~ARR_MAGIA;
}

EN_LINEA int32_t toma_uno(struct arr_bloque *b, uint32_t i)
{
    int64_t fisica = 0;
    int32_t rc = ((alloc_fn)b->fn_alloc)(0, (int64_t)b->memoria_fin, b->bloque_bytes, ALINEADO, TIPO, &fisica);
    if (rc != 0)
        return rc;
    void *en = 0;
    rc = ((map_fn)b->fn_map)(&en, b->bloque_bytes, PERMISO, 0, fisica, ALINEADO);
    if (rc == 0 && !en)
        rc = RC_SIN_DIRECCION;
    if (rc == 0 && !responde((uint64_t)(uintptr_t)en, b->bloque_bytes)) {
        ((unmap_fn)b->fn_unmap)(en, b->bloque_bytes);
        rc = RC_NO_SE_LEE;
    }
    if (rc != 0) {
        ((release_fn)b->fn_release)(fisica, b->bloque_bytes);
        return rc;
    }
    b->bloque_en[i] = (uint64_t)(uintptr_t)en;
    b->bloque_fisica[i] = (uint64_t)fisica;
    return 0;
}

EN_LINEA void toma(struct arr_bloque *b)
{
    uint32_t n = 0;
    int32_t rc = 0;
    for (; n < ARR_BLOQUES; n++) {
        rc = toma_uno(b, n);
        if (rc != 0)
            break;
    }
    if (n < ARR_BLOQUES) { /* todos o ninguno */
        for (uint32_t i = 0; i < n; i++) {
            ((unmap_fn)b->fn_unmap)((void *)(uintptr_t)b->bloque_en[i], b->bloque_bytes);
            ((release_fn)b->fn_release)((int64_t)b->bloque_fisica[i], b->bloque_bytes);
            b->bloque_en[i] = b->bloque_fisica[i] = 0;
        }
        n = 0;
    }
    b->bloques_rc = rc;
    b->bloques = n;
    __atomic_store_n(&b->terminado, 1, __ATOMIC_RELEASE);
}

EN_LINEA void anota(struct arr_bloque *b, const struct arr_gancho *g, uint64_t pedido, uint64_t dado, uint64_t salida,
                    int32_t rc)
{
    const uint32_t i = __atomic_fetch_add(&b->anotadas, 1, __ATOMIC_RELAXED);
    if (i >= ARR_PETICIONES)
        return;
    volatile struct arr_peticion *p = &b->peticion[i];
    p->dado = dado;
    p->resultado = rc == 0 && salida ? *(const uint64_t *)(uintptr_t)salida : 0;
    p->gancho = (uint32_t)(g - b->gancho);
    p->rc = rc;
    p->pedido = pedido; /* lo ultimo: distinto de 0 = anotada entera */
}

PRINCIPIO
uint64_t arr_pieza(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5)
{
    struct arr_gancho *g = mi_gancho();
    struct arr_bloque *b = (struct arr_bloque *)(uintptr_t)g->bloque;
    const sistema_fn original = (sistema_fn)g->original;
    uint64_t pedido = g->arg_bytes == 0 ? a0 : g->arg_bytes == 1 ? a1 : a2;
    __atomic_fetch_add(&g->llamadas, 1, __ATOMIC_RELAXED);
    if (pedido < g->anota_min)
        return original(a0, a1, a2, a3, a4, a5);

    const int reserva = pedido >= b->reserva_min && pedido <= b->reserva_max;
    /* lo que se pone a la vista se recorta solo si lo concedido fue recortado */
    const int recorta = reserva && (!g->mapea || __atomic_load_n(&b->recortadas, __ATOMIC_ACQUIRE));
    const uint64_t salida = g->arg_salida == 0 ? a0 : g->arg_salida == 3 ? a3 : a5;
    uint64_t dado = recorta ? pedido - b->recorte : pedido;
    uint64_t rc;
    for (;;) {
        rc = original(g->arg_bytes == 0 ? dado : a0, g->arg_bytes == 1 ? dado : a1, g->arg_bytes == 2 ? dado : a2, a3, a4, a5);
        if ((int32_t)rc == 0 || dado == pedido || g->mapea)
            break;
        b->recorte_rc = (int32_t)rc;
        dado = pedido; /* la recortada se nego: la entera, como el juego */
    }
    if (reserva && !g->mapea) {
        const int concedida = (int32_t)rc == 0 && dado != pedido;
        /* primero `recortadas`: el cargador toma mas reservas que recortadas por una negativa */
        if (concedida)
            __atomic_fetch_add(&b->recortadas, 1, __ATOMIC_RELEASE);
        __atomic_fetch_add(&b->reservas, 1, __ATOMIC_RELEASE);
        if (concedida && !__atomic_exchange_n(&b->tomando, 1, __ATOMIC_ACQ_REL))
            toma(b);
    }
    anota(b, g, pedido, dado, salida, (int32_t)rc);
    return rc;
}
