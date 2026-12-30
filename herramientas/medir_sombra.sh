#!/bin/bash
# medir_sombra.sh <salida.csv> : solo el suelo alrededor de la sombra del coche del jugador, lo que protege la regla de la sombra de FGNG
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); G=$P/build/metal
echo "origen,variante,velocidad_pct,giro_grados_s,fps_reales,par,psnr_sombra,psnr_sombra_repetir" > "$1"
for v in fgng apie atajo16 atajo250 campo2 campo2atajo8 campo2atajo16; do
  "$G/metal" "$G" $v sombra 3840 2160 2560 1440 28.06 3 30 40 100 0 15 20 200 0 30 40 100 90 | sed 's/^/simulado,/' >> "$1"
done
