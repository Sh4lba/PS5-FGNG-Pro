/* lanza.c - la unica pieza de FGNG en el hueco del juego: recorta la reserva de video, toma la memoria de FGNG y anade
 * sus pantallas a las del juego. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hace lo de core/regstub.c para 30 -> 60 (sin pedir 120 Hz y sin el bloque del menu de FGNG), el recorte de
 * arranque/pieza.c, que ya funciono en la consola, y toma ademas la memoria del nucleo. Las reglas son las de
 * core/stub.c con una diferencia: hay llamadas entre sus propias funciones, para no repetir codigo; ninguna sale de la
 * pieza (lo comprueba tools/check_blob.py, orden "compact").
 *
 * El juego recibe siempre una respuesta del sistema: si algo se niega, su llamada pasa como la hizo.
 */
#include "bloque.h"

typedef int32_t (*registro_fn)(int32_t, int32_t, int32_t, const void *, int32_t, uint64_t, int32_t, uint64_t);
typedef uint64_t (*reserva_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef int32_t (*alloc_fn)(int64_t, int64_t, uint64_t, uint64_t, int32_t, int64_t *);
typedef int32_t (*map_fn)(void **, uint64_t, int32_t, int32_t, int64_t, uint64_t);
typedef int32_t (*unmap_fn)(void *, uint64_t);
typedef int32_t (*release_fn)(int64_t, uint64_t);

/* como en core/regstub.c y core/stub.c */
#define ALINEADO        0x20000u
#define BLOQUE_TIPO     12
#define BLOQUE_PERMISO  0x33 /* CPU y GPU */
#define NUCLEO_TIPO     0
#define NUCLEO_PERMISO  3    /* solo CPU: la GPU no lee nunca la memoria del nucleo */

struct pantalla {
    uint64_t datos, meta, r0, r1;
};

#ifdef CP_EN_EL_MAC
extern struct cp_bloque *cp_bloque_de_prueba;
#define FUERA_DE_LINEA static
static inline struct cp_bloque *bloque(void) { return cp_bloque_de_prueba; }
#define ENTRADA
#else
#define FUERA_DE_LINEA static __attribute__((noinline))
static inline __attribute__((always_inline)) struct cp_bloque *bloque(void)
{
    uint64_t p;
    __asm__ volatile("movabsq $0x5a5a4f544341505a, %0" : "=r"(p)); /* CP_MARCA */
    return (struct cp_bloque *)(uintptr_t)p;
}
/* las dos entradas, en sitios fijos; despues van en el orden que quiera el compilador */
__asm__(".section .text.entry,\"ax\",@progbits\n"
        ".globl cp_entradas\ncp_entradas:\n"
        "    jmp cp_registro\n    .balign 8, 0xcc\n"
        "    jmp cp_reserva\n     .balign 8, 0xcc\n"
        ".text\n");
#define ENTRADA __attribute__((used, visibility("hidden")))
#endif
uint64_t cp_registro(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t cp_reserva(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

/* memoria directa a la vista del juego. 0 = tomada; si no, la negativa, y no queda nada tomado */
FUERA_DE_LINEA int32_t toma(const struct ng_launch *l, uint64_t bytes, int32_t tipo, int32_t permiso, volatile uint64_t *en,
                            volatile uint64_t *fisica)
{
    int64_t f = 0;
    void *a = 0;
    int32_t rc = ((alloc_fn)l->fn_alloc_direct)(0, (int64_t)l->direct_end, bytes, ALINEADO, tipo, &f);
    if (rc != 0)
        return rc;
    rc = ((map_fn)l->fn_map_direct)(&a, bytes, permiso, 0, f, ALINEADO);
    if (rc != 0 || !a) {
        ((release_fn)l->fn_release_direct)(f, bytes);
        return rc ? rc : -1;
    }
    *en = (uint64_t)(uintptr_t)a, *fisica = (uint64_t)f;
    return 0;
}

/* los bloques de FGNG, todos o ninguno, y despues la memoria de su nucleo */
FUERA_DE_LINEA void toma_todo(struct cp_bloque *b)
{
    struct ng_launch *l = &b->l;
    const uint32_t quiere = l->blocks_want > NG_LAUNCH_BLOCKS ? NG_LAUNCH_BLOCKS : l->blocks_want;
    uint32_t n = 0;
    int32_t rc = 0;
    while (n < quiere && (rc = toma(l, l->block_bytes, BLOQUE_TIPO, BLOQUE_PERMISO, &l->block_at[n], &l->block_phys[n])) == 0)
        n++;
    if (rc == 0 && n && b->nucleo_bytes)
        b->nucleo_rc = rc = toma(l, b->nucleo_bytes, NUCLEO_TIPO, NUCLEO_PERMISO, &b->nucleo_en, &b->nucleo_fisica);
    if (rc != 0) {
        for (uint32_t i = 0; i < n; i++) {
            ((unmap_fn)l->fn_munmap)((void *)(uintptr_t)l->block_at[i], l->block_bytes);
            ((release_fn)l->fn_release_direct)((int64_t)l->block_phys[i], l->block_bytes);
            l->block_at[i] = l->block_phys[i] = 0;
        }
        n = 0;
        l->take_rc = rc;
    }
    l->blocks = n;
}

ENTRADA uint64_t cp_registro(uint64_t pantalla, uint64_t conjunto, uint64_t primera, uint64_t lista, uint64_t cuantas,
                             uint64_t atributo, uint64_t a7, uint64_t a8)
{
    struct cp_bloque *b = bloque();
    struct ng_launch *l = &b->l;
    l->calls++;
    if (!l->taken) {
        l->taken = 1;
        toma_todo(b);
    }
    const uint32_t nuestras = ng_launch_shown_count(l->display_want, l->blocks);
    const int misma = pantalla == l->handle && conjunto == l->set_index && primera == l->start_index && cuantas == l->game_count;
    int cabe = nuestras && lista && atributo && cuantas && cuantas <= NG_LAUNCH_GAME_BUFFERS && (!l->expand_calls || misma);
    if (!cabe && l->expand_calls && pantalla == l->handle) { /* como core/regstub.c: FGNG se aparta y olvida las pantallas */
        l->expanded = 0;
        for (uint32_t i = 0; i < NG_LAUNCH_GAME_BUFFERS; i++)
            l->game_buffer[i] = 0;
    }
    for (;;) {
        volatile struct pantalla todas[NG_LAUNCH_GAME_BUFFERS + NG_LAUNCH_BLOCKS];
        const volatile struct pantalla *juego = (const volatile struct pantalla *)(uintptr_t)lista;
        const uint32_t suyas = (uint32_t)cuantas, total = cabe ? suyas + nuestras : 0;
        for (uint32_t i = 0; i < total; i++) { /* las de FGNG: la primera del juego, con otra direccion */
            const uint32_t de = i < suyas ? i : 0;
            todas[i].datos = i < suyas ? juego[de].datos : l->block_at[ng_launch_shown(i - suyas)];
            todas[i].meta = juego[de].meta, todas[i].r0 = juego[de].r0, todas[i].r1 = juego[de].r1;
        }
        const int32_t rc = ((registro_fn)l->fn_register)((int32_t)pantalla, (int32_t)conjunto, (int32_t)primera,
                                                         cabe ? (const void *)(uintptr_t)todas : (const void *)(uintptr_t)lista,
                                                         (int32_t)(cabe ? total : suyas), atributo, (int32_t)a7, a8);
        if (!cabe)
            return (uint64_t)(int64_t)rc;
        l->expand_rc = rc;
        if (rc != 0) { /* negada: la del juego, como la hizo */
            l->expanded = 0;
            l->fallback++;
            cabe = 0;
            continue;
        }
        for (uint32_t i = 0; i < NG_LAUNCH_GAME_BUFFERS; i++) {
            l->attribute[i] = ((const volatile uint64_t *)(uintptr_t)atributo)[i];
            l->game_buffer[i] = i < suyas ? juego[i].datos : 0;
        }
        l->handle = pantalla, l->set_index = conjunto, l->start_index = primera;
        l->game_count = suyas;
        l->first_index = (uint32_t)primera + suyas;
        l->expand_calls++;
        l->expanded = 1;
        return 0;
    }
}

ENTRADA uint64_t cp_reserva(uint64_t desde, uint64_t hasta, uint64_t bytes, uint64_t alineado, uint64_t uso, uint64_t salida)
{
    struct cp_bloque *b = bloque();
    const reserva_fn sistema = (reserva_fn)b->fn_reserva;
    if (bytes >= b->reserva_min && bytes <= b->reserva_max) {
        b->reservas++;
        const uint64_t rc = sistema(desde, hasta, bytes - b->recorte, alineado, uso, salida);
        if ((int32_t)rc == 0) {
            b->recortadas++;
            return rc;
        }
        b->recorte_rc = (int32_t)rc;
    }
    return sistema(desde, hasta, bytes, alineado, uso, salida);
}
