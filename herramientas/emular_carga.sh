#!/bin/bash
# emular_carga.sh - ejecuta en el emulador de rizin la pieza de carga/ compilada para la consola (x86-64): entra, pide su memoria de GPU, atiende tres cambios de imagen (sin carga, con carga y recogiendo) y se
# revisa palabra a palabra lo que deja en la lista del juego. El emulador se salta el reloj y el vaciado de cache, y no sabe mover
# 16 bytes de golpe (SSE): por eso el archivo exacto se comprueba en los dos primeros casos, y los cuatro se pasan con la misma
# pieza compilada sin SSE.
set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/entorno.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fgng-emular.XXXXXX")
cd "$T"
cat > stubs.s <<'S'
.globl _start
_start:
libre: # (0, fin, alinea, &en, &bytes): 400 MiB
 movq $0x40000000, (%rcx)
 movq $0x19000000, (%r8)
 xorl %eax, %eax
 ret
.balign 0x40
toma: # (0, fin, bytes, alinea, 0, &fisica)
 movq $0x40000000, (%r9)
 movq %rdx, 0x5000
 xorl %eax, %eax
 ret
.balign 0x40
mapa: # (&en, bytes, ...)
 movabsq $0x200000000, %rax
 movq %rax, (%rdi)
 xorl %eax, %eax
 ret
.balign 0x40
suelta:
 addq $1, 0x5008
 xorl %eax, %eax
 ret
.balign 0x40
hueco: # (cb, n): como sceAgcCbNop
 movq CB_UP(%rdi), %rax
 movl %esi, %ecx
 leaq (%rax,%rcx,4), %rdx
 movq %rdx, CB_UP(%rdi)
 ret
.balign 0x40
estado: # (pantalla, st)
 movq %rdi, 0x5010
 movq $0x123, (%rsi)
 movq $0x456, 0x10(%rsi)
 xorl %eax, %eax
 ret
.balign 0x40
sigue: # entre llamada y llamada: los casos, uno detras de otro
 jmp sigue
S
cat > campos.c <<'S'
#include <stddef.h>
#include <stdio.h>
#include "core/core.h"
#include "carga/bloque.h"
#define C(c) printf("%s=%zu\n", #c, offsetof(struct ng_shared, c));
#define D(c) printf("d_%s=%zu\n", #c, offsetof(struct car_datos, c));
#define F(c) printf("f_%s=%zu\n", #c, offsetof(struct car_fila, c));
#define N(n) printf("%s=%llu\n", #n, (unsigned long long)(n));
int main(void)
{
    C(magic) C(abi) C(state) C(stop) C(core_flip) C(fn_avail_direct) C(fn_alloc_direct) C(fn_map_direct) C(fn_release_direct) C(fn_cb_nop)
    C(fn_flip_status) C(direct_end) C(gpu_base) C(gpu_phys) C(gpu_bytes) C(gpu_busy) C(gpu_keep) C(capture_at) C(fail) C(detail)
    D(magia) D(fase) D(fija) D(error) D(enviadas) D(hechas) D(fila) F(numero) F(gpu_antes) F(gpu_despues) F(mostradas) F(mostrada_reloj)
    F(vueltas) F(sin_hacer) N(NG_ST_RUNNING) N(NG_SHARED_MAGIC) N(NG_ABI_VERSION) N(CAR_MAGIA) N(CAR_FIJA) N(CAR_LADO)
    printf("cb_up=%zu\ncb_down=%zu\ncb_bottom=%zu\nshared=%zu\nfila=%zu\n", offsetof(struct cb_head, up), offsetof(struct cb_head, down),
           offsetof(struct cb_head, bottom), sizeof(struct ng_shared), sizeof(struct car_fila));
    printf("n_hi=%zu\nn_cabeza=%zu\nn_codigo=%zu\n", offsetof(struct ngs_header, address32_hi), offsetof(struct ngs_header, header_bytes),
           offsetof(struct ngs_header, code_bytes));
    return 0;
}
S
cc -std=gnu11 -I"$FGNG_PROYECTO" -I"$FGNG_PROYECTO/core" -o campos campos.c && ./campos > campos.txt
sed -i '' "s/CB_UP/$(sed -n 's/^cb_up=//p' campos.txt)/" stubs.s
clang --target=x86_64-unknown-none-elf -c stubs.s -o stubs.o
ld.lld -Ttext=0x4000 -o stubs.elf stubs.o && llvm-objcopy -O binary stubs.elf stubs.bin
F="$FGNG_PROYECTO"
SIN_SSE=(clang --target=x86_64-unknown-none-elf -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-asynchronous-unwind-tables
         -fno-unwind-tables -fno-jump-tables -mno-sse -fPIE -fvisibility=hidden)
