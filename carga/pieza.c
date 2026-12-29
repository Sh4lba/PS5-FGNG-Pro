/* pieza.c - ocupa la lista de FGNG dentro del juego en lugar de su nucleo, y mide la GPU. No genera ni muestra nada.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Entra como el nucleo de FGNG (common/ng_inject.h): su pieza del cambio de imagen la llama una vez al principio y despues
 * antes de cada cambio. En cada uno anota cuando acaba la GPU lo del juego; si toca carga, le pide ademas un trabajo inutil de
 * duracion conocida en memoria propia, y anota cuando lo acaba. El juego recibe siempre su cambio de imagen sin tocar.
 *
 * Reglas del nucleo: sin bibliotecas, y sus datos a cero al entrar. Se coloca sola (core/core.ld).
 */
#include "../core/core.h"
#include "bloque.h"

#define HUECOS     16u      /* cambios de imagen que la GPU puede tener pendientes */
#define HUECO      0x400u
#define EN_VALLA   0x0u
#define EN_HUECOS  0x1000u
#define EN_CODIGO  0x8000u
#define EN_IMAGEN  0x10000u
#define H_BLOQUE   0x000u   /* dentro de cada hueco */
#define H_RELOJES  0x100u
#define H_HECHO    0x140u
#define H_TABLA    0x200u
#define BYTES      0x200000u
#define RESERVA_AL_JUEGO 0x4000000u /* 64 MiB que deben quedarle libres */
#define CALLADA    240u     /* cambios de imagen sin respuesta de la GPU */
#define MUESTRA    64u      /* puntos que se marcan al entrar y se miran despues de cada carga */

#ifdef CAR_EN_EL_MAC /* la prueba le cambia la ventana de direcciones, como a los de FGNG */
extern uint8_t car_shader[], car_shader_fin[];
#else
extern const uint8_t car_shader[], car_shader_fin[] __attribute__((visibility("hidden")));
#endif

static struct ng_shared *yo;
static uint8_t *memoria;
static const struct ngs_header *programa;
static struct { uint64_t reloj, mostradas, mostrada_reloj, vez; uint32_t tramo, nivel, vueltas; } pendiente[HUECOS];
#ifdef CAR_EN_EL_MAC /* al final de la memoria de la pieza; en la consola ya estan ahi */
static struct car_datos *donde;
#define datos (*donde)
#else
static struct car_datos datos;
#endif
static uint64_t vez, desde; /* cambios de imagen vistos; el primero con CAR_MIDE */

#ifndef CAR_EN_EL_MAC
struct rela { uint64_t offset, info; int64_t addend; };
extern const struct rela __rela_start[], __rela_end[] __attribute__((visibility("hidden")));
extern uint8_t __image_base[] __attribute__((visibility("hidden")));

static void coloca(void)
{
    uint8_t *const base = __image_base;
    for (const struct rela *r = __rela_start; r < __rela_end; r++)
        if ((uint32_t)r->info == 8) /* R_X86_64_RELATIVE */
            *(uint64_t *)(base + r->offset) = (uint64_t)(uintptr_t)(base + r->addend);
}

#else /* las pruebas: el enlazador ya la coloca, y el reloj es el del juego simulado */
extern uint64_t reloj_de_prueba;
static void coloca(void) { }
#endif

static void copia(void *a, const void *de, uint64_t n)
{
    volatile uint8_t *d = a;
    const uint8_t *s = de;
    for (uint64_t i = 0; i < n; i++)
        d[i] = s[i];
}

#ifndef CAR_EN_EL_MAC
static void vacia(const void *en, uint64_t n)
{
    const uint8_t *p = (const uint8_t *)((uintptr_t)en & ~(uintptr_t)63), *const fin = (const uint8_t *)en + n;
    for (; p < fin; p += 64)
        __asm__ volatile("clflush (%0)" : : "r"(p) : "memory");
    __asm__ volatile("mfence" : : : "memory");
}

