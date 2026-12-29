/* prototipo_consola_test.cpp - the console prototype's own code (prototipo/ps5 but for consola.c) on a stand-in console.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   prototipo_consola_test <build>/release/shaders
 *
 * 1. A generated frame from the very command words and tables the console gets, the shaders run as C++: as close to the
 *    real frame as the Mac's measurement says.
 * 2. The whole program on a made-up clock and a 60 Hz screen: no picture drawn over while it is shown, each picture the
 *    one its name says, the counts right, and an orderly end when something is missing.
 */
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../prototipo/mac/consola_falsa.hpp"

extern "C" {
#include "../../prototipo/ps5/taller.h"
int prototipo_main(void);
}

namespace {

int fails;
void expect(bool good, const std::string &what)
{
    std::printf("  %s  %s\n", good ? "ok " : "MAL", what.c_str());
    fails += !good;
}

void faults(const falsa::State &s, const std::string &what)
{
    expect(s.faults.empty(), what + ": sin escribir en imagenes a la vista, sin mezclar fotogramas");
    for (const std::string &f : s.faults)
        std::printf("       %s\n", f.c_str());
}

bool says(const falsa::State &s, const std::string &text)
{
    for (const std::string &line : s.log)
        if (line.find(text) != std::string::npos)
            return true;
    return false;
}

/* the number after `label` in the n-th line that has it (0 = the first) */
double number(const falsa::State &s, const std::string &label, int n)
{
    for (const std::string &line : s.log) {
        const size_t at = line.find(label);
        if (at != std::string::npos && n-- == 0)
            return std::atof(line.c_str() + at + label.size());
    }
    return -1.0;
}

bool near(double a, double b, double by) { return a > b - by && a < b + by; }

void print(const falsa::State &s)
{
    for (const std::string &line : s.log)
        std::printf("       | %s\n", line.c_str());
}

const std::string kReal = "FPS reales (dibujados por la escena):", kMade = "FPS interpolados (generados por FGNG):",
                  kShown = "FPS mostrados en pantalla:", kAdded = "frente a 30 FPS sin generar:",
                  kWait = "hasta que se ve:";

void picture_test()
{
    falsa::Settings settings;
    settings.run_shaders = true;
    static taller t;
    prueba p{};
    int opened = -1;
    const falsa::State s = falsa::run(settings, [&] {
        opened = taller_open(&t, 640, 360, 426, 240);
        if (opened == 0)
            p = taller_check(&t);
        taller_close(&t);
    });
    std::printf("Un fotograma por las ordenes de GPU de la consola, 640 x 360:\n");
    expect(opened == 0, "la memoria y los shaders se preparan");
    std::printf("       generado %.2f dB, repetir %.2f dB\n", p.fgng_db, p.repeat_db);
    expect(p.fgng_db > 25.0 && p.fgng_db > p.repeat_db + 7.0, "el fotograma generado se parece al real, como en la medida del Mac");
    faults(s, "comprobacion");
}

falsa::State whole(const falsa::Settings &settings, int want)
{
    int result = -1;
    const falsa::State s = falsa::run(settings, [&] { result = prototipo_main(); });
    expect(s.ended || result == want, "el programa termina con " + std::to_string(want));
    return s;
}

void rates(const falsa::State &s, double added)
{
    expect(near(number(s, kReal, 0), 29.97, 0.1) && near(number(s, kMade, 0), 0.0, 0.01) && near(number(s, kShown, 0), 29.97, 0.1),
           "30 sin generar: 30 reales, 0 interpolados, 30 mostrados");
    expect(near(number(s, kReal, 1), 29.97, 0.1) && near(number(s, kMade, 1), 29.97, 0.1) && near(number(s, kShown, 1), 59.94, 0.1),
           "30 -> 60: 30 reales, 30 interpolados, 60 mostrados");
    expect(near(number(s, kReal, 2), 59.94, 0.1) && near(number(s, kMade, 2), 0.0, 0.01) && near(number(s, kShown, 2), 59.94, 0.1),
           "referencia: 60 reales, 0 interpolados, 60 mostrados");
    expect(near(number(s, kAdded, 0), added, 1.2), "latencia anadida: " + std::to_string(added) + " ms");
}

void program_test()
{
    std::printf("El programa entero, GPU con tiempo de sobra (8 ms):\n");
    falsa::Settings settings;
    falsa::State s = whole(settings, 0);
    print(s);
    rates(s, 16.7);
    expect(near(number(s, kWait, 0), 16.7, 1.2) && near(number(s, kWait, 1), 33.4, 1.2), "lo que tarda en verse: 1 refresco sin generar, 2 generando");
    expect(says(s, "REGULAR") && !says(s, "IRREGULAR"), "regular");
    faults(s, "8 ms");

    std::printf("GPU justa (15 ms): un refresco mas de margen:\n");
    settings.scene_ms = 7.0, settings.make_ms = 8.0;
    s = whole(settings, 0);
    rates(s, 16.7);
    expect(near(number(s, kWait, 1), 50.0, 1.2), "lo que tarda en verse generando: 3 refrescos");
    faults(s, "15 ms");

    std::printf("Un fotograma lento en el tramo 30 -> 60, y la pantalla no da la hora:\n");
    settings = {};
    settings.slow_at = 14 + 1 + 300 + 1 + 100, settings.slow_ms = 30.0, settings.own_times = false;
    s = whole(settings, 0);
    expect(says(s, "REGULAR") && !says(s, "IRREGULAR") && near(number(s, "Tarde:", 1), 1.0, 1.1) && number(s, "Tarde:", 1) >= 1.0,
           "el retraso se cuenta y no se queda");
    expect(says(s, "hora en que se vio"), "se dice con que reloj se mide");
    faults(s, "fotograma lento");
}

/* a screen that waits for pictures (VRR, 48 to 60 Hz): it is told apart from a slow one, and runs at 60 all the same */
void vrr_test()
{
    std::printf("Con VRR, de 48 a 60 Hz:\n");
    falsa::Settings settings;
    settings.longest_ms = 1000.0 / 47.95;
    const falsa::State s = whole(settings, 0);
    rates(s, 16.7);
    expect(says(s, "REGULAR") && !says(s, "IRREGULAR"), "regular");
    expect(says(s, "59.94 Hz") && says(s, "47.95 Hz"), "se dice a cuanto va con imagenes y sin ellas");
    faults(s, "VRR");

    std::printf("Y la pantalla no admite repetir una imagen:\n");
    settings.repeats_refused = true;
    falsa::State other = whole(settings, 1);
    expect(says(other, "no admite repetir") && says(other, "no va a 60 Hz") && says(other, "VRR"), "con VRR: avisa y dice que probar");
    faults(other, "VRR sin repetir");
    settings.longest_ms = 0.0;
    other = whole(settings, 0);
    rates(other, 16.7);
    faults(other, "sin VRR y sin repetir");
}

void refusal_test()
{
    std::printf("Lo que puede faltar:\n");
    falsa::Settings settings;
    settings.scene_ms = 20.0, settings.make_ms = 20.0;
    falsa::State s = whole(settings, 0);
    expect(says(s, "Demasiado lento") && says(s, "Probando 1920 x 1080") && says(s, "REGULAR"), "a 4K no llega: sigue a 1080p");
    faults(s, "1080p");

    settings = {};
    settings.memory = 250u << 20;
    s = whole(settings, 0);
    expect(says(s, "Probando 1920 x 1080") && says(s, "REGULAR"), "sin memoria para 4K: sigue a 1080p");
    settings.memory = 1u << 20;
    s = whole(settings, 1);
    expect(s.submissions == 0 && s.notes == 1, "sin memoria: avisa y no envia nada a la GPU");

    settings = {};
    settings.game = "PPSA01547";
    s = whole(settings, 1);
    expect(s.submissions == 0 && !s.taken && says(s, "PPSA01547"), "con GTA VI abierto: avisa, sin tocar memoria ni GPU");

    settings = {};
    settings.lost_at = 5;
    s = whole(settings, 3);
    expect(s.ended && s.submissions == 5, "la GPU no responde: se cierra sin enviar nada mas");
    settings = {};
    settings.refresh_ms = 1000.0 / 119.88;
    s = whole(settings, 1);
    expect(says(s, "no va a 60 Hz"), "una pantalla a 120 Hz se rechaza");
}

/* the ends that are not the ordinary one: each says what happened and leaves nothing running */
void end_test()
{
    std::printf("Los finales con un fallo a medias:\n");
    falsa::Settings settings;
    settings.scene_ms = 7.0, settings.make_ms = 8.0;
    for (const int at : { 2, 3, 100, 101, 400, 401, 402, 403 }) { /* flips of the three stretches, their cards too */
        settings.flips_refused_at = at;
        const falsa::State s = whole(settings, 1);
        faults(s, "la pantalla deja de aceptar imagenes en la " + std::to_string(at));
        expect(s.notes == 1 && says(s, "ha dejado de aceptar"), "avisa en pantalla");
    }
    settings = {};
    settings.blind = true;
    falsa::State s = whole(settings, 0);
    expect(says(s, "sin medida") && !says(s, "Reales 0.0"), "sin datos de la pantalla: dice que no hay medida, no ceros");
    faults(s, "sin datos de la pantalla");
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2 || !falsa::load_shaders(argv[1])) {
        std::printf("usage: prototipo_consola_test <shaders folder>\n");
        return 2;
    }
    picture_test();
    program_test();
    vrr_test();
    refusal_test();
    end_test();
    std::printf(fails ? "prototipo_consola_test: %d failed\n" : "ok prototipo_consola_test\n", fails);
    return fails != 0;
}
