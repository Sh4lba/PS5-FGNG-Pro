/* compacto_prototipo_test.cpp - el prototipo autonomo hace de juego, con la pieza unica (compacto/lanza.c) en medio.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   compacto_prototipo_test <build>/release/shaders
 *
 * Se comparan dos ejecuciones del programa entero en la consola simulada, una directa y otra con:
 *   - el registro de pantallas por la pieza, que toma la memoria de FGNG y anade cuatro pantallas a las del prototipo;
 *   - el cambio de imagen directo al principio y, a media ejecucion, por una funcion que esta fuera del hueco, como hara
 *     el cargador cuando el nucleo este en su propia memoria.
 * Los FPS, la latencia y la regularidad tienen que salir iguales, y no puede aparecer ningun fallo de imagen.
 */
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../prototipo/mac/consola_falsa.hpp"

extern "C" {
#include "../../compacto/bloque.h"
#include "../../prototipo/ps5/consola.h"
int prototipo_main(void);
uint64_t cp_registro(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
struct cp_bloque *cp_bloque_de_prueba;
}

namespace {

int fails;
void expect(bool good, const std::string &what)
{
    std::printf("  %s  %s\n", good ? "ok " : "MAL", what.c_str());
    fails += !good;
}

constexpr int kSwapAt = 700; /* el cambio de imagen en que el nucleo entra */
constexpr uint64_t kBlock = 33423360, kCore = 0xc0000;

cp_bloque block;
int64_t held;
int direct, through; /* cambios de imagen de cada manera */
int pictures;        /* las que recibe la pantalla */
decltype(consola.video_register) system_register;
decltype(consola.video_flip) system_flip;

int32_t take(int64_t, int64_t, uint64_t bytes, uint64_t, int32_t, int64_t *physical)
{
    held += static_cast<int64_t>(bytes);
    *physical = 0x100000000ll + held;
    return 0;
}
int32_t map(void **at, uint64_t, int32_t, int32_t, int64_t physical, uint64_t)
{
    *at = reinterpret_cast<void *>(static_cast<uintptr_t>(physical)); /* nadie lee ni escribe ahi en esta prueba */
    return 0;
}
int32_t counted_register(int32_t handle, int32_t set, int32_t start, void *list, int32_t count, void *attribute, int32_t a7, void *a8)
{
    pictures = count;
    return system_register(handle, set, start, list, count, attribute, a7, a8);
}
int core_flip(int32_t handle, int32_t index, uint32_t mode, int64_t name)
{
    through++;
    return system_flip(handle, index, mode, name);
}
int first_flip(int32_t handle, int32_t index, uint32_t mode, int64_t name)
{
    if (++direct == kSwapAt)
        consola.video_flip = core_flip;
    return system_flip(handle, index, mode, name);
}
template <typename T> uint64_t number(T value) { return static_cast<uint64_t>(value); }
uint64_t address(void *at) { return reinterpret_cast<uintptr_t>(at); }
int through_blob(int32_t handle, int32_t set, int32_t start, void *list, int32_t count, void *attribute, int32_t a7, void *a8)
{
    return static_cast<int>(cp_registro(number(handle), number(set), number(start), address(list), number(count), address(attribute),
                                        number(a7), address(a8)));
}

falsa::State run(bool blob, const falsa::Settings &settings)
{
    int result = -1;
    block = {}, held = 0, direct = through = pictures = 0;
    const falsa::State s = falsa::run(settings, [&] {
        if (blob) {
            system_register = consola.video_register, system_flip = consola.video_flip;
            block.l.magic = NG_LAUNCH_MAGIC;
            block.l.fn_register = address(reinterpret_cast<void *>(counted_register));
            block.l.fn_alloc_direct = address(reinterpret_cast<void *>(take));
            block.l.fn_map_direct = address(reinterpret_cast<void *>(map));
            block.l.block_bytes = kBlock, block.l.blocks_want = 6, block.l.display_want = 4;
            block.nucleo_bytes = kCore;
            cp_bloque_de_prueba = &block;
            consola.video_register = through_blob, consola.video_flip = first_flip;
        }
        result = prototipo_main();
    });
    expect(result == 0 && s.faults.empty(), std::string(blob ? "con" : "sin") + " la pieza: termina bien y sin fallos de imagen");
    for (const std::string &f : s.faults)
        std::printf("       %s\n", f.c_str());
    return s;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2 || !falsa::load_shaders(argv[1])) {
        std::printf("uso: compacto_prototipo_test <carpeta de shaders>\n");
        return 2;
    }
    for (const double ms : { 8.0, 15.0 }) { /* GPU con tiempo de sobra, y justa */
        falsa::Settings settings;
        settings.scene_ms = ms * 3 / 8, settings.make_ms = ms * 5 / 8;
        std::printf("Escena y FGNG en %.0f ms de GPU:\n", ms);
        const falsa::State without = run(false, settings), with = run(true, settings);
        expect(block.l.blocks == 6 && block.nucleo_en && held == static_cast<int64_t>(6 * kBlock + kCore), "FGNG tiene sus seis bloques y la memoria del nucleo");
        expect(block.l.expanded == 1 && pictures == static_cast<int>(block.l.game_count) + 4, "la pantalla recibe las del prototipo y cuatro mas");
        expect(direct == kSwapAt && through > 100, "el cambio de imagen pasa al nucleo a media ejecucion");
        expect(with.log == without.log && with.flips == without.flips && with.submissions == without.submissions,
               "FPS reales, interpolados y mostrados, latencia y regularidad: iguales linea por linea");
        if (ms < 10.0)
            for (const std::string &line : with.log)
                if (line.find("FPS") != std::string::npos)
                    std::printf("       | %s\n", line.c_str());
    }
    std::printf("compacto_prototipo_test: %s\n", fails ? "FALLOS" : "bien");
    return fails != 0;
}
