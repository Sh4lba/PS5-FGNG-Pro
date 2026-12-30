#!/bin/bash
# medir_ruido.sh <salida.csv> : cuanto ahorra la version barata cuando la imagen tiene ruido (la escena del prototipo es mas limpia que un juego)
set -euo pipefail
P=$(cd "$(dirname "$0")/.." && pwd); G=$P/build/metal; t="3840 2160 2560 1440 28.06"; q="30 1 100 0"
echo "origen,ruido_de_255,variante,pixeles_por_el_atajo_pct,grupos_enteros_pct,coste_contra_fgng_pct,psnr,psnr_fgng,mal_pct,mal_fgng_pct" > "$1"
for r in 0 2 4 8; do
  export RUIDO=$r; f=$("$G/metal" "$G" fgng calidad $t 1 $q)
  for u in 8 16; do
    m=$("$G/metal" "$G" mapa$u mapa $t 1 $q | sed 's/[^0-9.,]//g; s/^\([0-9.]*\),32\(.*\)/\1,\2/')
    c=$("$G/metal" "$G" campo2atajo$u coste $t 10 $q | awk -F, '$4 != "todo" { a += $5; b += $6 } END { printf "%.0f", 100 * a / b }')
    v=$("$G/metal" "$G" campo2atajo$u calidad $t 1 $q)
    echo "simulado (coste en la GPU del Mac),$r,campo2atajo$u,$m,$c,$(cut -d, -f6 <<<"$v"),$(cut -d, -f6 <<<"$f"),$(cut -d, -f12 <<<"$v"),$(cut -d, -f12 <<<"$f")" >> "$1"
  done
done