(cd "$F" && "${SIN_SSE[@]}" -c carga/pieza.c -o "$T/pieza.o" && "${SIN_SSE[@]}" -c gpu/ng_gpu_words.c -o "$T/palabras.o")
ld.lld -pie --no-dynamic-linker -z norelro -z notext --apply-dynamic-relocs -e ng_core_entry -T "$F/core/core.ld" -o pieza.elf pieza.o \
    palabras.o "$F/build/carga/shader.o"
llvm-objcopy -O binary pieza.elf pieza.whole
(cd "$F" && python3 -I tools/check_blob.py cut "$T/pieza.whole" "$T/pieza.img")
cat > emula.py <<'S'
import re, struct, subprocess, sys
DONDE, CASOS = sys.argv[1], int(sys.argv[2])
C = dict((k, int(v)) for k, v in (l.split('=') for l in open('campos.txt')))
S = {n.split()[2]: int(n.split()[0], 16) for n in subprocess.run(['llvm-nm', 'stubs.elf'], capture_output=True, text=True, check=True).stdout.splitlines()}
P = {n.split()[-1]: int(n.split()[0], 16) for n in subprocess.run(['llvm-nm', DONDE + '/pieza.elf'], capture_output=True, text=True, check=True).stdout.splitlines()}
# 0x100 parada, 0x2000 los datos de FGNG, 0x4000 funciones del sistema, 0x6000 la lista del juego, 0x8000 la pieza
# (por debajo de 0x10000: mas arriba el emulador calcula mal los saltos cortos)
IMG, SH, CB, LISTA, GPU, FIN = 0x8000, 0x2000, 0x5800, 0x6000, 0x200000000, 0x60000
GUARDA = dict(rbx=0xb1, rbp=0xb2, r12=0xb3, r13=0xb4, r14=0xb5, r15=0xb6)
img = open(DONDE + '/pieza.img', 'rb').read()
m = bytearray(FIN)
m[IMG:IMG + len(img)] = img
st = open('stubs.bin', 'rb').read(); m[0x4000:0x4000 + len(st)] = st
q = lambda en, v: struct.pack_into('<Q', m, en, v)
i = lambda en, v: struct.pack_into('<I', m, en, v)
q(SH + C['magic'], C['NG_SHARED_MAGIC']); i(SH + C['abi'], C['NG_ABI_VERSION']); i(SH + C['state'], C['NG_ST_RUNNING'])
q(SH + C['direct_end'], 0x355600000)
for campo, f in dict(fn_avail_direct='libre', fn_alloc_direct='toma', fn_map_direct='mapa', fn_release_direct='suelta', fn_cb_nop='hueco', fn_flip_status='estado').items():
    q(SH + C[campo], S[f])
q(CB + C['cb_bottom'], LISTA); q(CB + C['cb_up'], LISTA + 0x40); q(CB + C['cb_down'], LISTA + 0x1f00)
m[0x100] = 0xf4 # al volver se para aqui
open('todo.bin', 'wb').write(m)
DATOS = IMG + P['datos']
def llama(en, rdi, rsi):
    r = dict(rdi=rdi, rsi=rsi, rdx=1, rcx=4, r8=5, r9=6, rip=en, rsp=0x5ff08, **GUARDA)
    return ['ar %s=%#x' % x for x in r.items()] + ['wv8 0x100 @ 0x5ff08', 'aesu 0x100'] + ['echo MARCA_regs'] + ['ar ' + x for x in ('rip', 'rsp', 'rax') + tuple(GUARDA)]
