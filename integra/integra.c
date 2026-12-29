/* integra.c - la integracion, paso a paso. Ver integra.h. SPDX-License-Identifier: GPL-3.0-or-later */
#define ENT_SOLO_ARRANQUE
#include "../entrada/entrada.c" /* la espera del arranque, igual que en la prueba de entrada */
#include "integra.h"

#include <stdio.h>

#define COMPRUEBA_LIMITE_MS 120000u
#define COMPRUEBA_CADA_MS   100u
#define SEGUNDO_MS   1000u
#define PARTIDA_S    600u /* lo que se espera a que el juego use su escalador en cada fotograma */
#define PARTIDA_SEGUIDOS 5u
#define ESCALADOR_MIN 20.0
#define EN_ESPERA_S  30u  /* el programa que no genera: lo que mide antes de salir */
#define JUGANDO_S    900u /* lo que se espera a que quien juega diga que ya esta en la partida */
#define PRIMERO_S    15u  /* el primer tramo: corto, para retirarse pronto si algo se ve mal */
#define SIGUE_S      300u /* en pausa despues del primero, a que diga que se ha visto bien */
#define TRAMOS       5u
#define GENERA_S     50u
#define PAUSA_S      10u
#define CALIENTA_S   3u   /* tras cada cambio, lo que no entra en las medias */
#define SIN_LEER_MAX 5u
#define DESPUES_S    20u  /* el juego, ya sin nada de FGNG */

struct marcha {
    const struct arr_sistema *s;
    const struct ent_piezas *p;
    const struct int_medios *m;
    struct int_resultado *r;
    struct ent_plan plan;
    struct cp_bloque b;
    struct int_muestra antes, ahora;
    struct int_vigila vigila;
    int hay;            /* hay una lectura anterior */
    unsigned ms, segundo, sin_leer;
};

enum paso { SIGUE_BIEN, RETIRATE, JUEGO_CERRADO, AVISADO };

static enum paso retirate(struct marcha *d, const char *por_que)
{
    snprintf(d->r->motivo, sizeof d->r->motivo, "%s", por_que);
    return RETIRATE;
}

/* un segundo mas: la lectura, sus cifras y su fila. Las cifras valen si *hay */
static enum paso un_segundo(struct marcha *d, const char *tramo, struct int_cifras *c, int *hay)
{
    char t[512];
    *hay = 0;
    if (!deja_pasar(d->s, SEGUNDO_MS, &d->ms))
        return JUEGO_CERRADO;
    d->segundo++;
    if (int_lee(d->s, d->m, &d->ahora) != 0)
        return ++d->sin_leer >= SIN_LEER_MAX ? retirate(d, "no se pueden leer los datos del nucleo") : SIGUE_BIEN;
    d->sin_leer = 0;
    if (d->hay) {
        int_cifras(&d->antes, &d->ahora, d->p->ticks_por_segundo, c);
        int_fila(t, sizeof t, d->segundo, tramo, c, &d->ahora);
        if (d->m->dato)
            d->m->dato(d->s->ctx, t);
        *hay = 1;
    }
    d->antes = d->ahora, d->hay = 1;
    return d->m->piden_parar(d->s->ctx) ? retirate(d, "se ha pedido parar") : SIGUE_BIEN;
}

/* el nucleo recien metido: sus comprobaciones, como en la prueba de entrada */
static enum paso espera_comprobaciones(struct marcha *d)
{
    static struct ng_shared n;
    const char *por_que = "";
    for (unsigned t = 0; t < COMPRUEBA_LIMITE_MS; t += COMPRUEBA_CADA_MS, d->ms += COMPRUEBA_CADA_MS) {
        if (!d->s->abierto(d->s->ctx))
            return JUEGO_CERRADO;
        const enum ent_veredicto v =
            d->s->leer(d->s->ctx, d->s->base + ENT_DATOS_EN, &n, sizeof n) == 0 ? ent_juzga(&n, &por_que) : ENT_SIGUE;
        if (v == ENT_BIEN) {
            ent_di(d->s, "comprobaciones del nucleo: todas bien; hueco libre mas grande %" PRIu64 " MiB", n.direct_free >> 20);
            return SIGUE_BIEN;
        }
        if (v == ENT_MAL)
            return retirate(d, por_que);
        d->s->esperar(d->s->ctx, COMPRUEBA_CADA_MS);
    }
    return retirate(d, "las comprobaciones del nucleo no han acabado a tiempo");
}

