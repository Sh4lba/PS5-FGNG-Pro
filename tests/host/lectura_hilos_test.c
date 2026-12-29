/* lectura_hilos_test.c - la pieza de la lectura con hilos y reloj de verdad: un hilo dibuja y otro la lee desde fuera.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 1. A toda velocidad: ninguna nota aceptada puede mezclar dos llamadas.
 * 2. A 30 por segundo, con la lista abierta un rato despues de escalar: que ve la pieza dentro y que se ve desde fuera.
 * Lo que tarda en cerrarse la lista es una suposicion de esta prueba. El dato del juego solo lo puede dar la consola.
 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>

#include "../../lectura/lectura.c" /* para usar su propia manera de aceptar una nota */

#define DIR(f) ((uint64_t)(uintptr_t)(f))
#define ABIERTA_US   4700u
#define FOTOGRAMA_US 33333u
#define SEGUNDOS     12u

uint64_t lec_pieza(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
struct lec_gancho *lec_gancho_de_prueba;
uint64_t lec_contexto_de_prueba;
int lec_engancha(const struct arr_sistema *s, enum lec_final *final) { (void)s; *final = LEC_NADA_ESCRITO; return -1; }
void lec_di(const struct arr_sistema *s, const char *formato, ...) { (void)s, (void)formato; }

static uint64_t ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}
uint64_t lec_reloj_de_prueba(void) { return ns(); }
static void duerme(uint64_t us)
{
    nanosleep(&(struct timespec){ (time_t)(us / 1000000), (long)(us % 1000000 * 1000) }, NULL);
}

static struct lec_bloque bloque;
static _Alignas(16) _Atomic uint64_t contexto[0x12700 / 8];
static uint64_t entrada[2][12];
static atomic_int sigue;
#define LISTA ((_Atomic uint64_t *)&contexto[LEC_LISTA_EN / 8])

static void pon(int abierta)
{
    static const uint64_t valor[4] = { 0x200000, 0x210000, 0x200100, 0x20ff00 };
    for (unsigned i = 0; i < 4; i++)
        atomic_store(&LISTA[i], abierta ? valor[i] : 0);
}
static uint64_t escala(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h)
{
    atomic_fetch_add(&LISTA[2], 8);
    return a ^ b ^ c ^ d ^ e ^ f ^ g ^ h;
}
static void *dibuja(void *deprisa)
{
    uint64_t toca = ns();
    for (uint64_t i = 1; atomic_load(&sigue); i++) {
        uint64_t *en = entrada[i & 1];
        for (unsigned k = 0; k < 10; k++)
            en[k] = i * 16 + k;
        pon(1);
        (void)lec_pieza(i, i + 1, DIR(en), i + 3, i + 4, i + 5, i + 6, i + 7);
        if (deprisa)
            continue;
        duerme(ABIERTA_US);
        pon(0); /* entregada a la GPU */
        toca += FOTOGRAMA_US * 1000ull;
        const uint64_t ahora = ns();
        if (toca > ahora)
            duerme((toca - ahora) / 1000);
    }
    return NULL;
}
static void empieza(pthread_t *hilo, int deprisa)
{
    memset(&bloque, 0, sizeof bloque);
    struct lec_gancho *g = &bloque.gancho[LEC_PSSR];
    g->original = DIR(escala), g->notas = DIR(&bloque.nota[0]), g->mascara = LEC_NOTAS_ESCALADOR - 1, g->contexto = 1;
    g->copia[0].arg = 2, g->copia[0].bytes = 0x50, g->comprobado[0] = DIR(contexto);
    lec_gancho_de_prueba = g, lec_contexto_de_prueba = DIR(contexto);
    atomic_store(&sigue, 1);
    if (pthread_create(hilo, NULL, dibuja, deprisa ? &sigue : NULL) != 0)
        exit(2);
}
static const struct lec_nota *lee(void)
{
    static struct lec_bloque a, b;
    memcpy(&a, &bloque, sizeof a);
    atomic_thread_fence(memory_order_seq_cst);
    memcpy(&b, &bloque, sizeof b);
    return nota_entera(&a, &b, LEC_PSSR);
}
static int entera(const struct lec_nota *n)
{
    const uint64_t i = n->numero;
    int bien = n->contexto[0] == DIR(contexto) && n->contexto[1] == DIR(contexto) && n->mirada[0] == 1 && n->mirada[1] == 1 && n->reloj[0] <= n->reloj[1] && n->arg[2] == DIR(entrada[i & 1]);
    for (unsigned k = 0; k < LEC_ARGUMENTOS; k++)
        bien = bien && (k == 2 || n->arg[k] == i + k);
    for (unsigned k = 0; k < 10; k++)
        bien = bien && n->copia[0][k] == i * 16 + k;
    return bien && n->lista[LEC_ANTES][2] == 0x200100 && n->lista[LEC_DESPUES][2] == 0x200108;
}

