#!/usr/bin/env python3
"""mapas10.py <carpeta de shaders del nucleo integrado> - tres programas solo para medir en el Mac. SPDX-License-Identifier: GPL-3.0-or-later

  viejo      el resolve de 10 bits con el atajo de 8 bits del prototipo, tal cual
  mapa       blanco donde vale el atajo de 10 bits, negro donde no;   mapaviejo   lo mismo con el de 8 bits"""
import pathlib
import sys

LLAMA = "    if (prev && atajo(p, cell, t, s, size))\n        return;\n"
PINTA = "    imageStore(dst, p, vec4(prev && atajo(p, cell, t, s, size) ? 1.0 : 0.0));\n    return;\n"
GUARDA = "    imageStore(dst, p, (t < 0.5 ? cA : cB) / 255.0);\n"
INCLUYE = '#include "atajo10.glsl"'


def una_vez(texto, trozo):
    if texto.count(trozo) != 1:
        sys.exit("mapas10.py: esto ya no esta una sola vez: " + trozo)
    return texto


def main():
    d = pathlib.Path(sys.argv[1])
    r = una_vez(una_vez((d / "resolve_atajo.comp").read_text(), LLAMA), INCLUYE)
    mapa = r.replace(LLAMA, PINTA)
    for nombre, de, atajo in (("viejo", r, "atajo.glsl"), ("mapa", mapa, "mapa10.glsl"), ("mapaviejo", mapa, "mapa8.glsl")):
        (d / (nombre + ".comp")).write_text(de.replace(INCLUYE, f'#include "{atajo}"'))
    for de, a in (("atajo10.glsl", "mapa10.glsl"), ("atajo.glsl", "mapa8.glsl")):
        (d / a).write_text(una_vez((d / de).read_text(), GUARDA).replace(GUARDA, ""))


if __name__ == "__main__":
    main()
