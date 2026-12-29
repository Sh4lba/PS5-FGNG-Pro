#!/usr/bin/env python3
"""nucleo_integrado.py <salida> - el nucleo de FGNG con las mejoras medidas en el prototipo de 28 a 56. SPDX-License-Identifier: GPL-3.0-or-later

core/, common/, gpu/, switches/ y shaders/ no se tocan: esto escribe una copia en <salida> y cambia solo lo de abajo. Cada cambio se busca por
su texto exacto y un numero fijo de veces; si FGNG cambia, esto falla en vez de seguir. Los cambios, por lo que consiguen:
  campo      el campo de movimiento a la mitad de tamano (shaders/prototipo/snap_medio.comp lee de cada 2 x 2 el mas cercano)
  tiempos    lo que tarda cada grupo de pasadas en la GPU, que FGNG solo mide en su version de pruebas (NG_TIEMPOS_GPU)
  pantalla   una pantalla de 60 Hz con VRR: el reparto de FGNG solo la reconoce si el sistema le ha dado 120 Hz
  reparto    repartir los fotogramas desde el 2 % de sobra y no desde el 10 %, como en el prototipo (RITMO_REGULAR 102)
  atajo      el resolve con el atajo de umbral 16: el de 8 bits, el mismo del prototipo; el de 10 bits, shaders/integra/atajo10.glsl
  latencia   lo que tarda en verse un fotograma del juego, con la generacion y en pausa (integra/latencia.h)
  logotipo   el de FGNG al empezar, quitado: se pintaria sobre la partida
  cajas      con 10 bits, FGNG da por visible un elemento de la interfaz si en su caja hay bordes quietos. Con la camara parada todo esta quieto:
             las cajas se encendian sin nada dentro, y 60 fotogramas despues seguian ahi, como un recorte a la derecha. Ahora solo cuentan los
             bordes quietos de una caja por la que el mundo se mueve
  mapa       FGNG sabe si el mapa es el grande por la capa de interfaz del juego, que este programa no lee; sin ella supone el pequeno, y el
             resto del grande salia cortado. Se lo dice el ajuste hud_fix, bit 32 (integra/conecta.c)
  escondido  con 10 bits, FGNG da el mapa por visible siempre y deja quieto su sitio: cuando el juego lo esconde queda ahi un rastro. Ahora se
             mira si lo que hay en ese sitio se mueve con el mundo (VOTA_MAPA y DECIDE_MAPA); si es asi, el sitio se trata como el resto"""
import pathlib
import shutil
import sys

SI_PRUEBAS = "#ifdef NG_DEBUG_BUILD\n"
SI_TIEMPOS = "#if defined(NG_DEBUG_BUILD) || defined(NG_TIEMPOS_GPU)\n"

VRR60 = """/* Una pantalla de 60 Hz con VRR (no es de FGNG): medido en la consola, 47,91 Hz cuando nadie cambia la imagen (20,87 ms) y una imagen en cada
 * refresco de 59,94 Hz cuando si. Las dos esperas respondidas; una, al menos, en ese reposo, y la otra tambien o de un fotograma de 60 Hz (la
 * acabo una imagen que esperaba). Una pantalla fija de 60 Hz da 16,68 ms o multiplos enteros, y ninguno cae en el reposo. Con 120 Hz dados por
 * el sistema decide la regla de FGNG. vrr_pace 2: siempre */
static int vrr_de_60(int32_t run)
{
    const uint64_t a = g->vblank_wait[0], b = g->vblank_wait[1], hz = g->tsc_hz;
    if (!hz || g->vblank_wait_rc != 0 || (ng_mode_asks_120hz(run) && ng_launch_120hz(launch) == 1))
        return 0;
    if (NG_SW(&cfg, vrr_pace) == 2)
        return 1;
    const int reposo_a = ng_display_vrr_idle(a, hz), reposo_b = ng_display_vrr_idle(b, hz);
    return NG_SW(&cfg, vrr_pace) && ((reposo_a && (reposo_b || ng_display_60hz_frame(b, hz))) || (reposo_b && ng_display_60hz_frame(a, hz)));
}

"""
VRR60_PONE = """    if (!g->grid_vrr && vrr_de_60(run)) {
        g->vblank_ticks = g->tsc_hz * 1000u / 59940u;
        g->vblank_forced = 1;
        g->grid_vrr = show_vrr(1);
        g->flip_check = 0;
    }
"""
TOMAR = "void display_take(void)\n{\n"
FIN_TOMAR = ("    g->flip_check = ng_display_check(g->vblank_measured, g->vblank_wait[0], g->vblank_wait[1], g->vblank_wait_rc,\n"
             "                                     g->tsc_hz, launch, run, g->run_force) ? 1u : 0u;\n")
