#!/usr/bin/env python3
"""pon_atajo.py <salida.comp> - el resolve de FGNG con el atajo (shaders/prototipo/atajo.glsl) puesto delante de sus reglas.
SPDX-License-Identifier: GPL-3.0-or-later

shaders/motion/resolve.comp no se toca: esto escribe una copia, y al lado los archivos que la copia incluye. La usan el banco de la GPU
del Mac (prototipo/mac/metal.sh) y el prototipo de 28 a 56 (prototipo/vrr), asi que lo que se mide en uno es lo que lleva el otro."""
import pathlib
import shutil
import sys

LEIDO = "    // this pixel in A and in B: read once here"
PUESTO = "    if (prev && atajo(p, cell, t, s, size))\n        return;\n"
PRINCIPAL = "void main()\n"


def cambia(texto, *pares):
    for antes, despues in pares:
        if texto.count(antes) != 1:
            sys.exit("pon_atajo.py: el resolve ya no tiene (una sola vez): " + antes)
        texto = texto.replace(antes, despues)
    return texto


def main():
    salida = pathlib.Path(sys.argv[1])
    salida.parent.mkdir(parents=True, exist_ok=True)
    resolve = pathlib.Path("shaders/motion/resolve.comp").read_text()
    salida.write_text(cambia(resolve, (PRINCIPAL, '#include "atajo.glsl"\n\n' + PRINCIPAL), (LEIDO, PUESTO + LEIDO)))
    carpetas = ("shaders/common", "shaders/motion")
    for incluido in [*(f for c in carpetas for f in pathlib.Path(c).glob("*.glsl")), pathlib.Path("shaders/prototipo/atajo.glsl")]:
        shutil.copy(incluido, salida.parent)


if __name__ == "__main__":
    main()
