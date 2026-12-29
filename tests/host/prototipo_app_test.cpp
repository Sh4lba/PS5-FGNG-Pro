/* prototipo_app_test.cpp - the console prototype built as an application of its own (PROTOTIPO_APP), on the stand-in console.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   prototipo_app_test <build>/release/shaders
 *
 * An application is closed by the user, from the PS button: at its end it must stay, with its last picture on the screen
 * and nothing more sent to the GPU. The rest of the program is the one prototipo_consola_test looks at.
 */
#include <cstdio>
#include <string>

#include "../../prototipo/mac/consola_falsa.hpp"

extern "C" int prototipo_main(void);

namespace {

int fails;
void expect(bool good, const std::string &what)
{
    std::printf("  %s  %s\n", good ? "ok " : "MAL", what.c_str());
    fails += !good;
}

bool says(const falsa::State &s, const std::string &text)
{
    for (const std::string &line : s.log)
        if (line.find(text) != std::string::npos)
            return true;
    return false;
}

falsa::State whole(const falsa::Settings &settings, int want)
{
    int result = -1;
    const falsa::State s = falsa::run(settings, [&] { result = prototipo_main(); });
    expect(result == want && s.faults.empty(), "termina con " + std::to_string(want) + " y sin fallos de imagen");
    expect(s.stayed == 1, "se queda abierta hasta que el usuario la cierre");
    return s;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2 || !falsa::load_shaders(argv[1])) {
        std::printf("usage: prototipo_app_test <shaders folder>\n");
        return 2;
    }
    std::printf("La prueba entera:\n");
    falsa::Settings settings;
    falsa::State s = whole(settings, 0);
    expect(s.shown_at_stay, "con la ultima imagen en pantalla");
    expect(says(s, "REGULAR") && !says(s, "IRREGULAR"), "regular");

    std::printf("Sin memoria:\n");
    settings.memory = 1u << 20;
    s = whole(settings, 1);
    expect(s.submissions == 0 && s.notes == 1 && !s.shown_at_stay, "avisa y no usa ni la GPU ni la pantalla");

    std::printf("La pantalla deja de aceptar imagenes:\n");
    settings = {};
    settings.flips_refused_at = 100;
    s = whole(settings, 1);
    expect(says(s, "ha dejado de aceptar"), "avisa en pantalla");

    std::printf("La pantalla no va a 60 Hz:\n");
    settings = {};
    settings.refresh_ms = 1000.0 / 119.88;
    s = whole(settings, 1);
    expect(says(s, "no va a 60 Hz") && !says(s, "websrv"), "avisa, sin hablar de websrv");

    std::printf(fails ? "prototipo_app_test: %d failed\n" : "ok prototipo_app_test\n", fails);
    return fails != 0;
}