OTRA_VEZ = ("    return ng_display_again(g->vblank_wait[0], g->vblank_wait[1], g->vblank_wait_rc, g->tsc_hz, launch, mode_run(),\n"
            "                            g->run_force);\n")
MEDIDA = "        words_size(words, &w, &h);\n"
MITAD = MEDIDA + """        uint32_t dw, dh; /* snap_medio.comp lee la profundidad en el mismo sitio que el movimiento: han de medir lo mismo */
        words_size(words + 8, &dw, &dh);
        if (dw != w || dh != h) {
            unused++;
            return 0;
        }
        w /= 2, h /= 2;
"""

HILO = """static struct ng_pace_report report;
"""
LATENCIA = HILO + """
/* La latencia (integra/latencia.h): de la entrega del juego a que se ve ese fotograma suyo.
 *   con los cambios repartidos  hasta que el hilo lo manda a la pantalla, que con VRR lo ensena en el acto
 *   con los dos en la lista     a cada cambio le toca un numero, el de los ya vistos mas los que esperan; cuando la cuenta de los vistos llega
 *                               a el, se sabe cuando se vio. Si el que se ve es el interpolado, el del juego sale un refresco despues
 *   en pausa                    igual, con un cambio por fotograma */
#define PEDIDOS 16u
static uint64_t pedido, visto;
static struct { uint64_t numero, cuando, mas; uint32_t pantalla; } pedidos[PEDIDOS];

static uint32_t us(uint64_t t);

void pace_pedido(uint64_t cuando)
{
    pedido = cuando;
}

static void apunta(uint64_t numero, uint32_t pantalla, uint64_t mas)
{
    const uint32_t n = (uint32_t)(numero % PEDIDOS);
    pedidos[n].numero = numero, pedidos[n].cuando = pedido, pedidos[n].pantalla = pantalla, pedidos[n].mas = mas;
}

static void mira_visto(const volatile uint64_t *estado, volatile uint64_t *suma, volatile uint32_t *cuantos, volatile uint32_t *mayor)
{
    const uint64_t cuenta = estado[0];
    const uint32_t i = (uint32_t)(cuenta % PEDIDOS);
    if (cuenta != visto && pedidos[i].numero == cuenta && estado[2] > pedidos[i].cuando) {
        const uint32_t t = us(estado[2] + pedidos[i].mas - pedidos[i].cuando);
        if (pedidos[i].pantalla != (uint32_t)estado[7]) {
            report.latencia.dudas++;
        } else {
            *suma += t, *cuantos += 1;
            if (t > *mayor)
                *mayor = t;
        }
    }
    visto = cuenta;
}

void pace_en_pausa(const volatile uint64_t *estado, uint32_t pantalla)
{
    mira_visto(estado, &report.latencia.sin_us, &report.latencia.sin_n, &report.latencia.sin_max_us);
    apunta(estado[0] + (estado[6] >> 32) + 1, pantalla, 0);
}

void pace_visto(const volatile uint64_t *estado)
{
    mira_visto(estado, &report.latencia.lista_us, &report.latencia.lista_n, &report.latencia.lista_max_us);
}

void pace_en_lista(const volatile uint64_t *estado, uint32_t interpolado, uint32_t del_juego, uint64_t refresco)
{
    const uint64_t esperan = estado[0] + (estado[6] >> 32);
    apunta(esperan + 1, interpolado, refresco);
    apunta(esperan + 2, del_juego, 0);
}
"""
HECHO = "        refusals = 0;\n        cur_made++, cur_at = now;\n"
HECHO_MIDE = HECHO + """        if (at_flip + 1 == j->n) {
            const uint32_t t = us(now - j->pedido);
            p->latencia.con_us += t, p->latencia.con_n++;
            if (t > p->latencia.con_max_us)
                p->latencia.con_max_us = t;
        }
"""
ENTREGA = "    show_flip(a, handle, index, d, e, f, now);\n    if (!display)\n"
RELEASE = "    uint32_t waiting = queue_drain(handle, flip_status(handle), placed, sent == finished);\n"
RELEASE_MIRA = RELEASE + "    if (g->flip_status_rc == 0)\n        pace_visto(g->flip_status);\n"
DOS = "    const int twice = !even && !drop && !refused && ("
DOS_APUNTA = """    if (!even && !drop && !refused && motion && added == 1 && g->flip_status_rc == 0)
        pace_en_lista(g->flip_status, launch->first_index + buffer[0], (uint32_t)index, (uint64_t)show_hold * g->vblank_ticks);
""" + DOS
PAUSA = "    if (g->copy == NG_COPY_PAUSED && ours) {\n        flip_status(handle); /* the loader's rates come from it */\n"

