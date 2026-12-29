#!/usr/bin/env python3
"""escena_juego.py <salida.comp> - la escena del prototipo con la interfaz donde la pone el juego. SPDX-License-Identifier: GPL-3.0-or-later

La del prototipo lleva un mapa pequeno y un letrero dentro de la caja del telefono: con ella no se ve lo que pasa cuando el mapa es el grande
y en las cajas no hay nada. shaders/prototipo/escena.comp no se toca. Al compilar:
  MAPA_PEQUENO   el mapa de tamano normal; si no, el grande (los dos sitios, de shaders/common/ng_hud.glsl)
  TELEFONO       un aviso en la caja del telefono; si no, nada
  SIN_MAPA       el juego ha escondido el mapa: en su sitio se ve el mundo
  MAPA_ALFA=x    el mapa deja ver el mundo por detras (1 si no se dice)
El mapa se mueve con la camara, como el del juego. Los dibujos son inventados: no hay nada del juego."""
import pathlib
import sys

INICIO, FIN = "vec4 hud(vec2 at)\n{\n", "\nvoid main()\n"
TAPA, VELA = "    if (over.a > 0.0) {\n", "    if (over.a >= 1.0) {\n"
PONE = "    imageStore(dst, p, vec4(clamp(c * 0.25, 0.0, 1.0), 0.0));\n"
MEZCLA = "    imageStore(dst, p, vec4(mix(clamp(c * 0.25, 0.0, 1.0), over.rgb, over.a), over.a > 0.0 ? 1.0 : 0.0));\n"
HUD = INICIO + """    vec2 p = at * (2160.0 / float(esc.shown.y));
#ifdef MAPA_PEQUENO
    vec2 a = vec2(94.0, 1797.0), b = vec2(638.0, 2075.0);
#else
    vec2 a = vec2(94.0, 1669.0), b = vec2(868.0, 2075.0);
#endif
#ifndef MAPA_ALFA
#define MAPA_ALFA 1.0
#endif
#ifndef SIN_MAPA
    vec2 icono = abs(p - vec2(b.x + 26.0, b.y - 90.0));
    if (max(icono.x, icono.y) < 24.0)
        return icono.x + icono.y < 20.0 ? vec4(0.98, 0.98, 0.98, 1.0) : vec4(0.10, 0.75, 0.80, 1.0);
    if (length(max(max(a - p, p - b), vec2(0.0))) < 30.5) {
        vec2 q = p - 0.5 * (a + b);
        q = vec2(q.x * esc.turn.y + q.y * esc.turn.x, q.y * esc.turn.y - q.x * esc.turn.x) + 6.0 * vec2(esc.cam_now.x, -esc.cam_now.z);
        vec2 calle = abs(fract(q / vec2(300.0, 210.0)) - vec2(0.5));
        return length(p - 0.5 * (a + b)) < 18.0 ? vec4(0.95, 0.95, 0.95, 1.0) : calle.x < 0.10 || calle.y < 0.13 ? vec4(0.80, 0.74, 0.84, MAPA_ALFA)
                                                                                                                : vec4(0.42, 0.52, 0.80, MAPA_ALFA);
    }
#endif
#ifdef TELEFONO
    vec2 t = p - vec2(3010.0, 1600.0);
    if (t.x >= 0.0 && t.x < 750.0 && t.y >= 0.0 && t.y < 420.0) {
        vec2 letra = fract(t / vec2(34.0, 70.0));
        bool tinta = t.y > 70.0 && t.y < 350.0 && t.x > 40.0 && t.x < 700.0 && letra.x > 0.25 && letra.x < 0.75 && letra.y > 0.3 && letra.y < 0.8;
        return tinta ? vec4(0.95, 0.95, 0.95, 1.0) : vec4(0.08, 0.09, 0.12, 1.0);
    }
#endif
    return vec4(0.0);
}
"""


def main():
    s = pathlib.Path("shaders/prototipo/escena.comp").read_text()
    if s.count(INICIO) != 1 or FIN not in s[s.index(INICIO):] or s.count(TAPA) != 1 or s.count(PONE) != 1:
        sys.exit("escena_juego.py: la escena del prototipo ha cambiado")
    pathlib.Path(sys.argv[1]).write_text(s[: s.index(INICIO)] + HUD + s[s.index(FIN, s.index(INICIO)):].replace(TAPA, VELA).replace(PONE, MEZCLA))


if __name__ == "__main__":
    main()