/* sigue en espera, como se dejo */
static const char *deja_de_esperar(const struct int_muestra *a)
{
    const char *por_que = "";
    return ent_juzga(&a->n, &por_que) == ENT_BIEN ? NULL : *por_que ? por_que : "el nucleo ya no esta en espera";
}

/* hasta que el juego pasa por la pieza del escalador en cada fotograma, con las imagenes que hacen falta */
static enum paso espera_partida(struct marcha *d)
{
    const char *falta_de = "el juego no usa su escalador", *dicho = "";
    unsigned seguidos = 0;
    for (unsigned i = 0; i < PARTIDA_S; i++) {
        struct int_cifras c;
        int hay;
        const enum paso p = un_segundo(d, "espera", &c, &hay);
        if (p != SIGUE_BIEN)
            return p;
        if (!hay)
            continue;
        const char *const mal = deja_de_esperar(&d->ahora);
        if (mal)
            return retirate(d, mal);
        const int llama = c.escalador >= ESCALADOR_MIN && c.escalador >= c.reales * 0.9;
        falta_de = "el juego no usa su escalador en cada fotograma";
        seguidos = llama && int_imagenes_buenas(&d->ahora.escala, &falta_de) ? seguidos + 1 : 0;
        if (seguidos == PARTIDA_SEGUIDOS) {
            ent_di(d->s, "escalador: %.1f llamadas y %.1f fotogramas reales por segundo; imagenes como las espera FGNG", c.escalador, c.reales);
            return SIGUE_BIEN;
        }
        if (!seguidos && falta_de != dicho)
            ent_di(d->s, "  segundo %u: %s", d->segundo, dicho = falta_de);
    }
    return retirate(d, *falta_de ? falta_de : "el juego no llega a usar su escalador cinco segundos seguidos");
}

/* el programa que no genera: todo conectado, y el juego como siempre */
static enum paso mide_en_espera(struct marcha *d)
{
    for (unsigned i = 0; i < EN_ESPERA_S; i++) {
        struct int_cifras c;
        int hay;
        const enum paso p = un_segundo(d, "espera", &c, &hay);
        const char *const mal = p == SIGUE_BIEN ? deja_de_esperar(&d->ahora) : NULL;
        if (p != SIGUE_BIEN)
            return p;
        if (mal)
            return retirate(d, mal);
        if (hay)
            int_acumula(&d->r->sin, &c);
    }
    return SIGUE_BIEN;
}

#ifndef INT_SIN_GENERAR
/* con hasta_que_siga, acaba antes si quien juega dice que siga: AVISADO */
static enum paso tramo(struct marcha *d, const char *nombre, unsigned segundos, int en_pausa, int hasta_que_siga)
{
    unsigned quietos = 0; /* segundos seguidos en el estado que toca */
    memset(&d->vigila, 0, sizeof d->vigila);
    for (unsigned i = 0; i < segundos; i++) {
        struct int_cifras c;
        int hay;
        const enum paso p = un_segundo(d, nombre, &c, &hay);
        if (p != SIGUE_BIEN)
            return p;
        if (!hay)
            continue;
        d->r->generado |= d->ahora.n.warp_frames != 0;
        const char *const mal = int_juzga(&d->vigila, &d->ahora, &c, en_pausa, d->p->ticks_por_segundo);
        if (mal)
            return retirate(d, mal);
        quietos = d->ahora.n.copy == (en_pausa ? NG_COPY_PAUSED : NG_COPY_SHOWING) ? quietos + 1 : 0;
        if (quietos > CALIENTA_S)
            int_acumula(en_pausa ? &d->r->sin : &d->r->con, &c);
        if (hasta_que_siga && d->m->senal(d->s->ctx, INT_SIGUE))
            return AVISADO;
    }
    return SIGUE_BIEN;
}

static enum paso pon_generacion(struct marcha *d, int si)
{
    const uint32_t en = ENT_DATOS_EN + (uint32_t)(offsetof(struct ng_shared, cfg) + offsetof(struct ng_cfg, enabled));
    const int32_t v = si;
    if (int_escribe(d->s, en, &v, sizeof v) == 0)
        return SIGUE_BIEN;
    return d->s->abierto(d->s->ctx) ? retirate(d, "no se ha podido cambiar un ajuste del nucleo") : JUEGO_CERRADO;
}
#endif

