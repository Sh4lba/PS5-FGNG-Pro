#!/usr/bin/env python3
"""traza_ritmo.py - de carga.csv (medida en la consola) a la traza que usa la simulacion de ritmo con VRR (tests/host/ritmo_vrr_test.c).
Uso: python3 -I traza_ritmo.py carga.csv salida.csv

Una fila por fotograma real de los bloques con carga: cuando se pidio el cambio, cuando termino la GPU (lo del juego y la carga) y cuando
se vio, en microsegundos desde el principio del bloque. Los dos relojes se juntan asi: con la GPU llena, la imagen se ve en cuanto la GPU
termina, y esa diferencia es constante (varia 0,01 ms); se toma como cero. Es lo unico supuesto: todo lo demas es medido."""
import csv, statistics as st, sys
GPU_MS, NIVEL, PEDIDAS = 99776.0, (0, 2000, 3200, 4500, 6000, 8000), 3
filas = [{k: v if k == 'fase' else int(v) for k, v in r.items()} for r in csv.DictReader(open(sys.argv[1], newline='')) if None not in r.values()]
med = [f for f in filas if f['fase'] == 'medida']
tsc = (med[-1]['reloj'] - med[0]['reloj']) / ((med[-1]['gpu_antes'] - med[0]['gpu_antes']) / GPU_MS)
vista = {f['mostradas']: f['mostrada_reloj'] for f in filas}
cuenta = min(f['mostradas'] - f['numero'] for f in med) + PEDIDAS # la imagen del fotograma n es la numero n + cuenta que se ve
bloques = {}
for f in med:
    bloques.setdefault(f['tramo'], []).append(f)
n = 0
with open(sys.argv[2], 'w', newline='') as s:
    w = csv.writer(s, lineterminator='\n')
    w.writerow(('bloque', 'carga_us', 'minuto_x100', 'pedida_us', 'fin_gpu_us', 'carga_medida_us', 'vista_us'))
    for t, b in bloques.items():
        if not b[0]['nivel'] or len(b) < 90 or any(q['numero'] != p['numero'] + 1 for p, q in zip(b, b[1:])):
            continue
        r0, g0 = b[0]['reloj'], b[0]['gpu_despues']
        ped = [(f['reloj'] - r0) / tsc for f in b]
        fin = [(f['gpu_despues'] - g0) / GPU_MS for f in b]
        ve = [(vista[f['numero'] + cuenta] - r0) / tsc if f['numero'] + cuenta in vista else None for f in b] # algunas no se llegaron a leer
        junta = min(v - f for v, f in list(zip(ve, fin))[30:] if v is not None)
        for f, p, g, v in zip(b, ped, fin, ve):
            w.writerow((t, NIVEL[f['nivel']], round((r0 - med[0]['reloj']) / tsc / 600), round(1000 * p), round(1000 * (g + junta)),
                        round((f['gpu_despues'] - f['gpu_antes']) / GPU_MS * 1000), '' if v is None else round(1000 * v)))
        n += 1
print('bloques con carga en la traza:', n)
