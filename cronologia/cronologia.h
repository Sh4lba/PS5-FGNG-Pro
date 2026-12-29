/* cronologia.h - la medicion de tres minutos desde fuera del juego: cuando esta abierta la lista de ordenes del hilo de
 * dibujo de GTA VI 01.003.000 y cuando no, fotograma a fotograma. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Solo lee. `struct cro_sistema` no tiene ninguna funcion para escribir en el juego, pararlo ni enviarle senales, y toda
 * lectura pasa antes por el mapa de memoria del sistema: solo paginas que se pueden leer y que no son codigo.
 *
 * La primera lectura (29-dic) vio la lista valida en 95 de 679 miradas sueltas. Eso puede ser que el juego la abra solo
 * en algunos fotogramas (un problema de sincronizacion, que impediria generar en los demas) o que las miradas cayeran
 * tarde (un error de muestreo). Aqui se mira muchas veces por fotograma, se apunta el mayor hueco entre dos miradas, y
 * los fotogramas con un hueco grande no se juzgan.
 */
#ifndef CRONOLOGIA_H
#define CRONOLOGIA_H

#include <stddef.h>
#include <stdint.h>

#define CRO_ZONAS_MAX    4096
#define CRO_CONTEXTOS    2u       /* hilos que se siguen a la vez: cada lectura cuesta unos 0,12 ms en la consola */
#define CRO_HILOS_MAX    512u
#define CRO_MEDIDA_US    180000000ull
#define CRO_PERIODO_US   1000u    /* entre dos miradas, si leer cuesta poco */
#define CRO_CARGA        2u       /* el programa lee, como mucho, uno de cada tantos microsegundos */
#define CRO_HUECO_MAX_US 2000u    /* con un hueco mayor, el fotograma no se juzga (la lista parece abierta unos 4,7 ms) */

struct cro_zona {
    uint64_t desde, hasta;
    int lee, escribe, ejecuta;
    int propia;  /* memoria corriente del proceso: ni un archivo, ni memoria directa */
    int directa; /* memoria directa: de ahi reparte el juego la suya, tambien la de sus hilos */
};

struct cro_hilo_sistema {
    uint32_t numero;
    char nombre[20];
};

struct cro_sistema {
    int (*leer)(void *ctx, uint64_t dir, void *a, size_t n); /* 0 = leidos */
    int (*mapa)(void *ctx, struct cro_zona *z, int max);     /* cuantas zonas, por orden; -1 = no se sabe */
    int (*hilos)(void *ctx, struct cro_hilo_sistema *h, int max); /* los hilos del juego segun el sistema; -1 = no se sabe */
    int (*abierto)(void *ctx);                               /* 1 = el juego sigue abierto */
    uint64_t (*ahora_us)(void *ctx);
    void (*esperar_us)(void *ctx, uint32_t us);
    void (*linea)(void *ctx, const char *texto);             /* una linea del informe */
    void (*fotograma)(void *ctx, const char *fila);          /* una fila de fotogramas.csv */
    void (*mirada)(void *ctx, const char *fila);             /* una fila de miradas.csv */
    void *ctx;
    uint64_t base;      /* donde esta cargado el juego */
    const char *origen; /* "consola" o "simulado": va en cada fila */
};

enum cro_final {
    CRO_OTRA_VERSION, /* no es la 01.003.000: no se ha medido nada */
    CRO_SIN_LISTA,    /* no se ha encontrado el hilo de dibujo: no dice nada de su lista */
    CRO_SIN_MARCA,    /* no se ve cuando cambia de fotograma: no se puede juzgar */
    CRO_MUESTREO,     /* demasiados huecos entre miradas: no concluyente */
    CRO_SIEMPRE,      /* la lista se abre en todos los fotogramas: el 14 % era un error de muestreo */
    CRO_REPARTIDA,    /* se abre en todos, pero cada vez en un hilo */
    CRO_A_VECES,      /* solo en algunos fotogramas: es del juego, no de la medida */
    CRO_DUDOSA,       /* entre lo uno y lo otro */
    CRO_OTRO_HILO,    /* lo que se ha seguido no se parece al hilo del escalador: no dice nada de su lista */
    CRO_CERRADO,      /* el juego se ha cerrado */
    CRO_ANOMALIA      /* parada por precaucion */
};

struct cro_resultado {
    uint32_t fotogramas, juzgados, vistos, vistos_en_alguno, en_la_marca, miradas, partidas;
    uint32_t contextos, principal;
    double fps, abierta;       /* fotogramas por segundo; parte del tiempo que la lista principal esta abierta, 0..1 */
    double tras_la_marca_ms;   /* mediana de lo que sigue abierta despues de la marca */
    double periodo_ms, medido_s;
    uint32_t posibles;         /* hilos seguidos que podrian ser el del escalador */
    int con_aviso;             /* y lo son porque llevan el aviso que el juego pone alrededor del escalador */
    uint32_t hilos, numerados; /* encontrados en la memoria, y cuantos reconoce el sistema */
    double al_cambiar;         /* hilos con lista escrita y aviso justo al cambiar de fotograma, de media */
};

enum cro_final cro_mide(const struct cro_sistema *s, struct cro_resultado *r);
const char *cro_texto(enum cro_final f);

#define CRO_COLUMNAS_FOTOGRAMA \
    "origen,fotograma,ms,duracion_ms,miradas,hueco_max_ms,juzgado,hilo,estado_en_la_marca,miradas_abierta,abierta_tras_la_marca_ms,abierta_en_algun_hilo"
#define CRO_COLUMNAS_MIRADA "origen,us,coste_us,marca_nueva,hilo,estado,bytes_escritos,contexto,aviso"

#endif
