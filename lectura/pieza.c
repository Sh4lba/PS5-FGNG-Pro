/* pieza.c - va entre el juego y cuatro de sus funciones: anota con que se llaman y deja pasar la llamada.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Las reglas de core/stub.c: sin datos, sin textos, sin llamadas que ponga el compilador; su unica direccion es una
 * constante dentro de una instruccion. Los argumentos llegan a la funcion como los puso el juego, y el juego recibe
 * su respuesta tal cual.
 *
 * Del juego solo sigue los punteros que recibe como argumento y que su gancho nombra. Los que haya dentro de lo copiado
 * los sigue el programa desde fuera, donde una direccion mala da un error y no cierra el juego.
 */
#include "bloque.h"

typedef uint64_t (*original_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

#define EN_LINEA static inline __attribute__((always_inline))

/* un puntero de un proceso: ni un numero pequeno, ni del nucleo, y alineado */
#define PUNTERO_MIN 0x10000ull
#define PUNTERO_MAX 0x800000000000ull

#ifdef LEC_EN_EL_MAC
#define PRINCIPIO
uint64_t lec_pieza(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
extern struct lec_gancho *lec_gancho_de_prueba;
extern uint64_t lec_contexto_de_prueba;
EN_LINEA struct lec_gancho *mi_gancho(void) { return lec_gancho_de_prueba; }
EN_LINEA uint64_t contexto(void) { return lec_contexto_de_prueba; }
#else
#define PRINCIPIO __attribute__((section(".text.entry"), used))
EN_LINEA struct lec_gancho *mi_gancho(void)
{
    uint64_t p;
    __asm__ volatile("movabsq $0x5a5a4543544c415a, %0" : "=r"(p)); /* LEC_MARCA */
    return (struct lec_gancho *)(uintptr_t)p;
}
EN_LINEA uint64_t contexto(void)
{
    uint64_t hilo;
    __asm__ volatile("movq %%fs:0, %0" : "=r"(hilo));
    return *(const volatile uint64_t *)(uintptr_t)(hilo - LEC_CONTEXTO);
}
#endif

EN_LINEA void copia(volatile uint64_t *a, uint64_t de, uint32_t bytes)
{
    const int bueno = de >= PUNTERO_MIN && de < PUNTERO_MAX && !(de & 7);
    for (uint32_t i = 0; i < LEC_COPIA_MAX / 8; i++)
        a[i] = bueno && i < bytes / 8 ? ((const volatile uint64_t *)(uintptr_t)de)[i] : 0;
}

PRINCIPIO
uint64_t lec_pieza(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7)
{
    struct lec_gancho *g = mi_gancho();
    const uint32_t llamada = __atomic_fetch_add(&g->llamadas, 1, __ATOMIC_RELAXED);
    struct lec_nota *n = (struct lec_nota *)(uintptr_t)g->notas + (llamada & g->mascara);
    __atomic_exchange_n(&n->numero, 0, __ATOMIC_SEQ_CST); /* a medias, desde antes de la primera escritura */
    n->arg[0] = a0, n->arg[1] = a1, n->arg[2] = a2, n->arg[3] = a3;
    n->arg[4] = a4, n->arg[5] = a5, n->arg[6] = a6, n->arg[7] = a7;
    n->contexto = g->contexto ? contexto() : 0;
    for (uint32_t i = 0; i < LEC_COPIAS; i++)
        copia(n->copia[i], n->arg[g->copia[i].arg & (LEC_ARGUMENTOS - 1)], g->copia[i].bytes);
    __atomic_store_n(&n->numero, (uint64_t)llamada + 1, __ATOMIC_RELEASE);
    return ((original_fn)g->original)(a0, a1, a2, a3, a4, a5, a6, a7);
}