static void cuenta_suma(const struct arr_sistema *s, const char *nombre, const struct int_suma *t);

#ifdef INT_SIN_GENERAR
/* el programa que no genera no lleva dentro el codigo que quita la espera */
static enum paso genera(struct marcha *d)
{
    return retirate(d, "este programa no genera");
}
#else
/* que el juego use su escalador no dice que se este jugando: tambien lo usa en el menu. Lo dice quien juega, y despues, otra vez el escalador */
static enum paso espera_jugando(struct marcha *d)
{
    ent_di(d->s, "esperando a que quien juega avise de que ya esta en la partida");
    d->s->aviso(d->s->ctx, "Prueba FGNG: cuando estes JUGANDO, dilo en el chat y empiezo. Aun no genero nada");
    for (unsigned i = 0; i < JUGANDO_S; i++) {
        struct int_cifras c;
        int hay;
        const enum paso p = un_segundo(d, "espera", &c, &hay);
        const char *const mal = p == SIGUE_BIEN ? deja_de_esperar(&d->ahora) : NULL;
        if (p != SIGUE_BIEN)
            return p;
        if (mal)
            return retirate(d, mal);
        if (d->m->senal(d->s->ctx, INT_JUGANDO)) {
            ent_di(d->s, "  segundo %u: ya se esta jugando", d->segundo);
            return espera_partida(d);
        }
    }
    return retirate(d, "nadie ha avisado de que ya se esta jugando");
}

/* el unico sitio que quita la espera */
static enum paso primer_tramo(struct marcha *d)
{
    const uint32_t ya = 0;
    d->s->aviso(d->s->ctx, "Prueba FGNG: GENERANDO fotogramas 15 segundos. Fijate en la imagen");
    if (int_escribe(d->s, ENT_DATOS_EN + offsetof(struct ng_shared, fg_hold), &ya, sizeof ya) != 0)
        return d->s->abierto(d->s->ctx) ? retirate(d, "no se ha podido quitar la espera") : JUEGO_CERRADO;
    ent_di(d->s, "espera quitada en el segundo %u: FGNG empieza a generar", d->segundo);
    enum paso p = tramo(d, "primero", PRIMERO_S, 0, 0);
    p = p == SIGUE_BIEN ? pon_generacion(d, 0) : p;
    if (p != SIGUE_BIEN)
        return p;
    cuenta_suma(d->s, "primer tramo", &d->r->con);
    if (!d->r->generado)
        return retirate(d, "el primer tramo ha pasado sin ningun fotograma interpolado");
    (void)d->m->senal(d->s->ctx, INT_SIGUE); /* un aviso de antes de haberlo visto entero no vale */
    d->s->aviso(d->s->ctx, "Prueba FGNG: primer tramo hecho, en PAUSA. Di en el chat como se ha visto");
    p = tramo(d, "pausa", SIGUE_S, 1, 1);
    if (p == SIGUE_BIEN)
        ent_di(d->s, "nadie ha dicho que siga: lo dejo en el primer tramo");
    return p;
}

static enum paso genera(struct marcha *d)
{
    enum paso p = espera_jugando(d);
    p = p == SIGUE_BIEN ? primer_tramo(d) : p;
    if (p != AVISADO)
        return p;
    ent_di(d->s, "  segundo %u: se ha visto bien; siguen %u tramos de %u segundos", d->segundo, TRAMOS, GENERA_S);
    d->s->aviso(d->s->ctx, "Prueba FGNG: GENERANDO fotogramas 5 minutos, con pausas de 10 segundos. Juega normal");
    p = SIGUE_BIEN;
    for (unsigned i = 0; p == SIGUE_BIEN && i < TRAMOS; i++) {
        p = pon_generacion(d, 1);
        p = p == SIGUE_BIEN ? tramo(d, "genera", GENERA_S, 0, 0) : p;
        p = p == SIGUE_BIEN ? pon_generacion(d, 0) : p;
        p = p == SIGUE_BIEN ? tramo(d, "pausa", PAUSA_S, 1, 0) : p;
    }
    return p;
}
#endif

