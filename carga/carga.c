/* carga.c - la medida del tiempo de GPU libre, paso a paso. Ver carga.h. SPDX-License-Identifier: GPL-3.0-or-later */
#define ENT_SOLO_ARRANQUE
#include "../entrada/entrada.c" /* la espera del arranque, igual que en la prueba de entrada */
#include "carga.h"

#include <stdio.h>
#include <stdlib.h>

#define ENTRA_MS    15000u   /* para que el juego pase por la pieza por primera vez */
#define QUIETA_MS   4000u
#define PRUEBA_MS   800u     /* con cada numero de vueltas, al calibrar */
#define RONDAS      12u
#define BUSCA_MS    1.5      /* carga con la que ya se mide bien cuantas vueltas hacen falta */
#define COMPRUEBA_US 4500u
#define ENTRA_EN_PARTIDA_MS 120000u
#define MIDE_MS     600000u
#define CADA_MS     500u
#define REPASA_MS   1000u    /* cada cuanto se mira si una carga estorba */
#define ULTIMAS     8u
#define INTENTA     3u

static const uint32_t nivel_us[CAR_NIVELES] = CAR_US;

struct mide {
    const struct arr_sistema *s;
    struct car_medida *m;
    car_dato dato;
    uint64_t en;             /* struct car_datos dentro del juego */
    double ticks_ms;
    uint64_t leidas, suma_desde;
    struct car_fila ultima[ULTIMAS], primera; /* la fila n en (n - 1) % ULTIMAS */
    uint32_t tramo, en_tramo, error;
};

/* --- hablar con la pieza --- */

static int escribe_dato(struct mide *d, size_t campo, const void *v, size_t n)
{
    int rc = -1;
    for (unsigned i = 0; rc != 0 && i < INTENTA && d->s->abierto(d->s->ctx); i++) {
        if (ent_para(d->s) != 0)
            return -1;
        rc = d->s->escribir(d->s->ctx, d->en + campo, v, n);
        d->s->seguir(d->s->ctx);
    }
    return rc;
}

static int pide(struct mide *d, enum car_fase fase, uint32_t fija)
{
    const uint32_t v[2] = { (uint32_t)fase, fija };
    _Static_assert(offsetof(struct car_datos, fija) == offsetof(struct car_datos, fase) + 4, "van juntos");
    return escribe_dato(d, offsetof(struct car_datos, fase), v, sizeof v);
}

/* una fila mas: al CSV, y a la cuenta de su nivel si ya se esta midiendo */
static void anota(struct mide *d, const struct car_fila *f)
{
    char t[256];
    const struct car_fila *const antes = &d->ultima[(f->numero - 2) % ULTIMAS];
    d->en_tramo = f->numero > 1 && f->tramo == d->tramo ? d->en_tramo + 1 : 0;
    d->tramo = f->tramo;
    if (d->suma_desde && f->numero > d->suma_desde)
        car_suma(d->m, antes, f, d->en_tramo, d->ticks_ms);
    d->ultima[(f->numero - 1) % ULTIMAS] = *f;
    snprintf(t, sizeof t, "%" PRIu64 ",%s,%u,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%u", (uint64_t)f->numero,
             d->suma_desde && f->numero > d->suma_desde ? "medida" : "preparacion", f->tramo, f->nivel, f->vueltas, f->reloj, f->gpu_antes,
             f->gpu_despues, f->mostradas, f->mostrada_reloj, f->sin_hacer);
    if (d->dato)
        d->dato(d->s->ctx, t);
}

/* las filas nuevas. -1 = no se ha podido leer, o la pieza se ha parado */
static int recoge(struct mide *d)
{
    static uint8_t cabeza[offsetof(struct car_datos, fila)];
    if (d->s->leer(d->s->ctx, d->en, cabeza, sizeof cabeza) != 0)
        return -1;
    uint64_t magia, hechas;
    memcpy(&magia, cabeza, 8);
    memcpy(&hechas, cabeza + offsetof(struct car_datos, hechas), 8);
    memcpy(&d->error, cabeza + offsetof(struct car_datos, error), 4);
    if (magia != CAR_MAGIA)
        return -1;
    if (hechas > d->leidas + CAR_FILAS / 2) { /* se han quedado atras: puede que la pieza las este pisando */
        d->m->perdidas += (uint32_t)(hechas - d->leidas);
        d->leidas = hechas;
    }
    while (d->leidas < hechas) {
        struct car_fila f;
        const uint64_t n = d->leidas + 1, en = d->en + offsetof(struct car_datos, fila) + (n - 1) % CAR_FILAS * sizeof f;
        if (d->s->leer(d->s->ctx, en, &f, sizeof f) != 0)
            return -1;
        d->leidas = n;
        if (f.numero == n)
            anota(d, &f);
        else
            d->m->perdidas++;
    }
    return d->error ? -1 : 0;
}

