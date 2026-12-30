#!/bin/bash
# emular_escala.sh - ejecuta en el emulador de rizin la pieza del escalador de FGNG (core/applystub.c, sin cambios) compilada para la consola
# (x86-64), con la direccion de datos que le pone la integracion. Casos: en espera (solo apunta las imagenes), generando (llama ademas al
# nucleo despues del juego, con el contexto del hilo), sin imagenes y sin entrada. Siempre: la funcion del juego, una vez, con sus seis
# argumentos, y su resultado de vuelta.
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-emular.XXXXXX")
cd "$T"
cat > stubs.s <<'S'
.globl _start
_start:
juego: # la funcion del escalador: guarda sus seis argumentos y la pila, y ensucia los registros que puede
 movabsq $0x5000, %rax
 addq $1, (%rax)
 movq %rdi, 0x100(%rax)
 movq %rsi, 0x108(%rax)
 movq %rdx, 0x110(%rax)
 movq %rcx, 0x118(%rax)
 movq %r8, 0x120(%rax)
 movq %r9, 0x128(%rax)
 movq %rsp, 0x130(%rax)
 movabsq $0x1122334455667788, %rax
 xorl %edi, %edi
 xorl %esi, %esi
 xorl %edx, %edx
 xorl %ecx, %ecx
 xorl %r8d, %r8d
 xorl %r9d, %r9d
 xorl %r10d, %r10d
 xorl %r11d, %r11d
 ret
.balign 0x80
despues: # (struct ng_apply *, contexto): cuantas veces habia pasado ya la del juego
 movabsq $0x5008, %rax
 addq $1, (%rax)
 movq %rdi, 0x140(%rax)
 movq %rsi, 0x148(%rax)
 movq %rsp, 0x150(%rax)
 movq -8(%rax), %rcx
 movq %rcx, 0x158(%rax)
 xorl %eax, %eax
 ret
