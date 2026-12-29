/* entrada_gpu.h - una GPU de mentira para la prueba de entrada: lee palabra a palabra lo que el nucleo pone en la lista del
 * juego y hace lo que harian sus dos programas de comprobacion. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Escrita a partir de gpu/ng_gpu_words.c. No sabe de tiempos, de caches ni del procesador grafico de verdad: solo dice que
 * las ordenes estan bien formadas y que el nucleo juzga bien lo que recibe. */
#ifndef ENTRADA_GPU_H
#define ENTRADA_GPU_H

#include "../../core/core.h"

enum gpu_modo { GPU_BIEN, GPU_PUNTO_MAL, GPU_CALLADA, GPU_COPIA_CALLADA, GPU_COPIA_MAL, GPU_REPARTO_MAL, GPU_AJENA, GPU_MODOS };
static struct {
    enum gpu_modo modo;
    unsigned dibujos, copias, repartos, fuera;
    uint64_t bloque;                           /* la memoria de GPU del nucleo */
    int (*suya)(uint64_t desde, uint64_t bytes); /* 1 = memoria de FGNG: solo ahi puede escribir */
} gfx;

struct gpu_imagen {
    uint64_t en;
    uint32_t w, h, paso;
    int repartida;
};

static struct gpu_imagen gpu_lee_imagen(const uint32_t *d)
{
    struct gpu_imagen i = { (uint64_t)d[0] << 8 | (uint64_t)(d[1] & 0xff) << 40, ((d[2] & 0x3fff) << 2 | d[1] >> 30) + 1,
                            (d[2] >> 14 & 0x3fff) + 1, 0, (d[3] & 0x01f00000) == 0x01b00000 };
    i.paso = d[4] ? d[4] + 1 : i.w;
    return i;
}

static void gpu_pon(const struct gpu_imagen *i, uint32_t x, uint32_t y, uint32_t v)
{
    const uint64_t en = i->repartida ? ng_tiled_offset(i->w, x, y) : ((uint64_t)y * i->paso + x) * 4;
    memcpy((uint8_t *)(uintptr_t)i->en + en, &v, 4);
}

static uint64_t gpu_ocupa(const struct gpu_imagen *i)
{
    return i->repartida ? (uint64_t)((i->w + 127) / 128) * ((i->h + 127) / 128) * 0x10000u : (uint64_t)i->paso * i->h * 4;
}

/* shaders/probe/fill.comp */
static void gpu_dibuja(const struct frame_block *b, const struct gpu_imagen *a)
{
    for (int32_t y = 0; y < b->render_h; y++)
        for (int32_t x = 0; x < b->render_w; x++) {
            const float c[4] = { ((float)x + 0.5f) / (float)b->render_w, ((float)y + 0.5f) / (float)b->render_h, b->phase, 1.0f };
            const float k = (((x >> 6) ^ (y >> 6)) & 1) ? 1.0f : 0.5f;
            uint32_t v = 0;
            for (int i = 0; i < 4; i++)
                v |= (uint32_t)(c[i] * k * 255.0f + 0.5f) << (8 * i);
            if (gfx.modo == GPU_PUNTO_MAL && gfx.dibujos == 40 && x == 5 && y == 7)
                v ^= 0x4000;
            gpu_pon(a, (uint32_t)x, (uint32_t)y, v);
        }
}

/* shaders/probe/copy.comp */
static void gpu_copia(const struct frame_block *b, const struct gpu_imagen *de, const struct gpu_imagen *a)
{
    for (uint32_t y = 0; y < (uint32_t)b->render_h; y++)
        for (uint32_t x = 0; x < (uint32_t)b->render_w; x++) {
            uint32_t v;
            memcpy(&v, (const uint8_t *)(uintptr_t)de->en + ((uint64_t)y * de->paso + x) * 4, 4);
            if ((gfx.modo == GPU_COPIA_MAL && !a->repartida && x == 9 && y == 2) ||
                (gfx.modo == GPU_REPARTO_MAL && a->repartida && x == 9 && y == 2))
                v ^= 1;
            gpu_pon(a, x, y, v);
        }
    if (gfx.modo == GPU_AJENA && a->repartida) /* una palabra de mas, debajo de la imagen que se ve */
        *(uint32_t *)(uintptr_t)(a->en + ng_tiled_offset(a->w, 0, a->h + 4)) ^= 1;
}

