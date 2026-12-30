#!/usr/bin/env python3
"""analiza_carga.py - de carga.csv (carga/carga.c) a cuanto tiempo de GPU deja libre el juego.
Uso: python3 -I analiza_carga.py carga.csv [salida.csv]

Con VRR la pantalla espera a la imagen, y un retraso no dura un refresco entero: 34 o 36 ms en vez de 50. Por eso tarde es cualquier
imagen que pasa de 33,367 ms en mas de 0,4 (sin carga, 99,6 de cada 100 quedan por debajo). La cuenta de la propia prueba no lo hacia.

Tiempo de GPU del juego: solo se sabe donde la carga llena la GPU, porque entonces el tiempo entre fotogramas es lo del juego mas la
carga. En los demas bloques lo unico que se sabe es que cabia: al menos esa carga."""
import csv, statistics as st, sys
CUADRO, MARGEN, ACOMODA, MITAD, PARON = 33.367, 0.4, 8, 60, 250.0
GPU_MS = 99776.0
PEDIDO = [0, 2000, 3200, 4500, 6000, 8000]
def lee(archivo):
    with open(archivo, newline='') as f:
        return [{k: v if k == 'fase' else int(v) for k, v in r.items()} for r in csv.DictReader(f) if None not in r.values()]
def bloques(filas):
    med = [f for f in filas if f['fase'] == 'medida']
    tsc = (med[-1]['reloj'] - med[0]['reloj']) / ((med[-1]['gpu_antes'] - med[0]['gpu_antes']) / GPU_MS)
    r, en = [], 0
    for a, b in zip(med, med[1:]):
        if b['tramo'] != a['tramo'] or not r:
            r.append(dict(tramo=b['tramo'], nivel=b['nivel'], minuto=(b['reloj'] - med[0]['reloj']) / tsc / 60000, ms=[], im=0, tarde=0, gpu=[], carga=[]))
            en = 0
            continue
        en += 1
        k = r[-1]
        if en < ACOMODA or b['numero'] != a['numero'] + 1:
            continue
        carga = (b['gpu_despues'] - b['gpu_antes']) / GPU_MS
        k['carga'].append(carga)
        if en >= MITAD: # ya sin el fotograma de adelanto que lo tapaba. De final a final de lo del juego: su trabajo y la carga de antes
            k['gpu'].append((b['gpu_antes'] - a['gpu_antes']) / GPU_MS)
        n, ms = b['mostradas'] - a['mostradas'], (b['mostrada_reloj'] - a['mostrada_reloj']) / tsc
        if n > 0 and 0 < ms <= PARON:
            k['ms'].append(ms); k['im'] += n; k['tarde'] += n if ms / n > CUADRO + MARGEN else 0
    return [k for k in r if len(k['gpu']) >= 30]
def main():
    bl = bloques(lee(sys.argv[1]))
    print('pedida  imagenes  tarde      %   FPS medio   bloques: sin retraso / con')
    for i in range(6):
        x = [b for b in bl if b['nivel'] == i]
        im, ta, ms = sum(b['im'] for b in x), sum(b['tarde'] for b in x), sum(sum(b['ms']) for b in x)
        lim = sum(b['tarde'] <= .02 * b['im'] for b in x)
        print('%6d  %7d  %5d  %6.2f  %7.2f     %3d / %d' % (PEDIDO[i], im, ta, 100 * ta / im, 1000 * im / ms, lim, len(x) - lim))
    # bloques con la GPU llena: el ritmo de la GPU pasa del cuadro
    filas, lleno = [], []
    for b in bl:
        g, c = st.mean(b['gpu']), st.mean(b['carga'])
        esta = b['nivel'] and g > CUADRO + .3
        libre = CUADRO - (g - c) if esta else None
        filas.append((b['tramo'], round(b['minuto'], 2), PEDIDO[b['nivel']], round(c, 3), b['im'], b['tarde'], round(g, 3), '' if libre is None else round(libre, 2)))
        if esta:
            lleno.append((libre, b))
    v = sorted(x[0] for x in lleno)
    print('bloques con carga que llenan la GPU: %d de %d; tiempo libre estimado: min %.2f, p10 %.2f, mediana %.2f, p90 %.2f, max %.2f ms' % (
        len(v), sum(b['nivel'] > 0 for b in bl), v[0], v[len(v) // 10], st.median(v), v[len(v) * 9 // 10], v[-1]))
    print('por minutos: % tarde con cada carga | tiempo libre estimado (bloques)')
    for m in range(11):
        x = [b for b in bl if int(b['minuto']) == m]
        if not x: continue
        t = []
        for i in range(6):
            y = [b for b in x if b['nivel'] == i]
            t.append('%5s' % ('%.0f' % (100 * sum(b['tarde'] for b in y) / sum(b['im'] for b in y)) if y else '-'))
        l = [q for q, b in lleno if int(b['minuto']) == m]
        print('%3d %s | %s' % (m, ' '.join(t), ' '.join('%.1f' % q for q in l)))
    if len(sys.argv) > 2:
        with open(sys.argv[2], 'w', newline='') as f:
            w = csv.writer(f); w.writerow('tramo minuto carga_pedida_us carga_medida_ms imagenes tarde gpu_entre_fotogramas_ms libre_estimado_ms'.split()); w.writerows(filas)
main()
