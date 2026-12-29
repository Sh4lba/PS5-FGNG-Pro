/* medida.h - lo que ha pasado en un tramo, con una pantalla que no va a refrescos iguales. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * prototipo/cuenta.h cuenta refrescos de 60 Hz; con VRR no hay refrescos que contar, y aqui se miden tiempos. Lo que se ha visto sale de
 * lo que informa la pantalla, nunca de lo que se ha enviado. Sin sistema ni GPU: se prueba en el ordenador. */
#ifndef PROTOTIPO_VRR_MEDIDA_H
#define PROTOTIPO_VRR_MEDIDA_H

#include "../cuenta.h"

#define MEDIDA_GRUPOS 5u /* enum gpu_group de prototipo/ps5/gpu.h, en su orden */

struct medida_fotograma { /* un fotograma real */
    uint64_t empieza, acaba;  /* por el reloj del programa: cuando se pide y cuando se ve que la GPU ha acabado */
    uint32_t momento;         /* el tiempo de la escena en el, en microsegundos: el nombre de su imagen */
    float gpu_ms[MEDIDA_GRUPOS];
};

struct medida {
    double segundos, reales, generados, mostrados;       /* por segundo */
    double media, desvio, minimo, p99, maximo;           /* ms de una imagen a la siguiente */
    double antes_generado, antes_real;                   /* la media de los que acaban en una imagen generada, y en una real */
    double tiron, tiron95;                               /* ms que se aparta cada paso de lo que ha avanzado la escena: media y percentil 95 */
    double espera, espera95;                             /* ms desde que se pide un fotograma real hasta que se ve: mediana y percentil 95 */
    double gpu[MEDIDA_GRUPOS], gpu_total, gpu_total95;   /* ms por fotograma real */
    uint32_t cambios, repetidas, desorden;               /* repetidas: imagenes que han durado mas de lo que tocaba */
    int propia;                                          /* 1 = con la hora que da la pantalla; 0 = con la hora a la que se ha visto */
};

/* las imagenes del tramo `tramo`, sin sus primeros MEDIDA_ARRANQUE fotogramas reales: el primero no lleva ninguno generado delante y el
 * ritmo se esta ajustando. largo_ms: lo mas que puede durar una imagen sin repetirse. 0, o -1 si no hay bastante para medir */
#define MEDIDA_ARRANQUE 8u
int medida_tramo(struct medida *m, const struct cuenta_muestra *muestras, uint32_t cuantas, uint32_t tramo, const struct medida_fotograma *f,
                 uint32_t fotogramas, double largo_ms);

/* el valor de `v` que deja por debajo la parte `p` (0 a 1). Lo ordena */
double medida_percentil(double *v, uint32_t n, double p);

/* como cuenta_psnr, solo en un rectangulo y todos los puntos */
struct medida_zona { uint32_t x0, y0, x1, y1; };
double medida_zona_db(const uint8_t *x, const uint8_t *real, uint32_t w, struct medida_zona z, cuenta_lugar lugar);
/* la parte de la imagen que esta claramente mal, en %: cuadros de 32 x 32 a menos de 20 dB del real (prototipo/mac/medir.cpp wrong_part) */
double medida_mal(const uint8_t *x, const uint8_t *real, uint32_t w, uint32_t h, cuenta_lugar lugar);

#endif
