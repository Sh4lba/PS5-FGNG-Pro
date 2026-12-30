#!/bin/bash
# medir_parpadeo.sh <salida.csv> : cuanto cambia el error de un fotograma generado al siguiente, 20 seguidos de cada recorrido, en la GPU del Mac
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); G=$P/build/metal; T=$(mktemp -d)
for r in seguido deprisa giros; do
  ( for v in fgng campo2atajo16; do "$G/metal" "$G" $v parpadeo 3840 2160 2560 1440 28.06 $r 30 1 21; done | sed 's/^/Mac,/' > "$T/$r.csv" ) & eval "id_$r=$!"
done
for r in seguido deprisa giros; do eval "wait \$id_$r"; done
{ echo "origen,variante,recorrido,fps_reales,fotograma,cambio_del_error,pixeles_que_cambian_mucho_pct"; cat "$T"/{seguido,deprisa,giros}.csv; } > "$1"
