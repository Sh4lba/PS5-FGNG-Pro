#!/bin/bash
# empaqueta_app.sh - compila el prototipo independiente como aplicacion con su icono. No envia nada a ninguna consola.
#   v3 = 30 a 60 (PPSA99360)   v4 = 28 a 56 con VRR (PPSA99361)
# Uso:  source herramientas/entorno.sh; export PS5_PAYLOAD_SDK=... APP_BOILERPLATE=...
#       make prototipo-ps5 vrr-ps5 && herramientas/empaqueta_app.sh v3|v4      -> build/app/PPSA9936x/
# APP_BOILERPLATE es una copia de https://github.com/drakmor/ps5-native-app-boilerplate en el commit 470695e (GPL-3.0-or-later): de
# ahi salen la herramienta que convierte el ELF y la libc.prx de arranque, que es suya y no de Sony. ZLIB_RAIZ, si se pone, es una carpeta con
# zlib.h y libz.a; si no, se usa la del sistema, y el archivo comprimido puede no salir igual byte a byte.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${PS5_PAYLOAD_SDK:?falta PS5_PAYLOAD_SDK}" "${APP_BOILERPLATE:?falta APP_BOILERPLATE}"
S=$PS5_PAYLOAD_SDK
T=$APP_BOILERPLATE/tooling/native
H=build/app/herramienta
RUNTIME_SHA=e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036
case ${1:-} in
  v3) TITULO=PPSA99360 VERSION='"3 (aplicacion)"' GEN=build/prototipo-ps5/gen AJUSTES=prototipo/ps5/app DEFS=()
      FUENTES=(prototipo/ps5/*.c) ;;
  v4) TITULO=PPSA99361 VERSION='"4 (28 a 56 con VRR)"' GEN=build/vrr/gen AJUSTES=prototipo/vrr DEFS=(-DPROTOTIPO_VRR)
      FUENTES=(prototipo/ps5/{consola,gpu,pantalla,taller}.c prototipo/vrr/*.c) ;;
  *) sed -n 2,9p "$0"; exit 2 ;;
esac
ls "$GEN"/*.c > /dev/null 2>&1 || { echo "falta antes: make prototipo-ps5 vrr-ps5"; exit 1; }
APP=build/app/$TITULO B=build/app/obj-$TITULO
mkdir -p "$H" "$B" "$APP/sce_sys" "$APP/sce_module"

if [ ! -x "$H/ps5-native-tool" ]; then
  zlib=(-lz); [ -z "${ZLIB_RAIZ:-}" ] || zlib=(-I "$ZLIB_RAIZ" "$ZLIB_RAIZ/libz.a")
  ${CXX:-c++} -std=c++20 -O2 "$T"/{native_app_builder,self_container,elf_object,sce_module_writer}.cpp "${zlib[@]}" -o "$H/ps5-native-tool"
  ${CXX:-c++} -std=c++20 -O2 "$T/libc_builder.cpp" -o "$H/libc-builder"
fi
if [ ! -f "$H/libc.prx" ]; then
  "$H/libc-builder" "$T/runtime/api-surface.txt" "$T/runtime/imports.txt" "$H/libc.raw.elf"
  "$H/ps5-native-tool" self --sign --in "$H/libc.raw.elf" --out "$H/libc.prx"
fi
[ "$(shasum -a 256 "$H/libc.prx" | cut -c1-64)" = "$RUNTIME_SHA" ] || echo "aviso: libc.prx no es identica a la que publica su proyecto (otra zlib?)"

LIBS=(libkernel libSceLibcInternal libSceAgc libSceAgcDriver libSceVideoOut libSceSystemService)
OPCIONES=(-target x86_64-sie-ps5 -fvisibility-nodllstorageclass=default -isysroot "$S" -isystem "$S/target/include"
          -fno-stack-protector -fno-plt -femulated-tls -std=gnu11 -O2 -ffp-contract=off -Wall -Wextra -Werror
          -ffunction-sections -fdata-sections -DPROTOTIPO_APP ${DEFS[@]+"${DEFS[@]}"} "-DPROTOTIPO_VERSION=$VERSION")
objetos=()
for f in prototipo/ps5/app/arranque.c "${FUENTES[@]}" prototipo/enlaces.c prototipo/cuenta.c prototipo/plan.c gpu/ng_gpu_words.c "$GEN"/*.c; do
  o=$B/$(basename "$f" .c).o
  clang "${OPCIONES[@]}" -c -o "$o" "$f"
  objetos+=("$o")
done
stubs=() opciones=()
for l in "${LIBS[@]}"; do stubs+=("$S/target/lib/$l.so"); opciones+=(--stub "$S/target/lib/$l.so"); done
"$S/bin/prospero-lld" -T prototipo/ps5/app/aplicacion.ld --eh-frame-hdr --gc-sections --version-script "$T/app-symbols.map" -e _start \
  -o "$B/llvm-pie.elf" "${objetos[@]}" --as-needed "${stubs[@]}"
"$H/ps5-native-tool" link --in "$B/llvm-pie.elf" --out "$B/eboot.elf" "${opciones[@]}" \
  --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
python3 -I herramientas/revisar_ejecutable.py "$B/eboot.elf" "$B/llvm-pie.elf" # se para aqui si la consola lo rechazaria
"$H/ps5-native-tool" self --sign --in "$B/eboot.elf" --out "$APP/eboot.bin" --magic 0x1D3D154F
cp "$H/libc.prx" "$APP/sce_module/libc.prx"
cp "$AJUSTES/param.json" "$AJUSTES/icon0.png" "$APP/sce_sys/"
(cd "$APP" && find . -type f ! -name .DS_Store | sort | xargs shasum -a 256)
