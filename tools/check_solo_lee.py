"""check_solo_lee.py - que un programa de consola no pueda escribir en otro proceso.
SPDX-License-Identifier: GPL-3.0-or-later

  check_solo_lee.py <programa.elf> <carpeta de su codigo>

Mira dos cosas: que el codigo no nombre ninguna de las funciones de PROHIBIDAS, y que en el programa enlazado ninguna
instruccion de las funciones propias llame a ellas (el SDK las trae juntas en un archivo, asi que pueden estar dentro sin
que nadie las use)."""
import pathlib
import re
import subprocess
import sys

PROHIBIDAS = re.compile(
    r"\b(mdbg_(copyin|set\w+)|kernel_(mprotect|set_vmem_protection|proc_copyin|proc_set\w+|copyin|set\w+)|ptrace|"
    r"sceKernel\w*Protect|mprotect|PT_\w+|SIGSTOP|SIGKILL|SIGTERM|system|execve?|posix_spawn|unlink|rename|remove)\s*\(")
PROPIAS = re.compile(r"^(main|cro_\w+|seg_\w+|notas_nuevas|cuentas|parte|afina|mejora_sin_leer|di|basta|reloj|fila|por_segundo|tiempo_de|leer|mapa|abierto|ahora\w*|esperar_us|linea|fotograma|mirada|al_archivo|guarda|sigue|"
                     r"una_\w+|hilos\w*|donde|numero_de|senala_\w+|comprueba|recorre|todos|zona_desde|vueltas|prueba|baraja|espera_marca|mira\w*|busca\w*|es_el_juego|lista|avisa|ritmo|anomalia|informa|resume|cierra_foto|suma)$")


def en_el_codigo(carpeta):
    malas = []
    for f in sorted(pathlib.Path(carpeta).glob("*.[ch]")):
        sin_notas = re.sub(r"/\*.*?\*/|//[^\n]*", "", f.read_text(), flags=re.S)
        malas += [f"{f}: {m.group(0)}" for m in PROHIBIDAS.finditer(sin_notas)]
        malas += [f"{f}: kill con una senal" for m in re.finditer(r"\bkill\s*\(([^;]*?),\s*([^)]+)\)", sin_notas)
                  if m.group(2).strip() != "0"]
    return malas


def en_el_programa(elf):
    texto = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", elf], capture_output=True, text=True, check=True).stdout
    malas, funcion, vistas = [], "", 0
    for linea in texto.splitlines():
        cabeza = re.match(r"^[0-9a-f]+ <([^>]+)>:", linea)
        if cabeza:
            funcion = cabeza.group(1)
            vistas += bool(PROPIAS.match(funcion))
            continue
        destino = re.search(r"\b(?:call|jmp)q?\s.*<([^>+]+)>", linea)
        if destino and PROPIAS.match(funcion) and PROHIBIDAS.match(destino.group(1) + "("):
            malas.append(f"{funcion} llama a {destino.group(1)}")
    if not vistas:
        malas.append("no se reconoce ninguna funcion propia: el programa no lleva nombres")
    return malas


def main():
    malas = en_el_codigo(sys.argv[2]) + en_el_programa(sys.argv[1])
    for m in malas:
        print("check_solo_lee:", m)
    print("check_solo_lee:", "FALLOS" if malas else "solo lee")
    return bool(malas)


if __name__ == "__main__":
    sys.exit(main())
