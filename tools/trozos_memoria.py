"""trozos_memoria.py - saca del codigo de FGNG, sin cambiarlas, las partes que piden memoria directa, para ejecutarlas en
este ordenador contra un sistema simulado (presupuesto/). SPDX-License-Identifier: GPL-3.0-or-later

  trozos_memoria.py <carpeta de salida>

Cada trozo se busca por su principio. Si FGNG cambia y uno no aparece una sola vez, esto falla en vez de usar uno viejo."""
import pathlib
import re
import sys


def funcion(texto, principio):
    if texto.count(principio) != 1:
        sys.exit(f"trozos_memoria: {principio!r} aparece {texto.count(principio)} veces")
    desde = texto.index(principio)
    hondo = 0
    for i in range(texto.index("{", desde), len(texto)):
        hondo += (texto[i] == "{") - (texto[i] == "}")
        if hondo == 0:
            return texto[desde:i + 1] + "\n"
    sys.exit("trozos_memoria: funcion sin cerrar")


def entre(texto, desde, hasta):
    if texto.count(desde) != 1 or hasta not in texto[texto.index(desde):]:
        sys.exit(f"trozos_memoria: no encuentro el trozo que empieza por {desde!r}")
    a = texto.index(desde)
    return texto[a:texto.index(hasta, a) + len(hasta)] + "\n"


def definiciones(texto, nombres):
    fuera = []
    for n in nombres:
        m = re.findall(rf"^#define {n}\b.*$", texto, flags=re.M)
        if len(m) != 1:
            sys.exit(f"trozos_memoria: #define {n} aparece {len(m)} veces")
        fuera.append(m[0].split("/*")[0].rstrip())
    return "\n".join(fuera) + "\n"


CABEZA = '''/* hecho por tools/trozos_memoria.py a partir de {de}: no lo cambies */
#include "presupuesto/trozos.h"
#include "core/core.h"
#define flush(...) ((void)0)
extern struct ng_shared *ng_de_prueba;
#define g ng_de_prueba
'''


def main():
    salida = pathlib.Path(sys.argv[1])
    lee = {n: pathlib.Path(f"core/{n}.c").read_text() for n in ("entry", "motion", "ui", "fsr3", "show")}

    nucleo = CABEZA.format(de="core/entry.c") + "#define fail(why, detail) ((void)(detail), (int)(why))\n" \
        "uint8_t *gpu;\nint trozo_nucleo(struct ng_shared *s)\n{\n" + \
        entre(lee["entry"], "    int64_t phys = 0;\n    int32_t rc = -1;", "    s->gpu_bytes = gpu_bytes;\n") + \
        "    gpu = at;\n    s->gpu_base = (uint64_t)(uintptr_t)gpu;\n    return 0;\n}\n"

    m = lee["motion"]
    movimiento = CABEZA.format(de="core/motion.c") + definiciones(m, ["LEVELS", "SLOTS"]) + \
        entre(m, "/* the work memory */\nstatic uint8_t *work;", "dil_at, dil_bytes;") + \
        funcion(m, "static void work_drop(void)\n") + funcion(m, "static int work_take(uint32_t w, uint32_t h, int may_drop)\n") + \
        "int trozo_movimiento(uint32_t w, uint32_t h) { return work_take(w, h, 1); }\n" \
        "void trozo_movimiento_suelta(void) { work_drop(); }\n" \
        "void trozo_movimiento_olvida(void) { work = 0, work_bytes = work_texels = work_room = 0; }\n" \
        "uint64_t trozo_movimiento_fin(void) { return dil_at + dil_bytes; }\n"

    u = lee["ui"]
    interfaz = CABEZA.format(de="core/ui.c") + definiciones(u, ["MW", "MN", "SAMP_OFF", "TN", "TM_OFF", "TL_OFF", "BUF_WORDS",
                                                             "ST_MO", "ST_MO_HAD"]) + \
        "static uint8_t *buf;\nstatic uint32_t mask_of[3];\n" \
        "static uint32_t *state_words(void) { static uint32_t w[64]; return w; }\n" + funcion(u, "static int ui_take(void)\n") + \
        "int trozo_interfaz(void) { return ui_take(); }\nvoid trozo_interfaz_olvida(void) { buf = 0; }\n"

    f = lee["fsr3"]
    fsr3 = CABEZA.format(de="core/fsr3.c") + \
        definiciones(f, ["MW", "MH", "LW", "LH", "OF_LEVELS", "MV_LEVELS", "SLOTS", "WORK_ALIGN"]) + \
        entre(f, "/* the work memory: images and buffers at fixed offsets (layout) */", "#define MASKS_BYTES 256u") + \
        funcion(f, "static uint64_t layout(uint64_t base, uint32_t gens, int place)\n") + \
        funcion(f, "static int work_take(uint32_t gens)\n") + \
        "int trozo_fsr3(uint32_t gens) { return work_take(gens); }\nvoid trozo_fsr3_olvida(void) { work = 0, work_bytes = 0; }\n"

    s = lee["show"]
    efectos = CABEZA.format(de="core/show.c") + '#include "core/fx.h"\n' + \
        funcion(s, "static int32_t fx_alloc(void *ctx, uint64_t bytes, int32_t type, int64_t *phys)\n") + \
        "int trozo_efectos(uint64_t bytes, int64_t *phys) { return fx_alloc(0, bytes, 12, phys); }\n"

    salida.mkdir(parents=True, exist_ok=True)
    for nombre, texto in (("nucleo", nucleo), ("movimiento", movimiento), ("interfaz", interfaz), ("fsr3", fsr3), ("efectos", efectos)):
        (salida / f"{nombre}.c").write_text(texto)


main()
