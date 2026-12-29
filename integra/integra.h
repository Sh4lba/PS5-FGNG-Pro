/* integra.h - FGNG dentro de GTA VI 01.003.000: de 30 a 60 fotogramas, durante unos minutos y con marcha atras.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La entrada es la que ya funciono en la consola (entrada/): la memoria al arrancar, el nucleo dentro con la generacion en espera y sus
 * comprobaciones. A partir de ahi, lo nuevo, y cada paso solo si el anterior ha salido bien:
 *   1. conecta.c: con el nucleo aun en espera, sus ajustes, las funciones del reparto regular y la pieza del escalador
 *   2. se espera a que el juego llame a su escalador en cada fotograma, con imagenes como las que FGNG sabe leer
 *   3. solo en el programa que genera, y cuando quien juega avisa de que ya esta en la partida: se suelta la espera durante un primer tramo
 *      corto y se queda en pausa. Si avisa de que se ha visto bien, vienen los demas: tramos con la generacion puesta y tramos en pausa, para
 *      comparar en la misma partida. Cada segundo, una fila de medidas (medida.c)
 *   4. a la primera anomalia, si alguien deja el archivo de parada o al cumplirse el tiempo: el nucleo fuera y los punteros del juego
 *      como estaban
 *
 * Del juego solo se tocan datos en la RAM: nada de sus archivos, de su codigo ni de sus protecciones. Todo se va al cerrar el juego.
 */
#ifndef INTEGRA_INTEGRA_H
#define INTEGRA_INTEGRA_H

#include "../entrada/entrada.h"
#include "bloque.h"

#define INT_GRUPOS NG_MO_GPU_GROUPS

/* una lectura de todo lo que publica el nucleo */
struct int_muestra {
    uint64_t reloj; /* el contador del procesador al leerla */
    struct ng_shared n;
    struct ng_apply escala;
    struct int_ritmo ritmo;
    int hay_ritmo;
    uint64_t en_uso, maximo; /* la memoria de video del juego */
    uint8_t rechazado;
};

/* lo que ha pasado entre dos lecturas, por segundo. Un fotograma anadido es interpolado, copia de uno del juego (menus, cortes de camara) o
 * mezcla de los dos: van aparte, y solo el primero cuenta como interpolado */
struct int_cifras {
    double segundos, reales, interpolados, copias, mezclas, mostrados;
    double gpu_ms, gpu_grupo_ms[INT_GRUPOS]; /* por fotograma del juego; < 0 = sin medida */
    double latencia_ms;                      /* con generacion o en pausa, lo que haya; < 0 = sin medida */
    double escalador;                        /* llamadas del juego a su escalador */
    double esperan;                          /* cambios de imagen a la espera, al leer */
};

/* un tramo o varios juntos */
struct int_suma {
    double segundos, reales, interpolados, copias, mezclas, mostrados, gpu_ms, gpu_max_ms, latencia_ms;
    unsigned medidas, con_gpu, con_latencia, flojos; /* flojos: segundos con menos de INT_MOSTRADOS_MIN mostrados */
};
#define INT_MOSTRADOS_MIN 56.0

struct int_resultado {
    struct int_suma con, sin;
    char motivo[160]; /* por que se retiro antes de tiempo; vacio = no lo hizo */
    int generado;     /* 1 = se llego a ver algun fotograma interpolado */
};

/* lo que la persona que juega dice por fuera del juego, una vez cada cosa. El menu y las cargas usan el mismo escalador y la misma memoria
 * que la partida (consola, 29 de diciembre): desde aqui no se distinguen, asi que no se adivina */
enum int_senal { INT_JUGANDO /* ya esta en la partida */, INT_SIGUE /* el primer tramo se ha visto bien */ };

/* lo que hace falta ademas de struct ent_piezas y struct arr_sistema */
struct int_medios {
    const uint8_t *escala; /* la pieza del escalador */
    uint32_t escala_bytes;
    uint64_t (*reloj)(void *ctx);
    int (*piden_parar)(void *ctx);
    void (*dato)(void *ctx, const char *fila); /* una fila del CSV */
    int genera; /* 0 = todo menos soltar la espera */
#ifndef INT_SIN_GENERAR
    int (*senal)(void *ctx, enum int_senal cual); /* 1 = la han dado; al leerla se gasta */
#endif
};

enum ent_final int_prueba(const struct arr_sistema *s, const struct ent_piezas *p, const struct int_medios *m, struct int_resultado *r);

/* --- lo que se reparten los archivos de esta carpeta --- */

/* conecta.c */
enum int_conexion { INT_CONECTADO, INT_SIN_CONECTAR, INT_CONEXION_ROTA /* un puntero que no se puede devolver */ };
enum int_conexion int_conecta(const struct arr_sistema *s, const struct ent_plan *plan, const struct int_medios *m);
int int_imagenes_buenas(const struct ng_apply *a, const char **por_que);

/* salida.c */
int int_escribe(const struct arr_sistema *s, uint32_t en, const void *de, size_t n); /* 0 = escrito, con el juego parado; tres intentos */
int int_saca(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms); /* 1 = los dos punteros devueltos */

/* medida.c */
int int_lee(const struct arr_sistema *s, const struct int_medios *m, struct int_muestra *a); /* 0 = leida */
void int_cifras(const struct int_muestra *antes, const struct int_muestra *ahora, uint64_t ticks_por_segundo, struct int_cifras *c);
void int_acumula(struct int_suma *t, const struct int_cifras *c);
extern const char int_cabecera[];
void int_fila(char *t, size_t n, unsigned segundo, const char *tramo, const struct int_cifras *c, const struct int_muestra *a);

/* juicio.c: la vigilancia mientras genera. NULL = todo sigue bien; si no, por que hay que retirarse */
struct int_vigila {
    uint64_t desde;      /* cuando empezo este tramo */
    uint64_t giro_desde, giros; /* la ultima vez que el juego cambio de imagen, y cuantas iban */
    uint64_t lento_desde, mezcla_desde, parado_desde; /* desde cuando dura cada cosa; 0 = no pasa */
    uint32_t warp, llamadas; /* al empezar el tramo */
    int empezado;
};
const char *int_juzga(struct int_vigila *v, const struct int_muestra *a, const struct int_cifras *c, int en_pausa, uint64_t ticks_por_segundo);

#endif
