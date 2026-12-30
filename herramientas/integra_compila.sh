#!/bin/bash
# compila la prueba simulada de la integracion en build/host/integra_test, sin ejecutarla. Si no compila, borra la anterior: que no se use sin querer
cd "$(dirname "$0")/.." || exit 1
rm -f build/host/integra_test
cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=all -Wall -Wextra -Werror -Wno-unused-function \
  -include integra/recorte.h -DCP_EN_EL_MAC -Icore -o build/host/integra_test tests/host/integra_test.c integra/{integra,conecta,medida,juicio,salida}.c \
  entrada/engancha.c entrada/nucleo.c compacto/lanza.c build/integra/nativo/*.o 2>&1 | grep -v "duplicate\|^ld: warning"
test -x build/host/integra_test