/* 0 = pasado el rato; -1 = la pieza se ha parado o el juego se ha cerrado */
static int sigue(struct mide *d, unsigned cuanto, unsigned *ms)
{
    for (unsigned t = 0; t < cuanto; t += CADA_MS / 5, *ms += CADA_MS / 5) {
        if (!d->s->abierto(d->s->ctx) || recoge(d) != 0)
            return -1;
        d->s->esperar(d->s->ctx, CADA_MS / 5);
    }
    return d->s->abierto(d->s->ctx) && recoge(d) == 0 ? 0 : -1;
}

/* --- calibrar --- */

static int menor(const void *a, const void *b)
{
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* la mediana de lo que han tardado las ultimas, si todas llevaban esas vueltas y la GPU las ha hecho; < 0 = no valen */
static double tarda(const struct mide *d, uint32_t vueltas)
{
    double ms[ULTIMAS];
    if (d->leidas < ULTIMAS || d->m->gpu_por_ms <= 0)
        return -1;
    for (unsigned i = 0; i < ULTIMAS; i++) {
        const struct car_fila *f = &d->ultima[i];
        if (f->vueltas != vueltas || f->sin_hacer || f->gpu_despues < f->gpu_antes)
            return -1;
        ms[i] = (double)(f->gpu_despues - f->gpu_antes) / d->m->gpu_por_ms;
    }
    qsort(ms, ULTIMAS, sizeof ms[0], menor);
    return ms[ULTIMAS / 2];
}

static uint32_t hasta_el_tope(double v)
{
    return v < 1 ? 1 : v > CAR_VUELTAS_MAX ? CAR_VUELTAS_MAX : (uint32_t)v;
}

/* el reloj de la GPU contra el del procesador, sin carga. 1 = se sabe */
static int mide_reloj(struct mide *d, unsigned *ms)
{
    if (pide(d, CAR_QUIETA, 0) != 0 || sigue(d, 1000, ms) != 0)
        return 0;
    const struct car_fila de = d->ultima[(d->leidas - 1) % ULTIMAS];
    if (!d->leidas || sigue(d, QUIETA_MS, ms) != 0)
        return 0;
    const struct car_fila a = d->ultima[(d->leidas - 1) % ULTIMAS];
    if (a.numero <= de.numero + ULTIMAS || a.gpu_antes <= de.gpu_antes || a.reloj <= de.reloj)
        return 0;
    d->m->gpu_por_ms = (double)(a.gpu_antes - de.gpu_antes) / ((double)(a.reloj - de.reloj) / d->ticks_ms);
    ent_di(d->s, "reloj de la GPU: %.0f pasos por milisegundo", d->m->gpu_por_ms);
    return d->m->gpu_por_ms > 1000;
}

/* cuantas vueltas hacen un milisegundo; 0 = no se ha podido saber */
static double calibra(struct mide *d, unsigned *ms)
{
    const double nada = tarda(d, 0);
    double por_ms = 0;
    uint32_t v = 64;
    for (unsigned i = 0; nada >= 0 && i < RONDAS; i++) {
        if (pide(d, CAR_FIJA, v) != 0 || sigue(d, PRUEBA_MS, ms) != 0)
            return 0;
        const double t = tarda(d, v);
        ent_di(d->s, "  %u vueltas: %.3f ms (sin carga, %.3f)", v, t, nada);
        if (t < 0)
            return 0;
        if (por_ms > 0) { /* la comprobacion: con lo calculado sale lo que se pidio */
            const double pedido = COMPRUEBA_US / 1000.0;
            if (t - nada > pedido * 0.9 && t - nada < pedido * 1.1)
                return por_ms;
        }
        if (t - nada >= BUSCA_MS) {
            por_ms = v / (t - nada);
            v = hasta_el_tope(por_ms * COMPRUEBA_US / 1000.0);
        } else if (v == CAR_VUELTAS_MAX) {
            return 0;
        } else {
            v = hasta_el_tope(v * 4.0);
        }
    }
    return 0;
}

/* --- medir --- */

/* las cargas que retrasan demasiado dejan de pedirse, y todas las mayores */
static uint32_t recorta(struct mide *d, uint32_t permitidos)
{
    for (unsigned i = 1; i < CAR_NIVELES; i++)
        if (permitidos >> i & 1 && car_sobra(&d->m->nivel[0], &d->m->nivel[i])) {
            const uint32_t quedan = permitidos & ((1u << i) - 1);
            if (escribe_dato(d, offsetof(struct car_datos, permitidos), &quedan, 4) != 0)
                return permitidos;
            ent_di(d->s, "  la carga de %u us retrasa demasiado el juego: ya no se pide, ni las mayores", nivel_us[i]);
            return quedan;
        }
    return permitidos;
}

static void tabla(const struct mide *d)
{
    ent_di(d->s, "carga pedida (us), carga medida (ms, media y maxima), imagenes, tarde, media entre imagenes (ms)");
    for (unsigned i = 0; i < CAR_NIVELES; i++) {
        const struct car_cuenta *c = &d->m->nivel[i];
        ent_di(d->s, "  %5u  %6.3f %6.3f  %6u  %5u (%.2f %%)  %.3f", nivel_us[i], c->medidas ? c->carga_ms / c->medidas : 0, c->carga_max_ms,
               c->imagenes, c->tarde, c->imagenes ? 100.0 * c->tarde / c->imagenes : 0, c->imagenes ? c->suma_ms / c->imagenes : 0);
    }
    const int libre = car_mayor_libre(d->m);
    if (libre < 0)
        ent_di(d->s, "no hay bastantes imagenes para saber cuanto queda libre");
    else
        ent_di(d->s, "la mayor carga sin retrasos: %u us por fotograma; FGNG necesita unos 3150", nivel_us[libre]);
    ent_di(d->s, "filas perdidas: %u", d->m->perdidas);
}

static int mide(struct mide *d, double por_ms, unsigned *ms)
{
    uint32_t v[CAR_NIVELES + 1];
    for (unsigned i = 0; i < CAR_NIVELES; i++)
        v[i] = nivel_us[i] ? hasta_el_tope(por_ms * nivel_us[i] / 1000.0) : 0;
    uint32_t permitidos = v[CAR_NIVELES] = (1u << CAR_NIVELES) - 1;
    _Static_assert(offsetof(struct car_datos, permitidos) == offsetof(struct car_datos, vueltas) + 4 * CAR_NIVELES, "van juntos");
    if (pide(d, CAR_QUIETA, 0) != 0 || escribe_dato(d, offsetof(struct car_datos, vueltas), v, sizeof v) != 0)
        return -1;
    d->s->aviso(d->s->ctx, "Prueba FGNG: GPU calibrada. Entra en la partida; empiezo a medir en 2 minutos");
    if (sigue(d, ENTRA_EN_PARTIDA_MS, ms) != 0 || pide(d, CAR_MIDE, 0) != 0)
        return -1;
    d->suma_desde = d->leidas + ULTIMAS;
    d->s->aviso(d->s->ctx, "Prueba FGNG: midiendo 10 minutos. Juega normal; puede haber tirones cortos");
    for (unsigned t = 0; t < MIDE_MS; t += REPASA_MS) {
        if (sigue(d, REPASA_MS, ms) != 0)
            return -1;
        permitidos = recorta(d, permitidos);
        if (t % 60000 == 0)
            ent_di(d->s, "  minuto %u: %" PRIu64 " imagenes anotadas", t / 60000, d->leidas);
    }
    return 0;
}

/* --- la prueba --- */

/* el sitio de los datos de la pieza, cuando ya ha entrado. 1 = dentro y bueno */
static int encuentra(struct mide *d, const struct ent_plan *plan, const struct cp_bloque *b, unsigned *ms)
{
    static struct ng_shared n;
    memset(&n, 0, sizeof n);
    for (unsigned t = 0; t < ENTRA_MS && d->s->abierto(d->s->ctx); t += 100, *ms += 100) {
        car_estado(d->s, &n);
        if (n.state == NG_ST_RUNNING && n.capture_at)
            break;
        d->s->esperar(d->s->ctx, 100);
    }
    d->en = n.capture_at;
    if (n.state == NG_ST_RUNNING && d->en >= b->nucleo_en && d->en + sizeof(struct car_datos) <= b->nucleo_en + plan->region_bytes)
        return 1;
    ent_di(d->s, "la pieza no ha entrado: estado %u, fallo %u (%" PRId64 ")", n.state, n.fail, n.detail);
    return 0;
}

static enum ent_final con_la_pieza(struct mide *d, const struct ent_plan *plan, const struct cp_bloque *b, unsigned *ms)
{
    double por_ms = 0;
    int bien = encuentra(d, plan, b, ms);
    if (bien && (!(bien = mide_reloj(d, ms)) || !(bien = (por_ms = calibra(d, ms)) > 0)))
        ent_di(d->s, "no se ha podido calibrar la GPU (error %u)", d->error);
    if (bien) {
        ent_di(d->s, "calibrada: %.0f vueltas por milisegundo", por_ms);
        bien = mide(d, por_ms, ms) == 0;
        tabla(d);
        if (!bien)
            ent_di(d->s, "la medida se ha cortado (error de la pieza %u)", d->error);
    }
    if (d->s->abierto(d->s->ctx) && !car_saca(d->s, plan, ms))
        bien = -1;
    if (!d->s->abierto(d->s->ctx))
        return ENT_CERRADO;
    return bien < 0 ? ENT_A_MEDIAS : bien ? ENT_CONSEGUIDO : ENT_NUCLEO_MAL;
}

static enum ent_final pasos(const struct arr_sistema *s, const struct ent_piezas *p, car_dato dato, struct car_medida *m)
{
    static struct ent_plan plan;
    static struct cp_bloque b;
    static struct mide d;
    enum ent_final final = ENT_NADA_ESCRITO;
    unsigned ms = 0;
    memset(&b, 0, sizeof b), memset(&d, 0, sizeof d);
    d.s = s, d.m = m, d.dato = dato, d.ticks_ms = (double)p->ticks_por_segundo / 1000.0;
    if (ent_engancha(s, p, &plan, &final) != 0)
        return final;
    ent_di(s, "piezas dentro; esperando a que el juego registre sus pantallas y pida su memoria de video");
    const int visto = espera_arranque(s, &b, &ms);
    if (visto < 0)
        return cerrado(s, &b, ms, "antes de registrar sus pantallas y pedir su memoria");
    if (!visto)
        return ENT_SIN_REGISTRO;
    cuenta_arranque(s, &b, ms);
    if (!b.recortadas || b.l.blocks != NG_LAUNCH_BLOCKS || !b.nucleo_en)
        return ENT_SIN_MEMORIA;
    s->aviso(s->ctx, "Prueba FGNG: memoria conseguida. Espera en el menu, un minuto");
    if (!deja_pasar(s, CALMA_MS, &ms))
        return cerrado(s, &b, ms, "con la memoria recortada y sin la pieza");
    if (mira(s, &b) != 0 || !pantallas_buenas(&b)) {
        ent_di(s, "las pantallas no son dos de 10 bits con las de FGNG detras: la pieza no entra");
        return ENT_NUCLEO_FUERA;
    }
    if (ent_mete_nucleo(s, p, &plan, &b, &final) != 0)
        return s->abierto(s->ctx) ? final : cerrado(s, &b, ms, "al meter la pieza");
    final = con_la_pieza(&d, &plan, &b, &ms);
    return final == ENT_CERRADO ? cerrado(s, &b, ms, "con la pieza dentro") : final;
}

enum ent_final car_prueba(const struct arr_sistema *s, const struct ent_piezas *p, car_dato dato, struct car_medida *m)
{
    static const char *const texto[] = {
        [ENT_NADA_ESCRITO] = "no se ha escrito nada en el juego",
        [ENT_DESHECHO] = "deshecho, el juego sigue como estaba",
        [ENT_A_MEDIAS] = "a medias: cierra el juego",
        [ENT_CERRADO] = "el juego se ha cerrado",
        [ENT_SIN_REGISTRO] = "el juego no ha registrado sus pantallas por la pieza",
        [ENT_SIN_MEMORIA] = "no hay memoria para FGNG",
        [ENT_NUCLEO_FUERA] = "la pieza que mide no ha podido entrar",
        [ENT_NUCLEO_MAL] = "la pieza ha entrado y no ha podido medir hasta el final",
        [ENT_MEMORIA_JUSTA] = "",
        [ENT_CONSEGUIDO] = "medido. Sin generar ni mostrar ningun fotograma",
    };
    memset(m, 0, sizeof *m);
    ent_di(s, "tiempo de GPU libre: carga de prueba dentro del juego, sin generar fotogramas");
    if (dato)
        dato(s->ctx, "numero,fase,tramo,nivel,vueltas,reloj,gpu_antes,gpu_despues,mostradas,mostrada_reloj,sin_hacer");
    const enum ent_final final = pasos(s, p, dato, m);
    ent_di(s, "RESULTADO: %s", texto[final]);
    return final;
}
