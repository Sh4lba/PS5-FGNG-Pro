#!/bin/bash
# emular_entrada.sh - ejecuta en el emulador de rizin la pieza del cambio de imagen de FGNG (core/stub.c, sin cambios) compilada para
# la consola (x86-64), con la direccion que le pone la prueba de entrada. Casos: primera llamada (entra en el nucleo), nucleo en
# marcha, retirada con todo devuelto, retirada con la GPU ocupada, y nucleo que se niega a entrar.
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-emular.XXXXXX")
cd "$T"
cat > stubs.s <<'S'
.globl _start
_start:
# cada funcion suma uno a su contador, desde 0x5000
cambia: # la del juego: guarda sus seis argumentos y la pila
 movabsq $0x5000, %rax
 addq $1, (%rax)
 movq %rdi, 0x100(%rax)
 movq %rsi, 0x108(%rax)
 movq %rdx, 0x110(%rax)
 movq %rcx, 0x118(%rax)
 movq %r8, 0x120(%rax)
 movq %r9, 0x128(%rax)
 movq %rsp, 0x130(%rax)
 movl $42, %eax
 ret
.balign 0x80
nucleo: # (a..f): 0 = el cambio de imagen del juego tal cual
 movabsq $0x5008, %rax
 addq $1, (%rax)
 movq %rdx, 0x140(%rax)
 xorl %eax, %eax
 xorl %edi, %edi
 xorl %esi, %esi
 xorl %edx, %edx
 xorl %ecx, %ecx
 ret
.balign 0x80
quita: # (en, bytes)
 movabsq $0x5010, %rax
 addq $1, (%rax)
 movq (%rax), %rcx
 shlq $4, %rcx
 addq %rax, %rcx
 movq %rdi, 0x200(%rcx)
 movq %rsi, 0x208(%rcx)
 xorl %eax, %eax
 ret
.balign 0x80
devuelve: # (fisica, bytes)
 movabsq $0x5018, %rax
 addq $1, (%rax)
 movq (%rax), %rcx
 shlq $4, %rcx
 addq %rax, %rcx
 movq %rdi, 0x280(%rcx)
 movq %rsi, 0x288(%rcx)
 xorl %eax, %eax
 ret
.balign 0x80
entra: # (struct ng_shared *): contesta lo que haya en 0x5040
 movabsq $0x5020, %rax
 addq $1, (%rax)
 movq %rdi, 0x140(%rax)
 movq 0x20(%rax), %rax
 ret
S
clang --target=x86_64-unknown-none-elf -c stubs.s -o stubs.o
ld.lld -Ttext=0x4000 -o stubs.elf stubs.o && llvm-objcopy -O binary stubs.elf stubs.bin
cat > campos.c <<'S'
#include <stddef.h>
#include <stdio.h>
#include "entrada/bloque.h"
#define C(c) printf("%s=%zu\n", #c, offsetof(struct ng_shared, c));
#define N(n) printf("%s=%llu\n", #n, (unsigned long long)(n));
int main(void)
{
    C(magic) C(abi) C(state) C(stop) C(go) C(flips) C(fn_flip) C(core_flip) C(fn_munmap) C(fn_release_direct) C(region) C(region_phys)
    C(region_bytes) C(entry_offset) C(gpu_base) C(gpu_phys) C(gpu_bytes) C(gpu_busy) C(gpu_keep) C(released) C(release_rc) C(fail)
    C(detail) N(NG_ST_READY) N(NG_ST_RUNNING) N(NG_ST_STOPPED) N(NG_ST_FAILED) N(NG_FAIL_ENTRY) N(NG_STUB_PLACEHOLDER)
    printf("total=%zu\n", sizeof(struct ng_shared));
    return 0;
}
S
cc -std=gnu11 -I"$FGNG_PROYECTO" -o campos campos.c && ./campos > campos.txt
cat > emula.py <<'S'
import re, struct, subprocess, sys
C = dict((k, int(v)) for k, v in (l.split('=') for l in open('campos.txt')))
S = {n.split()[2]: int(n.split()[0], 16) for n in subprocess.run(['llvm-nm', 'stubs.elf'], capture_output=True, text=True, check=True).stdout.splitlines()}
PIEZA, DATOS = 0x1000, 0x2000
GUARDA = dict(rbx=0xb1, rbp=0xb2, r12=0xb3, r13=0xb4, r14=0xb5, r15=0xb6)
ARGS = (0x1111, 77, 1, 4, 5, 6)
def emula(nombre, contesta=0, **pon):
    m = bytearray(0x10000)
    b = open(sys.argv[1] + '/build/release/core/stub.bin', 'rb').read()
    marca = struct.pack('<Q', C['NG_STUB_PLACEHOLDER'])
    assert b.count(marca) == 1
    m[PIEZA:PIEZA + len(b)] = b.replace(marca, struct.pack('<Q', DATOS))
    st = open('stubs.bin', 'rb').read(); m[0x4000:0x4000 + len(st)] = st
    base = dict(fn_flip=(S['cambia'], 'Q'), fn_munmap=(S['quita'], 'Q'), fn_release_direct=(S['devuelve'], 'Q'),
                region=(S['entra'] - 0x40, 'Q'), entry_offset=(0x40, None), region_phys=(0x70000000, 'Q'), region_bytes=(0xc0000, 'Q'))
    for k, (v, t) in {**base, **pon}.items():
        t = t or ('I' if C['entry_offset'] % 8 else 'Q')
        struct.pack_into('<' + t, m, DATOS + C[k], v)
    struct.pack_into('<Q', m, 0x5040, contesta)
    m[0x100] = 0xf4
    struct.pack_into('<Q', m, 0x7f08, 0x100)
    open(nombre + '.bin', 'wb').write(m)
    regs = dict(zip(('rdi', 'rsi', 'rdx', 'rcx', 'r8', 'r9'), ARGS), rip=PIEZA, rsp=0x7f08, **GUARDA)
    g = ['e asm.arch=x86', 'e asm.bits=64', 'e io.cache=true', 'e scr.color=0', 'aei']
    g += ['ar %s=%#x' % r for r in regs.items()] + ['aesu 0x100'] + ['ar ' + r for r in ('rip', 'rsp', 'rax') + tuple(GUARDA)]
    g += ['p8 %d @ %#x' % (C['total'], DATOS), 'p8 1024 @ 0x5000']
    open(nombre + '.rz', 'w').write('\n'.join(g) + '\n')
    t = subprocess.run(['rizin', '-q', '-i', nombre + '.rz', nombre + '.bin'], capture_output=True, text=True).stdout
    r = dict((k, int(v, 16)) for k, v in re.findall(r'(r\w+) = 0x([0-9a-f]+)', t))
    sh, ex = [bytes.fromhex(x) for x in re.findall(r'^[0-9a-f]{64,}$', t, re.M)]
    n = lambda en: struct.unpack_from('<Q', ex, en - 0x5000)[0]
    # siempre: vuelve al juego, con los registros que hay que guardar, un cambio de imagen con los mismos seis argumentos y la pila alineada
    assert (r['rip'], r['rsp'], r['rax'] & 0xffffffff) == (0x100, 0x7f10, 42), (nombre, r)
    assert all(r[k] == v for k, v in GUARDA.items()), (nombre, r)
    assert n(0x5000) == 1 and tuple(n(0x5100 + 8 * i) for i in range(6)) == ARGS and n(0x5130) % 16 == 8, nombre
    return (lambda c, f='<I': struct.unpack_from(f, sh, C[c])[0]), n
