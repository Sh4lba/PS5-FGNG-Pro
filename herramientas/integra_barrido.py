"""integra_barrido.py: la integracion entera en el simulador, con la carga de GPU que se midio en el juego y varios costes de FGNG.

Uso: python3 -I integra_barrido.py [salida.csv]
Todo lo que sale es SIMULADO: el juego, la GPU y la pantalla son de mentira (tests/host/integra_gpu.h, pantalla_vrr.h). La carga del juego si se
midio en la consola (data/carga-bloques.csv): unos 32,4 ms por fotograma en las escenas intensas, con 0,5 a 1,4 ms libres.
"""
import concurrent.futures as cf
import csv
import os
import pathlib
import re
import subprocess
import sys

FUENTE = pathlib.Path(__file__).resolve().parent.parent
PIEZAS = ["build/compacto/lanza.bin", "build/release/core/stub.bin", "build/integra/core/core.img", "build/release/core/applystub.bin"]
JUEGO_MS = (30.0, 31.5, 32.0, 32.4, 32.9)
COSTE_MS = (1.4, 1.8, 2.4, 3.2)
CIFRAS = re.compile(r"generando, [\d.]+ s: ([\d.]+) reales \+ ([\d.]+) interpolados \(y ([\d.]+) copias, ([\d.]+) mezclas\) = ([\d.]+) mostrados"
                    r" por segundo; (\d+) de (\d+) segundos")
GPU = re.compile(r"GPU de FGNG: ([\d.]+) ms")
LATENCIA = re.compile(r"a la pantalla: ([\d.]+) ms")


def simula(caso):
    juego, coste = caso
    entorno = dict(os.environ, VER="1", GPU=str(juego), COSTE=str(coste))
    texto = subprocess.run(["build/host/integra_ver", *PIEZAS], cwd=FUENTE, env=entorno, capture_output=True, text=True, timeout=120).stdout
    total = texto[texto.rfind("\ngenerando, ") + 1:]  # antes va el resumen del primer tramo, con las mismas lineas
    c, g, l = CIFRAS.search(total), GPU.search(total), LATENCIA.findall(total)
    if not c or not g or len(l) != 2 or "FAIL" in texto or "hasta el final, y retirado" not in texto:
        raise SystemExit(f"la simulacion {caso} no ha acabado bien:\n{texto}")
    reales, interpolados, copias, mezclas, mostrados = (float(x) for x in c.groups()[:5])
    return dict(origen="simulado", juego_gpu_ms=juego, fgng_gpu_ms=float(g[1]), fps_reales=reales, fps_interpolados=interpolados,
                fps_copias=copias, fps_mezclas=mezclas, fps_mostrados=mostrados, segundos_con_menos_de_56=int(c[6]), segundos=int(c[7]),
                latencia_generando_ms=float(l[0]), latencia_en_pausa_ms=float(l[1]))


def main():
    with cf.ThreadPoolExecutor(3) as p:
        filas = list(p.map(simula, [(j, c) for j in JUEGO_MS for c in COSTE_MS]))
    if len(sys.argv) > 1:
        with open(sys.argv[1], "w", newline="") as f:
            w = csv.DictWriter(f, filas[0].keys())
            w.writeheader()
            w.writerows(filas)
    for f in filas:
        print(*f.values())


main()
