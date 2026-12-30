#!/bin/bash
# emular_compacto.sh - ejecuta en el emulador de rizin la pieza unica (compacto/lanza.c) compilada para la consola (x86-64),
# que este Mac no puede ejecutar. Casos: el registro de pantallas con todo concedido, el registro cuando se niega la memoria
# del nucleo, la reserva de video recortada, y otra reserva que no es la de video.
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-emular.XXXXXX")
cd "$T"
cat > stubs.s <<'S'
.globl _start
_start:
# cada funcion del sistema suma uno a su contador, desde 0x5000: asigna 0, pone 8, quita 0x10, devuelve 0x18, registra 0x20
asigna: # (desde, hasta, bytes, alineado, tipo, *fisica): se niega cuando su contador llega al numero de 0x5040
 movabsq $0x5000, %rax
 addq $1, (%rax)
 movq (%rax), %rcx
 cmpq 0x40(%rax), %rcx
 je niega
 movq %rdx, 0x48(%rax)
 movq %r8, 0x50(%rax)
 shlq $32, %rcx
 movq %rcx, (%r9)
 xorl %eax, %eax
 ret
niega: movl $0x80020023, %eax
 ret
.balign 0x80
pone: # (**en, bytes, permiso, modo, fisica, alineado)
 movabsq $0x5008, %rax
 addq $1, (%rax)
 movq (%rax), %rcx
 shlq $28, %rcx
 movq %rcx, (%rdi)
 movq %rdx, 0x50(%rax)
 xorl %eax, %eax
 ret
.balign 0x80
quita:
 movabsq $0x5010, %rax
 addq $1, (%rax)
 xorl %eax, %eax
 ret
.balign 0x80
devuelve:
 movabsq $0x5018, %rax
 addq $1, (%rax)
 xorl %eax, %eax
 ret
.balign 0x80
registra: # (pantalla, conjunto, primera, lista, cuantas, atributo, a7, a8): guarda cuantas y las dos primeras palabras de seis
 movabsq $0x5020, %rax
 addq $1, (%rax)
 movq %r8, 0x100(%rax)
 movq 0(%rcx), %r10
 movq %r10, 0x108(%rax)
 movq 0x20(%rcx), %r10
 movq %r10, 0x110(%rax)
 movq 0x40(%rcx), %r10
 movq %r10, 0x118(%rax)
 movq 0x60(%rcx), %r10
 movq %r10, 0x120(%rax)
 movq 0x80(%rcx), %r10
 movq %r10, 0x128(%rax)
 movq 0xa0(%rcx), %r10
 movq %r10, 0x130(%rax)
 movq 0xa8(%rcx), %r10
 movq %r10, 0x138(%rax)
 movq %rsp, 0x140(%rax)
 xorl %eax, %eax
 ret
.balign 0x80
reserva: # guarda los bytes pedidos y el sexto argumento
 movabsq $0x5300, %rax
 movq %rdx, (%rax)
 movq %r9, 8(%rax)
 xorl %eax, %eax
 ret
