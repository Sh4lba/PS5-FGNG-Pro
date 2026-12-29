#!/usr/bin/env python3
# glsl2msl.py - una pasada de FGNG (GLSL) como programa de Metal, para medirla en la GPU de este Mac. SPDX-License-Identifier: GPL-3.0-or-later
#
#   glsl2msl.py <shader.comp> <nombre> <salida.metal> [-DNOMBRE[=VALOR] ...] [-I<carpeta> ...]
#
# Como tools/glsl2cpp.py (usa sus funciones): el texto del shader no se toca salvo por reglas fijas. Todo queda dentro de una estructura,
# porque Metal no admite variables globales. Los enlaces van en orden: bloques y buferes por un lado, imagenes por otro; la primera linea
# de la salida los nombra, y el programa que lo ejecuta los busca ahi.
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from glsl2cpp import braces_for_array_constructors, inline, strip_comments  # noqa: E402

CABEZA = r"""
#include <metal_stdlib>
using namespace metal;
typedef float2 vec2; typedef float3 vec3; typedef float4 vec4; typedef int2 ivec2; typedef int3 ivec3; typedef int4 ivec4;
typedef uint2 uvec2; typedef uint3 uvec3; typedef uint4 uvec4; typedef bool2 bvec2; typedef bool3 bvec3; typedef bool4 bvec4;
typedef texture2d<float, access::sample> sampler2D; typedef texture2d<float, access::write> image2D;
constexpr sampler ng_filtro(filter::linear, address::clamp_to_edge, coord::normalized);
#define floatBitsToUint(x) as_type<uint>(float(x))
#define uintBitsToFloat(x) as_type<float>(uint(x))
#define atomicMax(m, v) atomic_fetch_max_explicit((device atomic_uint *)&(m), (v), memory_order_relaxed)
#define atomicAdd(m, v) atomic_fetch_add_explicit((device atomic_uint *)&(m), (v), memory_order_relaxed)
#define bitCount(x) popcount(x)
template <typename T> static auto lessThan(T a, T b) { return a < b; }
template <typename T> static auto lessThanEqual(T a, T b) { return a <= b; }
template <typename T> static auto greaterThan(T a, T b) { return a > b; }
template <typename T> static auto greaterThanEqual(T a, T b) { return a >= b; }
template <typename T> static auto equal(T a, T b) { return a == b; }
template <typename T> static auto notEqual(T a, T b) { return a != b; }
static uint packHalf2x16(float2 v) { return as_type<uint>(half2(v)); }
static float2 unpackHalf2x16(uint u) { return float2(as_type<half2>(u)); }
static float4 texelFetch(sampler2D s, int2 p, int) { return s.read(uint2(clamp(p, int2(0), int2(s.get_width(), s.get_height()) - 1))); }
static float4 textureLod(sampler2D s, float2 uv, float) { return s.sample(ng_filtro, uv, level(0)); }
static int2 textureSize(sampler2D s, int) { return int2(s.get_width(), s.get_height()); }
static void imageStore(image2D d, int2 p, float4 v) { d.write(v, uint2(p)); }
static int2 imageSize(image2D d) { return int2(d.get_width(), d.get_height()); }
"""


def saca_constantes(src):
    """las constantes de fuera de toda llave, al principio: `const T N = ...;` -> `constant T N = ...;`"""
    fuera, dentro, nivel, i = [], [], 0, 0
    pat = re.compile(r"const\s+(\w+)\s+(\w+\s*(?:\[\s*\d*\s*\])?)\s*=")
    inicio = True
    while i < len(src):
        c = src[i]
        if nivel == 0 and inicio:
            m = pat.match(src, i)
            if m:
                fin = src.index(";", i)
                dentro.append("constant %s %s =%s;\n" % (m.group(1), m.group(2), src[m.end():fin]))
                fuera.append("\n" * src[i:fin].count("\n"))
                i = fin + 1
                continue
        nivel += {"{": 1, "}": -1, "(": 1, ")": -1}.get(c, 0)
        inicio = c in ";}\n \t" if not c.isspace() else inicio
        fuera.append(c)
        i += 1
    return "".join(dentro), "".join(fuera)


def con_llaves(src, tipo):
    i = 0
    while m := re.compile(r"\b%s\s*\(" % tipo).search(src, i):
        nivel, j = 1, m.end()
        while nivel:
            nivel += {"(": 1, ")": -1}.get(src[j], 0)
            j += 1
        src = src[:m.end() - 1] + "{" + src[m.end():j - 1] + "}" + src[j:]
        i = m.end()
    return src


