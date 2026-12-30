#!/bin/bash
# medir_espacio.sh - compila las piezas de FGNG con -Oz y la pieza unica, y escribe build/resultados/espacio/alternativas.csv
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-espacio.XXXXXX")
cd "$FGNG_PROYECTO"
make build/compacto/lanza.bin > /dev/null
F="--target=x86_64-unknown-none-elf -ffreestanding -fno-builtin -fno-stack-protector -fno-asynchronous-unwind-tables
   -fno-unwind-tables -fno-jump-tables -fPIC -mno-red-zone -mgeneral-regs-only -Oz"
for p in regstub:ng_regstub stub:ng_stub_flip applystub:ng_applystub sizestub:ng_sizestub; do
  s=${p%%:*}
  clang $F -c "core/$s.c" -o "$T/$s.o"
  ld.lld -T core/stub.ld -e "${p##*:}" -o "$T/$s.elf" "$T/$s.o"
  llvm-objcopy -O binary "$T/$s.elf" "$T/$s.oz.bin"
done
R=$(llvm-readelf -s -W build/compacto/lanza.elf | awk '$8 == "cp_reserva" { print $3 }')
cc -std=gnu11 -Wall -Wextra -Werror -I. -o "$T/espacio" herramientas/espacio_alternativas.c loader/place.c
mkdir -p build/resultados/espacio
"$T/espacio" build/release/core "$T" build/compacto/lanza.bin "$R" > build/resultados/espacio/alternativas.csv
column -s, -t build/resultados/espacio/alternativas.csv
