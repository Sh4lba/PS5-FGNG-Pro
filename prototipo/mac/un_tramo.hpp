/* un_tramo.hpp - un solo tramo del prototipo de 28 a 56 en la consola de mentira, con la carga que se quiera. SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PROTOTIPO_MAC_UN_TRAMO_HPP
#define PROTOTIPO_MAC_UN_TRAMO_HPP

#include "consola_falsa.hpp"

extern "C" {
#include "../ps5/pantalla.h"
#include "../vrr/pruebas.h"
}

constexpr double kLargo = 20.86, kCorto = 1000.0 / 59.94; /* ms: los refrescos de la pantalla */

/* el momento de la escena que tiene que haber en una imagen de un_tramo (SEGUIDO), y en su cartel */
inline double momento_de_un_tramo(uint64_t nombre)
{
    return nombre >> 33 == 1u ? ((static_cast<double>(nombre >> 1 & 0xffffffffu) - 1e6) / 1e6 + SEGUIDO.sitio) * 60.0 : 1.8;
}

/* dentro de falsa::run: abre todo, como prototipo/vrr/principal.c, ensena un tramo y lo mide. 0, o -1 */
inline int un_tramo(const tramo &s, medida *m, bucle_datos *d)
{
    static taller t;
    reloj_gpu g{};
    if (taller_open(&t, 3840, 2160, 2560, 1440) != 0 || bucle_calibra(&t, &g) != 0)
        return -1;
    void *imagenes[TALLER_COUNT];
    for (uint32_t i = 0; i < TALLER_COUNT; i++)
        imagenes[i] = taller_picture(&t, i);
    encargo cartel{};
    cartel.now = 0.03, cartel.real = TALLER_CARD, cartel.from_fps = cartel.to_fps = 1;
    gpu_wait(taller_frame(&t, &cartel));
    if (pantalla_open(imagenes, TALLER_COUNT, 3840, 2160) != 0 || pantalla_watch() != 0 || pantalla_flip(TALLER_CARD, cuenta_nombre(50, 1, 0)) != 0)
        return -1;
    pantalla_settle();
    const uint32_t cada = s.genera ? 1u : 2u;
    pantalla_watch_clear();
    int bien = pantalla_cada(cada) == 0 && bucle_tramo(&t, &g, &s, 0, static_cast<uint64_t>(kCorto * 1e6), d) == BUCLE_BIEN;
    const cuenta_muestra *vistas;
    const uint32_t cuantas = pantalla_samples(&vistas);
    bien = bien && medida_tramo(m, vistas, cuantas, 0, d->fotograma, d->hechos, kLargo + (cada - 1u) * kCorto) == 0;
    gpu_drain();
    pantalla_watch_end();
    pantalla_close();
    taller_close(&t);
    return bien ? 0 : -1;
}

#endif
