"""nucleo_nativo.py - prepara el nucleo de FGNG (core/) y su pieza del cambio de imagen para compilarlos en este
ordenador, y ejecutarlos contra un juego y una GPU simulados. SPDX-License-Identifier: GPL-3.0-or-later

  nucleo_nativo.py <carpeta de salida> [integra]

Con `integra` prepara tambien la pieza del escalador, y las esperas del nucleo dejan pasar el tiempo de la prueba.

Solo cambia lo que es del procesador de la consola: las instrucciones de cache y de reloj, y como se coloca la imagen en
memoria. Cada cambio se busca con su texto exacto y un numero fijo de veces: si FGNG cambia, esto falla en vez de seguir."""
import pathlib
import re
import sys

COMUNES = [('__asm__ volatile("pause");', ";"), ('__asm__ volatile("mfence" : : : "memory");', "__sync_synchronize();")]
CAMBIOS = {
    "util.c": [
        ('__asm__ volatile("clflush (%0)" : : "r"(p) : "memory");', "(void)p;", 1),
        ('__asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));',
         "{ extern uint64_t reloj_de_prueba; lo = (uint32_t)reloj_de_prueba, hi = (uint32_t)(reloj_de_prueba >> 32); }", 1),
    ],
    # el enlazador de este ordenador ya coloca la imagen; en la consola lo hace el propio nucleo
    "entry.c": [("    relocate();\n", "", 1)],
    "stub.c": [
        ('__asm__ volatile("movabsq $0x5a5a474e31465a5a, %0" : "=r"(p));',
         "{ extern uint64_t giro_datos_de_prueba; p = giro_datos_de_prueba; }", 1),
        ('__attribute__((section(".text.entry"), used))', "", 1),
        # la imagen que hay en la memoria del juego es de otro procesador: la prueba la comprueba y llama a la de aqui
        ("((entry_fn)(uintptr_t)(s->region + s->entry_offset))(s)", "entra_de_prueba(s->region + s->entry_offset, s)", 1),
        ("typedef int (*entry_fn)(struct ng_shared *);", "int entra_de_prueba(uint64_t en, struct ng_shared *s);", 1),
    ],
}


# la pieza del escalador: la direccion de sus datos y el puntero del hilo del juego los pone la prueba
ESCALADOR = [
    ('__asm__ volatile("movabsq $0x5a5a474e3341505a, %0" : "=r"(p));', "{ extern uint64_t escala_datos_de_prueba; p = escala_datos_de_prueba; }", 1),
    ('__attribute__((section(".text.entry"), used))', "", 1),
    ('__asm__ volatile("movq %%fs:0, %0" : "=r"(self));', "{ extern uint64_t hilo_de_prueba; self = hilo_de_prueba; }", 1),
    ("((apply_fn)p->fn_original)(a, b, c, d, e, f);", "escalador_de_prueba(p->fn_original, a, b, c, d, e, f);", 1),
    ("typedef uint64_t (*apply_fn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);",
     "uint64_t escalador_de_prueba(uint64_t en, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);", 1),
]
ESPERA = ('__asm__ volatile("pause");', "{ extern void pausa_de_prueba(void); pausa_de_prueba(); }")


def cambia(nombre, texto):
    for de, a, veces in CAMBIOS.get(nombre, []):
        if texto.count(de) != veces:
            sys.exit(f"nucleo_nativo: {nombre}: {de!r} aparece {texto.count(de)} veces, no {veces}")
        texto = texto.replace(de, a)
    if nombre == "entry.c":
        texto, n = re.subn(r"static void relocate\(void\)\n\{.*?\n\}\n", "", texto, flags=re.S)
        if n != 1:
            sys.exit("nucleo_nativo: entry.c: no encuentro relocate()")
    for de, a in COMUNES:
        texto = texto.replace(de, a)
    quedan = [m for m in re.findall(r'__asm__ volatile\("([^"]*)"', texto) if m]
    if quedan:
        sys.exit(f"nucleo_nativo: {nombre}: queda ensamblador de la consola: {quedan}")
    return texto


def datos(texto):
    """los archivos que lleva dentro, en el formato de este ordenador. Se pueden cambiar: la prueba les pone la ventana"""
    texto = re.sub(r'\.section \.note\.GNU-stack.*', "", texto)
    texto = re.sub(r'\.section \.rodata\.\w+, "a"', ".section __DATA,__archivos", texto)
    texto = re.sub(r"\.globl (\w+)", r".globl _\1", texto)
    texto = re.sub(r"\.hidden (\w+)", r".private_extern _\1", texto)
    return re.sub(r"^(\w+):$", r"_\1:", texto, flags=re.M)


def main():
    salida = pathlib.Path(sys.argv[1])
    salida.mkdir(parents=True, exist_ok=True)
    fuera = {"applystub.c", "padstub.c", "regstub.c", "sizestub.c"} # las otras piezas: esta prueba no las usa
    if sys.argv[2:] == ["integra"]:
        fuera.remove("applystub.c")
        CAMBIOS["applystub.c"] = ESCALADOR
        COMUNES[0] = ESPERA
    for f in sorted(pathlib.Path("core").glob("*.c")):
        if f.name not in fuera:
            (salida / f.name).write_text(cambia(f.name, f.read_text()))
    for n in ("blobs.S", "blobs_fsr3.S"):
        (salida / n).write_text(datos(pathlib.Path("core", n).read_text()))


main()
