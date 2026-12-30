# entorno.sh - variables para compilar. Uso: source herramientas/entorno.sh
# LLVM 18 y no uno mas nuevo: con el 23 el enganche del cambio de imagen ocupa 2176 bytes y FGNG solo admite 2048.
# Las rutas son las de Homebrew en un Mac con Apple Silicon; si las tuyas son otras, pon LLVM_BIN y LLD_BIN antes.
# PS5_PAYLOAD_SDK lo pones tu: hace falta para los programas de consola, y tiene que conocer tu firmware.
FGNG_PROYECTO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
export FGNG_PROYECTO
LLVM_BIN=${LLVM_BIN:-/opt/homebrew/opt/llvm@18/bin}
export LLVM_CONFIG=${LLVM_CONFIG:-$LLVM_BIN/llvm-config}
export PATH="$LLVM_BIN:${LLD_BIN:-/opt/homebrew/opt/lld/bin}:$PATH"
