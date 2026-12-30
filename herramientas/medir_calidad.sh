#!/bin/bash
# medir_calidad.sh <salida.csv> : FGNG tal cual en movimientos rapidos, a 30 y a 28,06 fotogramas reales por segundo, en los mismos sitios de la calle.
# En la GPU del Mac, a 4K desde 1440p (prototipo/mac/metal.sh). Simulado con la escena del prototipo, no con imagenes del juego.
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp -d)
for f in 30 28.06; do FPS=$f PARES=6 "$P/herramientas/medir_variantes.sh" calidad "$T/$f.csv" fgng & done; wait
{ cat "$T/30.csv"; tail -n +2 "$T/28.06.csv"; } > "$1"
