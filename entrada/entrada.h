/* entrada.h - la prueba de entrada: el nucleo de FGNG dentro de GTA VI 01.003.000, sin generar fotogramas.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Averigua lo que faltaba antes de generar: si el juego arranca con 592 MiB menos en su reserva de video, si la consola
 * deja ejecutar el nucleo en memoria propia, y si la GPU cumple ordenes de FGNG puestas en la lista del juego. Cada paso
 * empieza solo si el anterior ha salido bien:
 *   1. al abrirse el juego: la pieza de arranque; recorta la reserva y toma los seis bloques y la memoria del nucleo
 *   2. un rato despues, en el menu: el nucleo a su memoria, permiso de ejecucion y el puntero del cambio de imagen
 *   3. las comprobaciones de FGNG: cien dibujos pequenos en memoria suya, la copia de un bloque a otro y su reparto en
 *      pantalla; todo se vuelve a leer y se compara
 *   4. el nucleo fuera, y diez minutos mirando la memoria del juego
 *
 * No genera porque el nucleo lleva la espera de FGNG puesta (struct ng_shared fg_hold): pasa sus comprobaciones y se queda
 * parado antes de medir la pantalla y de tomar la memoria del movimiento. Nada de este programa quita esa espera. Si aun
 * asi se viera un fotograma suyo, la prueba lo saca y termina.
 *
 * Del juego solo se tocan datos en la RAM, nunca su codigo. Todo pasa por struct arr_sistema (arranque/sistema.h): la
 * consola en ps5.c, un juego simulado en tests/host/entrada_test.c.
 */
#ifndef ENTRADA_ENTRADA_H
#define ENTRADA_ENTRADA_H

#include "../arranque/sistema.h"
#include "bloque.h"

enum ent_final {
    ENT_NADA_ESCRITO,  /* algo no coincidia: el juego sigue como estaba */
    ENT_DESHECHO,      /* fallo una escritura y se devolvio todo */
    ENT_A_MEDIAS,      /* fallo una escritura y no se pudo devolver todo */
    ENT_CERRADO,       /* el juego se cerro durante la prueba */
    ENT_SIN_REGISTRO,  /* el juego no registro sus pantallas por la pieza */
    ENT_SIN_MEMORIA,   /* no hubo recorte, o no quedo sitio para lo de FGNG */
    ENT_NUCLEO_FUERA,  /* hay memoria, pero el nucleo no ha podido entrar: no ha llegado a ejecutarse nada suyo */
    ENT_NUCLEO_MAL,    /* el nucleo ha entrado y alguna comprobacion ha fallado; la prueba termina ahi */
    ENT_MEMORIA_JUSTA, /* las comprobaciones bien, pero al juego le falta la memoria recortada */
    ENT_CONSEGUIDO     /* todas las comprobaciones bien, y el juego abierto y con memoria hasta el final */
};

/* lo que se mete en el juego */
struct ent_piezas {
    const uint8_t *lanza, *giro, *nucleo;
    uint32_t lanza_bytes, giro_bytes, nucleo_bytes;
    uint64_t ticks_por_segundo; /* del contador del procesador */
};

enum ent_final ent_prueba(const struct arr_sistema *s, const struct ent_piezas *p);

/* --- lo que se reparten los archivos de esta carpeta --- */

enum ent_ganchos { ENT_RESERVA, ENT_REGISTRO, ENT_CAMBIO, ENT_GANCHOS };

/* lo que se sabe del juego antes de escribir en el */
struct ent_plan {
    uint64_t original[ENT_GANCHOS];
    struct cp_bloque bloque;
    uint32_t region_bytes; /* la memoria del nucleo */
};

void ent_di(const struct arr_sistema *s, const char *f, ...) __attribute__((format(printf, 2, 3)));

/* engancha.c */
int ent_engancha(const struct arr_sistema *s, const struct ent_piezas *p, struct ent_plan *plan, enum ent_final *final);
uint32_t ent_puntero(enum ent_ganchos g);
uint64_t ent_reconoce(const struct arr_sistema *s, enum ent_ganchos g); /* la funcion del sistema de ese puntero; 0 = no lo es */
int ent_para(const struct arr_sistema *s); /* 0 = parado; lo intenta tres veces */

/* nucleo.c */
int ent_mete_nucleo(const struct arr_sistema *s, const struct ent_piezas *p, const struct ent_plan *plan,
                    const struct cp_bloque *b, enum ent_final *final);

/* comprueba.c */
enum ent_veredicto { ENT_SIGUE, ENT_BIEN, ENT_MAL };
enum ent_veredicto ent_juzga(const struct ng_shared *n, const char **por_que);
enum ent_final ent_comprueba(const struct arr_sistema *s, const struct ent_plan *plan, unsigned *ms);

#endif