HUD_FIX = "    flags |= motion_hud_flags(NG_SW(&cfg, hud_fix), ten, flags);\n"

# archivo: (texto, por cual, cuantas veces)
CAMBIOS = {
    "core/motion.c": [
        (MEDIDA, MITAD, 1),
        (SI_PRUEBAS + "/* GPU time by pass group", SI_TIEMPOS + "/* GPU time by pass group", 1),
        (SI_PRUEBAS + "    stamp_ring = frame_no % RING;", SI_TIEMPOS + "    stamp_ring = frame_no % RING;", 1),
        (SI_PRUEBAS + "    stamp_n[stamp_ring] = 0;", SI_TIEMPOS + "    stamp_n[stamp_ring] = 0;", 1),
        (SI_PRUEBAS + "        /* the last pass of its group", SI_TIEMPOS + "        /* the last pass of its group", 1),
    ],
    "core/tests.c": [
        (FIN_TOMAR, FIN_TOMAR + VRR60_PONE, 1),
        # las esperas que acabo una imagen no dicen nada: se mide otra vez, hasta las mismas NG_VRR_MEASURES
        (OTRA_VEZ, "    if (NG_SW(&cfg, vrr_pace) && !g->grid_vrr && g->vblank_wait_rc == 0)\n        return 1;\n" + OTRA_VEZ, 1),
    ],
    "common/ng_pace.h": [
        ("return gap * 10 >= slot * 11 ? gap : 0;", "return gap * 100 >= slot * 102 ? gap : 0;", 1),
        ("#include <stdint.h>\n", "#include <stdint.h>\n#include \"latencia.h\"\n", 1),
        ("                                     *    waiting: not looked at */\n};", "                                     *    waiting: not looked at */\n"
         "    struct int_latencia latencia;\n};", 1),
    ],
    "core/pace.c": [
        ("j->slot + g->tsc_hz / 500u)", "j->slot + g->tsc_hz / 4000u)", 1),
        ("    uint64_t handle, mode, arg, slot;\n};", "    uint64_t handle, mode, arg, slot, pedido;\n};", 1),
        (HILO, LATENCIA, 1),
        (HECHO, HECHO_MIDE, 2),
        ("j->arg = arg, j->slot = slot;\n", "j->arg = arg, j->slot = slot, j->pedido = pedido;\n", 1),
    ],
    "core/show.c": [
        # un juego que llega muy pronto al cambio de imagen (menos de medio periodo) no contaba, y el periodo se quedaba en el de su ultimo
        # tramo lento: cuenta como medio periodo, y vuelve al suyo poco a poco (tests/host/integra_test.c, "vuelve a ir sobrado")
        ("        const uint64_t d = entry - follow_entry - follow_held;\n",
         "        const uint64_t tardo = entry - follow_entry - follow_held, d = tardo < base / 2 ? base / 2 : tardo;\n", 1),
        (ENTREGA, "    if (display)\n        pace_pedido(ticks());\n" + ENTREGA, 1),
        (RELEASE, RELEASE_MIRA, 1), (DOS, DOS_APUNTA, 1),
        (PAUSA, PAUSA + "        if (g->flip_status_rc == 0)\n            pace_en_pausa(g->flip_status, (uint32_t)index);\n", 1),
    ],
    "core/ui.c": [(HUD_FIX, HUD_FIX + "    flags |= (NG_SW(&cfg, hud_fix) & 32) ? 8192u : 0u; /* UI_MAPA_GRANDE (uihud.comp) */\n", 1)],
    "core/core.h": [("void pace_reset(void);", "void pace_reset(void);\nvoid pace_pedido(uint64_t cuando);\n"
                     "void pace_en_pausa(const volatile uint64_t *estado, uint32_t pantalla);\n"
                     "void pace_visto(const volatile uint64_t *estado);\n"
                     "void pace_en_lista(const volatile uint64_t *estado, uint32_t interpolado, uint32_t del_juego, uint64_t refresco);", 1)],
    "switches/switches.def": [("NG_SWITCH(intro,       DEBUG, 1, 0,   1, 0,", "NG_SWITCH(intro,       DEBUG, 0, 0,   1, 0,", 1)],
}
MAPA_GRANDE = "const uint UI_MAPA_GRANDE = 8192u; // hud_fix 32: el mapa del juego es el grande, lo vea o no la comprobacion (no es de FGNG)\n"
PRINCIPAL = "void main()\n{\n#if HALF == 0\n"
MUEVE = """#if HALF == 0
// No es de FGNG: el mundo se mueve por la caja del elemento e? Los bordes quietos que cuenta la mitad 1 solo dicen "interfaz" si es asi: con la
// camara parada tambien lo estan los de la calle. 8 x 6 puntos de la caja en la instantanea de B; se mueve si lo hacen la mitad de los que tienen
// movimiento, MUEVE pixeles o mas de una imagen de 3840 (lo que separa los dos puntos de cada voto). El cielo no tiene, y en el no hay bordes
const float MUEVE = 4.0;
bool mundo_mueve(uint e, bool large)
{
    const vec2 lo = vec2(float(hud_box(e, 0u, true, large)), float(hud_box(e, 1u, true, large)));
    const vec2 hi = vec2(float(hud_box(e, 2u, true, large)), float(hud_box(e, 3u, true, large)));
    const vec2 k = vec2(ui.render_size) / vec2(float(OW), float(OH));
    const float cielo = float(ui.render_size.x) * float(ui.render_size.x);
    uint con = 0u, van = 0u;
    for (int j = 0; j < 6; j++)
        for (int i = 0; i < 8; i++) {
            const vec2 q = mix(lo, hi, (vec2(float(i), float(j)) + 0.5) / vec2(8.0, 6.0)) * k;
            const vec2 m = snap_motion(clamp(ivec2(q), ivec2(0), ui.render_size - 1));
            if (dot(m, m) >= cielo)
                continue;
            con++;
            van += length(m / k) >= MUEVE ? 1u : 0u;
        }
    return van * 2u >= con;
}
#endif

"""
# escondido: la mitad 0, con sus 64 hilos, vota; la mitad 1, que va detras de una barrera, decide antes de que se haga la imagen
MAPA_FUERA = """// No es de FGNG: esta escondido el mapa? Palabras del estado que FGNG no usa: los votos de este fotograma (16 bits bajos, el mundo; altos, el
// mapa), los fotogramas seguidos que dicen que no esta, y los ultimos votos, para mirarlos
const uint ST_MAPA_VOTOS = 21u, ST_MAPA_SIN = 22u, ST_MAPA_VISTO = 23u;
const uint MAPA_SEGUIDOS = 3u; // cuantos hacen falta para darlo por escondido. Para darlo por visible, uno
"""
VOTA_MAPA = """#if HALF == 0
// 128 puntos dentro del mapa pequeno, que tambien es del grande. En cada uno, el fotograma B contra A en el mismo sitio y contra A donde el
// movimiento del mundo dice que estaba lo que se ve: si solo cuadra lo segundo, ahi se ve el mundo; si no, hay algo encima. Donde el mundo
// apenas se mueve o las dos cuadran igual no se vota
const float MAPA_CUADRA = 8.0; // codigos de 255; con la curva de HDR el asfalto apenas tiene contraste
void vota_mapa(uint hilo)
{
    const vec2 lo = vec2(hud_map_side(0u, false), hud_map_side(1u, false)), hi = vec2(hud_map_side(2u, false), hud_map_side(3u, false));
    const vec2 capa = vec2(float(OW), float(OH)), k = vec2(ui.render_size) / capa;
    const float cielo = float(ui.render_size.x) * float(ui.render_size.x);
    uint mundo = 0u, mapa = 0u;
    for (uint i = hilo; i < 128u; i += 64u) {
        const vec2 q = mix(lo, hi, (vec2(float(i % 16u), float(i / 16u)) + 0.5) / vec2(16.0, 8.0));
        const vec2 m = snap_motion(clamp(ivec2(q * k), ivec2(0), ui.render_size - 1));
        if (dot(m, m) >= cielo || length(m / k) < MUEVE)
            continue;
        const vec3 b = textureLod(newer, q / capa, 0.0).rgb * 255.0;
        const float quieto = mx3(abs(textureLod(older, q / capa, 0.0).rgb * 255.0 - b));
        const float llevado = mx3(abs(textureLod(older, (q + m / k) / capa, 0.0).rgb * 255.0 - b));
        mundo += quieto - llevado >= MAPA_CUADRA ? 1u : 0u;
        mapa += llevado - quieto >= MAPA_CUADRA || min(quieto, llevado) >= 2.0 * MAPA_CUADRA ? 1u : 0u;
    }
    if (mundo + mapa != 0u)
        atomicAdd(uist.w[ST_MAPA_VOTOS], mundo | (mapa << 16));
}
#elif HALF == 1
// los que lo dan por escondido: del todo claro. Uno que diga lo contrario lo devuelve; sin votos bastantes, como estaba
void decide_mapa()
{
    const uint votos = uist.w[ST_MAPA_VOTOS], mundo = votos & 0xffffu, mapa = votos >> 16, sin = uist.w[ST_MAPA_SIN];
    uist.w[ST_MAPA_VOTOS] = 0u;
    uist.w[ST_MAPA_VISTO] = votos;
    if (mundo >= 6u && mundo >= 4u * mapa)
        uist.w[ST_MAPA_SIN] = min(sin + 1u, MAPA_SEGUIDOS);
    else if (mapa >= 4u && mapa * 2u >= mundo)
        uist.w[ST_MAPA_SIN] = 0u;
}
#endif

"""
MIRA_CAJAS = """    if ((ui.flags & UI_BOXES) != 0u) // bits 0..4 de ST_SIZE, libres: en que cajas valen los votos de este fotograma
        for (uint e = 0u; e < HUD_ELEMENTS; e++)
            uist.w[ST_SIZE] |= mundo_mueve(e, large) ? 1u << e : 0u;
"""
LARGE = "    const bool large = leftL != 0u;\n" # de aqui lo leen, en ST_HUD, la mitad 1 y la pasada que hace la imagen
VOTOS = "        for (; i < base + nx * ny; i += stride) {\n"
MITAD1 = "#elif HALF == 1\n    if ((ui.flags & UI_BOXES) == 0u)\n        return;\n"
SEGUIDO = "    const uint carry = hud_carry(ui.frame, uist.w[ST_HUD]);\n"
HUD = [(PRINCIPAL, MAPA_GRANDE + MAPA_FUERA + MUEVE + VOTA_MAPA + PRINCIPAL + "    if ((ui.flags & UI_HDR) != 0u)\n        vota_mapa(gl_GlobalInvocationID.y * 8u + gl_GlobalInvocationID.x);\n", 1),
       (SEGUIDO, SEGUIDO + "    if (carry == CARRY_NONE) // lo de antes de un parón no vale: a la vista hasta que se vea otra cosa\n        uist.w[ST_MAPA_SIN] = 0u;\n", 1),
       (MITAD1, "#elif HALF == 1\n    if (gl_GlobalInvocationID.x == 0u && gl_GlobalInvocationID.y == 0u)\n        decide_mapa();\n" + MITAD1.split("\n", 1)[1], 1),
       (LARGE, "    const bool large = leftL != 0u || (ui.flags & UI_MAPA_GRANDE) != 0u;\n" + MIRA_CAJAS, 1),
       (VOTOS, "        const bool vale = (uist.w[ST_SIZE] >> e & 1u) != 0u; // la mitad 0 de este fotograma\n" + VOTOS +
        "            if (!vale)\n                continue;\n", 1)]
