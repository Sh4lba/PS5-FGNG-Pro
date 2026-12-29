#!/usr/bin/env python3
"""saca_cargas.py > prototipo/vrr/cargas.h - lo que tardo la GPU en cada fotograma de GTA VI, para repetirlo en el prototipo.
SPDX-License-Identifier: GPL-3.0-or-later

De tests/host/ritmo_traza.csv, medida en la consola: con la GPU siempre ocupada, lo que va de un fin al siguiente menos la carga
inutil que llevaba. Donde el juego llego a 30 por segundo la GPU descansaba, y el numero es lo mas que pudo tardar."""
import csv

PERFILES = (("INTENSA", (87, 111), "la parte intensa de la medida: casi igual todo el rato"),
            ("SACUDIDAS", (45, 49), "la parte con mas cambios bruscos de un fotograma a otro"))


def tiempos(filas, bloque):
    suyas = [f for f in filas if int(f["bloque"]) == bloque]
    fines = [int(f["fin_gpu_us"]) for f in suyas]
    return [(b - a - int(f["carga_medida_us"])) / 1000 for a, b, f in zip(fines, fines[1:], suyas[1:])]


def main():
    filas = list(csv.DictReader(open("tests/host/ritmo_traza.csv")))
    print("/* cargas.h - hecho por tools/mac/saca_cargas.py: no se edita. SPDX-License-Identifier: GPL-3.0-or-later\n *\n"
          " * Milisegundos de GPU de cada fotograma de GTA VI, medidos en la consola. Solo son tiempos: no hay nada del juego. */\n"
          "#ifndef PROTOTIPO_VRR_CARGAS_H\n#define PROTOTIPO_VRR_CARGAS_H\n")
    cuantos = {sum(len(tiempos(filas, b)) for b in bloques) for _, bloques, _ in PERFILES}
    assert len(cuantos) == 1
    print(f"#define CARGAS_N {cuantos.pop()}u")
    for nombre, bloques, que in PERFILES:
        ms = [t for b in bloques for t in tiempos(filas, b)]
        print(f"\n/* {que}. Media {sum(ms) / len(ms):.2f} ms, de {min(ms):.2f} a {max(ms):.2f} */")
        print(f"static const float CARGA_{nombre}[CARGAS_N] = {{")
        for i in range(0, len(ms), 14):
            print("    " + " ".join(f"{t:.2f}f," for t in ms[i:i + 14]))
        print("};")
    print("\n#endif")


main()
