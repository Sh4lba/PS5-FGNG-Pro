#!/bin/bash
# pasa cada prueba en su propio proceso, seis a la vez; sale con 1 si falla alguna.   todas.sh [una]
cd "$(dirname "$0")" || exit 2
if [ $# = 1 ]; then
  t=$(perl -e 'alarm 50; exec @ARGV' python3 -W ignore prueba_vigilancia.py "Vigilancia.$1" 2>&1) && { echo "bien $1"; exit 0; }
  echo "MAL  $1"; echo "$t" | grep -aE "Error|Alarm|line [0-9]+, in test" | cut -c1-260 | tail -4; exit 1
fi
grep -o "def test_[a-z_0-9]*" prueba_vigilancia.py | cut -c5- | xargs -P 6 -n 1 bash "./$(basename "$0")"