S
clang --target=x86_64-unknown-none-elf -c stubs.s -o stubs.o
ld.lld -Ttext=0x4000 -o stubs.elf stubs.o && llvm-objcopy -O binary stubs.elf stubs.bin
# las posiciones de los campos salen del propio encabezado, no de numeros escritos aqui
cat > campos.c <<'S'
#include <stddef.h>
#include <stdio.h>
#include "compacto/bloque.h"
#define L(c) printf("%s=%zu\n", #c, offsetof(struct ng_launch, c));
#define B(c) printf("%s=%zu\n", #c, offsetof(struct cp_bloque, c));
int main(void)
{
    L(magic) L(fn_register) L(fn_alloc_direct) L(fn_map_direct) L(fn_munmap) L(fn_release_direct) L(direct_end) L(block_bytes)
    L(blocks_want) L(display_want) L(blocks) L(take_rc) L(block_at) L(expanded) L(first_index) L(game_count)
    B(fn_reserva) B(reserva_min) B(reserva_max) B(recorte) B(nucleo_bytes) B(reservas) B(recortadas) B(nucleo_rc) B(nucleo_en)
    B(nucleo_fisica)
    printf("total=%zu\nCP_RECORTE=%llu\n", sizeof(struct cp_bloque), CP_RECORTE);
    return 0;
}
S
cc -std=gnu11 -I"$FGNG_PROYECTO" -o campos campos.c && ./campos > campos.txt
cat > emula.py <<'S'
import re, struct, subprocess, sys
C = dict((k, int(v)) for k, v in (l.split('=') for l in open('campos.txt')))
S = {n.split()[2]: int(n.split()[0], 16) for n in subprocess.run(['llvm-nm', 'stubs.elf'], capture_output=True, text=True, check=True).stdout.splitlines()}
PIEZA, BLOQUE, MIB = 0x1000, 0x2000, 1 << 20
GUARDA = dict(rbx=0xb1, rbp=0xb2, r12=0xb3, r13=0xb4, r14=0xb5, r15=0xb6)
def emula(nombre, entrada, args, pila=(), niega=0):
    m = bytearray(0x40000)
    b = bytearray(open(sys.argv[1] + '/build/compacto/lanza.bin', 'rb').read())
    marca = struct.pack('<Q', 0x5a5a4f544341505a)
    assert b.count(marca) == 2
    m[PIEZA:PIEZA + len(b)] = b.replace(marca, struct.pack('<Q', BLOQUE))
    st = open('stubs.bin', 'rb').read(); m[0x4000:0x4000 + len(st)] = st
    def q(c, v): m[BLOQUE + C[c]:BLOQUE + C[c] + 8] = struct.pack('<Q', v)
    def d(c, v): m[BLOQUE + C[c]:BLOQUE + C[c] + 4] = struct.pack('<I', v)
    q('fn_register', S['registra']); q('fn_alloc_direct', S['asigna']); q('fn_map_direct', S['pone'])
    q('fn_munmap', S['quita']); q('fn_release_direct', S['devuelve']); q('fn_reserva', S['reserva'])
    q('direct_end', 0x380000000); q('block_bytes', 33423360); d('blocks_want', 6); d('display_want', 4)
    q('reserva_min', 6000 * MIB); q('reserva_max', 6400 * MIB); q('recorte', C['CP_RECORTE']); q('nucleo_bytes', 0xc0000)
    m[0x5040:0x5048] = struct.pack('<Q', niega)
    m[0x6000:0x6040] = struct.pack('<8Q', 0x1111000, 1, 2, 3, 0x2222000, 4, 5, 6)   # las dos pantallas del juego
    m[0x6100:0x6140] = struct.pack('<8Q', *range(10, 18))                            # su atributo
    m[0x100] = 0xf4
    m[0x7f08:0x7f08 + 8 * (1 + len(pila))] = struct.pack('<%dQ' % (1 + len(pila)), 0x100, *pila)
    open(nombre + '.bin', 'wb').write(m)
    regs = dict(zip(('rdi', 'rsi', 'rdx', 'rcx', 'r8', 'r9'), args), rip=PIEZA + entrada, rsp=0x7f08, **GUARDA)
    lee = ('rip', 'rsp', 'rax') + tuple(GUARDA)
    g = ['e asm.arch=x86', 'e asm.bits=64', 'e io.cache=true', 'e scr.color=0', 'aei']
    g += ['ar %s=%#x' % r for r in regs.items()] + ['aesu 0x100'] + ['ar ' + r for r in lee]
    g += ['p8 %d @ %#x' % (C['total'], BLOQUE), 'p8 1024 @ 0x5000']
    open(nombre + '.rz', 'w').write('\n'.join(g) + '\n')
    t = subprocess.run(['rizin', '-q', '-i', nombre + '.rz', nombre + '.bin'], capture_output=True, text=True).stdout
    r = dict((k, int(v, 16)) for k, v in re.findall(r'(r\w+) = 0x([0-9a-f]+)', t))
    bl, ex = [bytes.fromhex(x) for x in re.findall(r'^[0-9a-f]{64,}$', t, re.M)]
    assert (r['rip'], r['rsp']) == (0x100, 0x7f10), (nombre, r)
    assert all(r[k] == v for k, v in GUARDA.items()), (nombre, r)
    return (r['rax'], lambda c, f='<Q': struct.unpack_from(f, bl, C[c])[0], lambda en: struct.unpack_from('<Q', ex, en - 0x5000)[0],
            struct.unpack_from('<6Q', bl, C['block_at']))
juego = (7, 0, 0, 0x6000, 2, 0x6100)
rax, b, n, at = emula('registro', 0, juego, (0, 0))
assert rax == 0 and b('blocks', '<I') == 6 and b('expanded', '<I') == 1 and b('first_index', '<I') == 2 and b('game_count', '<I') == 2
assert [n(0x5000 + 8 * i) for i in range(5)] == [7, 7, 0, 0, 1] and b('nucleo_en') == 7 << 28 and b('nucleo_fisica') == 7 << 32
assert (n(0x5048), n(0x5050), n(0x5058)) == (0xc0000, 0, 3)            # lo ultimo pedido: el nucleo, solo para la CPU
assert at == tuple(i << 28 for i in range(1, 7)) and n(0x5160) % 16 == 8  # y la pila, alineada
assert [n(0x5120 + 8 * i) for i in range(8)] == [6, 0x1111000, 0x2222000, at[0], at[1], at[4], at[5], 1]
print('registro: 2 pantallas del juego + 4 de FGNG; seis bloques y la memoria del nucleo')
rax, b, n, at = emula('sin-nucleo', 0, juego, (0, 0), niega=7)
assert rax == 0 and b('blocks', '<I') == 0 and b('expanded', '<I') == 0 and b('nucleo_en') == 0 and at == (0,) * 6
assert [n(0x5000 + 8 * i) for i in range(5)] == [7, 6, 6, 6, 1] and b('take_rc', '<I') == 0x80020023 == b('nucleo_rc', '<I')
assert n(0x5120) == 2 and n(0x5128) == 0x1111000
print('registro sin memoria para el nucleo: se devuelve todo y el juego registra sus 2 pantallas')
rax, b, n, at = emula('reserva', 8, (1, 2, 6236 * MIB, 4, 5, 0x66))
assert rax == 0 and n(0x5300) == 6236 * MIB - C['CP_RECORTE'] and n(0x5308) == 0x66 and b('reservas', '<I') == b('recortadas', '<I') == 1
rax, b, n, at = emula('otra', 8, (1, 2, 68 * MIB, 4, 5, 0x66))
assert rax == 0 and n(0x5300) == 68 * MIB and b('reservas', '<I') == 0
print(f"reserva de 6236 MiB: se piden {6236 - C['CP_RECORTE'] // MIB}; una de 68 MiB pasa igual")
print('emulacion de la pieza unica: bien')
S
python3 -I emula.py "$FGNG_PROYECTO"