static uint64_t reloj(void)
{
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return (uint64_t)hi << 32 | lo;
}
#else
static void vacia(const void *en, uint64_t n) { (void)en, (void)n; }
static uint64_t reloj(void) { return reloj_de_prueba; }
#endif

static uint8_t *hueco(uint64_t numero)
{
    return memoria + EN_HUECOS + (numero % HUECOS) * HUECO;
}

/* la muestra: una fila de puntos repartidos por la imagen */
static volatile uint32_t *punto(uint32_t i)
{
    return (volatile uint32_t *)(void *)(memoria + EN_IMAGEN + ((uint64_t)i * (CAR_LADO / MUESTRA) * CAR_LADO + i * (CAR_LADO / MUESTRA)) * 4);
}

/* lo que la GPU ha acabado pasa a las filas, en orden */
static void cobra(void)
{
    while (datos.hechas < datos.enviadas) {
        const uint64_t n = datos.hechas + 1;
        uint8_t *const h = hueco(n);
        vacia(h + H_HECHO, 4);
        if (*(volatile uint32_t *)(h + H_HECHO) != (uint32_t)n) {
            if (vez - pendiente[n % HUECOS].vez > CALLADA) {
                datos.error = CAR_GPU_CALLADA;
                yo->gpu_keep = 1; /* la GPU aun podria escribir ahi: esa memoria no se devuelve */
                yo->gpu_busy = 0;
            }
            return;
        }
        vacia(h + H_RELOJES, 16);
        struct car_fila *const f = &datos.fila[(n - 1) % CAR_FILAS];
        f->numero = 0;
        f->reloj = pendiente[n % HUECOS].reloj;
        f->gpu_antes = ((const volatile uint64_t *)(h + H_RELOJES))[0];
        f->gpu_despues = ((const volatile uint64_t *)(h + H_RELOJES))[1];
        f->mostradas = pendiente[n % HUECOS].mostradas;
        f->mostrada_reloj = pendiente[n % HUECOS].mostrada_reloj;
        f->tramo = pendiente[n % HUECOS].tramo, f->nivel = pendiente[n % HUECOS].nivel;
        f->vueltas = pendiente[n % HUECOS].vueltas;
        f->sin_hacer = 0;
        for (uint32_t i = 0; f->vueltas && i < MUESTRA; i++) {
            vacia((const void *)punto(i), 4);
            f->sin_hacer += *punto(i) >> 24 != 0xffu;
        }
        __atomic_store_n(&f->numero, n, __ATOMIC_RELEASE);
        datos.hechas = n;
    }
    yo->gpu_busy = 0;
}

/* las palabras al final de lo que el juego lleva puesto en su lista. 0 = puestas */
static int pon(struct cb_head *cb, const uint32_t *w, uint32_t n)
{
    if (cb->bottom > cb->up || cb->up > cb->down) {
        datos.error = CAR_LISTA_RARA;
        return -1;
    }
    uint32_t *const en = ((cb_nop_fn)yo->fn_cb_nop)(cb, n);
    const int64_t movido = en ? cb->up - en : -1;
    if (!en || (movido != n && movido != n + 1)) {
        datos.error = CAR_SIN_SITIO; /* el hueco se queda vacio: no hace nada */
        return -1;
    }
    copia(en, w, (uint64_t)n * 4);
    if (movido == n + 1)
        en[n] = 0xffff1000u;
    return 0;
}

/* que toca en este cambio de imagen */
static void elige(uint32_t *tramo, uint32_t *nivel, uint32_t *vueltas)
{
    const uint32_t fase = datos.fase;
    *tramo = *nivel = *vueltas = 0;
    if (fase != CAR_MIDE)
        desde = 0;
    if (fase == CAR_FIJA)
        *vueltas = datos.fija;
    if (fase == CAR_MIDE) {
        if (!desde)
            desde = vez;
        *tramo = (uint32_t)((vez - desde) / CAR_TRAMO);
        *nivel = car_horario(*tramo);
        if (!(datos.permitidos >> *nivel & 1))
            *nivel = 0;
        *vueltas = datos.vueltas[*nivel];
    }
    if (*vueltas > CAR_VUELTAS_MAX)
        *vueltas = CAR_VUELTAS_MAX;
}

