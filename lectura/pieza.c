/* pieza.c - va entre el juego y cuatro de sus funciones: anota con que se llaman y deja pasar la llamada.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Las reglas de core/stub.c: sin datos, sin textos, sin llamadas que ponga el compilador; su unica direccion es una
 * constante dentro de una instruccion. Los argumentos llegan a la funcion como los puso el juego, y el juego recibe
 * su respuesta tal cual.
 *
 * Del juego solo sigue los punteros que recibe como argumento y que su gancho nombra, y la lista de ordenes de un
 * contexto que el programa ya ha comprobado. Los que haya dentro de lo copiado los sigue el programa desde fuera, donde
 * una direccion mala da un error y no cierra el juego.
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
uint64_t lec_reloj_de_prueba(void);
EN_LINEA struct lec_gancho *mi_gancho(void) { return lec_gancho_de_prueba; }
EN_LINEA uint64_t contexto(void) { return lec_contexto_de_prueba; }
EN_LINEA uint64_t reloj(void) { return lec_reloj_de_prueba(); }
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
EN_LINEA uint64_t reloj(void)
{
    uint32_t bajo, alto;
    __asm__ volatile("rdtsc" : "=a"(bajo), "=d"(alto));
    return (uint64_t)alto << 32 | bajo;
}
#endif

EN_LINEA void copia(volatile uint64_t *a, uint64_t de, uint32_t bytes)
{
    const int bueno = de >= PUNTERO_MIN && de < PUNTERO_MAX && !(de & 7);
    for (uint32_t i = 0; i < LEC_COPIA_MAX / 8; i++)
        a[i] = bueno && i < bytes / 8 ? ((const volatile uint64_t *)(uintptr_t)de)[i] : 0;
}

EN_LINEA int comprobado(const struct lec_gancho *g, uint64_t c)
{
    int si = 0;
    for (uint32_t i = 0; i < LEC_CONTEXTOS; i++)
        si |= c && g->comprobado[i] == c;
    return si;
}

/* la lista como esta en este momento, en el hilo que la usa y en el contexto que tiene ahora. La condicion es la de FGNG */
EN_LINEA void mira_lista(struct lec_gancho *g, struct lec_nota *n, uint32_t vez)
{
    n->reloj[vez] = reloj();
    const uint64_t c = contexto();
    const int si = comprobado(g, c);
    n->contexto[vez] = c;
    n->mirada[vez] = (uint64_t)si;
    const volatile uint64_t *l = (const volatile uint64_t *)(uintptr_t)(c + LEC_LISTA_EN);
    for (uint32_t i = 0; i < LEC_LISTA_PALABRAS; i++)
        n->lista[vez][i] = si ? l[i] : 0;
    const uint64_t fondo = n->lista[vez][0], sube = n->lista[vez][2], baja = n->lista[vez][3];
    if (si)
        __atomic_fetch_add(&g->miradas[vez], 1, __ATOMIC_RELAXED);
    if (si && fondo && fondo <= sube && sube <= baja)
        __atomic_fetch_add(&g->bien[vez], 1, __ATOMIC_RELAXED);
}

PRINCIPIO
uint64_t lec_pieza(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7)
{
    struct lec_gancho *g = mi_gancho();
    const original_fn original = (original_fn)g->original;
    const uint32_t llamada = __atomic_fetch_add(&g->llamadas, 1, __ATOMIC_RELAXED);
    struct lec_nota *n = (struct lec_nota *)(uintptr_t)g->notas + (llamada & g->mascara);
    __atomic_exchange_n(&n->numero, 0, __ATOMIC_SEQ_CST); /* a medias, desde antes de la primera escritura */
    n->arg[0] = a0, n->arg[1] = a1, n->arg[2] = a2, n->arg[3] = a3;
    n->arg[4] = a4, n->arg[5] = a5, n->arg[6] = a6, n->arg[7] = a7;
    for (uint32_t i = 0; i < LEC_COPIAS; i++)
        copia(n->copia[i], n->arg[g->copia[i].arg & (LEC_ARGUMENTOS - 1)], g->copia[i].bytes);
    if (!g->contexto) {
        __atomic_store_n(&n->numero, (uint64_t)llamada + 1, __ATOMIC_RELEASE);
        return original(a0, a1, a2, a3, a4, a5, a6, a7);
    }
    mira_lista(g, n, LEC_ANTES);
    const uint64_t respuesta = original(a0, a1, a2, a3, a4, a5, a6, a7);
    mira_lista(g, n, LEC_DESPUES);
    if (n->contexto[LEC_ANTES] != n->contexto[LEC_DESPUES])
        __atomic_fetch_add(&g->cambios, 1, __ATOMIC_RELAXED);
    __atomic_store_n(&n->numero, (uint64_t)llamada + 1, __ATOMIC_RELEASE);
    return respuesta;
}