LEIDO = "    // this pixel in A and in B: read once here"
ATAJO_ARCHIVOS = "#if NG_HDR\n#include \"atajo10.glsl\"\n#else\n#include \"atajo.glsl\"\n#endif\n\nvoid main()\n"
# el sitio del mapa, en el resolve: on_minimap (hold.glsl) es la unica que lo dice, y las reglas del coche se apartan de esa esquina
PANEL = "bool on_minimap(vec2 q, float grow, float k, bool large)\n{\n"
HOLD = [(PANEL, "bool mapa_escondido = false; // no es de FGNG: el juego lo ha escondido, y su sitio es mundo (uihud.comp, decide_mapa)\n" + PANEL +
         "    if (mapa_escondido)\n        return false;\n", 1)]
ESQUINA = "                            (float(p.x) < (mapLarge ? size.x * (1080.0 / 3840.0)"
MIRA_MAPA = "    mapa_escondido = (ui.flags & UI_HDR) != 0u && hud_fresh(ui.frame, uist.w[ST_HUD]) && uist.w[ST_MAPA_SIN] >= MAPA_SEGUIDOS;\n"
RESOLVE = [("void main()\n", MAPA_FUERA + ATAJO_ARCHIVOS, 1), (ESQUINA, ESQUINA.replace("(float", "(!mapa_escondido && float"), 1),
           (LEIDO, MIRA_MAPA + "    if (prev && atajo(p, cell, t, s, size))\n        return;\n" + LEIDO, 1)]
