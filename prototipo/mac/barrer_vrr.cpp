/* barrer_vrr.cpp - el bucle del prototipo de 28 a 56 (prototipo/vrr/bucle.c) en la consola de mentira, con muchas cargas y costes de FGNG.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   barrer_vrr <build>/release/shaders <parte de 0 a N-1> <N>
 *
 * Todo SIMULADO. Lo que se sabe de la consola: lo que tarda el juego en cada fotograma (cargas.h), FGNG tal cual (3,15 ms con la copia) y
 * como cambia la pantalla de imagen. Lo que NO se sabe: lo que tardan las pasadas optimizadas; por eso van tres costes. */
#include <cstdio>
#include <cstdlib>
#include <string>

#include "un_tramo.hpp"

namespace {

constexpr double kFgngMs = 3.15;
constexpr double kCostes[] = { kFgngMs, 2.7, 2.2, 1.7 }; /* el primero, medido en la consola; los demas, supuestos */
constexpr double kDeMas[] = { -4.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };

struct caso { const char *carga; const float *ms; double de_mas, coste; int genera; uint32_t umbral; double siesta; };

/* el tiempo de las pasadas, para que la suma sea la que se pide */
falsa::Settings ajustes(const caso &c)
{
    falsa::Settings a;
    a.scene_ms = 5.0, a.longest_ms = kLargo, a.nap_late_ms = c.siesta;
    const double campo = a.field_ms / 4.0;
    a.short_resolve_ms = c.coste - a.snap_ms - campo;
    a.moment = momento_de_un_tramo;
    return a;
}

void escribe(const caso &c)
{
    static bucle_datos d;
    medida m{};
    int resultado = -1;
    const falsa::State s = falsa::run(ajustes(c), [&] { resultado = un_tramo({ "", c.genera, c.coste != kFgngMs, c.umbral, &SEGUIDO, c.ms, c.de_mas }, &m, &d); });
    if (resultado != 0) {
        std::fprintf(stderr, "sin medida: %s %.1f %.2f\n", c.carga, c.de_mas, c.coste);
        std::exit(1);
    }
    std::printf("simulado,%s,%.1f,%s,%.2f,%.1f,%.2f,%.2f,%.2f,%.3f,%.3f,%.2f,%.2f,%.3f,%.3f,%u,%u,%u,%u,%.2f,%.2f,%.2f,%zu\n", c.carga, c.de_mas,
                !c.genera ? "sin FGNG" : c.umbral == RITMO_FGNG ? "su ritmo" : "regular", c.genera ? c.coste : 0.0, c.siesta, m.reales, m.generados,
                m.mostrados, m.media, m.desvio, m.p99, m.maximo, m.tiron, m.tiron95, m.repetidas, m.cambios, m.desorden, d.tirados, m.espera,
                m.espera95, m.gpu_total, s.faults.size());
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 4 || !falsa::load_shaders(argv[1])) {
        std::fprintf(stderr, "uso: barrer_vrr <build>/release/shaders <parte> <partes>\n");
        return 2;
    }
    const int parte = std::atoi(argv[2]), partes = std::atoi(argv[3]);
    int n = 0;
    const auto uno = [&](const caso &c) {
        if (n++ % partes == parte)
            escribe(c);
    };
    const struct { const char *nombre; const float *ms; } cargas[] = { { "intensa", CARGA_INTENSA }, { "sacudidas", CARGA_SACUDIDAS } };
    for (const auto &carga : cargas)
        for (const double de_mas : kDeMas) {
            uno({ carga.nombre, carga.ms, de_mas, kFgngMs, 0, RITMO_FGNG, 0.0 });
            uno({ carga.nombre, carga.ms, de_mas, kFgngMs, 1, RITMO_FGNG, 0.0 });
            for (const double coste : kCostes)
                uno({ carga.nombre, carga.ms, de_mas, coste, 1, RITMO_REGULAR, 0.0 });
        }
    for (const auto &carga : cargas) /* el sistema despierta al programa mas tarde de lo pedido */
        for (const double siesta : { 0.5, 1.0, 2.0, 4.0 })
            for (const double coste : { kFgngMs, 2.2 })
                uno({ carga.nombre, carga.ms, 0.0, coste, 1, RITMO_REGULAR, siesta });
    return 0;
}
