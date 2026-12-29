/* carga_gpu.h - una GPU de mentira con reloj: lee lo que la pieza de carga/ pone en la lista, y tarda. Lleva tambien la
 * pantalla. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Modelo sencillo: la GPU hace una cosa detras de otra y contesta cuando acaba; el juego lleva un fotograma de adelanto; y
 * cada imagen dura al menos dos refrescos. Dice que la cuenta y el juicio son buenos, no cuanto tarda GTA VI. */
#ifndef CARGA_GPU_H
#define CARGA_GPU_H

#include <string.h>

#include "../../core/core.h"

extern uint8_t car_shader[], car_shader_fin[];
extern uint64_t reloj_de_prueba;
#define NS_REFRESCO 16683350ull

static struct {
    uint64_t bloque, fuera;
    int (*suya)(uint64_t desde, uint64_t bytes);
    uint64_t libre_ns, mostrada_ns, anterior_ns, mostradas; /* cuando acaba la GPU; las dos ultimas imagenes mostradas */
    struct { uint64_t cuando, en, valor; uint32_t bytes; } escritura[64]; /* lo que escribira al llegar ahi */
    unsigned escrituras;
    double pesado_ms;                           /* y a partir de pesado_desde_ns, este */
    uint64_t pesado_desde_ns;
    double juego_ms, vuelta_ns, paso_ns;        /* el fotograma del juego; una vuelta de la carga; un paso de su reloj */
    unsigned cargas, no_hace, callada_desde, cambios;
    uint32_t vueltas_max;
    int vrr;                                    /* la pantalla espera a la imagen: no hay refrescos fijos */
} gfx;

static uint64_t gpu_reloj(void)
{
    return (uint64_t)((double)gfx.libre_ns / gfx.paso_ns) + 123456789;
}

/* la GPU llega hasta este momento: lo que habia pedido escribir antes, escrito */
static void gpu_avanza(void)
{
    unsigned quedan = 0;
    for (unsigned i = 0; i < gfx.escrituras; i++) {
        if (gfx.escritura[i].cuando <= reloj_de_prueba)
            memcpy((void *)(uintptr_t)gfx.escritura[i].en, &gfx.escritura[i].valor, gfx.escritura[i].bytes);
        else
            gfx.escritura[quedan++] = gfx.escritura[i];
    }
    gfx.escrituras = quedan;
}

static int gpu_lanza(const uint32_t *r, const uint32_t *grupos)
{
    const struct ngs_header *sh = (const void *)car_shader;
    const uint64_t codigo = ((uint64_t)r[(0xb834u - 0xb800u) / 4] << 32 | r[(0xb830u - 0xb800u) / 4]) << 8;
    if (!gfx.suya(codigo, sh->code_bytes) || memcmp((const void *)(uintptr_t)codigo, (const uint8_t *)sh + sh->header_bytes, sh->code_bytes))
        return -1;
    const uint8_t *t = (const uint8_t *)(uintptr_t)((uint64_t)sh->address32_hi << 32 | r[(0xb900u - 0xb800u) / 4 + sh->table_user_word]);
    uint32_t b[4], i[8];
    memcpy(b, t + ng_shader_binding(sh, 0)->offset, 16);
    memcpy(i, t + ng_shader_binding(sh, 1)->offset, 32);
    const struct frame_block *f = (const void *)(uintptr_t)(b[0] | (uint64_t)(b[1] & 0xffff) << 32);
    const uint64_t en = (uint64_t)i[0] << 8 | (uint64_t)(i[1] & 0xff) << 40;
    if (grupos[0] * 8 < (uint32_t)f->render_w || grupos[1] * 8 < (uint32_t)f->render_h || grupos[2] != 1)
        return -2;
    if (!gfx.suya(en, (uint64_t)f->render_w * (uint64_t)f->render_h * 4)) {
        gfx.fuera++;
        return -3;
    }
    /* las tres primeras, enteras; despues una fila de cada ocho, que es donde mira la pieza */
    for (int64_t y = 0; !gfx.no_hace && y < f->render_h; y += gfx.cargas < 3 ? 1 : 8)
        for (int64_t x = 0; x < f->render_w; x++)
            ((uint32_t *)(uintptr_t)en)[y * f->render_w + x] = 0xff112233u;
    gfx.vueltas_max = (uint32_t)f->display_w > gfx.vueltas_max ? (uint32_t)f->display_w : gfx.vueltas_max;
    gfx.libre_ns += (uint64_t)(f->display_w * gfx.vuelta_ns) + 20000;
    gfx.cargas++;
    return 0;
}