static void manda(struct cb_head *cb, uint64_t pantalla)
{
    const uint64_t n = datos.enviadas + 1, base = (uint64_t)(uintptr_t)memoria;
    if (n - datos.hechas >= HUECOS) {
        datos.saltadas++;
        return;
    }
    uint8_t *const h = hueco(n);
    const uint64_t en = (uint64_t)(uintptr_t)h;
    uint32_t tramo, nivel, vueltas, palabras[2 * NG_STAMP_WORDS + NG_BARRIER_WORDS + NG_DISPATCH_MAX_WORDS + NG_DONE_WORDS];
    elige(&tramo, &nivel, &vueltas);
    struct ng_words w = { palabras, palabras + sizeof palabras / sizeof palabras[0], 0 };
    ng_emit_stamp(&w, en + H_RELOJES);
    if (vueltas) {
        const struct frame_block b = { .render_w = CAR_LADO, .render_h = CAR_LADO, .display_w = (int32_t)vueltas,
                                       .display_h = CAR_LADO, .phase = 0.25f };
        copia(h + H_BLOQUE, &b, sizeof b);
        vacia(h + H_BLOQUE, sizeof b);
        ng_emit_barrier(&w, base + EN_VALLA, (uint32_t)n);
        const uint32_t grupos = ng_groups(CAR_LADO, programa->workgroup[0]);
        if (ng_emit_dispatch(&w, programa, base + EN_CODIGO, en + H_TABLA, grupos, grupos) != 0) {
            datos.error = CAR_SIN_SITIO;
            return;
        }
    }
    ng_emit_stamp(&w, en + H_RELOJES + 8);
    ng_emit_done(&w, en + H_HECHO, (uint32_t)n);
    uint64_t st[16] = { 0 };
    const int32_t rc = yo->fn_flip_status ? ((flip_status_fn)yo->fn_flip_status)((int32_t)pantalla, st) : -1;
    if (pon(cb, palabras, (uint32_t)(w.at - palabras)) != 0)
        return;
    pendiente[n % HUECOS].reloj = reloj();
    pendiente[n % HUECOS].mostradas = rc == 0 ? st[0] : 0;
    pendiente[n % HUECOS].mostrada_reloj = rc == 0 ? st[2] : 0;
    pendiente[n % HUECOS].vez = vez;
    pendiente[n % HUECOS].tramo = tramo, pendiente[n % HUECOS].nivel = nivel, pendiente[n % HUECOS].vueltas = vueltas;
    yo->gpu_busy = 1;
    datos.enviadas = n;
}

/* la llama la pieza del cambio de imagen antes de cada uno. Siempre 0: el cambio del juego, como estaba */
static uint64_t cambio(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    (void)c, (void)d, (void)e, (void)f;
    if (yo->state != NG_ST_RUNNING || !a || datos.error == CAR_GPU_CALLADA)
        return 0;
    vez++;
    cobra(); /* tambien tras un error: hasta que la GPU no acaba no se puede salir */
    if (!yo->stop && !datos.error)
        manda((struct cb_head *)(uintptr_t)a, b);
    return 0;
}

static int niega(uint32_t por_que, int64_t detalle)
{
    yo->detail = detalle, yo->fail = por_que, yo->state = NG_ST_FAILED;
    return -1;
}