CARPETAS = ("core", "common", "gpu", "switches")


def cambia(nombre, texto, cambios):
    for antes, despues, veces in cambios:
        if texto.count(antes) != veces:
            sys.exit(f"nucleo_integrado: {nombre}: esto aparece {texto.count(antes)} veces y no {veces}: {antes!r}")
        texto = texto.replace(antes, despues)
    return texto


def main():
    salida = pathlib.Path(sys.argv[1])
    for carpeta in CARPETAS:
        shutil.copytree(carpeta, salida / carpeta, dirs_exist_ok=True)
    shutil.copy("integra/latencia.h", salida / "common")
    for nombre, cambios in CAMBIOS.items():
        if nombre == "core/tests.c": # la regla, delante del comentario de display_take
            texto = pathlib.Path(nombre).read_text()
            antes = texto[: texto.index(TOMAR)]
            inicio = antes.rindex("/*")
            texto = texto[:inicio] + VRR60 + texto[inicio:]
            (salida / nombre).write_text(cambia(nombre, texto, cambios))
        else:
            (salida / nombre).write_text(cambia(nombre, pathlib.Path(nombre).read_text(), cambios))
    pasadas = salida / "shaders"
    pasadas.mkdir(parents=True, exist_ok=True)
    (pasadas / "resolve_atajo.comp").write_text(cambia("resolve.comp", pathlib.Path("shaders/motion/resolve.comp").read_text(), RESOLVE))
    for archivo in [*pathlib.Path("shaders/motion").glob("*.glsl"), pathlib.Path("shaders/prototipo/atajo.glsl"), pathlib.Path("shaders/integra/atajo10.glsl")]:
        shutil.copy(archivo, pasadas)
    (pasadas / "hold.glsl").write_text(cambia("hold.glsl", pathlib.Path("shaders/motion/hold.glsl").read_text(), HOLD))
    (pasadas / "uihud.comp").write_text(cambia("uihud.comp", pathlib.Path("shaders/motion/uihud.comp").read_text(), HUD))


if __name__ == "__main__":
    main()
