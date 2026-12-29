/* conecta.c - con el nucleo dentro y en espera: sus ajustes, el reparto regular y la pieza del escalador. Ver integra.h.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "integra.h"

#include <inttypes.h>
#include <stddef.h>
#include <string.h>

#define CONECTA_TROZO 0x300u
#define INTERVALO_MAX 4
#define HUD_MAPA_GRANDE 32 /* hud_fix: no es de FGNG, lo pone tools/nucleo_integrado.py */

#define DE_FGNG(campo) (ENT_DATOS_EN + (uint32_t)offsetof(struct ng_shared, campo))

static uint64_t busca(const struct arr_sistema *s, const char *biblioteca, const char *nombre)
{
    const uint64_t f = s->funcion(s->ctx, biblioteca, nombre);
    if (!f)
        ent_di(s, "no se encuentra %s en %s", nombre, biblioteca);
    return f;
}

static int pon(const struct arr_sistema *s, uint32_t en, const void *de, size_t n)
{
    return s->escribir(s->ctx, s->base + en, de, n);
}

/* los ajustes: los de FGNG, sin lo que necesita partes suyas que este programa no lleva (la capa de interfaz del juego) */
static int ajusta(const struct arr_sistema *s)
{
    struct ng_cfg cfg;
    uint32_t paso = 0;
    int32_t intervalo = 0;
    const uint32_t si = 1, de_30 = INT_PASO_DE_30;
    const uint64_t paso_en = s->base + PASO, intervalo_en = s->base + INTERVALO;
    if (s->leer(s->ctx, paso_en, &paso, 4) != 0 || s->leer(s->ctx, intervalo_en, &intervalo, 4) != 0)
        return -1;
    if (paso != INT_PASO_DE_30) {
        ent_di(s, "el juego no va a su paso de 30 fotogramas (%#x): otro programa lo ha cambiado", paso);
        return -1;
    }
    ng_cfg_defaults(&cfg);
    cfg.ui_masks = 0;
    /* sin esa capa FGNG no sabe si el mapa del juego es el grande y supone el pequeno: el resto salia cortado. En la foto del
     * 29 de diciembre es el grande. Si fuera el pequeno, en el banco del Mac esa zona empeora 0,1 puntos (0,5 a 153 km/h) */
    cfg.hud_fix |= HUD_MAPA_GRANDE;
    /* el sitio del ritmo propio del juego, para devolverselo al acabar; si no tiene un valor de los suyos, el nucleo lo calcula */
    const int suyo = intervalo >= 1 && intervalo <= INTERVALO_MAX;
    ent_di(s, "el juego: paso de 1/30, intervalo de pantalla %d%s", (int)intervalo, suyo ? "" : " (no se usa)");
    return pon(s, DE_FGNG(cfg), &cfg, sizeof cfg) == 0 && pon(s, DE_FGNG(step_stock), &de_30, 4) == 0 &&
           pon(s, DE_FGNG(step_at), &paso_en, 8) == 0 && (!suyo || pon(s, DE_FGNG(rate_own_at), &intervalo_en, 8) == 0) &&
           pon(s, DE_FGNG(cfg_set), &si, 4) == 0 ? 0 : -1;
}

/* las funciones con que el hilo del nucleo reparte los fotogramas en una pantalla con VRR */
static int da_el_ritmo(const struct arr_sistema *s)
{
    const uint64_t duerme = busca(s, "libkernel.sprx", "sceKernelUsleep");
    const struct ng_pace r = { NG_PACE_MAGIC, busca(s, "libSceVideoOut.sprx", "sceVideoOutSubmitFlip"),
                               busca(s, "libkernel.sprx", "scePthreadCreate"), busca(s, "libkernel.sprx", "scePthreadJoin"), 0 };
    if (!duerme || !r.fn_submit_flip || !r.fn_thread_create || !r.fn_thread_join)
        return -1;
    return pon(s, DE_FGNG(fn_usleep), &duerme, 8) == 0 && pon(s, INT_RITMO_EN, &r, sizeof r) == 0 ? 0 : -1;
}