static void cuenta_suma(const struct arr_sistema *s, const char *nombre, const struct int_suma *t)
{
    if (t->segundos <= 0) {
        ent_di(s, "%s: sin medidas", nombre);
        return;
    }
    ent_di(s, "%s, %.0f s: %.2f reales + %.2f interpolados (y %.2f copias, %.2f mezclas) = %.2f mostrados por segundo; %u de %u segundos con "
           "menos de %.0f", nombre, t->segundos, t->reales / t->segundos, t->interpolados / t->segundos, t->copias / t->segundos,
           t->mezclas / t->segundos, t->mostrados / t->segundos, t->flojos, t->medidas, INT_MOSTRADOS_MIN);
    if (t->con_gpu)
        ent_di(s, "  GPU de FGNG: %.3f ms por fotograma real (el peor segundo, %.3f)", t->gpu_ms / t->con_gpu, t->gpu_max_ms);
    if (t->con_latencia)
        ent_di(s, "  de la entrega del juego a la pantalla: %.1f ms", t->latencia_ms / t->con_latencia);
}

/* todo lo del nucleo tal como quedo, para entender un fallo sin repetir la prueba */
static void cuenta_nucleo(const struct arr_sistema *s, const struct int_muestra *a)
{
    const struct ng_shared *n = &a->n;
    const struct ng_pace_report *r = &a->ritmo.r;
    ent_di(s, "  nucleo: estado %u, fallo %u (%" PRId64 "), copia %u (%d), cambios %" PRIu64 ", saltados %u, anillo lleno %u", n->state, n->fail,
           n->detail, n->copy, n->copy_detail, n->flips, n->show_skipped, n->ring_full);
    ent_di(s, "  movimiento: memoria %" PRIu64 " KiB, fotografias %u (negadas %u), interpolados %u, copias %u, mezclas %u, cortes %u, sin nuevo %u",
           n->motion_bytes >> 10, n->snaps, n->snap_refused, n->warp_frames, n->real_frames, n->mix_frames, n->scene_cuts, n->scene_stale);
    ent_di(s, "  escalador: llamadas %" PRIu64 "; por cambio de imagen 0: %u, 1: %u, 2 o mas: %u", a->escala.calls, n->apply_steps[0],
           n->apply_steps[1], n->apply_steps[2]);
    ent_di(s, "  10 bits: %u, motivo %u, prueba %u, a la espera %u, pausas %u", n->hdr_on, n->hdr_why, n->hdr_test, n->hdr_held, n->hdr_pauses);
    ent_di(s, "  pantalla: esperas %" PRIu64 " y %" PRIu64 " (%d), VRR %u, medidas %u; ritmo pedido %u (%d), del juego %d (%s, %d)",
           n->vblank_wait[0], n->vblank_wait[1], n->vblank_wait_rc, n->grid_vrr, n->vblank_measures, n->rate_asked, n->rate_rc,
           n->rate_restore, n->rate_restore_own ? "suyo" : "calculado", n->rate_restore_rc);
    if (a->hay_ritmo)
        ent_di(s, "  reparto: estado %u (%d), regulares %u, rafagas %u, sin mostrar %u, negados %u (%d), desordenados %u, tarde %u us, latencia "
               "dudosa %u", r->state, r->create_rc, r->even, r->burst, r->dropped, r->refused, r->last_rc, r->behind, r->late_max_us,
               a->ritmo.latencia.dudas);
    ent_di(s, "  memoria de video del juego: %" PRIu64 " MiB, maximo %" PRIu64 " de %u, rechazos %u", a->en_uso >> 20, a->maximo >> 20,
           (unsigned)(ENT_RESERVA_MIB - (CP_RECORTE >> 20)), a->rechazado);
}

/* con el nucleo dentro. Pase lo que pase, al acabar se saca */
static enum ent_final con_el_nucleo(struct marcha *d)
{
    const struct arr_sistema *const s = d->s;
    int rota = 0;
    enum paso p = espera_comprobaciones(d);
    if (p == SIGUE_BIEN) {
        const enum int_conexion c = int_conecta(s, &d->plan, d->m);
        rota = c == INT_CONEXION_ROTA;
        p = c == INT_CONECTADO ? p : retirate(d, "no se ha podido conectar la pieza del escalador");
    }
    if (p == SIGUE_BIEN) {
        ent_di(s, "conectado: ajustes, reparto regular y pieza del escalador. La generacion sigue en espera");
        s->aviso(s->ctx, "Prueba FGNG: todo conectado. Entra en la partida");
        p = espera_partida(d);
    }
    if (p == SIGUE_BIEN)
        p = d->m->genera ? genera(d) : mide_en_espera(d);
    if (d->hay)
        cuenta_nucleo(s, &d->ahora);
    if (!s->abierto(s->ctx))
        return ENT_CERRADO;
    if (d->r->motivo[0])
        ent_di(s, "me retiro: %s", d->r->motivo);
    const int fuera = int_saca(s, &d->plan, &d->ms);
    if (!s->abierto(s->ctx))
        return ENT_CERRADO;
    if (!fuera || rota)
        return ENT_A_MEDIAS;
    if (!deja_pasar(s, DESPUES_S * 1000u, &d->ms))
        return ENT_CERRADO;
    return p == SIGUE_BIEN ? ENT_CONSEGUIDO : ENT_NUCLEO_MAL;
}

