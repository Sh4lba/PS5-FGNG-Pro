"""leer_cabeceras.py: lo que un ejecutable o un paquete de PS5 deja leer sin descifrar nada. Solo lee.

Uso: python3 -I leer_cabeceras.py eboot.bin [otro.prx ...]
De un ejecutable: los bloques del contenedor (cifrado, comprimido), la cabecera ELF y sus segmentos, y cuanto parece
azar el contenido de cada bloque. No descifra, no escribe y no guarda contenido del juego.
"""
import math
import os
import struct
import sys

SAMPLE = 1 << 20
NAMES = {1: "LOAD", 2: "DYNAMIC", 3: "INTERP", 4: "NOTE", 7: "TLS", 0x61000000: "SCE_DYNLIBDATA", 0x61000001: "SCE_PROCPARAM",
         0x61000002: "SCE_MODULEPARAM", 0x61000010: "SCE_RELRO", 0x6474e550: "EH_FRAME", 0x6474e552: "RELRO",
         0x6fffff00: "SCE_COMMENT", 0x6fffff01: "SCE_LIBVERSION"}


def entropy(data):
    """bits por byte: 8 es azar puro (cifrado), el codigo x86 suele dar entre 5,5 y 6,8"""
    if not data:
        return 0.0
    counts = [0] * 256
    for b in data:
        counts[b] += 1
    return -sum(c / len(data) * math.log2(c / len(data)) for c in counts if c)


def executable(path):
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        head = f.read(0x4000)
        magic, version, mode, endian, attributes, key, header, meta, told, count, flags = struct.unpack_from("<4s4BIHHQHH", head)
        print(f"{path}\n  magia {magic.hex()} tipo {key:#x} cabecera {header:#x} metadatos {meta:#x} tamano dicho {told} real {size}")
        blocks = [struct.unpack_from("<QQQQ", head, 0x20 + 32 * i) for i in range(count)]
        at = 0x20 + 32 * count
        if head[at:at + 4] != b"\x7fELF":
            print("  la cabecera ELF no esta a la vista")
            return
        entry, table = struct.unpack_from("<QQ", head, at + 24)
        number = struct.unpack_from("<H", head, at + 56)[0]
        segments = [struct.unpack_from("<IIQQQQQQ", head, at + table + 56 * i) for i in range(number)]
        print(f"  ELF a la vista: entrada {entry:#x}, {number} segmentos")
        for i, (kind, access, offset, va, _, stored, memory, align) in enumerate(segments):
            print(f"  {i:2} {NAMES.get(kind, hex(kind)):15} permisos {access} dir {va:#011x}-{va + memory:#011x} en archivo {stored:#x} alineado {align:#x}")
        for i, (props, offset, stored, memory) in enumerate(blocks):
            f.seek(offset)
            bits = entropy(f.read(min(stored, SAMPLE)))
            print(f"  bloque {i:2} segmento {props >> 20 & 0xfff:3} cifrado {props >> 1 & 1} firmado {props >> 2 & 1} comprimido {props >> 3 & 1} "
                  f"datos {props >> 11 & 1} {stored:#x}->{memory:#x} azar {bits:.3f}")


for name in sys.argv[1:]:
    executable(name)