def preprocesa(src, defines):
    """solo #if/#ifdef de fuera: lo hace el propio cc, sin tocar nada mas"""
    import subprocess
    r = subprocess.run(["cc", "-E", "-P", "-x", "c", "-", *defines], input=src, capture_output=True, text=True)
    if r.returncode:
        sys.exit("glsl2msl: " + r.stderr)
    return r.stdout


def main():
    ruta, nombre, salida = sys.argv[1:4]
    defines = [a for a in sys.argv[4:] if a.startswith("-D")]
    aqui = os.path.dirname(os.path.abspath(ruta))
    dirs = [aqui, os.path.join(aqui, "..", "common")] + [a[2:] for a in sys.argv[4:] if a.startswith("-I")]
    src = preprocesa(strip_comments(inline(ruta, dirs, [ruta])), defines)
    grupo = re.search(r"layout\s*\(\s*local_size_x\s*=\s*(\d+)\s*,\s*local_size_y\s*=\s*(\d+)", src)
    bufs, imgs, estructuras = [], [], []

    def bloque(m):
        estructuras.append("struct %s {%s};\n" % (m.group(1), m.group(2)))
        bufs.append((m.group(1), "constant %s &" % m.group(1), m.group(3), None))
        return "%s %s;\n" % (m.group(1), m.group(3))
    src = re.sub(r"layout\s*\([^)]*\)\s*uniform\s+(\w+)\s*\{(.*?)\}\s*(\w+)\s*;", bloque, src, flags=re.S)

    def bufer(m):
        bufs.append((m.group(1), "device %s *" % m.group(2), m.group(4), m.group(3)))
        return "struct %s_t { device %s *%s; };\n%s_t %s;\n" % (m.group(1), m.group(2), m.group(3), m.group(1), m.group(4))
    src = re.sub(r"layout\s*\([^)]*\)\s*(?:\w+\s+)*?buffer\s+(\w+)\s*\{\s*(\w+)\s+(\w+)\s*\[\s*\d*\s*\]\s*;\s*\}\s*(\w+)\s*;", bufer, src, flags=re.S)

    def imagen(m):
        imgs.append((m.group(2), m.group(1)))
        return "%s %s;\n" % (m.group(1), m.group(2))
    src = re.sub(r"layout\s*\([^)]*\)\s*uniform\s+(?:readonly\s+|writeonly\s+)*(sampler2D|image2D)\s+(\w+)\s*;", imagen, src)
    src = re.sub(r"layout\s*\([^)]*\)\s*in\s*;", "", src)
    if re.search(r"\blayout\s*\(", src):
        sys.exit("glsl2msl: %s: enlace desconocido" % ruta)
    src = braces_for_array_constructors(src)
    src = re.sub(r"\b(inout|out)\s+(\w+)\s+(\w+)\s*(?=[,)])", r"thread \2 &\3", src)
    src = re.sub(r"([(,]\s*)in\s+(?=\w+\s+\w+\s*[,)])", r"\1", src)
    src = re.sub(r"\bvoid\s+main\s*\(\s*\)", "void main_()", src)
    for tipo in re.findall(r"\bstruct\s+(\w+)\s*\{", src): # T(a, b, ..) de una estructura propia: T{a, b, ..}
        src = con_llaves(src, tipo)
    constantes, src = saca_constantes(src)
    pone = ["    P.gl_GlobalInvocationID = donde;"]
    toma = []
    for i, (tipo, decl, var, miembro) in enumerate(bufs):
        toma.append("%s%s_ [[buffer(%d)]]" % (decl, var, i))
        pone.append("    P.%s%s = %s_;" % (var, "." + miembro if miembro else "", var))
    for i, (var, tipo) in enumerate(imgs):
        toma.append("%s %s_ [[texture(%d)]]" % (tipo, var, i))
        pone.append("    P.%s = %s_;" % (var, var))
    with open(salida, "w") as f:
        f.write("// %s %s %s | %s | %s\n" % (nombre, grupo.group(1), grupo.group(2), " ".join(b[0] for b in bufs), " ".join(i[0] for i in imgs)))
        f.write(CABEZA + "".join(estructuras) + constantes)
        f.write("struct Pasada {\nuvec3 gl_GlobalInvocationID;\n" + src + "\n};\n")
        f.write("kernel void %s(%s, uint3 donde [[thread_position_in_grid]])\n{\n    Pasada P;\n%s\n    P.main_();\n}\n" % (nombre, ", ".join(toma), "\n".join(pone)))


main()
