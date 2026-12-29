#!/bin/bash
# metal.sh : construye en build/metal el banco de la GPU del Mac (metal.mm) y las pasadas de FGNG, tal cual y abaratadas.
# Desde fuente/, despues de  make build/host/prototipo_test.ok . Los shaders de FGNG no se tocan: las variantes son copias en build/metal.
set -euo pipefail
B=build/metal; mkdir -p $B/shaders
msl() { python3 -I tools/mac/glsl2msl.py "shaders/$1" "$2" "$B/$3.metal" -Ibuild/release/gen "${@:4}"; }
python3 -I tools/mac/escena_juego.py $B/shaders/escena_juego.comp # el mapa y las cajas de la interfaz, donde los pone el juego
for v in "" "_pequeno -DMAPA_PEQUENO=1" "_telefono -DTELEFONO=1" "_sinmapa -DSIN_MAPA=1" "_velado -DMAPA_ALFA=0.75"; do set -- $v; n=${1:-}; [ $# = 0 ] || shift
    python3 -I tools/mac/glsl2msl.py $B/shaders/escena_juego.comp color $B/color_juego$n.metal -Ibuild/release/gen "$@"; done
msl prototipo/escena.comp color color;          msl prototipo/escena.comp vectores vectores -DVECTORES=1
msl motion/snap.comp snap snap;                 msl prototipo/snap_medio.comp snap snap_medio
msl motion/clear.comp prep prep -DPREP=1;       msl motion/clear.comp clear clear
msl motion/scatter.comp keys keys;              msl motion/scatter.comp write write -DWRITE=1
msl motion/down.comp down down;                 msl motion/up.comp up up
msl motion/holes.comp holes holes;              msl motion/resolve.comp resolve resolve
python3 -I tools/mac/pon_atajo.py $B/shaders/atajo.comp
python3 -I - "$B/shaders" <<'P'
import sys
r = open("shaders/motion/resolve.comp").read()
def cambia(s, *pares):
    for a, b in pares:
        if s.count(a) != 1:
            sys.exit("metal.sh: el resolve ya no tiene (una sola vez): " + a)
        s = s.replace(a, b)
    return s
leido = "    // this pixel in A and in B: read once here"
atajo = open(sys.argv[1] + "/atajo.comp").read() # tools/mac/pon_atajo.py: la misma copia que lleva el prototipo de la consola
relleno, retiene = "    if (prev)\n        fill_fix(", "!on_minimap(c, 40.0, K, mapLarge) && !passHold)"
sin_relleno, sin_retener = (relleno, "    if (false)\n        fill_fix("), (retiene, "false)")
for nombre, pares in (("sinreglas", (sin_relleno, sin_retener)), ("sinrelleno", (sin_relleno,)), ("sinretener", (sin_retener,))):
    open(sys.argv[1] + "/" + nombre + ".comp", "w").write(cambia(r, *pares))
viaje = "    const bool travel = drive_hold((ng.flags & FLAG_HOLD_ALWAYS) != 0u, ui.frame, uist.w[ST_DRIVE]);\n"
for nombre, de in (("apie", r), ("apieatajo", atajo)): # como FGNG cuando no se conduce: la regla de la sombra del coche, apagada
    open(sys.argv[1] + "/" + nombre + ".comp", "w").write(cambia(de, (viaje, "    const bool travel = false;\n")))
# el suelo: siempre por el atajo, valga o no; y el mapa: blanco donde vale el atajo, negro donde no
suelo = "    if (marca || encima || mx3(ad3(cA, cB)) > ATAJO)\n        return false;\n"
g = open("shaders/prototipo/atajo.glsl").read()
open(sys.argv[1] + "/suelo.comp", "w").write(atajo.replace('#include "atajo.glsl"', cambia(g, (suelo, "    if (marca && encima && ng.t > 2.0)\n        return false;\n"), ("== 0u)\n        return false", "== 0u && ng.t > 2.0)\n        return false"))))
mapa = "    imageStore(dst, p, vec4(prev && atajo(p, cell, t, s, size) ? 1.0 : 0.0));\n    return;\n"
g2 = cambia(g, ("    imageStore(dst, p, (t < 0.5 ? cA : cB) / 255.0);\n", ""))
open(sys.argv[1] + "/mapa.comp", "w").write(cambia(r, ("void main()\n", g2 + "\nvoid main()\n"), (leido, mapa + leido)))
P
inc="-Ishaders/motion -Ishaders/common -Ishaders/prototipo -Ibuild/release/gen"
for u in 4 8 16 24 250; do python3 -I tools/mac/glsl2msl.py $B/shaders/atajo.comp resolve $B/resolve_atajo$u.metal $inc -DATAJO=$u.0; python3 -I tools/mac/glsl2msl.py $B/shaders/mapa.comp resolve $B/resolve_mapa$u.metal $inc -DATAJO=$u.0; done
for v in sinreglas sinrelleno sinretener suelo apie apieatajo; do python3 -I tools/mac/glsl2msl.py $B/shaders/$v.comp resolve $B/resolve_$v.metal $inc; done
# las imagenes del juego son de 10 bits: el resolve de FGNG para ellas, sus dos pasadas que buscan la interfaz, y el nucleo integrado con su atajo
msl motion/uihud.comp hud0 hud0 -DHALF=0;       msl motion/uihud.comp hud1 hud1 -DHALF=1
msl motion/resolve.comp resolve resolve10 -DNG_HDR=1
python3 -I tools/nucleo_integrado.py $B/integra
python3 -I tools/mac/mapas10.py $B/integra/shaders
for h in 0 1; do python3 -I tools/mac/glsl2msl.py $B/integra/shaders/uihud.comp hud$h $B/hud${h}_integra.metal -Ishaders/common -Ibuild/release/gen -DHALF=$h; done
inc10="-I$B/integra/shaders -Ishaders/common -Ibuild/release/gen"
for v in resolve_atajo viejo mapa mapaviejo; do python3 -I tools/mac/glsl2msl.py $B/integra/shaders/$v.comp resolve $B/resolve10_$v.metal $inc10 -DNG_HDR=1 -DATAJO=16.0; done
for u in 4 8; do python3 -I tools/mac/glsl2msl.py $B/integra/shaders/resolve_atajo.comp resolve $B/resolve10_atajo$u.metal $inc10 -DNG_HDR=1 -DATAJO=$u.0; done
O=(); for n in color vectores snap prep clear keys write down up holes resolve plan; do O+=(build/host/prototipo/$n.o); done
c++ -std=gnu++20 -O2 -ffp-contract=off -fobjc-arc -Wall -Wextra -Werror -Wno-unused-function -Itests/host -o $B/metal prototipo/mac/metal.mm "${O[@]}" \
    -framework Metal -framework Foundation