def foto(nombre):
    return ['echo MARCA_' + nombre, 'p8 %d @ %#x' % (FIN, 0), 'echo MARCA_gpu', 'p8 0x9000 @ %#x' % GPU]
HECHO, RELOJ, TABLA = 0x140, 0x100, 0x200
hueco = lambda n: GPU + 0x1000 + n % 16 * 0x400
g = ['e asm.arch=x86', 'e asm.bits=64', 'e io.cache=true', 'e scr.color=0', 'on malloc://0x200000 %#x' % GPU, 'aei']
g += llama(IMG + P['ng_core_entry'], SH, 0) + foto('entra')
g += llama(IMG + P['cambio'], CB, 77) + foto('quieta')
g += ['wv8 1000 @ %#x' % (hueco(1) + RELOJ), 'wv8 1007 @ %#x' % (hueco(1) + RELOJ + 8), 'wv4 1 @ %#x' % (hueco(1) + HECHO)]
g += ['wv4 %d @ %#x' % (C['CAR_FIJA'], DATOS + C['d_fase']), 'wv4 1500 @ %#x' % (DATOS + C['d_fija'])]
g += llama(IMG + P['cambio'], CB, 77) + foto('carga')
g += ['wv8 2000 @ %#x' % (hueco(2) + RELOJ), 'wv8 2300 @ %#x' % (hueco(2) + RELOJ + 8), 'wv4 2 @ %#x' % (hueco(2) + HECHO)]
g += ['wv4 1 @ %#x' % (SH + C['stop'])] + llama(IMG + P['cambio'], CB, 77) + foto('retira')
open('todo.rz', 'w').write('\n'.join(g) + '\n')
t = subprocess.run(['rizin', '-q', '-i', 'todo.rz', 'todo.bin'], capture_output=True, text=True, timeout=60, stdin=subprocess.DEVNULL).stdout
fotos = {}
for r, nombre, mem, gpu in re.findall(r'MARCA_regs\n(.*?)MARCA_(\w+)\n([0-9a-f]+)\nMARCA_gpu\n([0-9a-f]+)', t, re.S):
    regs = dict((k, int(v, 16)) for k, v in re.findall(r'(r\w+) = 0x([0-9a-f]+)', r))
    assert (regs['rip'], regs['rsp'], regs['rax']) == (0x100, 0x5ff10, 0), (nombre, regs)
    assert all(regs[k] == v for k, v in GUARDA.items()), (nombre, regs)
    fotos[nombre] = bytes.fromhex(mem), bytes.fromhex(gpu)
