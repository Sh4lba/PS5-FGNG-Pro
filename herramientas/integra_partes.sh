#!/bin/bash
# para errores_a_proposito.py: las tres partes de la integracion simulada a la vez, en la copia que se le da, y fuera en cuanto una falla.
# Entera en un solo proceso tarda unos cuatro minutos, que es el limite de la herramienta. Uso: integra_partes.sh <copia>
cd "$1" || exit 2
rm -f parte0 parte1 parte2
for i in 0 1 2; do
  (PARTE=$i AL_PRIMERO=1 "$1/t" build/compacto/lanza.bin build/release/core/stub.bin build/integra/core/core.img build/release/core/applystub.bin \
     > "salida$i" 2>&1; echo $? > "parte$i.x"; mv "parte$i.x" "parte$i") &
done
for _ in $(seq 900); do
  hechas=0
  for i in 0 1 2; do
    test -f "parte$i" || continue
    hechas=$((hechas + 1))
    if test "$(cat "parte$i")" != 0; then grep -h "error:" "salida$i"; pkill -f "^$1/t "; exit 1; fi
  done
  test $hechas = 3 && exit 0
  sleep 0.25
done
pkill -f "^$1/t "
exit 1
