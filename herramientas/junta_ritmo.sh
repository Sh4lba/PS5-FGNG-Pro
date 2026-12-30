#!/bin/bash
# junta_ritmo.sh <salida.csv> : los dos resultados de ritmo_vrr_test en una tabla. umbral_pct 110 = FGNG como esta; 102 = con el umbral en 1,02 refrescos y la comprobacion del orden en 0,25 ms.
set -euo pipefail
R=$(cd "$(dirname "$0")/../build/ritmo" && pwd)
{ head -1 "$R/110/ritmo.csv" | sed 's/^origen,/origen,umbral_pct,/'; for u in 110 102; do tail -n +2 "$R/$u/ritmo.csv" | sed "s/^simulado,/simulado,$u,/"; done; } > "$1"
