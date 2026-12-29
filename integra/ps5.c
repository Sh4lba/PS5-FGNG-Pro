/* ps5.c - la integracion en la consola: espera a que se abra GTA VI, la hace una vez y termina. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hay que enviarla con el juego cerrado. Salen dos programas de este archivo: con INT_GENERA 0 (el de siempre) conecta todo y no genera; con
 * INT_GENERA 1 espera al archivo CARPETA/jugando.txt, genera 15 segundos, se queda en pausa y, si aparece CARPETA/sigue.txt, genera cinco
 * minutos mas. En la consola escribe CARPETA/integra.txt y CARPETA/integra.csv; para acabar antes basta con dejar un
 * archivo CARPETA/para.txt. */
#ifndef INT_GENERA
#define INT_GENERA 0
#endif
#if INT_GENERA && defined(INT_SIN_GENERAR)
#error "o genera, o no lleva con que generar"
#endif
#define ENT_SOLO_CONSOLA
#define ETIQUETA "[integra] "
#include "../entrada/ps5.c"
#include "integra.h"

#define PARA CARPETA "/para.txt"
#if INT_GENERA
static const char *const senales[] = { [INT_JUGANDO] = CARPETA "/jugando.txt", [INT_SIGUE] = CARPETA "/sigue.txt" };
static int senal(void *ctx, enum int_senal cual)
{
    (void)ctx;
    return unlink(senales[cual]) == 0;
}
#endif

extern const uint8_t int_escala_bin[], int_nucleo_img[];
extern const uint32_t int_escala_bin_len, int_nucleo_img_len;

static FILE *datos_csv;

static void dato(void *ctx, const char *fila)
{
    (void)ctx;
    if (!datos_csv)
        return;
    fprintf(datos_csv, "%s\n", fila);
    fflush(datos_csv); /* si el juego se cierra o la consola se reinicia, lo medido queda */
}

static uint64_t reloj(void *ctx)
{
    uint32_t bajo, alto;
    (void)ctx;
    __asm__ volatile("rdtsc" : "=a"(bajo), "=d"(alto));
    return (uint64_t)alto << 32 | bajo;
}

static int piden_parar(void *ctx)
{
    (void)ctx;
    return unlink(PARA) == 0;
}

static const char *texto_integra(enum ent_final f, const struct int_resultado *r)
{
    switch (f) {
    case ENT_CONSEGUIDO:   return INT_GENERA ? "Prueba FGNG: terminada y retirada. El juego sigue sin ella" :
                                               "Prueba FGNG: todo conecta. No se ha generado nada";
    case ENT_NUCLEO_MAL:   return r->generado ? "Prueba FGNG: ha generado y se ha retirado antes de tiempo" :
                                                "Prueba FGNG: retirada sin generar. El motivo esta en integra.txt";
    case ENT_NUCLEO_FUERA: return "Prueba FGNG: terminada. El nucleo no ha entrado";
    case ENT_SIN_MEMORIA:  return "Prueba FGNG: terminada. No queda sitio para FGNG";
    case ENT_SIN_REGISTRO: return "Prueba FGNG: terminada. No he visto las pantallas del juego";
    case ENT_CERRADO:      return "Prueba FGNG: el juego se ha cerrado. El motivo esta en integra.txt";
    case ENT_A_MEDIAS:     return "Prueba FGNG: ha fallado a medias. CIERRA EL JUEGO";
    case ENT_DESHECHO:     return "Prueba FGNG: no se pudo aplicar. El juego sigue como estaba";
    case ENT_MEMORIA_JUSTA:
    case ENT_NADA_ESCRITO: break;
    }
    return "Prueba FGNG: no he tocado el juego. El motivo esta en integra.txt";
}

int main(void)
{
    static struct int_resultado r;
    struct consola *c = &consola;
    permisos_propios();
    if (busca_juego() > 0) {
        avisa("Prueba FGNG: el juego ya esta abierto. Cierralo y enviame otra vez");
        return 1;
    }
    avisa(INT_GENERA ? "Prueba FGNG: lista, va a GENERAR fotogramas. Abre GTA VI ahora" : "Prueba FGNG: lista, sin generar. Abre GTA VI ahora");
    if (!espera_juego(c)) {
        avisa("Prueba FGNG: no he encontrado GTA VI abierto. Fin");
        return 1;
    }
    mkdir(CARPETA, 0777);
    unlink(PARA);
#if INT_GENERA
    unlink(senales[INT_JUGANDO]), unlink(senales[INT_SIGUE]);
#endif
    c->informe = fopen(CARPETA "/integra.txt", "w");
    datos_csv = fopen(CARPETA "/integra.csv", "w");
    if (!c->informe || !datos_csv)
        klog_printf(ETIQUETA "no se puede crear un archivo: %s; el informe queda en este registro\n", strerror(errno));
    const struct ent_piezas p = { ent_lanza_bin, ng_stub_bin, int_nucleo_img, ent_lanza_bin_len, ng_stub_bin_len, int_nucleo_img_len,
                                  sceKernelGetTscFrequency() };
    const struct int_medios m = { int_escala_bin, int_escala_bin_len, reloj, piden_parar, dato, INT_GENERA,
#if INT_GENERA
                                 senal,
#endif
    };
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion_fgng, .parar = parar, .seguir = seguir,
                                   .ejecutable = ejecutable_fgng, .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso,
                                   .ctx = c, .base = c->base, .memoria_fin = (uint64_t)sceKernelGetDirectMemorySize() };
    const enum ent_final final = int_prueba(&s, &p, &m, &r);
    if (c->informe)
        fclose(c->informe);
    if (datos_csv)
        fclose(datos_csv);
    avisa(texto_integra(final, &r));
    return final == ENT_CONSEGUIDO ? 0 : 1;
}
