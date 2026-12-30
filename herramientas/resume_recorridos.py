"""resume_recorridos.py <recorridos.csv> : las dos versiones, fotograma contra fotograma, a lo largo de cada tramo."""
import csv, statistics as s, sys
filas = list(csv.DictReader(open(sys.argv[1])))
def p(v, q):
    v = sorted(v); return v[round(q * (len(v) - 1))]
def grupo(nombre, vale):
    a, b = ([f for f in filas if f["variante"] == v and vale(f)] for v in ("fgng", "campo2atajo16"))
    if not a:
        return
    assert [f["fotograma"] for f in a] == [f["fotograma"] for f in b]
    print(f"\n{nombre} ({len(a)} fotogramas)")
    for m, peor in (("psnr", 0.05), ("sombra", 0.05), ("mal_pct", 0.95)):
        x, y = [float(f[m]) for f in a], [float(f[m]) for f in b]
        d = [j - i for i, j in zip(x, y)]
        print(f"  {m:8} tal cual media {s.mean(x):6.2f} peor 5% {p(x, peor):6.2f} | optimizado {s.mean(y):6.2f} {p(y, peor):6.2f} | diferencia media {s.mean(d):+.2f}, de {min(d):+.2f} a {max(d):+.2f}, a peor en {sum(k < 0 if m != 'mal_pct' else k > 0 for k in d)}")
for r in ("seguido", "deprisa", "giros"):
    grupo(r, lambda f: f["recorrido"] == r)
for a, b in ((0, 45), (45, 90), (90, 135), (135, 999)):
    grupo(f"giros de {a} a {b} grados/s", lambda f: f["recorrido"] == "giros" and a <= abs(float(f["giro_grados_s"])) < b)