static enum ent_final pasos(struct marcha *d)
{
    const struct arr_sistema *const s = d->s;
    enum ent_final final = ENT_NADA_ESCRITO;
    if (ent_engancha(s, d->p, &d->plan, &final) != 0)
        return final;
    ent_di(s, "piezas dentro; esperando a que el juego registre sus pantallas y pida su memoria de video");
    const int visto = espera_arranque(s, &d->b, &d->ms);
    if (visto < 0)
        return cerrado(s, &d->b, d->ms, "antes de registrar sus pantallas y pedir su memoria");
    if (!visto)
        return ENT_SIN_REGISTRO;
    cuenta_arranque(s, &d->b, d->ms);
    if (!d->b.recortadas || d->b.l.blocks != NG_LAUNCH_BLOCKS || !d->b.nucleo_en)
        return ENT_SIN_MEMORIA;
    s->aviso(s->ctx, "Prueba FGNG: memoria conseguida. Espera en el menu, un minuto");
    if (!deja_pasar(s, CALMA_MS, &d->ms))
        return cerrado(s, &d->b, d->ms, "con la memoria recortada y sin el nucleo");
    if (mira(s, &d->b) != 0 || !pantallas_buenas(&d->b)) {
        ent_di(s, "las pantallas no son dos de 10 bits con las de FGNG detras: el nucleo no entra");
        return ENT_NUCLEO_FUERA;
    }
    if (ent_mete_nucleo(s, d->p, &d->plan, &d->b, &final) != 0)
        return s->abierto(s->ctx) ? final : cerrado(s, &d->b, d->ms, "al meter el nucleo");
    ent_di(s, "nucleo dentro, con la generacion en espera");
    final = con_el_nucleo(d);
    return final == ENT_CERRADO ? cerrado(s, &d->b, d->ms, "con el nucleo dentro o al sacarlo") : final;
}

enum ent_final int_prueba(const struct arr_sistema *s, const struct ent_piezas *p, const struct int_medios *m, struct int_resultado *r)
{
    static const char *const texto[] = {
        [ENT_NADA_ESCRITO] = "no se ha escrito nada en el juego",
        [ENT_DESHECHO] = "deshecho, el juego sigue como estaba",
        [ENT_A_MEDIAS] = "a medias: cierra el juego",
        [ENT_CERRADO] = "el juego se ha cerrado",
        [ENT_SIN_REGISTRO] = "el juego no ha registrado sus pantallas por la pieza",
        [ENT_SIN_MEMORIA] = "no hay memoria para FGNG",
        [ENT_NUCLEO_FUERA] = "hay memoria, y el nucleo no ha podido entrar",
        [ENT_NUCLEO_MAL] = "retirado antes de tiempo; el juego sigue",
        [ENT_MEMORIA_JUSTA] = "",
        [ENT_CONSEGUIDO] = "hasta el final, y retirado",
    };
    static struct marcha d;
    memset(&d, 0, sizeof d), memset(r, 0, sizeof *r);
    d.s = s, d.p = p, d.m = m, d.r = r;
    ent_di(s, m->genera ? "integracion de FGNG: GENERA fotogramas dentro del juego"
                        : "integracion de FGNG: todo conectado, sin generar fotogramas");
    if (m->dato)
        m->dato(s->ctx, int_cabecera);
    const enum ent_final final = pasos(&d);
    if (m->genera)
        cuenta_suma(s, "generando", &r->con);
    cuenta_suma(s, m->genera ? "en pausa" : "en espera", &r->sin);
    ent_di(s, "fotogramas interpolados: %s", r->generado ? "SI" : "ninguno");
    ent_di(s, "RESULTADO: %s%s%s", texto[final], r->motivo[0] ? ": " : "", r->motivo);
    return final;
}
