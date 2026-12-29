/* ps5.c - la medida del tiempo de GPU libre en la consola: espera a que se abra GTA VI, la hace una vez y termina.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hay que enviarla con el juego cerrado. En la consola escribe dos archivos: CARPETA/carga.txt y CARPETA/carga.csv. */
#define ENT_SOLO_CONSOLA
#define ETIQUETA "[carga] "
#include "../entrada/ps5.c"
#include "carga.h"

extern const uint8_t car_pieza_img[];
extern const uint32_t car_pieza_img_len;

static FILE *datos_csv;

static void dato(void *ctx, const char *fila)
{
    (void)ctx;
    if (datos_csv)
        fprintf(datos_csv, "%s\n", fila);
}

static const char *texto_carga(enum ent_final f, const struct car_medida *m)
{
    switch (f) {
    case ENT_CONSEGUIDO:   return car_mayor_libre(m) < 0 ? "Prueba FGNG: terminada, con pocos datos" : "Prueba FGNG: medida terminada";
    case ENT_NUCLEO_MAL:   return "Prueba FGNG: terminada sin medir hasta el final. El motivo esta en carga.txt";
    case ENT_NUCLEO_FUERA: return "Prueba FGNG: terminada. La pieza que mide no ha entrado";
    case ENT_SIN_MEMORIA:  return "Prueba FGNG: terminada. No queda sitio para FGNG";
    case ENT_SIN_REGISTRO: return "Prueba FGNG: terminada. No he visto las pantallas del juego";
    case ENT_CERRADO:      return "Prueba FGNG: el juego se ha cerrado. El motivo esta en carga.txt";
    case ENT_A_MEDIAS:     return "Prueba FGNG: ha fallado a medias. CIERRA EL JUEGO";
    case ENT_DESHECHO:     return "Prueba FGNG: no se pudo aplicar. El juego sigue como estaba";
    case ENT_MEMORIA_JUSTA:
    case ENT_NADA_ESCRITO: break;
    }
    return "Prueba FGNG: no he tocado el juego. El motivo esta en carga.txt";
}

int main(void)
{
    static struct car_medida m;
    struct consola *c = &consola;
    permisos_propios();
    if (busca_juego() > 0) {
        avisa("Prueba FGNG: el juego ya esta abierto. Cierralo y enviame otra vez");
        return 1;
    }
    avisa("Prueba FGNG: lista. Abre GTA VI ahora");
    if (!espera_juego(c)) {
        avisa("Prueba FGNG: no he encontrado GTA VI abierto. Fin");
        return 1;
    }
    mkdir(CARPETA, 0777);
    c->informe = fopen(CARPETA "/carga.txt", "w");
    datos_csv = fopen(CARPETA "/carga.csv", "w");
    if (!c->informe || !datos_csv)
        klog_printf(ETIQUETA "no se puede crear un archivo: %s; el informe queda en este registro\n", strerror(errno));
    const struct ent_piezas p = { ent_lanza_bin, ng_stub_bin, car_pieza_img, ent_lanza_bin_len, ng_stub_bin_len, car_pieza_img_len,
                                  sceKernelGetTscFrequency() };
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion_fgng, .parar = parar, .seguir = seguir,
                                   .ejecutable = ejecutable_fgng, .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso,
                                   .ctx = c, .base = c->base, .memoria_fin = (uint64_t)sceKernelGetDirectMemorySize() };
    const enum ent_final final = car_prueba(&s, &p, dato, &m);
    if (c->informe)
        fclose(c->informe);
    if (datos_csv)
        fclose(datos_csv);
    avisa(texto_carga(final, &m));
    return final == ENT_CONSEGUIDO ? 0 : 1;
}
