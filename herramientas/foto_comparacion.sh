#!/bin/bash
# foto_comparacion.sh <salida.png> [variante] : real, FGNG y la version barata (por defecto campo2atajo16). Filas: giro de 90 grados/s (carril y ventanas) y recta al 200 %. Escena del prototipo, a 28,06 reales.
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); G=$P/build/metal; T=$(mktemp -d); V=${2:-campo2atajo16}
for v in fgng "$V"; do
  mkdir -p "$T/$v/giro" "$T/$v/recta"
  "$G/metal" "$G" "$v" foto 3840 2160 2560 1440 28.06 "$T/$v/giro" 30 1 100 90
  "$G/metal" "$G" "$v" foto 3840 2160 2560 1440 28.06 "$T/$v/recta" 15 1 200 0
done
n=0; for f in "giro crop=1000:560:2000:1420" "giro crop=1000:560:2560:300" "recta crop=1000:560:700:1250"; do
  set -- "$1" $f; n=$((n + 1))
  ffmpeg -v error -y -i "$T/fgng/$2/real.ppm" -i "$T/fgng/$2/generado.ppm" -i "$T/$V/$2/generado.ppm" -filter_complex "[0]$3[x];[1]$3[y];[2]$3[z];[x][y][z]hstack=3" -frames:v 1 "$T/$n.png"
done
ffmpeg -v error -y -i "$T/1.png" -i "$T/2.png" -i "$T/3.png" -filter_complex vstack=3 -frames:v 1 "$1"
