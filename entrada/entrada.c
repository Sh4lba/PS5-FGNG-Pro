/* entrada.c - la prueba de entrada, paso a paso. Ver entrada.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "entrada.h"

#include <inttypes.h>
#include <stddef.h>
#include <string.h>

#define REGISTRO_MS   180000u /* lo que se espera a que el juego registre sus pantallas */
#define REGISTRO_CADA 50u
#define RESERVA_MS    60000u  /* y, ya registradas, a que pida su reserva de video */
#define CALMA_MS      45000u  /* desde el registro hasta meter el nucleo: el juego en sus presentaciones o en el menu */
#define CALMA_CADA    500u
#define VIGILA_MS     600000u
#define VIGILA_CADA   2000u
#define PARTE_CADA    60000u

/* una lectura del bloque; la anterior se conserva si esta falla o sale rota */
static int mira(const struct arr_sistema *s, struct cp_bloque *b)
{
    static struct cp_bloque nuevo;
    if (s->leer(s->ctx, s->base + ENT_LANZAMIENTO_EN, &nuevo, sizeof nuevo) != 0 || nuevo.l.magic != NG_LAUNCH_MAGIC)
        return -1;
    memcpy(b, &nuevo, sizeof *b);
    return 0;
}

static enum ent_final cerrado(const struct arr_sistema *s, const struct cp_bloque *b, unsigned ms, const char *cuando)
{
    ent_di(s, "el juego se cerro a los %u s, %s: %u reservas, %u recortadas, %u registros, %u bloques", ms / 1000, cuando, b->reservas,
           b->recortadas, b->l.calls, b->l.blocks);
    return ENT_CERRADO;
}

/* Hasta que el juego ha hecho las dos cosas: registrar sus pantallas y pedir su reserva de video. En la consola registra
 * primero (29 de diciembre, 09:15); se admite cualquier orden. 1 = registradas, 0 = no las registro, -1 = cerrado */
static int espera_arranque(const struct arr_sistema *s, struct cp_bloque *b, unsigned *ms)
{
    int registradas = 0;
    for (unsigned t = 0; t < (registradas ? RESERVA_MS : REGISTRO_MS); t += REGISTRO_CADA, *ms += REGISTRO_CADA) {
        if (!s->abierto(s->ctx))
            return -1;
        const int visto = mira(s, b) == 0;
        if (!registradas && visto && (b->l.expand_calls || b->l.fallback || b->l.take_rc))
            registradas = 1, t = 0;
        if (registradas && b->reservas)
            return 1;
        s->esperar(s->ctx, REGISTRO_CADA);
    }
    if (registradas && !b->reservas)
        ent_di(s, "el juego no ha pedido su reserva de video en %u s", RESERVA_MS / 1000);
    return registradas;
}

static void cuenta_arranque(const struct arr_sistema *s, const struct cp_bloque *b, unsigned ms)
{
    ent_di(s, "a los %u s: reserva recortada %u de %u (negativa %#x); bloques %u de %u (negativa %#x); memoria del nucleo %s (%#x)",
           ms / 1000, b->recortadas, b->reservas, (unsigned)b->recorte_rc, b->l.blocks, NG_LAUNCH_BLOCKS, (unsigned)b->l.take_rc,
           b->nucleo_en ? "tomada" : "NO", (unsigned)b->nucleo_rc);
    ent_di(s, "sitio en la memoria fisica: bloques desde %#" PRIx64 " hasta %#" PRIx64 ", nucleo %#" PRIx64 " (a la vista en %#" PRIx64 ")",
           b->l.block_phys[0], b->l.block_phys[NG_LAUNCH_BLOCKS - 1], b->nucleo_fisica, b->nucleo_en);
    ent_di(s, "pantallas: %u del juego y %s de FGNG (respuesta %#x, negadas %u); formato %#x, %ux%u", b->l.game_count,
           b->l.expanded ? "las cuatro" : "ninguna", (unsigned)b->l.expand_rc, b->l.fallback, (unsigned)(b->l.attribute[4] >> 56),
           (unsigned)(b->l.attribute[1] >> 32), (unsigned)b->l.attribute[2]);
}

/* 0 = cerrado */
static int deja_pasar(const struct arr_sistema *s, unsigned cuanto, unsigned *ms)
{
    for (unsigned t = 0; t < cuanto; t += CALMA_CADA, *ms += CALMA_CADA) {
        if (!s->abierto(s->ctx))
            return 0;
        s->esperar(s->ctx, CALMA_CADA);
    }
    return s->abierto(s->ctx);
}

/* las pantallas como hacen falta para que el nucleo compruebe sin dibujar nada en ellas: con las de 8 bits pondria su
 * logotipo mientras espera (core/text.c, kind) */
static int pantallas_buenas(const struct cp_bloque *b)
{
    return b->l.expanded && b->l.game_count == 2 && b->l.attribute[4] >> 56 == ENT_FORMATO_10;
}

