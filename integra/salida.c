/* salida.c - deshacer lo de conecta.c y sacar el nucleo como en la prueba de entrada: es el mismo codigo (entrada/comprueba.c).
 * SPDX-License-Identifier: GPL-3.0-or-later */
#define ENT_SOLO_SALIDA
#include "integra.h"
#include "../entrada/comprueba.c"

int int_escribe(const struct arr_sistema *s, uint32_t en, const void *de, size_t n)
{
    return escribe(s, en, de, n);
}

/* Primero el nucleo, que deja de hacer fotografias de las imagenes del juego, espera a la GPU y devuelve su memoria y el ritmo de la pantalla.
 * Despues el puntero del escalador: hasta entonces su pieza solo deja pasar. Las piezas se quedan escritas: un hilo del juego puede estar
 * saliendo de ellas */
int int_saca(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms)
{
    const uint64_t suya = s->base + PSSR_FUNCION;
    uint64_t ahora = 0;
    const int cambio = saca(s, plan, ms);
    if (!s->abierto(s->ctx))
        return 0;
    /* solo si es el de esta pieza: el que haya puesto otro programa no se toca */
    const int leido = s->leer(s->ctx, s->base + INT_PUNTERO_ESCALA, &ahora, 8) == 0;
    int escala = leido && ahora != s->base + INT_ESCALA_EN;
    if (!escala) {
        escala = escribe(s, INT_PUNTERO_ESCALA, &suya, 8) == 0;
        ent_di(s, "el puntero del escalador %s", escala ? "vuelve a ser el del juego" : "NO se ha devuelto");
    }
    return cambio && escala;
}
