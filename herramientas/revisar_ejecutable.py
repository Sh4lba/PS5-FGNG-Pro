"""revisar_ejecutable.py: lo que el cargador de la PS5 exige a los bloques de un ejecutable de aplicacion.

Uso: python3 -I revisar_ejecutable.py eboot.elf [enlazado.elf]   (el ELF, no el eboot.bin empaquetado)
Con el ELF que salio del enlazador comprueba ademas que lo que queda en memoria es lo mismo, y las mismas correcciones.
Sale con 1 si algun bloque no cumple. La regla viene del registro de la consola, 29 de diciembre de 2026:
"segment #2 of eboot.bin is not page aligned ... align 16384 va 0x20000 offset 0x240f8".
"""
import struct
import sys

PAGE = 0x4000
LOAD = (1, 0x61000010)  # PT_LOAD y PT_SCE_RELRO
FIELDS = "<IIQQQQQQ"


def segments(data):
    if data[:4] != b"\x7fELF":
        raise SystemExit("no es un ELF")
    start = struct.unpack_from("<Q", data, 32)[0]
    count = struct.unpack_from("<H", data, 56)[0]
    return [struct.unpack_from(FIELDS, data, start + 56 * i) for i in range(count)]


def faults(data):
    found, last_end = [], 0
    for i, (kind, flags, offset, va, _, size, memory, align) in enumerate(segments(data)):
        if kind not in LOAD:
            continue
        told = f"bloque {i}: va {va:#x} posicion {offset:#x} tamano {size:#x} permisos {flags} alineado {align:#x}"
        if flags == 0:  # las tablas del sistema: basta con la misma posicion dentro de la pagina
            if va % PAGE != offset % PAGE:
                found.append(told + " <- posicion distinta dentro de la pagina")
            continue
        if va % PAGE or offset % PAGE:
            found.append(told + " <- no empieza en una pagina")
        if offset + size > len(data) or size > memory:
            found.append(told + " <- se sale del archivo o de su memoria")
        if va < last_end:
            found.append(told + " <- pisa el anterior")
        last_end = va + memory
    return found


def sections(data):
    start = struct.unpack_from("<Q", data, 40)[0]
    count, names = struct.unpack_from("<HH", data, 60)
    table = [struct.unpack_from("<IIQQQQIIQQ", data, start + 64 * i) for i in range(count)]
    text = table[names][4]
    return [(data[text + s[0]:data.index(b"\0", text + s[0])].decode(), s) for s in table]


def in_memory(data, va, size):
    """los bytes que el cargador pone en esa direccion, o None"""
    for kind, _, offset, at, _, stored, _, _ in segments(data):
        if kind == 1 and at <= va and va + size <= at + stored:
            return data[offset + va - at:offset + va - at + size]
    return None


def corrections(data):
    """(direccion, tipo, sumando) de cada correccion que hara el cargador"""
    dynamic = next(p for p in segments(data) if p[0] == 2)
    tags = dict(struct.unpack_from("<qQ", data, at) for at in range(dynamic[2] + dynamic[5] - 16, dynamic[2] - 1, -16))
    found = []
    for table, size in ((7, 8), (23, 2)):  # RELA y RELASZ, JMPREL y PLTRELSZ
        raw = in_memory(data, tags.get(table, 0), tags.get(size, 0)) if tags.get(size) else b""
        for at in range(0, len(raw), 24):
            place, info, addend = struct.unpack_from("<QQq", raw, at)
            found.append((place, info & 0xffffffff, addend))
    return sorted(found)


METADATA = (".dynamic", ".dynsym", ".dynstr", ".gnu.hash", ".hash")


def differences(data, linked):
    found = []
    for name, s in sections(linked):
        kind, flags, va, offset, size = s[1], s[2], s[3], s[4], s[5]
        if not flags & 2 or kind == 8 or not size or name in METADATA or name.startswith(".rela."):
            continue
        if in_memory(data, va, size) != linked[offset:offset + size]:
            found.append(f"{name}: en memoria ({va:#x}, {size:#x} bytes) no queda lo que salio del enlazador")
    ours, theirs = corrections(data), corrections(linked)
    lost = [c for c in theirs if c not in ours]
    if lost:
        found.append(f"correcciones del enlazador que faltan: {len(lost)} de {len(theirs)}, la primera en {lost[0][0]:#x}")
    kept = [s for name, s in sections(linked) if s[2] & 2 and name not in METADATA and not name.startswith(".rela.")]
    for place, _, _ in (c for c in ours if c not in theirs):  # las que anade el convertidor, para sus propias tablas
        if any(s[3] <= place < s[3] + s[5] for s in kept):
            found.append(f"correccion anadida en {place:#x}, encima de algo del programa")
    for place, _, _ in ours:
        if not any(p[0] == 1 and p[1] & 2 and p[3] <= place < p[3] + p[6] for p in segments(data)):
            found.append(f"correccion en {place:#x}, donde no se puede escribir")
    return found


def main():
    files = []
    for path in sys.argv[1:3]:
        with open(path, "rb") as source:
            files.append(source.read())
    if not files:
        raise SystemExit(__doc__)
    found = faults(files[0]) + (differences(*files) if len(files) == 2 else [])
    print(f"{sys.argv[1]}: {'MAL' if found else 'bien'}")
    for line in found:
        print("  " + line)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