S
clang --target=x86_64-unknown-none-elf -c stubs.s -o stubs.o
ld.lld -Ttext=0x4000 -o stubs.elf stubs.o && llvm-objcopy -O binary stubs.elf stubs.bin
cat > campos.c <<'S'
#include <stddef.h>
#include <stdio.h>
#include "common/ng_apply.h"
#define C(c) printf("%s=%zu\n", #c, offsetof(struct ng_apply, c));
int main(void)
{
    C(magic) C(fn_original) C(calls) C(seq) C(cut) C(cuts) C(fov) C(object) C(words_at) C(words) C(fn_after) C(busy) C(fov_read) C(lod_writes)
    printf("marca=%llu\ntotal=%zu\n", (unsigned long long)NG_APPLYSTUB_PLACEHOLDER, sizeof(struct ng_apply));
    return 0;
}
S
cc -std=gnu11 -I"$FGNG_PROYECTO" -o campos campos.c && ./campos > campos.txt
cat > emula.py <<'S'
import re, struct, subprocess, sys
C = dict((k, int(v)) for k, v in (l.split('=') for l in open('campos.txt')))
S = {n.split()[2]: int(n.split()[0], 16) for n in subprocess.run(['llvm-nm', 'stubs.elf'], capture_output=True, text=True, check=True).stdout.splitlines()}
PIEZA, DATOS, ENTRADA, CONTEXTO = 0x1000, 0x2000, 0x8000, 0x77001234
GUARDA = dict(rbx=0xb1, rbp=0xb2, r12=0xb3, r13=0xb4, r14=0xb5, r15=0xb6)
IMAGEN = {0: (0x00, 0x8400), 1: (0x08, 0x8800), 2: (0x28, 0x8c00)}  # color, profundidad y movimiento: su sitio en la entrada y su objeto
def palabras(k): return [0xa0000000 + (k << 8) + i for i in range(8)]
def emula(nombre, tercero=ENTRADA, despues=False, imagenes=(0, 1, 2), corte=0):
    m = bytearray(0x10000)
    b = open(sys.argv[1] + '/build/release/core/applystub.bin', 'rb').read()
    marca = struct.pack('<Q', C['marca'])
    assert b.count(marca) == 1 and len(b) <= 0x300
    m[PIEZA:PIEZA + len(b)] = b.replace(marca, struct.pack('<Q', DATOS))
    st = open('stubs.bin', 'rb').read(); m[0x4000:0x4000 + len(st)] = st
    q = lambda en, v: struct.pack_into('<Q', m, en, v)
    q(DATOS + C['fn_original'], S['juego'])
    q(DATOS + C['fn_after'], S['despues'] if despues else 0)
    for k in imagenes:
        en, objeto = IMAGEN[k]
        q(ENTRADA + en, objeto); q(objeto + 8, objeto + 0x100); q(objeto + 0x128, objeto + 0x200); q(objeto + 0x218, objeto + 0x300)
        struct.pack_into('<8I', m, objeto + 0x300, *palabras(k))
    m[ENTRADA + 0x3d] = corte
    q(0, 0x6028); q(0x6000, CONTEXTO)  # el puntero del hilo (fs:0) y, 0x28 antes, su contexto
    m[0x100] = 0xf4
    q(0x7f08, 0x100)
    open(nombre + '.bin', 'wb').write(m)
    args = (0x1111, 0x2222, tercero, 4, 5, 6)
    regs = dict(zip(('rdi', 'rsi', 'rdx', 'rcx', 'r8', 'r9'), args), rip=PIEZA, rsp=0x7f08, **GUARDA)
    g = ['e asm.arch=x86', 'e asm.bits=64', 'e io.cache=true', 'e scr.color=0', 'aei']
    g += ['ar %s=%#x' % r for r in regs.items()] + ['aesu 0x100'] + ['ar ' + r for r in ('rip', 'rsp', 'rax') + tuple(GUARDA)]
    g += ['p8 %d @ %#x' % (C['total'], DATOS), 'p8 1024 @ 0x5000']
    open(nombre + '.rz', 'w').write('\n'.join(g) + '\n')
    t = subprocess.run(['rizin', '-q', '-i', nombre + '.rz', nombre + '.bin'], capture_output=True, text=True).stdout
    r = dict((k, int(v, 16)) for k, v in re.findall(r'(r\w+) = 0x([0-9a-f]+)', t))
    sh, ex = [bytes.fromhex(x) for x in re.findall(r'^[0-9a-f]{64,}$', t, re.M)]
    n = lambda en: struct.unpack_from('<Q', ex, en - 0x5000)[0]
    c = lambda campo, f='<I': struct.unpack_from(f, sh, C[campo])
    assert (r['rip'], r['rsp'], r['rax']) == (0x100, 0x7f10, 0x1122334455667788), (nombre, r)
    assert all(r[k] == v for k, v in GUARDA.items()), (nombre, r)
    assert n(0x5000) == 1 and tuple(n(0x5100 + 8 * i) for i in range(6)) == args and n(0x5130) % 16 == 8, (nombre, n(0x5000), n(0x5130))
    assert c('calls', '<Q')[0] == 1 and c('busy')[0] == 0 and c('lod_writes', '<H')[0] == 0 and c('fov_read')[0] == 0
    return c, n
def apuntadas(c, cuales):
    for k in range(3):
        en = IMAGEN[k][1]
        esperado = (en, en + 0x300, tuple(palabras(k))) if k in cuales else (0, 0, (0,) * 8)
        assert (c('object', '<3Q')[k], c('words_at', '<3Q')[k], c('words', '<24I')[8 * k:8 * k + 8]) == esperado, k
    assert c('seq')[0] == 2
c, n = emula('espera')
apuntadas(c, (0, 1, 2)); assert n(0x5008) == 0
print('en espera: apunta las tres imagenes y no llama al nucleo')
c, n = emula('genera', despues=True, corte=1)
apuntadas(c, (0, 1, 2))
assert (n(0x5008), n(0x5148), n(0x5150), n(0x5160)) == (1, DATOS, CONTEXTO, 1) and n(0x5158) % 16 == 8 and c('cut')[0] == 1  # cuts no: rizin hace mal el sbb con memoria con que lo suma
print('generando: el nucleo entra una vez, despues del juego, con el contexto de su hilo')
c, n = emula('sin_movimiento', imagenes=(0, 1))
apuntadas(c, (0, 1))
print('sin imagen de movimiento: queda como no dada')
c, n = emula('sin_entrada', tercero=0)
assert c('seq')[0] == 0
print('sin entrada: solo pasa la llamada')
print('emulacion de la pieza del escalador: bien')
S
python3 -I emula.py "$FGNG_PROYECTO"