/* 0 = una orden que se entiende y se ha hecho */
static int gpu_lanza(const uint32_t *registros, const uint32_t *grupos)
{
    const uint64_t codigo = ((uint64_t)registros[(0xb834u - 0xb800u) / 4] << 32 | registros[(0xb830u - 0xb800u) / 4]) << 8;
    const uint32_t *const usuario = &registros[(0xb900u - 0xb800u) / 4], *const lado = &registros[(0xb81cu - 0xb800u) / 4];
    const struct ngs_header *sh = codigo == gfx.bloque + OFF_CODE ? (const void *)ng_probe_fill
                                : codigo == gfx.bloque + OFF_CODE2 ? (const void *)ng_probe_copy : NULL;
    if (!sh || memcmp((const void *)(uintptr_t)codigo, (const uint8_t *)sh + sh->header_bytes, sh->code_bytes))
        return -1;
    if (registros[(0xb848u - 0xb800u) / 4] != sh->rsrc1 || memcmp(lado, sh->workgroup, sizeof sh->workgroup))
        return -2;
    const uint8_t *tabla = (const uint8_t *)(uintptr_t)((uint64_t)sh->address32_hi << 32 | usuario[sh->table_user_word]);
    uint32_t e[3][8] = { { 0 } };
    const uint32_t imagenes = sh == (const void *)ng_probe_fill ? 1 : 2;
    memcpy(e[0], tabla + ng_shader_binding(sh, 0)->offset, 16);
    for (uint32_t i = 1; i <= imagenes; i++)
        memcpy(e[i], tabla + ng_shader_binding(sh, i)->offset, 32);
    const struct frame_block *b = (const void *)(uintptr_t)(e[0][0] | (uint64_t)(e[0][1] & 0xffff) << 32);
    const struct gpu_imagen de = gpu_lee_imagen(e[1]), a = gpu_lee_imagen(e[imagenes]);
    if (grupos[0] * lado[0] < (uint32_t)b->render_w || grupos[1] * lado[1] < (uint32_t)b->render_h || grupos[2] != 1 ||
        a.w < (uint32_t)b->render_w || a.h < (uint32_t)b->render_h)
        return -3;
    if (!gfx.suya(a.en, gpu_ocupa(&a))) {
        gfx.fuera++;
        return -4;
    }
    if (imagenes == 1) {
        gpu_dibuja(b, &a);
        gfx.dibujos++;
    } else {
        gpu_copia(b, &de, &a);
        *(a.repartida ? &gfx.repartos : &gfx.copias) += 1;
    }
    return 0;
}

/* las palabras de una lista, en orden. 0 = todas se entienden */
static int gpu_ejecuta(const uint32_t *w, const uint32_t *fin)
{
    static uint32_t registros[0x400 / 4];
    if (gfx.modo == GPU_CALLADA || (gfx.modo == GPU_COPIA_CALLADA && gfx.dibujos == NG_PROBE_RUNS))
        return 0;
    while (w < fin) {
        const uint32_t cuantas = (w[0] >> 16 & 0x3fff) + 1, orden = w[0] >> 8 & 0xff;
        const uint32_t *d = w + 1;
        if (w[0] == 0xffff1000u) { /* no hace nada, de una palabra */
            w++;
            continue;
        }
        if (w[0] >> 30 != 3 || d + cuantas > fin)
            return -10;
        int rc = 0;
        if (orden == 0x76) {
            const uint32_t r = d[0] * 4 + 0xb000u;
            if (r < 0xb800u || r + (cuantas - 1) * 4 > 0xbc00u)
                return -11;
            memcpy(&registros[(r - 0xb800u) / 4], d + 1, (cuantas - 1) * 4);
        } else if (orden == 0x15) {
            rc = gpu_lanza(registros, d);
        } else if (orden == 0x49) { /* al acabar: un numero en la memoria */
            const uint64_t en = d[2] | (uint64_t)d[3] << 32;
            rc = cuantas == 7 && gfx.suya(en, 4) ? 0 : -12;
            if (rc == 0)
                memcpy((void *)(uintptr_t)en, &d[4], 4);
        } else if (orden == 0x93) { /* espera a ese numero: aqui ya tiene que estar */
            uint64_t ahora;
            memcpy(&ahora, (const void *)(uintptr_t)(d[1] | (uint64_t)d[2] << 32), 8);
            rc = (uint32_t)ahora >= d[3] ? 0 : -13;
        } else if (orden != 0x46 && orden != 0x10) {
            return -14;
        }
        if (rc != 0)
            return rc;
        w = d + cuantas;
    }
    return 0;
}

#endif