int main(void)
{
    pthread_t hilo;
    unsigned aceptadas = 0, rotas = 0, fallos = 0;
    empieza(&hilo, 1);
    for (const uint64_t fin = ns() + 3000000000ull; ns() < fin;) {
        const struct lec_nota *n = lee();
        aceptadas += n != NULL, rotas += n && !entera(n);
    }
    atomic_store(&sigue, 0), pthread_join(hilo, NULL);
    printf("a toda velocidad: %u llamadas, %u notas aceptadas, %u mezcladas\n", bloque.gancho[LEC_PSSR].llamadas, aceptadas, rotas);
    fallos += rotas || aceptadas < 1000;

    unsigned muestras = 0, dentro = 0, fuera = 0, tramo[10][2] = { { 0 } };
    empieza(&hilo, 0);
    duerme(100000);
    uint64_t ultima = 0;
    for (const uint64_t fin = ns() + SEGUNDOS * 1000000000ull; ns() < fin; duerme(23000 + muestras * 7919 % 33333)) {
        const struct lec_nota *n = lee();
        if (!n || n->numero <= ultima)
            continue;
        uint64_t l[4];
        for (unsigned i = 0; i < 4; i++)
            l[i] = atomic_load(&LISTA[i]);
        const uint64_t edad = (ns() - n->reloj[LEC_DESPUES]) / 1000;
        const int si = l[0] && l[0] <= l[2] && l[2] <= l[3];
        ultima = n->numero;
        muestras++, fuera += (unsigned)si, dentro += n->mirada[LEC_DESPUES] && n->lista[LEC_DESPUES][0] && n->lista[LEC_DESPUES][2] <= n->lista[LEC_DESPUES][3];
        const unsigned t = edad / 3333 > 9 ? 9 : (unsigned)(edad / 3333);
        tramo[t][0] += (unsigned)si, tramo[t][1]++;
    }
    atomic_store(&sigue, 0), pthread_join(hilo, NULL);
    const struct lec_gancho *g = &bloque.gancho[LEC_PSSR];
    printf("a 30 por segundo: %u llamadas, dentro validas %u; %u muestras: dentro %u, desde fuera %u (%.1f %%)\n", g->llamadas,
           g->bien[LEC_DESPUES], muestras, dentro, fuera, 100.0 * fuera / (muestras ? muestras : 1));
    for (unsigned t = 0; t < 10; t++)
        if (tramo[t][1])
            printf("  de %4.1f a %4.1f ms: desde fuera %u de %u\n", t * 3.333, (t + 1) * 3.333, tramo[t][0], tramo[t][1]);
    fallos += muestras < 100 || dentro != muestras || g->bien[LEC_DESPUES] != g->llamadas || !fuera || fuera * 3 > muestras;
    printf("lectura_hilos_test: %s\n", fallos ? "FALLOS" : "bien");
    return fallos != 0;
}
