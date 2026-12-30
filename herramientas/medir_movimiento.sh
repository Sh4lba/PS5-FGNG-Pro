#!/bin/bash
# medir_movimiento.sh : calidad del fotograma generado cuando todo se mueve mas deprisa (calle y giro de camara), en el Mac.
# Antes:  make build/host/prototipo_test.ok
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); M=$P/build/host/prototipo/medir; R=$P/build/resultados/rendimiento; T=$(mktemp -d); mkdir -p "$R"
# velocidad en %, giro en grados por segundo, primer par y paso (para mirar los mismos sitios de la calle)
for q in "50 0 60 80" "100 0 30 40" "200 0 15 20" "300 0 10 13" "100 45 30 40" "100 90 30 40" "100 180 30 40" "100 360 30 40"; do echo "$q"; done |
  xargs -P 4 -L 1 bash -c 'm="$0"; t="$1"; "$m" movimiento 1920 1080 1280 720 $4 6 $5 $2 $3 | sed "s/^/simulado,$2,$3,/" > "$t/$2-$3.csv"' "$M" "$T"
{ echo "origen,velocidad_pct,giro_grados_s,salida,render,par,psnr_fgng,psnr_mezcla,psnr_repetir,ssim_fgng,ssim_mezcla,ssim_repetir,hud_distintos"
  for q in 50-0 100-0 200-0 300-0 100-45 100-90 100-180 100-360; do cat "$T/$q.csv"; done; } > "$R/movimiento.csv"
