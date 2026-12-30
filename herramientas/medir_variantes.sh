#!/bin/bash
# medir_variantes.sh calidad|coste <salida.csv> <variante>... : las versiones mas baratas de FGNG contra FGNG tal cual, en la GPU del Mac.
# Antes:  make build/host/prototipo_test.ok && prototipo/mac/metal.sh
# calidad: a 28,06 fotogramas reales por segundo, 3 sitios de la calle por movimiento, tres variantes a la vez. coste: una detras de otra, sin nada mas en la GPU.
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); G=$P/build/metal; T=$(mktemp -d); que=$1; salida=$2; shift 2
Q="60 80 50 0  30 40 100 0  15 20 200 0  10 13 300 0  30 40 100 45  30 40 100 90  30 40 100 180  30 40 100 360" # par, paso, velocidad en %, giro en grados por segundo
if [ "$que" = calidad ]; then
  n=0
  for v in "$@"; do
    ( "$G/metal" "$G" "$v" calidad 3840 2160 2560 1440 "${FPS:-28.06}" "${PARES:-3}" $Q | sed "s/^/simulado,/" > "$T/$v.csv" ) &
    n=$((n + 1)); [ $((n % 3)) -ne 0 ] || wait
  done; wait
  echo "origen,variante,velocidad_pct,giro_grados_s,fps_reales,par,psnr_fgng,psnr_mezcla,psnr_repetir,ssim_fgng,ssim_mezcla,ssim_repetir,mal_fgng_pct,mal_mezcla_pct,mal_repetir_pct,hud_distintos" > "$salida"
else
  # cada variante, alternada fotograma a fotograma con FGNG tal cual
  for v in "$@"; do "$G/metal" "$G" "$v" coste 3840 2160 2560 1440 28.06 "${VECES:-15}" $Q | sed "s/^/medido en la GPU del Mac,/" > "$T/$v.csv"; done
  echo "origen,variante,velocidad_pct,giro_grados_s,pasada,mediana_ms_mac,fgng_alternado_ms_mac" > "$salida"
fi
for v in "$@"; do cat "$T/$v.csv" >> "$salida"; done
