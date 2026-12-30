#!/usr/bin/env python3
# resume_variantes.py : una tabla por movimiento de calidad_variantes.csv y otra de coste_variantes.csv (las escribe medir_variantes.sh)
import collections, csv, os, sys
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "resultados", "vrr")
MOV = [("50", "0"), ("100", "0"), ("200", "0"), ("300", "0"), ("100", "45"), ("100", "90"), ("100", "180"), ("100", "360")]
def lee(n):
    d = collections.defaultdict(list)
    for r in csv.DictReader(open(os.path.join(R, n))):
        d[r["variante"], r["velocidad_pct"], r["giro_grados_s"]].append(r)
    return d
def media(f, c): return sum(float(r[c]) for r in f) / len(f)
if os.path.exists(os.path.join(R, "calidad_variantes.csv")):
    q = lee("calidad_variantes.csv")
    for c, t in (("psnr_fgng", "PSNR (dB)"), ("ssim_fgng", "SSIM"), ("mal_fgng_pct", "imagen claramente mal (%)"), ("hud_distintos", "pixeles del HUD distintos")):
        print("\n%-17s" % t[:17], *("%8s" % ("%s/%s" % m) for m in MOV), "   media")
        for v in dict.fromkeys(k[0] for k in q):
            x = [media(q[(v,) + m], c) for m in MOV]
            print("%-17s" % v, *(("%8.4f" if c == "ssim_fgng" else "%8.2f") % y for y in x), " %8.4f" % (sum(x) / len(x)))
        if c in ("psnr_fgng", "mal_fgng_pct"):
            for otra in ("mezcla", "repetir"):
                x = [media(q[("fgng",) + m], c.replace("fgng", otra)) for m in MOV]
                print("%-17s" % otra, *("%8.2f" % y for y in x), " %8.4f" % (sum(x) / len(x)))
if os.path.exists(os.path.join(R, "coste_variantes.csv")):
    k = lee("coste_variantes.csv")
    def suma(v, m, c, solo=None):
        return sum(float(r[c]) for r in k[(v,) + m] if r["pasada"] != "todo" and (solo is None or (r["pasada"] == "resolve") == solo))
    print("\ncoste en el Mac contra FGNG alternado, %")
    for v in dict.fromkeys(x[0] for x in k):
        parte = lambda s: sum(suma(v, m, "mediana_ms_mac", s) for m in MOV) / sum(suma(v, m, "fgng_alternado_ms_mac", s) for m in MOV)
        print("%-17s" % v, *("%6.0f" % (100 * suma(v, m, "mediana_ms_mac") / suma(v, m, "fgng_alternado_ms_mac")) for m in MOV),
              "   resolve %.2f resto %.2f todo %.2f" % (parte(True), parte(False), parte(None)))
