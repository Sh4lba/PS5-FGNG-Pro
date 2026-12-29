/* ps5.c - la lectura de imagenes en la consola: espera a que se abra GTA VI, la hace una vez y termina.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hay que enviarla con el juego cerrado: las piezas solo se pueden poner mientras arranca. El lado de la consola es el
 * de la prueba de arranque (arranque/consola.h). En ella escribe un solo archivo, CARPETA/lectura.txt.
 */
#define ETIQUETA "[lectura] "
#include "../arranque/consola.h"

#include <time.h>

#include "lectura.h"

extern const uint8_t lec_pieza_bin[];
extern const uint32_t lec_pieza_bin_len;

static uint64_t ahora_ms(void)
{
    struct timespec t = { 0 };
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static const char *texto_final(enum lec_final f)
{
    switch (f) {
    case LEC_CONFIRMADO:   return "Lectura FGNG: terminada. Las imagenes estan donde FGNG las busca";
    case LEC_SIN_CONTEXTO: return "Lectura FGNG: terminada. Imagenes bien, falta la lista de ordenes";
    case LEC_DISTINTO:     return "Lectura FGNG: terminada. Las imagenes no estan donde esperaba";
    case LEC_SIN_LLAMADAS: return "Lectura FGNG: terminada. El juego no ha usado el escalador";
    case LEC_CERRADO:      return "Lectura FGNG: el juego se ha cerrado. El detalle esta en lectura.txt";
    case LEC_A_MEDIAS:     return "Lectura FGNG: ha fallado a medias. CIERRA EL JUEGO";
    case LEC_DESHECHO:     return "Lectura FGNG: no se pudo aplicar. El juego sigue como estaba";
    case LEC_NADA_ESCRITO: break;
    }
    return "Lectura FGNG: no he tocado el juego. El motivo esta en lectura.txt";
}

int main(void)
{
    struct consola *c = &consola;
    permisos_propios();
    if (busca_juego() > 0) {
        avisa("Lectura FGNG: el juego ya esta abierto. Cierralo y enviame otra vez");
        return 1;
    }
    avisa("Lectura FGNG: lista. Abre GTA VI ahora");
    for (unsigned t = 0; t < ESPERA_JUEGO_MS && (c->pid = busca_juego()) < 0; t += ESPERA_CADA_MS)
        espera_ms(ESPERA_CADA_MS);
    if (c->pid < 0) {
        avisa("Lectura FGNG: no se ha abierto GTA VI. Fin");
        return 1;
    }
    for (unsigned t = 0; t < ESPERA_BASE_MS && !c->base && !cerrandose(c->pid); t += 10) {
        if (ficha_buena(c->pid))
            c->base = (uint64_t)kernel_dynlib_mapbase_addr(c->pid, 0);
        if (!c->base)
            espera_ms(10);
    }
    mkdir(CARPETA, 0777);
    c->informe = fopen(CARPETA "/lectura.txt", "w");
    if (!c->informe)
        klog_printf(ETIQUETA "no se puede crear el informe: %s; queda en este registro\n", strerror(errno));
    enum lec_final final = LEC_NADA_ESCRITO;
    if (c->base) {
        const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion, .parar = parar, .seguir = seguir,
                                       .ejecutable = ejecutable, .abierto = abierto, .esperar = esperar, .linea = linea,
                                       .aviso = aviso, .ctx = c, .base = c->base, .pieza = lec_pieza_bin,
                                       .pieza_bytes = lec_pieza_bin_len };
        final = lec_lectura(&s, ahora_ms);
    } else {
        linea(c, "el juego no se deja localizar; no se ha escrito nada");
    }
    if (c->informe)
        fclose(c->informe);
    avisa(texto_final(final));
    return final == LEC_CONFIRMADO ? 0 : 1;
}