assert list(fotos) == ['entra', 'quieta', 'carga', 'retira'], t[-2000:]
Q = lambda b, en: struct.unpack_from('<Q', b, en)[0]
I = lambda b, en: struct.unpack_from('<I', b, en)[0]
a, gpu = fotos['entra']
sh = P['car_shader'] + IMG
cabeza, codigo = I(a, sh + C['n_cabeza']), I(a, sh + C['n_codigo'])
assert I(a, SH + C['fail']) == 0 and Q(a, SH + C['core_flip']) == IMG + P['cambio'] and Q(a, SH + C['capture_at']) == DATOS
assert (Q(a, SH + C['gpu_base']), Q(a, SH + C['gpu_phys']), Q(a, SH + C['gpu_bytes']), Q(a, 0x5000)) == (GPU, 0x40000000, 0x200000, 0x200000)
assert Q(a, DATOS) == C['CAR_MAGIA'] and gpu[0x8000:0x8000 + codigo] == a[sh + cabeza:sh + cabeza + codigo]
print('entra: toma 2 MiB, copia el programa de la GPU entero y dice donde estan sus datos')
def ordenes(b, de, a):
    w = struct.unpack_from('<%dI' % ((a - de) // 4), b, de); k = 0; r = []
    while k < len(w):
        if w[k] == 0xffff1000: k += 1; continue
        assert w[k] >> 30 == 3, hex(w[k])
        n = (w[k] >> 16 & 0x3fff) + 1
        r.append((w[k] >> 8 & 0xff, w[k + 1:k + 1 + n])); k += 1 + n
    assert k == len(w)
    return r
def escribe(o):
    return o[1][2] | o[1][3] << 32, o[1][1] >> 29, o[1][4]
b, _ = fotos['quieta']
fin1 = Q(b, CB + C['cb_up'])
o = ordenes(b, LISTA + 0x40, fin1)
e = [escribe(x) for x in o if x[0] == 0x49]
assert not [x for x in o if x[0] == 0x15] and [x[:2] for x in e[:2]] == [(hueco(1) + RELOJ, 3), (hueco(1) + RELOJ + 8, 3)] and e[-1][0] == hueco(1) + HECHO and e[-1][2] == 1
assert Q(b, DATOS + C['d_enviadas']) == 1 and Q(b, DATOS + C['d_hechas']) == 0 and I(b, SH + C['gpu_busy']) == 1 and Q(b, 0x5010) == 77
print('sin carga: dos horas y un aviso, en su propio hueco')
if CASOS == 2:
    sys.exit()
c, gpu = fotos['carga']
o = ordenes(c, fin1, Q(c, CB + C['cb_up']))
regs = {}
for x in o:
    if x[0] == 0x76:
        for k, v in enumerate(x[1][1:]): regs[0xb000 + (x[1][0] + k) * 4] = v
lanza = [x[1] for x in o if x[0] == 0x15]
e = [escribe(x) for x in o if x[0] == 0x49]
assert len(lanza) == 1 and lanza[0][:3] == (64, 64, 1), lanza
assert (regs[0xb834] << 32 | regs[0xb830]) << 8 == GPU + 0x8000, hex(regs[0xb830])
assert (hueco(2) + TABLA) & 0xffffffff in [v for k, v in regs.items() if 0xb900 <= k < 0xb940]
assert e[0][:2] == (hueco(2) + RELOJ, 3) and (hueco(2) + RELOJ + 8, 3) in [x[:2] for x in e] and e[-1][0] == hueco(2) + HECHO and e[-1][2] == 2
assert [k for k, x in enumerate(o) if x[0] == 0x15][0] < [k for k, x in enumerate(o) if x[0] == 0x49 and escribe(x)[0] == hueco(2) + RELOJ + 8][0]
B = hueco(2) - GPU
assert 1500 in struct.unpack_from('<64I', gpu, B) and struct.unpack_from('<64I', gpu, B).count(C['CAR_LADO']) >= 3
f = DATOS + C['d_fila']
assert (Q(c, f + C['f_numero']), Q(c, f + C['f_gpu_antes']), Q(c, f + C['f_gpu_despues']), Q(c, f + C['f_mostradas']), Q(c, f + C['f_mostrada_reloj'])) == (1, 1000, 1007, 0x123, 0x456)
print('con carga: un solo trabajo de 64 x 64 grupos, con su programa, su tabla y 1500 vueltas, entre las dos horas; y la fila 1, bien')
d, _ = fotos['retira']
f += C['fila']
assert Q(d, CB + C['cb_up']) == Q(c, CB + C['cb_up']) and I(d, SH + C['gpu_busy']) == 0 and Q(d, DATOS + C['d_hechas']) == 2
assert (Q(d, f + C['f_numero']), Q(d, f + C['f_gpu_antes']), Q(d, f + C['f_gpu_despues']), I(d, f + C['f_vueltas']), I(d, f + C['f_sin_hacer'])) == (2, 2000, 2300, 1500, 64)
print('retirada: recoge lo pendiente, no pide nada mas y dice que la GPU ya no usa su memoria')
# fuera de lo suyo no ha escrito nada: la lista del juego por debajo, y el resto de la memoria
assert d[LISTA:LISTA + 0x40] == bytes(m[LISTA:LISTA + 0x40]) and d[0x4000:0x4000 + len(st)] == st and Q(d, 0x5008) == 0
print('emulacion de la pieza de carga: bien')
S
echo "== el archivo exacto de la consola"; python3 -I emula.py "$F/build/carga" 2
echo "== sin SSE"; python3 -I emula.py "$T" 4