I = lambda v: (v, 'I')
s, n = emula('entra', state=I(C['NG_ST_READY']))
assert s('state') == C['NG_ST_RUNNING'] and n(0x5020) == 1 and n(0x5160) == DATOS and n(0x5008) == 0 and s('flips', '<Q') == 1
print('primera llamada: entra en el nucleo con sus datos, y el cambio de imagen del juego sale igual')
s, n = emula('marcha', state=I(C['NG_ST_RUNNING']), core_flip=(S['nucleo'], 'Q'))
assert n(0x5008) == 1 and n(0x5148) == ARGS[2] and n(0x5010) == 0
print('en marcha: pasa por el nucleo y sale con los seis argumentos del juego')
gpu = dict(gpu_base=(0x200000000, 'Q'), gpu_phys=(0x60000000, 'Q'), gpu_bytes=(0x200000, 'Q'))
s, n = emula('retira', state=I(C['NG_ST_RUNNING']), stop=I(1), core_flip=(S['nucleo'], 'Q'), **gpu)
assert s('state') == C['NG_ST_STOPPED'] and s('core_flip', '<Q') == 0 and s('released') == 3 and n(0x5008) == 0 and (n(0x5010), n(0x5018)) == (2, 2)
assert (n(0x5220), n(0x5228), n(0x5230), n(0x5238)) == (0x200000000, 0x200000, S['entra'] - 0x40, 0xc0000)
assert (n(0x52a8), n(0x52b0), n(0x52b8), n(0x52c0)) == (0x60000000, 0x200000, 0x70000000, 0xc0000)
print('retirada: devuelve sus dos trozos de memoria, con su direccion y su tamano, y no vuelve a llamar al nucleo')
s, n = emula('ocupada', state=I(C['NG_ST_RUNNING']), stop=I(1), gpu_busy=I(1), core_flip=(S['nucleo'], 'Q'), **gpu)
assert s('state') == C['NG_ST_RUNNING'] and n(0x5008) == 1 and n(0x5010) == 0
print('retirada con la GPU ocupada: espera, sin devolver nada')
s, n = emula('fuera', state=I(C['NG_ST_STOPPED']), stop=I(1), **gpu)
assert (n(0x5008), n(0x5010), n(0x5018), n(0x5020)) == (0, 0, 0, 0) and s('state') == C['NG_ST_STOPPED']
print('retirada ya: solo pasa el cambio de imagen')
s, n = emula('negado', contesta=5, state=I(C['NG_ST_READY']))
assert s('state') == C['NG_ST_FAILED'] and s('fail') == C['NG_FAIL_ENTRY'] and s('detail', '<q') == 5
print('el nucleo se niega a entrar: queda anotado y el juego sigue')
print('emulacion de la pieza del cambio de imagen: bien')
S
python3 -I emula.py "$FGNG_PROYECTO"
