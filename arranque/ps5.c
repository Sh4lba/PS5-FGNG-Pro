/* ps5.c - la prueba de arranque en la consola: espera a que se abra GTA VI, la hace una vez y termina.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hay que enviarla con el juego cerrado. Con el juego ya abierto no hace nada: la reserva ya esta hecha.
 * El lado de la consola esta en consola.h. En ella escribe un solo archivo, CARPETA/arranque.txt.
 */
#define ETIQUETA "[arranque] "
#include "consola.h"
#include "arranque.h"

int64_t sceKernelGetDirectMemorySize(void);

extern const uint8_t arr_pieza_bin[];
extern const uint32_t arr_pieza_bin_len;

static const char *texto_final(enum arr_final f)
{
    switch (f) {
    case ARR_CONSEGUIDO:   return "Prueba FGNG: superada. Hay memoria y el juego funciona";
    case ARR_CERRADO:      return "Prueba FGNG: el juego se ha cerrado. El motivo esta en arranque.txt";
    case ARR_SIN_RESERVA:  return "Prueba FGNG: terminada. No he visto la reserva de memoria";
    case ARR_SIN_MEMORIA:  return "Prueba FGNG: terminada. No queda sitio para FGNG";
    case ARR_A_MEDIAS:     return "Prueba FGNG: ha fallado a medias. CIERRA EL JUEGO";
    case ARR_DESHECHO:     return "Prueba FGNG: no se pudo aplicar. El juego sigue como estaba";
    case ARR_NADA_ESCRITO: break;
    }
    return "Prueba FGNG: no he tocado el juego. El motivo esta en arranque.txt";
}

int main(void)
{
    struct consola *c = &consola;
    permisos_propios();
    if (busca_juego() > 0) {
        avisa("Prueba FGNG: el juego ya esta abierto. Cierralo y enviame otra vez");
        return 1;
    }
    avisa("Prueba FGNG: lista. Abre GTA VI ahora");
    for (unsigned t = 0; t < ESPERA_JUEGO_MS && (c->pid = busca_juego()) < 0; t += ESPERA_CADA_MS)
        espera_ms(ESPERA_CADA_MS);
    if (c->pid < 0) {
        avisa("Prueba FGNG: no se ha abierto GTA VI. Fin");
        return 1;
    }
    for (unsigned t = 0; t < ESPERA_BASE_MS && !c->base && !cerrandose(c->pid); t += 10) {
        if (ficha_buena(c->pid))
            c->base = (uint64_t)kernel_dynlib_mapbase_addr(c->pid, 0);
        if (!c->base)
            espera_ms(10);
    }
    mkdir(CARPETA, 0777);
    c->informe = fopen(CARPETA "/arranque.txt", "w");
    if (!c->informe)
        klog_printf(ETIQUETA "no se puede crear el informe: %s; queda en este registro\n", strerror(errno));
    enum arr_final final = ARR_NADA_ESCRITO;
    if (c->base) {
        const struct arr_sistema s = { leer, escribir, funcion, parar, seguir, ejecutable, abierto, esperar, linea, aviso,
                                       c, c->base, (uint64_t)sceKernelGetDirectMemorySize(), arr_pieza_bin,
                                       arr_pieza_bin_len };
        final = arr_prueba(&s);
    } else {
        linea(c, "el juego no se deja localizar; no se ha escrito nada");
    }
    if (c->informe)
        fclose(c->informe);
    avisa(texto_final(final));
    return final == ARR_CONSEGUIDO ? 0 : 1;
}
