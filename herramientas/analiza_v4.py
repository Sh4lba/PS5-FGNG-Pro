"""analiza_v4.py <carpeta> : recalcula lo que dice el prototipo de 28 a 56 desde imagenes.csv y fotogramas.csv, sin usar sus propias medias.
Deja fuera los ocho primeros fotogramas de cada tramo, como el programa. Una imagen es repetida si dura mas que el refresco mas largo de la pantalla con VRR."""
import csv, pathlib, statistics as st, sys

ARRANQUE, LARGO, CORTO = 8, 20.86, 1000 / 59.94
d = pathlib.Path(sys.argv[1])
im, fo = {}, {}
for r in csv.DictReader(open(d / "imagenes.csv")):
    im.setdefault(int(r["tramo"]), []).append((int(r["momento_us"]), int(r["generada"]), int(r["hora_pantalla_us"]), int(r["vista_us"])))
for r in csv.DictReader(open(d / "fotogramas.csv")):
    fo.setdefault(int(r["tramo"]), []).append({k: float(v) for k, v in r.items()})
print("tramo,reales,generados,mostrados,paso,desviacion,minimo,maximo,repetidas,desorden,alternan_mal,espera_ms,espera95_ms,escena,carga,fgng,fgng_p95,fgng_max,gpu_total")
for t in sorted(im):
    f = fo[t][ARRANQUE:]
    desde = f[0]["momento_us"]
    v = [x for x in im[t] if x[0] >= desde]
    pasos = [(b[2] - a[2]) / 1000 for a, b in zip(v, v[1:])]
    dura = (v[-1][2] - v[0][2]) / 1e6
    gen = sum(x[1] for x in v[1:]); rea = len(v) - 1 - gen
    tope = (LARGO if any(x[1] for x in v) else LARGO + CORTO) + 0.5
    atraso = min(x[3] - x[2] for x in v)  # dos relojes: el de la pantalla y el del programa; el aviso mas rapido es el que menos retraso lleva
    ve = {x[0]: x[2] + atraso for x in v if not x[1]}
    esp = sorted((ve[int(x["momento_us"])] - x["pedido_us"]) / 1000 for x in f if int(x["momento_us"]) in ve)
    fg = sorted(x["gpu_copia_ms"] + x["gpu_campo_ms"] + x["gpu_imagen_ms"] for x in f)
    m = lambda k: st.mean(x[k] for x in f)
    print(f"{t},{rea/dura:.2f},{gen/dura:.2f},{(len(v)-1)/dura:.2f},{st.mean(pasos):.2f},{st.pstdev(pasos):.2f},{min(pasos):.2f},{max(pasos):.2f},"
          f"{sum(p > tope for p in pasos)},{sum(b[0] <= a[0] for a, b in zip(v, v[1:]))},{sum(a[1] == b[1] for a, b in zip(v, v[1:])) if gen else 0},"
          f"{st.mean(esp):.1f},{esp[int(len(esp)*.95)]:.1f},{m('gpu_escena_ms'):.2f},{m('gpu_carga_ms'):.2f},{st.mean(fg):.2f},{fg[int(len(fg)*.95)]:.2f},{fg[-1]:.2f},"
          f"{m('gpu_escena_ms') + m('gpu_carga_ms') + st.mean(fg):.2f}")
