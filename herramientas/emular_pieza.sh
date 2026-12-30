#!/bin/bash
# emular_pieza.sh - ejecuta en el emulador de rizin la pieza de la prueba de arranque compilada para la consola (x86-64),
# que este Mac no puede ejecutar. Dos casos: el sistema concede la reserva recortada, y el sistema la niega.
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-emular.XXXXXX")
cd "$T"
cat > stubs.s <<'S'
.globl _start
_start:
# 0x0 alloc/ampr (salida en r9)
alloc: movabsq $0x5000, %rax
 movq (%rax), %rcx
 movq %rcx, (%r9)
 addq $0x10000, (%rax)
 movq %rdx, 0x10(%rax)
 xorl %eax, %eax
 ret
.balign 0x40
map: movabsq $0x5008, %rax
 movq (%rax), %rcx
 movq %rcx, (%rdi)
 addq $0x1000, (%rax)
 xorl %eax, %eax
 ret
.balign 0x40
nada: xorl %eax, %eax
 ret
.balign 0x40
niega: movl $0x80020023, %eax
 ret
S
clang --target=x86_64-unknown-none-elf -c stubs.s -o stubs.o
ld.lld -Ttext=0x4000 -o stubs.elf stubs.o && llvm-objcopy -O binary stubs.elf stubs.bin
cat > hace.py <<'S'
import struct,sys
# imagen plana: pieza 0x1000, bloque 0x2000, funciones 0x4000, contadores 0x5000, salida 0x5100, pila 0x6000-0x8000, bloques 0x20000..
P,modo=sys.argv[1],sys.argv[2]
m=bytearray(0x40000)
b=bytearray(open(P+'/build/arranque/pieza.bin','rb').read())
gi=2; g=0x2000+208+40*gi
i=b.index(struct.pack('<Q',0x5a5a41525247415a)); b[i:i+8]=struct.pack('<Q',g)
m[0x1000:0x1000+len(b)]=b
st=open('stubs.bin','rb').read(); m[0x4000:0x4000+len(st)]=st
MiB=1<<20
q=lambda o,v: m.__setitem__(slice(0x2000+o,0x2000+o+8),struct.pack('<Q',v))
q(0,0x4555514e41525241);q(8,6000*MiB);q(16,6400*MiB);q(24,256*MiB)
q(32,0x4000);q(40,0x4040);q(48,0x4080);q(56,0x4080);q(64,13654*MiB);q(72,0x1000)
orig=0x4000 if modo!='niega' else 0x40c0
m[g:g+40]=struct.pack('<QQQIIII',0x2000,orig,1,2,5,0,0)
m[0x5000:0x5010]=struct.pack('<QQ',0x1000000,0x20000)
# al volver, a un bucle en 0x100
m[0x100]=0xf4
m[0x7f00:0x7f08]=struct.pack('<Q',0x100)
open(modo+'.bin','wb').write(m)
S
for modo in normal niega; do
  python3 -I hace.py "$FGNG_PROYECTO" $modo
  cat > $modo.rz <<S
e asm.arch=x86
e asm.bits=64
e io.cache=true
e scr.color=0
aei
ar rip=0x1000
ar rsp=0x7f00
ar rdi=1
ar rsi=2
ar rdx=6538919936
ar rcx=4
ar r8=5
ar r9=0x5100
aesu 0x100
ar rip
ar rax
ar rsp
p8 200 @ 0x2050
p8 32 @ 0x2170
p8 8 @ 0x20000
p8 8 @ 0x25ff8
S
  rizin -q -i $modo.rz $modo.bin > $modo.txt 2>&1
done
python3 -I - <<'S'
import re, struct
MiB = 1 << 20
def caso(n):
    t = open(n + '.txt').read()
    reg = dict((k, int(v, 16)) for k, v in re.findall(r'(r\w+) = 0x([0-9a-f]+)', t))
    h = [bytes.fromhex(x) for x in re.findall(r'^[0-9a-f]{16,}$', t, re.M)]
    c = struct.unpack_from('<IIiIIiII', h[0]); p = struct.unpack('<QQQIi', h[1])
    print('%s: vuelve a %#x con la pila en %#x y respuesta %#x; reservas %d, recortadas %d, bloques %d; pide %d MiB, se piden %d'
          % (n, reg['rip'], reg['rsp'], reg['rax'], c[0], c[1], c[4], p[0] // MiB, p[1] // MiB))
    return reg, c, p, h
r, c, p, h = caso('normal')
assert (r['rip'], r['rsp'], r['rax']) == (0x100, 0x7f08, 0) and c == (1, 1, 0, 1, 6, 0, 1, 1)
assert p[0] == 6236 * MiB and p[1] == 5980 * MiB and h[2] != h[3] and any(h[2]) and any(h[3])
r, c, p, h = caso('niega')
assert (r['rip'], r['rsp'], r['rax']) == (0x100, 0x7f08, 0x80020023) and c[0] == 1 and c[1] == 0 and c[4] == 0
assert p[1] == 6236 * MiB and not any(h[2])
print('emulacion de la pieza: bien')
S
