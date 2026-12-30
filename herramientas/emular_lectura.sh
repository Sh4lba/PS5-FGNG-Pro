#!/bin/bash
# emular_lectura.sh - ejecuta en el emulador de rizin la pieza de la lectura de imagenes compilada para la consola
# (x86-64), que este Mac no puede ejecutar. Comprueba que anota la llamada, que mira la lista de ordenes antes y despues de la funcion
# del juego y que esta la recibe intacta. Dos casos: con el contexto del hilo comprobado por el programa, y sin comprobar.
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-emular.XXXXXX")
cd "$T"
cat > stubs.s <<'S'
.globl _start
_start: # la funcion del juego: guarda sus ocho argumentos y la pila con la que llega
 movabsq $0x5000, %rax
 movq %rdi, (%rax)
 movq %rsi, 8(%rax)
 movq %rdx, 0x10(%rax)
 movq %rcx, 0x18(%rax)
 movq %r8, 0x20(%rax)
 movq %r9, 0x28(%rax)
 movq 8(%rsp), %r10
 movq %r10, 0x30(%rax)
 movq 0x10(%rsp), %r10
 movq %r10, 0x38(%rax)
 movq %rsp, 0x40(%rax)
 movabsq $0x2f610, %rax # la lista del contexto 0x1d000: la funcion avanza su puntero
 addq $0x500, 0x10(%rax)
 movl $0x1234, %eax
 ret