/* la pieza con la direccion de sus datos dentro, y sus datos. 0 = escritas; el juego aun no pasa por ella */
static int mete_escala(const struct arr_sistema *s, const struct int_medios *m)
{
    const uint64_t marca = NG_APPLYSTUB_PLACEHOLDER, datos_en = s->base + INT_APLICA_EN;
    const struct ng_apply datos = { .magic = NG_APPLY_MAGIC, .fn_original = s->base + PSSR_FUNCION };
    uint8_t pieza[CONECTA_TROZO], hueco[CONECTA_TROZO];
    unsigned marcas = 0;
    _Static_assert(INT_ESCALA_MAX <= CONECTA_TROZO, "cabe entera");
    if (m->escala_bytes < 8 || m->escala_bytes > INT_ESCALA_MAX)
        return -1;
    if (s->leer(s->ctx, s->base + INT_ESCALA_EN, hueco, INT_ESCALA_MAX) != 0)
        return -1;
    for (uint32_t i = 0; i < INT_ESCALA_MAX; i++)
        if (hueco[i]) {
            ent_di(s, "el hueco de la pieza del escalador no esta vacio");
            return -1;
        }
    memcpy(pieza, m->escala, m->escala_bytes);
    for (uint32_t i = 0; i + 8 <= m->escala_bytes; i++)
        if (!memcmp(pieza + i, &marca, 8)) {
            memcpy(pieza + i, &datos_en, 8);
            marcas++;
        }
    return marcas == 1 && pon(s, INT_APLICA_EN, &datos, sizeof datos) == 0 && pon(s, INT_ESCALA_EN, pieza, m->escala_bytes) == 0 ? 0 : -1;
}

/* el puntero del escalador a la pieza; si no queda bien, a la funcion del juego */
static enum int_conexion engancha(const struct arr_sistema *s)
{
    const uint64_t en = s->base + INT_PUNTERO_ESCALA, suya = s->base + PSSR_FUNCION, pieza = s->base + INT_ESCALA_EN;
    uint64_t ahora = 0;
    if (s->leer(s->ctx, en, &ahora, 8) != 0 || ahora != suya) {
        ent_di(s, "el puntero del escalador ya no es el del juego");
        return INT_SIN_CONECTAR;
    }
    if (s->escribir(s->ctx, en, &pieza, 8) == 0)
        return INT_CONECTADO;
    if (s->escribir(s->ctx, en, &suya, 8) == 0 || (s->leer(s->ctx, en, &ahora, 8) == 0 && ahora == suya)) {
        ent_di(s, "el puntero del escalador no se ha podido cambiar; sigue siendo el del juego");
        return INT_SIN_CONECTAR;
    }
    ent_di(s, "el puntero del escalador NO se ha podido devolver");
    return INT_CONEXION_ROTA;
}

/* 1 = el nucleo sigue en espera y es el que se metio */
static int en_espera(const struct arr_sistema *s)
{
    static struct ng_shared n;
    return s->leer(s->ctx, s->base + ENT_DATOS_EN, &n, sizeof n) == 0 && n.magic == NG_SHARED_MAGIC && n.state == NG_ST_RUNNING &&
           n.copy == NG_COPY_HELD && n.fg_hold == 1 && !n.stop;
}

enum int_conexion int_conecta(const struct arr_sistema *s, const struct ent_plan *plan, const struct int_medios *m)
{
    enum int_conexion c = INT_SIN_CONECTAR;
    (void)plan;
    if (ent_para(s) != 0)
        return c;
    if (!en_espera(s))
        ent_di(s, "el nucleo ya no esta en espera: no se conecta nada mas");
    else if (ajusta(s) != 0 || da_el_ritmo(s) != 0 || mete_escala(s, m) != 0)
        ent_di(s, "no se han podido dar al nucleo sus ajustes, sus funciones o la pieza del escalador");
    else
        c = engancha(s);
    s->seguir(s->ctx);
    return c;
}

/* --- lo que el juego da a su escalador --- */

static void medidas(const volatile uint32_t *d, uint32_t *w, uint32_t *h)
{
    *w = ((d[2] & 0x3fffu) << 2 | d[1] >> 30) + 1, *h = (d[2] >> 14 & 0x3fffu) + 1;
}

/* 1 = movimiento y profundidad como los lee la pasada del nucleo integrado: los dos dados, del mismo tamano y no mas grandes que el que se
 * comprobo en la consola */
int int_imagenes_buenas(const struct ng_apply *a, const char **por_que)
{
    uint32_t mw, mh, pw, ph, w[16];
    *por_que = "";
    if (!ng_apply_words(a, w)) {
        *por_que = "el juego no ha dado movimiento y profundidad";
        return 0;
    }
    medidas(&w[0], &mw, &mh), medidas(&w[8], &pw, &ph);
    if (mw != pw || mh != ph)
        *por_que = "movimiento y profundidad no miden lo mismo";
    else if (mw < 128 || mh < 128 || mw > 2560 || mh > 1440)
        *por_que = "el juego no dibuja a 2560 x 1440 o menos";
    else
        return 1;
    return 0;
}
