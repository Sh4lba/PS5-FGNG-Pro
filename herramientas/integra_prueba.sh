#!/bin/bash
# compila y ejecuta una sola pasada de la integracion simulada: integra_prueba.sh <VER 0|1> <GPU ms>
cd "$(dirname "$0")/.." || exit 1
cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function \
  -include integra/recorte.h -DCP_EN_EL_MAC -Icore -o build/host/integra_ver tests/host/integra_test.c integra/{integra,conecta,medida,juicio,salida}.c \
  entrada/engancha.c entrada/nucleo.c compacto/lanza.c build/integra/nativo/*.o 2>&1 | grep -v "duplicate\|^ld: warning" | head -40
VER=$1 GPU=$2 build/host/integra_ver build/compacto/lanza.bin build/release/core/stub.bin build/integra/core/core.img build/release/core/applystub.bin
