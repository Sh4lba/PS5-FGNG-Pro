#include <stdio.h>
#include <stdlib.h>
#include "place.h"
static void look(const char *name, uint32_t lo, uint32_t hi, int all)
{
    const struct ng_game g = { .pad_lo = lo, .pad_hi = hi };
    uint8_t *pad = calloc(1, hi - lo);
    /* las piezas de FGNG 1.0.0 (build/release/gen): lanzamiento, enlace de imagen, escalador, menu (sin el) */
    struct ng_place_piece p[NG_PLACE_PIECES] = { { "lanzamiento", 1504, 0 }, { "enlace de imagen", 1924, 0 }, { "escalador", 780, 0 }, { "menu", 0, 0 } };
    if (!all) p[0].bytes = p[2].bytes = 0;
    int first = 0;
    const int ok = ng_place_plan(&g, pad, pad, 1, p, NG_PLACE_PIECES, &first);
    printf("%s: hueco %u bytes, %s: %s\n", name, hi - lo, all ? "las tres piezas minimas" : "solo el enlace de imagen", ok ? "caben" : "NO caben");
    free(pad);
}
int main(void)
{
    for (int all = 1; all >= 0; all--) {
        look("01.002.001 (admitida)", 0x8f69300, 0x8f6c000, all);
        look("01.003.001 (admitida en ramas)", 0x8ec9300, 0x8ecc000, all);
        look("01.003.000 (la tuya)", 0x8ec78ac, 0x8ec8000, all);
    }
    return 0;
}
