#!/bin/bash
# ejecuta casos sueltos de la integracion simulada, a la vez: integra_casos.sh "menu en medio" "niega" ...
cd "$(dirname "$0")/.." || exit 1
n=0
for c in "$@"; do
  CASO="$c" build/host/integra_test build/compacto/lanza.bin build/release/core/stub.bin build/integra/core/core.img \
    build/release/core/applystub.bin > "build/host/caso$n.txt" 2>&1 &
  n=$((n + 1))
done
wait
for i in $(seq 0 $((n - 1))); do cat "build/host/caso$i.txt"; done
