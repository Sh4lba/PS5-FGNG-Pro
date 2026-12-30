#!/bin/bash
# medir_recorridos.sh <salida.csv> : la imagen a lo largo de los tramos del prototipo de 28 a 56 (seguido, conduccion rapida, giros), en la GPU del Mac.
# Con la misma camara que en la consola. Uno de cada PASO fotogramas (4). Antes: make build/host/prototipo_test.ok && prototipo/mac/metal.sh
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); G=$P/build/metal; T=$(mktemp -d); paso=${PASO:-4}; n=$((228 / paso))
for r in seguido deprisa giros; do
  ( for v in fgng campo2atajo16; do "$G/metal" "$G" $v recorrido 3840 2160 2560 1440 28.06 $r 8 "$paso" "$n"; done | sed 's/^/Mac,/' > "$T/$r.csv" ) & eval "id_$r=$!"
done
for r in seguido deprisa giros; do eval "wait \$id_$r"; done
{ echo "origen,variante,recorrido,fps_reales,fotograma,giro_grados_s,psnr,psnr_repetir,sombra,sombra_repetir,mal_pct,mal_repetir_pct"; cat "$T"/{seguido,deprisa,giros}.csv; } > "$1"