#ifndef ENT_SOLO_ARRANQUE /* carga/carga.c usa lo de arriba, y desde aqui sigue a su manera */
/* el juego con la reserva recortada: que siga abierto y que no le falte memoria */
static enum ent_final vigila(const struct arr_sistema *s, struct cp_bloque *b, unsigned *ms)
{
    const uint64_t limite = ENT_RESERVA_MIB * ENT_MIB - CP_RECORTE;
    unsigned rechazos = 0, leidas = 0;
    uint64_t tope = 0;
    for (unsigned t = 0; t < VIGILA_MS; t += VIGILA_CADA, *ms += VIGILA_CADA) {
        if (!s->abierto(s->ctx))
            return cerrado(s, b, *ms, "ya superadas las comprobaciones");
        uint64_t uso = 0, maximo = 0;
        uint8_t rechazado = 0;
        if (s->leer(s->ctx, s->base + EN_USO, &uso, 8) == 0 && s->leer(s->ctx, s->base + MAXIMO, &maximo, 8) == 0 &&
            s->leer(s->ctx, s->base + RECHAZADO, &rechazado, 1) == 0) {
            leidas++;
            rechazos += rechazado != 0;
            tope = maximo > tope ? maximo : tope;
            if (t % PARTE_CADA == 0)
                ent_di(s, "  minuto %u: en uso %" PRIu64 " MiB, maximo %" PRIu64 " de %" PRIu64 ", rechazos %u", t / 60000, uso >> 20,
                       maximo >> 20, limite >> 20, rechazos);
        }
        mira(s, b);
        s->esperar(s->ctx, VIGILA_CADA);
    }
    ent_di(s, "diez minutos: maximo %" PRIu64 " MiB de %" PRIu64 ", rechazos %u en %u lecturas; registros de pantalla %u", tope >> 20,
           limite >> 20, rechazos, leidas, b->l.calls);
    return !leidas || rechazos || tope > limite ? ENT_MEMORIA_JUSTA : ENT_CONSEGUIDO;
}

static enum ent_final pasos(const struct arr_sistema *s, const struct ent_piezas *p)
{
    static struct ent_plan plan;
    static struct cp_bloque b;
    enum ent_final final = ENT_NADA_ESCRITO;
    unsigned ms = 0;
    memset(&b, 0, sizeof b);
    if (ent_engancha(s, p, &plan, &final) != 0)
        return final;
    ent_di(s, "piezas dentro; esperando a que el juego registre sus pantallas y pida su memoria de video");
    const int visto = espera_arranque(s, &b, &ms);
    if (visto < 0)
        return cerrado(s, &b, ms, "antes de registrar sus pantallas y pedir su memoria");
    if (!visto)
        return ENT_SIN_REGISTRO;
    cuenta_arranque(s, &b, ms);
    if (!b.recortadas || b.l.blocks != NG_LAUNCH_BLOCKS || !b.nucleo_en)
        return ENT_SIN_MEMORIA;
    s->aviso(s->ctx, "Prueba FGNG: memoria conseguida. Espera en el menu, un minuto");
    if (!deja_pasar(s, CALMA_MS, &ms))
        return cerrado(s, &b, ms, "con la memoria recortada y sin el nucleo");
    if (mira(s, &b) != 0 || !pantallas_buenas(&b)) {
        ent_di(s, "las pantallas no son dos de 10 bits con las de FGNG detras: el nucleo no entra");
        return ENT_NUCLEO_FUERA;
    }
    if (ent_mete_nucleo(s, p, &plan, &b, &final) != 0)
        return s->abierto(s->ctx) ? final : cerrado(s, &b, ms, "al meter el nucleo");
    ent_di(s, "nucleo dentro, con la generacion en espera");
    final = ent_comprueba(s, &plan, &ms);
    if (final == ENT_CERRADO)
        return cerrado(s, &b, ms, "con el nucleo dentro");
    if (final != ENT_CONSEGUIDO)
        return final;
    s->aviso(s->ctx, "Prueba FGNG: comprobaciones bien. Juega 10 minutos con normalidad");
    return vigila(s, &b, &ms);
}

enum ent_final ent_prueba(const struct arr_sistema *s, const struct ent_piezas *p)
{
    static const char *const texto[] = {
        [ENT_NADA_ESCRITO] = "no se ha escrito nada en el juego",
        [ENT_DESHECHO] = "deshecho, el juego sigue como estaba",
        [ENT_A_MEDIAS] = "a medias: cierra el juego",
        [ENT_CERRADO] = "el juego se ha cerrado",
        [ENT_SIN_REGISTRO] = "el juego no ha registrado sus pantallas por la pieza",
        [ENT_SIN_MEMORIA] = "no hay memoria para FGNG",
        [ENT_NUCLEO_FUERA] = "hay memoria, y el nucleo no ha podido entrar",
        [ENT_NUCLEO_MAL] = "el nucleo ha entrado y no ha superado sus comprobaciones",
        [ENT_MEMORIA_JUSTA] = "las comprobaciones bien; al juego le falta la memoria recortada, o no se ha podido leer",
        [ENT_CONSEGUIDO] = "el nucleo se ejecuta, la GPU cumple sus ordenes y el juego va con 592 MiB menos. Sin generar nada",
    };
    ent_di(s, "prueba de entrada: el nucleo de FGNG dentro del juego, sin generar fotogramas");
    const enum ent_final final = pasos(s, p);
    ent_di(s, "RESULTADO: %s", texto[final]);
    return final;
}
#endif
