/* imagen.h - la ficha con la que el juego describe una imagen a la GPU: ocho palabras. Los campos son los que usan
 * gpu/ng_gpu_words.c (image_words) y core/motion.c (words_size). SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LECTURA_IMAGEN_H
#define LECTURA_IMAGEN_H

#include <stdint.h>

enum { LEC_COLOR, LEC_PROFUNDIDAD, LEC_MOVIMIENTO, LEC_IMAGENES };

#define LEC_LADO_MIN 64u
#define LEC_LADO_MAX 7680u
#define LEC_TIPO_2D       9u
#define LEC_TIPO_2D_CAPAS 13u

struct lec_imagen {
    uint64_t objeto; /* el objeto del juego */
    uint32_t w[8];
};

static inline uint64_t lec_direccion(const uint32_t *w) { return (uint64_t)w[0] << 8 | (uint64_t)(w[1] & 0xff) << 40; }
static inline uint32_t lec_ancho(const uint32_t *w) { return ((w[2] & 0xfffu) << 2 | w[1] >> 30) + 1; }
static inline uint32_t lec_alto(const uint32_t *w) { return (w[2] >> 14 & 0x3fffu) + 1; }
static inline uint32_t lec_formato(const uint32_t *w) { return w[1] >> 20 & 0x1ff; }
static inline uint32_t lec_tipo(const uint32_t *w) { return w[3] >> 28; }
static inline uint32_t lec_teselado(const uint32_t *w) { return w[3] >> 20 & 0x1f; }

static const struct lec_nombre {
    uint16_t formato;
    uint8_t vale; /* un bit por imagen: 1 color, 2 profundidad, 4 movimiento */
    const char *nombre;
} lec_formatos[] = {
    { 7, 2, "R16 normalizado" }, { 13, 2, "R16 flotante" },   { 22, 2, "R32 flotante" },
    { 23, 4, "RG16 normalizado" }, { 24, 4, "RG16 con signo" }, { 29, 4, "RG16 flotante" },
    { 36, 1, "RGB11/10 flotante" }, { 50, 1, "RGB10A2" },     { 56, 1, "RGBA8" },
    { 64, 4, "RG32 flotante" }, { 71, 1 | 4, "RGBA16 flotante" },
};

static inline const struct lec_nombre *lec_formato_conocido(uint32_t formato)
{
    for (unsigned i = 0; i < sizeof lec_formatos / sizeof lec_formatos[0]; i++)
        if (lec_formatos[i].formato == formato)
            return &lec_formatos[i];
    return 0;
}

/* 1 = tiene forma de imagen y su formato sirve para lo que deberia ser */
static inline int lec_imagen_vale(const uint32_t *w, unsigned cual)
{
    const struct lec_nombre *f = lec_formato_conocido(lec_formato(w));
    return lec_direccion(w) && lec_ancho(w) >= LEC_LADO_MIN && lec_ancho(w) <= LEC_LADO_MAX && lec_alto(w) >= LEC_LADO_MIN &&
           lec_alto(w) <= LEC_LADO_MAX && (lec_tipo(w) == LEC_TIPO_2D || lec_tipo(w) == LEC_TIPO_2D_CAPAS) && f &&
           (f->vale >> cual & 1);
}

#endif