/* el fotograma del juego y lo que haya puesto la pieza. 0 = todo se entiende */
static int gpu_ejecuta(const uint32_t *w, const uint32_t *fin)
{
    static uint32_t registros[0x400 / 4];
    const uint64_t ahora = reloj_de_prueba;
    uint64_t valla_en = 0;
    uint32_t valla = 0;
    const double juego = gfx.pesado_desde_ns && ahora >= gfx.pesado_desde_ns ? gfx.pesado_ms : gfx.juego_ms;
    gfx.libre_ns = (gfx.libre_ns > ahora ? gfx.libre_ns : ahora) + (uint64_t)(juego * 1e6);
    gfx.cambios++;
    if (gfx.callada_desde && gfx.cambios >= gfx.callada_desde)
        fin = w;
    while (w < fin) {
        const uint32_t cuantas = (w[0] >> 16 & 0x3fff) + 1, orden = w[0] >> 8 & 0xff;
        const uint32_t *d = w + 1;
        int rc = 0;
        if (w[0] == 0xffff1000u) {
            w++;
            continue;
        }
        if (w[0] >> 30 != 3 || d + cuantas > fin)
            return -10;
        if (orden == 0x76) {
            const uint32_t r = d[0] * 4 + 0xb000u;
            if (r < 0xb800u || r + (cuantas - 1) * 4 > 0xbc00u)
                return -11;
            memcpy(&registros[(r - 0xb800u) / 4], d + 1, (cuantas - 1) * 4);
        } else if (orden == 0x15) {
            rc = gpu_lanza(registros, d);
        } else if (orden == 0x49) {
            const uint64_t en = d[2] | (uint64_t)d[3] << 32, r = gpu_reloj();
            const int hora = d[1] >> 29 == 3;
            rc = cuantas == 7 && gfx.suya(en, hora ? 8 : 4) && gfx.escrituras < 64 ? 0 : -12;
            if (rc == 0) {
                gfx.escritura[gfx.escrituras].cuando = gfx.libre_ns, gfx.escritura[gfx.escrituras].en = en;
                gfx.escritura[gfx.escrituras].valor = hora ? r : d[4], gfx.escritura[gfx.escrituras++].bytes = hora ? 8 : 4;
                valla = hora ? valla : d[4], valla_en = hora ? valla_en : en;
            }
        } else if (orden == 0x93) {
            rc = valla_en == (d[1] | (uint64_t)d[2] << 32) && valla >= d[3] ? 0 : -13; /* la que acaba de pedir */
        } else if (orden != 0x46 && orden != 0x10) {
            return -14;
        }
        if (rc != 0)
            return rc;
        w = d + cuantas;
    }
    /* a la pantalla: en el primer refresco con la GPU acabada, y dos despues de la anterior */
    const uint64_t pronto = gfx.mostrada_ns + 2 * NS_REFRESCO, en = gfx.libre_ns > pronto ? gfx.libre_ns : pronto;
    gfx.anterior_ns = gfx.mostrada_ns;
    gfx.mostrada_ns = gfx.vrr ? en : (en + NS_REFRESCO - 1) / NS_REFRESCO * NS_REFRESCO;
    gfx.mostradas++;
    return 0;
}

#endif
