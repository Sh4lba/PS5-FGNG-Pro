/* barrer.cpp - the console prototype's own program on the stand-in console, for many made-up GPU times: when does 30 to 60
 * stop being regular? SPDX-License-Identifier: GPL-3.0-or-later
 *
 * FGNG's time is the one measured on the PS5 Pro (3.03 ms a real frame, and 0.12 for the vectors' copy). The scene's is
 * swept: GTA VI's is not known. One CSV line each, every one marked as simulated. */
#include <cstdio>
#include <cstdlib>
#include <string>

#include "consola_falsa.hpp"

extern "C" int prototipo_main(void);

namespace {

constexpr double kFgngMs = 3.15;

double number(const falsa::State &s, const std::string &label, int n)
{
    for (const std::string &line : s.log) {
        const size_t at = line.find(label);
        if (at != std::string::npos && n-- == 0)
            return std::atof(line.c_str() + at + label.size());
    }
    return -1.0;
}

/* the size it measures at: the prototype goes down to 1080p by itself when 4K is too slow */
std::string size_of(const falsa::State &s)
{
    std::string size = "?";
    for (const std::string &line : s.log)
        for (const char *one : { "3840 x 2160", "1920 x 1080" })
            if (line.find(one) != std::string::npos)
                size = one;
    return size;
}

void one(double scene_ms, double fgng_ms, double refresh_ms, bool can_go_down)
{
    falsa::Settings settings;
    if (!can_go_down)
        settings.small_share = 1.0; /* 1080p would cost the same: what counts is the time, not the size */
    settings.scene_ms = scene_ms, settings.make_ms = fgng_ms, settings.refresh_ms = refresh_ms;
    int result = -1;
    const falsa::State s = falsa::run(settings, [&] { result = prototipo_main(); });
    const double shown = number(s, "FPS mostrados en pantalla:", 1);
    std::printf("simulado,%s,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%d,%d\n", can_go_down ? "si" : "no", size_of(s).c_str(), scene_ms, fgng_ms, scene_ms + fgng_ms,
                number(s, "FPS reales (dibujados por la escena):", 1), number(s, "FPS interpolados (generados por FGNG):", 1), shown,
                number(s, "Entre imagenes: media", 1), number(s, "desviacion", 1), number(s, "hasta que se ve:", 1),
                number(s, "frente a 30 FPS sin generar:", 0), result, static_cast<int>(s.faults.size()));
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2 || !falsa::load_shaders(argv[1])) {
        std::fprintf(stderr, "usage: barrer <build>/release/shaders\n");
        return 2;
    }
    std::puts("origen,puede_bajar_a_1080p,resolucion,escena_ms,fgng_ms,gpu_por_fotograma_real_ms,fps_reales,fps_interpolados,fps_mostrados,entre_imagenes_media_ms,"
              "entre_imagenes_desviacion_ms,hasta_que_se_ve_ms,latencia_anadida_ms,termina_con,fallos_de_imagen");
    for (double scene = 4.0; scene <= 34.0; scene += 1.0)
        one(scene, kFgngMs, 1000.0 / 59.94, true);
    for (double fgng : { kFgngMs, 4.0, 6.0, 8.0 }) /* FGNG dearer than on the prototype, as with a heavier picture */
        for (double scene = 18.0; scene <= 34.0; scene += 1.0)
            one(scene, fgng, 1000.0 / 59.94, false);
    return 0;
}