S
clang --target=x86_64-unknown-none-elf -c stubs.s -o stubs.o
ld.lld -Ttext=0x4000 -o stubs.elf stubs.o && llvm-objcopy -O binary stubs.elf stubs.bin
cat > campos.c <<'S'
#include <stddef.h>
#include <stdio.h>
#include "lectura/bloque.h"
#define G(c) printf("g_%s=%zu\n", #c, offsetof(struct lec_gancho, c));
#define N(c) printf("n_%s=%zu\n", #c, offsetof(struct lec_nota, c));
int main(void)
{
    G(original) G(notas) G(mascara) G(contexto) G(copia) G(comprobado) G(llamadas) G(miradas) G(bien) G(cambios)
    N(numero) N(contexto) N(arg) N(copia) N(reloj) N(mirada) N(lista)
    printf("gancho=%zu\nnota=%zu\n", sizeof(struct lec_gancho), sizeof(struct lec_nota));
    return 0;
}
S
cc -std=gnu11 -I"$FGNG_PROYECTO" -o campos campos.c && ./campos > campos.txt
cat > emula.py <<'S'
import re, struct, subprocess, sys
C = dict((k, int(v)) for k, v in (l.split('=') for l in open('campos.txt')))
# imagen plana: hilo 0x3000, pieza 0x1000, gancho 0x2000, notas 0x2400, funcion 0x4000, lo que recibe 0x5000, entrada 0x20000,
# contexto 0x1d000 con su lista en 0x2f610
HILO, PIEZA, GANCHO, NOTAS, CONTEXTO = 0x3000, 0x1000, 0x2000, 0x2400, 0x1d000
LISTA = CONTEXTO + 0x12610
lista = (0x700000, 0x740000, 0x701000, 0x73f000, 0x6fbc10, 0x99, 0x10)
GUARDA = dict(rbx=0xb1, rbp=0xb2, r12=0xb3, r13=0xb4, r14=0xb5, r15=0xb6)
arg = (0x11, 0x22, 0x20000, 0x44, 0x55, 0x66, 0x21000, 0x88)
for nombre, comprobado in (('comprobado', CONTEXTO), ('sin comprobar', 0)):
    m = bytearray(0x40000)
    def q(en, *v): m[en:en + 8 * len(v)] = struct.pack('<%dQ' % len(v), *v)
    def d(en, *v): m[en:en + 4 * len(v)] = struct.pack('<%dI' % len(v), *v)
    b = bytearray(open(sys.argv[1] + '/build/lectura/pieza.bin', 'rb').read())
    i = b.index(struct.pack('<Q', 0x5a5a4543544c415a)); b[i:i + 8] = struct.pack('<Q', GANCHO)
    m[PIEZA:PIEZA + len(b)] = b
    st = open('stubs.bin', 'rb').read(); m[0x4000:0x4000 + len(st)] = st
    q(GANCHO + C['g_original'], 0x4000); q(GANCHO + C['g_notas'], NOTAS)
    d(GANCHO + C['g_mascara'], 3); d(GANCHO + C['g_contexto'], 1); d(GANCHO + C['g_copia'], 2, 0x50, 6, 0x10)
    q(GANCHO + C['g_comprobado'], 0, comprobado); d(GANCHO + C['g_llamadas'], 9)
    q(0, HILO); q(HILO - 0x28, CONTEXTO); q(LISTA, *lista)   # el puntero de hilo en fs:0, el contexto a su lado, y la lista
    q(0x20000, *range(0x100, 0x110)); q(0x21000, *range(0x200, 0x210))
    m[0x100] = 0xf4
    q(0x7f08, 0x100, 0x21000, 0x88)                          # vuelta, y los argumentos septimo y octavo
    open('m.bin', 'wb').write(m)
    regs = dict(rip=PIEZA, rsp=0x7f08, rdi=arg[0], rsi=arg[1], rdx=arg[2], rcx=arg[3], r8=arg[4], r9=arg[5], **GUARDA)
    nota = NOTAS + C['nota'] * (9 & 3)
    g = ['e asm.arch=x86', 'e asm.bits=64', 'e io.cache=true', 'e scr.color=0', 'aei'] + ['ar %s=%#x' % r for r in regs.items()]
    g += ['aesu 0x100'] + ['ar ' + r for r in ('rip', 'rsp', 'rax') + tuple(GUARDA)]
    g += ['p8 72 @ 0x5000', 'p8 %d @ %#x' % (C['nota'], nota), 'p8 %d @ %#x' % (C['gancho'], GANCHO)]
    open('m.rz', 'w').write('\n'.join(g) + '\n')
    t = subprocess.run(['rizin', '-q', '-i', 'm.rz', 'm.bin'], capture_output=True, text=True).stdout
    r = dict((k, int(v, 16)) for k, v in re.findall(r'(r\w+) = 0x([0-9a-f]+)', t))
    recibe, n, gan = [bytes.fromhex(x) for x in re.findall(r'^[0-9a-f]{64,}$', t, re.M)]
    recibe = struct.unpack('<9Q', recibe)
    def N(c, cuantas): return struct.unpack_from('<%dQ' % cuantas, n, C['n_' + c])
    def G(c, cuantas=1): return struct.unpack_from('<%dI' % cuantas, gan, C['g_' + c])
    assert (r['rip'], r['rsp'], r['rax']) == (0x100, 0x7f10, 0x1234), r
    assert all(r[k] == v for k, v in GUARDA.items()), r
    assert recibe[:8] == arg and recibe[8] % 16 == 8, recibe  # la pila, alineada como en cualquier llamada
    assert N('numero', 1) == (10,) and N('contexto', 2) == (CONTEXTO,) * 2 and N('arg', 8) == arg
    assert N('copia', 24) == tuple(range(0x100, 0x10a)) + (0, 0) + (0x200, 0x201) + (0,) * 10
    si = comprobado != 0
    despues = lista[:2] + (lista[2] + 0x500,) + lista[3:]
    assert N('mirada', 2) == (int(si),) * 2 and N('lista', 14) == (lista + despues if si else (0,) * 14), [hex(x) for x in N('lista', 14)]
    assert G('llamadas') == (10,) and G('miradas', 2) == (int(si),) * 2 and G('cambios') == (0,) and G('bien', 2) == (int(si),) * 2
    print('contexto %s: la funcion recibe sus ocho argumentos; lista mirada %d, valida antes y despues %s' % (nombre, si, G('bien', 2)))
print('emulacion de la pieza de lectura: bien')
S
python3 -I emula.py "$FGNG_PROYECTO"