/* la llama una vez la pieza del cambio de imagen. 0 = dentro */
__attribute__((visibility("default"))) int ng_core_entry(struct ng_shared *s)
{
    coloca();
    yo = s;
#ifdef CAR_EN_EL_MAC
    donde = (struct car_datos *)(uintptr_t)(s->region + s->region_bytes - sizeof *donde);
#endif
    if (s->magic != NG_SHARED_MAGIC || s->abi != NG_ABI_VERSION)
        return -2;
    programa = (const struct ngs_header *)(const void *)car_shader;
    const int visto = ng_shader_check(car_shader, (uint32_t)(car_shader_fin - car_shader));
    if (visto != 0 || programa->code_bytes > EN_IMAGEN - EN_CODIGO || programa->table_bytes > HUECO - H_TABLA)
        return niega(NG_FAIL_SHADER, visto);
    const struct ngs_binding *bloque = ng_shader_binding(programa, 0), *imagen = ng_shader_binding(programa, 1);
    if (!bloque || bloque->type != NGS_UNIFORM_BUFFER || !imagen || imagen->type != NGS_STORAGE_IMAGE)
        return niega(NG_FAIL_SHADER, -100);
    int64_t libre_en = 0, fisica = 0;
    uint64_t libre = 0;
    s->direct_free_rc = ((avail_fn)s->fn_avail_direct)(0, (int64_t)s->direct_end, GPU_ALIGN_MIN, &libre_en, &libre);
    s->direct_free = libre;
    if (s->direct_free_rc != 0 || libre < BYTES + RESERVA_AL_JUEGO)
        return niega(NG_FAIL_GPU_ALLOC, NG_NO_ROOM);
    int32_t rc = ((alloc_fn)s->fn_alloc_direct)(0, (int64_t)s->direct_end, BYTES, GPU_ALIGN, 0, &fisica);
    if (rc != 0)
        return niega(NG_FAIL_GPU_ALLOC, rc);
    void *en = 0;
    rc = ((map_fn)s->fn_map_direct)(&en, BYTES, 0x33, 0, fisica, GPU_ALIGN);
    if (rc != 0 || !en) {
        ((release_fn)s->fn_release_direct)(fisica, BYTES);
        return niega(NG_FAIL_GPU_MAP, rc);
    }
    memoria = en;
    const uint64_t base = (uint64_t)(uintptr_t)en;
    s->gpu_phys = (uint64_t)fisica, s->gpu_bytes = BYTES, s->gpu_base = base; /* al salir, la devuelve la otra pieza */
    if ((uint32_t)(base >> 32) != programa->address32_hi || (uint32_t)((base + BYTES - 1) >> 32) != programa->address32_hi)
        return niega(NG_FAIL_GPU_WINDOW, (int64_t)(base >> 32));
    for (uint32_t i = 0; i < EN_CODIGO / 8; i++)
        ((volatile uint64_t *)en)[i] = 0;
    copia(memoria + EN_CODIGO, (const uint8_t *)programa + programa->header_bytes, programa->code_bytes);
    struct ng_image img;
    if (ng_image_linear(&img, NG_FMT_RGBA8, CAR_LADO, CAR_LADO) != 0 || img.bytes > BYTES - EN_IMAGEN)
        return niega(NG_FAIL_SHADER, -101);
    img.address = base + EN_IMAGEN;
    for (uint32_t i = 0; i < HUECOS; i++) {
        uint32_t d[8];
        ng_desc_uniform_buffer(d, (uint64_t)(uintptr_t)hueco(i) + H_BLOQUE, UBO_BYTES);
        copia(hueco(i) + H_TABLA + bloque->offset, d, 16);
        ng_desc_storage_image(d, &img);
        copia(hueco(i) + H_TABLA + imagen->offset, d, 32);
    }
    vacia(memoria, EN_CODIGO + programa->code_bytes);
    for (uint32_t i = 0; i < MUESTRA; i++) { /* sin hacer: la primera carga tiene que cambiarlos */
        *punto(i) = 0;
        vacia((const void *)punto(i), 4);
    }
    datos.magia = CAR_MAGIA;
    s->capture_at = (uint64_t)(uintptr_t)&datos; /* donde la busca el programa */
    s->core_flip = (uint64_t)(uintptr_t)cambio;
    return 0;
}
