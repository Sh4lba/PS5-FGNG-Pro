"""Analisis final del seguimiento: analiza_seguimiento.py seguimiento.csv
   Separa: lo visto, lo que falta (llamadas que no se vieron), los huecos sin escalador y los fotogramas tarde."""
import collections, csv, statistics as st, sys
R = 1000 / 60
f = []
malas = 0
for r in csv.DictReader(open(sys.argv[1], errors="replace")):
    try:
        f.append((int(r["llamada"]), int(r["ms"]), float(r["intervalo_ms"]) if r["intervalo_ms"] else None,
                  float(r["dentro_ms"]), r["contexto"], r["lista_al_salir"], int(r["palabras_libres"])))
    except (TypeError, ValueError):
        malas += 1
s = f[1:] if f[0][2] is None or f[0][2] > f[0][1] else f
n = [x[0] for x in f]
assert n == sorted(set(n)), "llamadas repetidas o desordenadas"
print(f"filas {len(f)} (ilegibles {malas}); llamadas {n[0]}..{n[-1]}: vistas {len(n)} de {n[-1]-n[0]+1}, sin ver {n[-1]-n[0]+1-len(n)}")
print(f"duracion {(f[-1][1]-f[0][1])/60000:.2f} min")
huecos = [x for x in f if x[2] is not None and 1000 < x[2] <= x[1]]
print("huecos sin escalador:", [f"{(x[1]-x[2])/1000:.1f}-{x[1]/1000:.1f} s" for x in huecos], f"total {sum(x[2] for x in huecos)/1000:.1f} s")
v = [x[2] for x in f if x[2] is not None and x[2] <= 1000]
q = sorted(v)
print(f"intervalos {len(v)}: mediana {st.median(v):.2f}, p1 {q[len(q)//100]:.2f}, p99 {q[int(len(q)*.99)]:.2f}, p99.9 {q[int(len(q)*.999)]:.2f}, max {q[-1]:.2f} ms, desviacion {st.pstdev(v):.2f}")
c = collections.Counter(min(5, max(1, round(x / R))) for x in v)
print("refrescos por fotograma:", dict(sorted(c.items())))
t = [x for x in f if x[2] is not None and x[2] <= 1000 and round(x[2] / R) >= 3]
print(f"tarde {len(t)} de {len(v)} = {100*len(t)/len(v):.3f} %:", [(round(x[1] / 1000, 1), round(x[2], 1)) for x in t][:40])
print("lista:", dict(collections.Counter(x[5] for x in f)), "sitio libre", min(x[6] for x in f), "a", max(x[6] for x in f))
print("contextos:", dict(collections.Counter(x[4] for x in f)))
d = sorted(x[3] for x in f)
print(f"dentro del escalador: mediana {st.median(d):.3f}, max {d[-1]:.3f} ms")
