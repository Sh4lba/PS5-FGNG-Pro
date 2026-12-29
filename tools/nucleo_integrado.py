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
  logotipo   el de FGNG al empezar, quitado: se pintaria sobre la partida"""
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
    "core/core.h": [("void pace_reset(void);", "void pace_reset(void);\nvoid pace_pedido(uint64_t cuando);\n"
                     "void pace_en_pausa(const volatile uint64_t *estado, uint32_t pantalla);\n"
                     "void pace_visto(const volatile uint64_t *estado);\n"
                     "void pace_en_lista(const volatile uint64_t *estado, uint32_t interpolado, uint32_t del_juego, uint64_t refresco);", 1)],
    "switches/switches.def": [("NG_SWITCH(intro,       DEBUG, 1, 0,   1, 0,", "NG_SWITCH(intro,       DEBUG, 0, 0,   1, 0,", 1)],
}
LEIDO = "    // this pixel in A and in B: read once here"
ATAJO_ARCHIVOS = "#if NG_HDR\n#include \"atajo10.glsl\"\n#else\n#include \"atajo.glsl\"\n#endif\n\nvoid main()\n"
RESOLVE = [("void main()\n", ATAJO_ARCHIVOS, 1), (LEIDO, "    if (prev && atajo(p, cell, t, s, size))\n        return;\n" + LEIDO, 1)]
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


if __name__ == "__main__":
    main()
