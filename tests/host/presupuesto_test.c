/* presupuesto_test.c - lo que FGNG le quitaria a la reserva de video de GTA VI, contra la memoria de la consola simulada.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * De verdad: la pieza unica (compacto/lanza.c) y las funciones con las que FGNG pide memoria, sacadas de su codigo por
 * tools/trozos_memoria.py. Simulado: el sistema (presupuesto/directa.c), que antes tiene que colocar las peticiones del
 * juego donde las coloco la consola. Con una carpeta como argumento deja ahi sus CSV; todas sus filas dicen "simulado".
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common/ng_inject.h"
#include "compacto/bloque.h"
enum { RECORTE_ENTERO = CP_RECORTE >> 20 }; /* MiB: el de la prueba de entrada, con el campo de movimiento entero */
#include "integra/recorte.h"
enum { RECORTE_INTEGRA = CP_RECORTE >> 20 }; /* el del nucleo integrado, que lo lleva a la mitad (tools/nucleo_integrado.py) */
#include "presupuesto/directa.h"
#include "presupuesto/trozos.h"

static int fallos;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            fallos++; \
        } \
    } while (0)

uint64_t cp_registro(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t cp_reserva(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
struct cp_bloque *cp_bloque_de_prueba;
struct ng_shared *ng_de_prueba;
static struct cp_bloque bloque;
static struct ng_shared fgng;

#define DIR(f) ((uint64_t)(uintptr_t)(f))
#define MIB    DIR_MIB
#define DOS    (2 * MIB)
#define BLOQUE_BYTES 33423360ull
#define NUCLEO_BYTES 0xa0000ull
#define VIDEO_MIB 6236u
#define USO_MAXIMO_MIB 4890u /* medido en la consola el 29-dic, diez minutos */
#define USO_CON_FGNG_MIB 5605u /* lo mismo, con FGNG generando y 5.644 de limite (29-dic, 21:16) */
#define MARGEN    (64 * MIB) /* core/core.h MOTION_RESERVE */

/* --- el juego: lo que pidio en la consola, en su orden (registros/consola-20261229-arranque1 y -arranque2). Lo que hay
 * antes de la reserva y justo despues no se vio pedir: sale de los huecos entre las direcciones --- */
enum { TRAS_LA_RESERVA, TRAS_LO_NO_VISTO, TRAS_68, AL_FINAL, TRAS_3143, TRAS_998, TRAS_1043, TRAS_875, MOMENTOS };
/* En la consola el juego registra ANTES de pedir su reserva (29-dic, 09:15), y despues del trozo de 3143 MiB, que es donde
 * tiene sus pantallas. Entre ese y la reserva no se sabe donde: se prueban los cuatro sitios. Los cuatro primeros momentos son
 * los que supuse antes de verlo */

static const char *const momento[MOMENTOS] = { "tras la reserva", "tras 18 MiB del juego", "tras 86 MiB del juego", "tras 152 MiB del juego",
                                               "antes de la reserva: tras 3143 MiB", "antes de la reserva: tras 998 MiB",
                                               "antes de la reserva: tras 1043 MiB", "antes de la reserva: tras 875 MiB" };
struct sitios {
    uint64_t video, no_visto, p68, p66;
};

static uint64_t da_reserva(uint64_t a, uint64_t b, uint64_t bytes, uint64_t c, uint64_t d, uint64_t salida)
{
    (void)a, (void)b, (void)c, (void)d;
    return (uint64_t)(int64_t)dir_juego(bytes, DOS, (uint64_t *)(uintptr_t)salida);
}
static int32_t registra(int32_t a, int32_t b, int32_t c, const void *lista, int32_t n, uint64_t atributo, int32_t e, uint64_t f)
{
    (void)a, (void)b, (void)c, (void)lista, (void)n, (void)atributo, (void)e, (void)f;
    return 0;
}

static void prepara(uint64_t recorte_mib)
{
    dir_empieza();
    memset(&bloque, 0, sizeof bloque);
    memset(&fgng, 0, sizeof fgng);
    cp_bloque_de_prueba = &bloque, ng_de_prueba = &fgng;
    trozo_interfaz_olvida(), trozo_fsr3_olvida(), trozo_movimiento_olvida();
    struct ng_launch *l = &bloque.l;
    l->fn_alloc_direct = fgng.fn_alloc_direct = DIR(dir_pide);
    l->fn_map_direct = fgng.fn_map_direct = DIR(dir_pon);
    l->fn_munmap = fgng.fn_munmap = DIR(dir_quita);
    l->fn_release_direct = fgng.fn_release_direct = DIR(dir_devuelve);
    fgng.fn_avail_direct = DIR(dir_libre);
    l->direct_end = fgng.direct_end = DIR_TODO;
    l->fn_register = DIR(registra);
    l->block_bytes = BLOQUE_BYTES, l->blocks_want = NG_LAUNCH_BLOCKS, l->display_want = 4;
    bloque.fn_reserva = DIR(da_reserva);
    bloque.reserva_min = 6000 * MIB, bloque.reserva_max = 6400 * MIB;
    bloque.recorte = recorte_mib * MIB, bloque.nucleo_bytes = NUCLEO_BYTES;
}

/* sus cuatro primeros trozos empiezan en multiplos de 1 MiB; los de despues, de 2 */
static uint64_t juego_pide_a(uint64_t mib, uint64_t alineado)
{
    uint64_t en = ~0ull;
    return dir_juego(mib * MIB, alineado, &en) == 0 ? en : ~0ull;
}
static uint64_t juego_pide(uint64_t mib)
{
    return juego_pide_a(mib, DOS);
}

/* la pantalla: aqui es cuando la pieza toma los bloques y la memoria del nucleo */
static void registra_pantallas(void)
{
    static uint64_t lista[2][4] = { { 0x1056520000ull }, { 0x1058500000ull } }, atributo[8];
    EXPECT(cp_registro(1, 0, 0, DIR(lista), 2, DIR(atributo), 0, 0) == 0);
}

static struct sitios arranca_juego(int cuando)
{
    struct sitios s = { ~0ull, 0, 0, 0 };
    static const uint64_t antes[] = { 1207, 3143, 998, 1043, 875 };
    for (unsigned i = 0; i < sizeof antes / sizeof antes[0]; i++) {
        juego_pide_a(antes[i], 0x10000);
        if (i && cuando == TRAS_3143 + (int)i - 1)
            registra_pantallas();
    }
    cp_reserva(0, DIR_TODO, VIDEO_MIB * MIB, DOS, 0, DIR(&s.video));
    if (cuando == TRAS_LA_RESERVA)
        registra_pantallas();
    s.no_visto = juego_pide_a(18, 0x10000);
    if (cuando == TRAS_LO_NO_VISTO)
        registra_pantallas();
    s.p68 = juego_pide(68);
    if (cuando == TRAS_68)
        registra_pantallas();
    s.p66 = juego_pide(66);
    if (cuando == AL_FINAL)
        registra_pantallas();
    return s;
}

/* el simulador coloca lo que se midio donde se midio: la primera prueba sin recorte ni FGNG, y la segunda con 256 menos y los
 * seis bloques tomados al conceder la reserva (entonces sin la memoria del nucleo) */
static void prueba_como_la_consola(void)
{
    prepara(0);
    bloque.reserva_max = 0;
    struct sitios s = arranca_juego(-1);
    EXPECT(s.p68 == 0x34d000000ull && s.p66 == 0x351400000ull && s.p66 + 66 * MIB == DIR_TODO);
    prepara(256);
    bloque.nucleo_bytes = 0;
    s = arranca_juego(TRAS_LA_RESERVA);
    EXPECT(s.video == 0x1c6200000ull && s.p68 == 0x349000000ull && s.p66 == 0x34d400000ull);
    EXPECT(bloque.l.blocks == 6 && bloque.recortadas == 1 && directa.fgng == 6 * BLOQUE_BYTES);
}

/* --- FGNG entero, en su orden --- */
struct caso {
    uint32_t recorte;
    int cuando, fsr3, interfaz;
    uint32_t ancho, alto;
    uint32_t juego_mas; /* MiB que el juego pide despues, antes de que FGNG empiece a generar */
};
struct salida {
    int bloques, nucleo, gpu, generador, interfaz;
    int juego_negado; /* lo que el juego pidio de mas ya no cabia */
    uint64_t max, final, antes_del_generador, suma;
};

static struct salida corre(const struct caso *c)
{
    struct salida s = { 0 };
    prepara(c->recorte);
    const struct sitios j = arranca_juego(c->cuando);
    EXPECT(j.video != ~0ull && j.p68 != ~0ull && j.p66 != ~0ull); /* al juego no le falta nada de lo que pidio */
    s.bloques = (int)bloque.l.blocks, s.nucleo = bloque.nucleo_en != 0;
    if (s.bloques && s.nucleo)
        s.gpu = trozo_nucleo(&fgng) == 0;
    if (c->juego_mas)
        s.juego_negado = juego_pide(c->juego_mas) == ~0ull;
    s.antes_del_generador = dir_mayor(DOS);
    if (s.gpu)
        s.generador = c->fsr3 ? trozo_fsr3(1) == 0 : trozo_movimiento(c->ancho, c->alto);
    if (s.generador && c->interfaz)
        s.interfaz = trozo_interfaz();
    s.max = directa.fgng_max, s.final = dir_mayor(DOS), s.suma = dir_suma_libre();
    return s;
}

static int entero(const struct caso *c, const struct salida *s)
{
    return s->bloques == 6 && s->nucleo && s->gpu && s->generador && (!c->interfaz || s->interfaz);
}

/* FGNG se para: lo suyo vuelve al sistema (sus seis bloques, no: son pantallas hasta que el juego se cierra) */
static void para(void)
{
    if (fgng.uimask_base)
        EXPECT(dir_quita((void *)(uintptr_t)fgng.uimask_base, fgng.uimask_bytes) == 0 &&
               dir_devuelve((int64_t)fgng.uimask_phys, fgng.uimask_bytes) == 0);
    fgng.uimask_base = 0;
    trozo_interfaz_olvida();
    if (fgng.motion_base)
        EXPECT(dir_quita((void *)(uintptr_t)fgng.motion_base, fgng.motion_bytes) == 0 &&
               dir_devuelve((int64_t)fgng.motion_phys, fgng.motion_bytes) == 0);
    fgng.motion_base = 0;
    trozo_movimiento_olvida();
}

static FILE *abre(const char *carpeta, const char *nombre, const char *columnas)
{
    if (!carpeta)
        return 0;
    char ruta[512];
    snprintf(ruta, sizeof ruta, "%s/%s", carpeta, nombre);
    FILE *f = fopen(ruta, "w");
    if (f)
        fprintf(f, "%s\n", columnas);
    return f;
}
static double mib(uint64_t b)
{
    return (double)b / (double)MIB;
}
static const char *si(int v)
{
    return v ? "si" : "no";
}

static void una_fila(FILE *f, const struct caso *c)
{
    const struct salida s = corre(c);
    if (f)
        fprintf(f, "simulado,%u,%s,%s,%ux%u,%s,%d,%s,%s,%s,%s,%s,%.3f,%.3f,%.3f,%.3f,%u,%d\n", c->recorte, momento[c->cuando],
                c->fsr3 ? "FSR3" : "MOTION", c->ancho, c->alto, si(c->interfaz), s.bloques, si(s.nucleo), si(s.gpu), si(s.generador),
                c->interfaz ? si(s.interfaz) : "no pedida", si(entero(c, &s)), mib(s.max), mib(s.antes_del_generador), mib(s.final),
                mib(s.suma), VIDEO_MIB - c->recorte, (int)(VIDEO_MIB - c->recorte) - (int)USO_MAXIMO_MIB);
}

/* cada recorte, cada momento en que el juego puede registrar sus pantallas, cada generador, con y sin capa de interfaz */
static void prueba_recortes(const char *carpeta)
{
    static const uint32_t recortes[] = { 256, 320, 384, 438, 440, 442, 444, 446, 448, 464, 512, 592, 640, 1024 };
    FILE *f = abre(carpeta, "recortes.csv",
                   "origen,recorte_mib,pantallas_registradas,generador,resolucion_interna,capa_de_interfaz,bloques,nucleo,gpu_del_nucleo,"
                   "generador_en_marcha,mascaras,todo,fgng_max_mib,mayor_tramo_antes_del_generador_mib,mayor_tramo_al_final_mib,"
                   "libre_al_final_mib,reserva_del_juego_mib,margen_sobre_el_maximo_medido_mib");
    for (unsigned r = 0; r < sizeof recortes / sizeof recortes[0]; r++)
        for (int cuando = 0; cuando < MOMENTOS; cuando++)
            for (int k = 0; k < 4; k++)
                una_fila(f, &(struct caso){ recortes[r], cuando, k >> 1, k & 1, 2560, 1440, 0 });
    if (f)
        fclose(f);
    for (int cuando = 0; cuando < MOMENTOS; cuando++) {
        struct caso c = { RECORTE_ENTERO, cuando, 0, 1, 2560, 1440, 0 };
        struct salida s = corre(&c);
        EXPECT(entero(&c, &s) && s.final >= MARGEN && trozo_movimiento_fin() <= fgng.motion_bytes && fgng.motion_bytes == 180 * MIB);
        EXPECT(s.max == 6 * BLOQUE_BYTES + NUCLEO_BYTES + DOS + 180 * MIB + 8 * MIB);
        c.recorte = 256; /* el de la prueba de la consola no alcanza: con el, FGNG no genera */
        s = corre(&c);
        EXPECT(s.bloques == 6 && s.gpu && !s.generador);
        c.recorte = 384;
        s = corre(&c);
        EXPECT(!s.generador);
    }
}

/* el recorte mas pequeno con el que esta todo, en el peor de los momentos */
static uint32_t minimo(int fsr3, int interfaz, uint32_t ancho, uint32_t alto)
{
    for (uint32_t r = 192; r <= 1400; r += 2) {
        int bien = 1;
        for (int cuando = 0; bien && cuando < MOMENTOS; cuando++) {
            const struct caso c = { r, cuando, fsr3, interfaz, ancho, alto, 0 };
            const struct salida s = corre(&c);
            bien = entero(&c, &s);
        }
        if (bien)
            return r;
    }
    return 0;
}

/* cuanto puede pedir el juego despues de arrancar, y antes de que FGNG genere, sin que FGNG se quede sin ello: en el peor
 * de los momentos */
static uint32_t aguanta(uint32_t recorte, int fsr3, int interfaz)
{
    for (uint32_t mas = 0;; mas += 2)
        for (int cuando = 0; cuando < MOMENTOS; cuando++) {
            const struct caso c = { recorte, cuando, fsr3, interfaz, 2560, 1440, mas };
            const struct salida s = corre(&c);
            if (!entero(&c, &s) || s.juego_negado)
                return mas ? mas - 2 : 0;
        }
}

static void prueba_margen(const char *carpeta)
{
    static const struct { const char *nombre; int fsr3, interfaz; uint32_t w, h; } q[] = {
        { "MOTION a 2560x1440", 0, 0, 2560, 1440 }, { "MOTION con mascaras a 2560x1440", 0, 1, 2560, 1440 },
        { "MOTION con mascaras a 1920x1080", 0, 1, 1920, 1080 }, { "MOTION con mascaras a 3840x2160", 0, 1, 3840, 2160 },
        { "FSR3", 1, 0, 2560, 1440 }, { "FSR3 con mascaras", 1, 1, 2560, 1440 },
    };
    FILE *f = abre(carpeta, "minimos.csv", "origen,caso,recorte_minimo_mib,sobra_con_448_mib,reserva_del_juego_con_el_minimo_mib");
    for (unsigned i = 0; i < sizeof q / sizeof q[0]; i++) {
        const uint32_t m = minimo(q[i].fsr3, q[i].interfaz, q[i].w, q[i].h);
        if (f)
            fprintf(f, "simulado,%s,%u,%d,%u\n", q[i].nombre, m, 448 - (int)m, VIDEO_MIB - m);
        printf("  recorte minimo, %s: %u MiB\n", q[i].nombre, m);
        if (i == 1)
            EXPECT(m <= 448 && m > 384);
    }
    if (f)
        fclose(f);
    static const uint32_t recortes[] = { 448, 464, 480, 512, 576, 592, 640, 1024 };
    f = abre(carpeta, "presion.csv", "origen,recorte_mib,generador,capa_de_interfaz,el_juego_puede_pedir_despues_mib,reserva_del_juego_mib,"
                                      "margen_sobre_el_maximo_medido_mib");
    for (unsigned r = 0; r < sizeof recortes / sizeof recortes[0]; r++)
        for (int k = 0; k < 4; k++)
            if (f)
                fprintf(f, "simulado,%u,%s,%s,%u,%u,%d\n", recortes[r], k >> 1 ? "FSR3" : "MOTION", si(k & 1),
                        aguanta(recortes[r], k >> 1, k & 1), VIDEO_MIB - recortes[r], (int)(VIDEO_MIB - recortes[r]) - (int)USO_MAXIMO_MIB);
    if (f)
        fclose(f);
    EXPECT(aguanta(RECORTE_ENTERO, 0, 1) >= 128);
    printf("  con 448, despues de arrancar el juego puede pedir %u MiB mas (%u si no hay mascaras)\n", aguanta(448, 0, 1), aguanta(448, 0, 0));
    printf("  con %u, %u MiB mas\n", (unsigned)RECORTE_ENTERO, aguanta(RECORTE_ENTERO, 0, 1));
}

/* --- cada peticion de FGNG negada, de cuatro maneras --- */
static void prueba_errores(const char *carpeta)
{
    static const char *const como[] = { "el sistema niega la memoria", "no deja ponerla a la vista", "la pone sin direccion",
                                        "niega esa y todas las siguientes" };
    FILE *f = abre(carpeta, "errores.csv", "origen,peticion,fallo,bloques,nucleo,gpu_del_nucleo,generador_en_marcha,mascaras,"
                                            "el_juego_sigue,queda_algo_sin_devolver");
    const struct caso c = { 448, AL_FINAL, 0, 1, 2560, 1440, 0 };
    for (unsigned i = 1; i <= 12; i++)
        for (unsigned k = 0; k < 4; k++) {
            prepara(c.recorte);
            arranca_juego(-1);
            *(k == 0 ? &directa.niega_pedir : k == 1 ? &directa.niega_poner : k == 2 ? &directa.sin_direccion : &directa.niega_desde) = i;
            registra_pantallas(); /* aqui dentro se comprueba que el juego recibe un 0 */
            const int bloques = (int)bloque.l.blocks, nucleo = bloque.nucleo_en != 0;
            const int gpu = bloques && nucleo && trozo_nucleo(&fgng) == 0;
            const int genera = gpu && trozo_movimiento(2560, 1440), mascaras = genera && trozo_interfaz();
            EXPECT(bloques == 0 || bloques == 6);
            EXPECT((bloques == 6) == nucleo);
            if (!bloques)
                EXPECT(directa.fgng == 0);
            para();
            const uint64_t debe = bloques ? 6 * BLOQUE_BYTES + NUCLEO_BYTES + (gpu ? DOS : 0) : 0;
            EXPECT(directa.fgng == debe && directa.malas == 0);
            if (f)
                fprintf(f, "simulado,%u,%s,%d,%s,%s,%s,%s,si,%s\n", i, como[k], bloques, si(nucleo), si(gpu), si(genera), si(mascaras),
                        si(directa.fgng != debe));
        }
    if (f)
        fclose(f);
}

/* el generador se para, vuelve y cambia de resolucion miles de veces: no se pierde memoria. Segun por que resolucion empiece
 * puede quedarse sin sitio: las mascaras se ponen justo encima de lo suyo, y FGNG solo pide de nuevo cuando necesita mas */
static uint32_t muchas_veces(uint32_t recorte, int cuando, int empieza_a_1440, int ultimo_hueco, unsigned vueltas, uint32_t *malas)
{
    static const uint32_t lados[][2] = { { 2560, 1440 }, { 1920, 1080 }, { 1280, 720 }, { 2240, 1260 } };
    prepara(recorte);
    directa.ultimo_hueco = ultimo_hueco;
    arranca_juego(cuando);
    EXPECT(trozo_nucleo(&fgng) == 0);
    const uint64_t mayor = dir_mayor(DOS), suma = dir_suma_libre();
    uint32_t azar = 1, negadas = 0;
    for (unsigned i = 0; i < vueltas; i++) {
        if (empieza_a_1440 && !fgng.motion_base)
            negadas += !trozo_movimiento(2560, 1440);
        azar = azar * 1664525u + 1013904223u;
        const uint32_t *l = lados[azar >> 28 & 3];
        negadas += !trozo_movimiento(l[0], l[1]);
        if (azar >> 27 & 1)
            negadas += !trozo_interfaz();
        if (azar >> 26 & 1) {
            para();
            EXPECT(dir_mayor(DOS) == mayor && dir_suma_libre() == suma);
        }
    }
    para();
    EXPECT(dir_mayor(DOS) == mayor && dir_suma_libre() == suma && directa.malas == 0);
    *malas = directa.malas;
    return negadas;
}

static void prueba_muchas_veces(const char *carpeta)
{
    static const uint32_t recortes[] = { 448, 464, 512, 544, 576, 592, 608, 640, 1024 };
    FILE *f = abre(carpeta, "cambios-de-resolucion.csv", "origen,recorte_mib,hueco_que_elige_el_sistema,empieza_a,vueltas,peticiones_negadas,memoria_perdida");
    for (unsigned r = 0; r < sizeof recortes / sizeof recortes[0]; r++)
        for (int j = 0; j < 4; j++) {
            const int k = j & 1, ultimo = j >> 1;
            const unsigned vueltas = 5000;
            uint32_t malas = 0;
            uint32_t n = muchas_veces(recortes[r], AL_FINAL, k, ultimo, vueltas, &malas);
            for (int cuando = TRAS_3143; cuando < MOMENTOS; cuando++) { /* la cifra que cuenta: la peor */
                uint32_t mal = 0;
                const uint32_t otra = muchas_veces(recortes[r], cuando, k, ultimo, vueltas, &mal);
                n = otra > n ? otra : n, malas += mal;
            }
            if (f)
                fprintf(f, "simulado,%u,%s,%s,%u,%u,%s\n", recortes[r], ultimo ? "el ultimo" : "el primero", k ? "2560x1440" : "cualquiera", vueltas, n, si(malas != 0));
            if (!ultimo)
                printf("  %u MiB, 5.000 paradas y cambios, empezando a %s: %u negadas\n", recortes[r], k ? "2560x1440" : "cualquier resolucion", n);
            if (k || recortes[r] >= RECORTE_ENTERO)
                EXPECT(n == 0);
            else if (recortes[r] == 448)
                EXPECT(n > 0); /* el problema conocido: si deja de salir, hay que mirar por que */
        }
    if (f)
        fclose(f);
}

/* lo que FGNG mira es el mayor tramo seguido, no la suma; y las mascaras se quedan sin sitio antes de tocar el margen */
static void prueba_tramos(void)
{
    prepara(440);
    arranca_juego(AL_FINAL);
    EXPECT(trozo_nucleo(&fgng) == 0 && trozo_movimiento(2560, 1440) && !trozo_interfaz() && dir_mayor(DOS) >= MARGEN);
    prepara(448);
    arranca_juego(AL_FINAL);
    EXPECT(trozo_nucleo(&fgng) == 0 && trozo_movimiento(1920, 1080) && trozo_interfaz());
    const uint64_t arriba = dir_mayor(DOS), suma = dir_suma_libre();
    trozo_movimiento_suelta();
    EXPECT(dir_mayor(DOS) == arriba && dir_suma_libre() == suma + 102 * MIB);
    EXPECT(!trozo_movimiento(2560, 1440)); /* sumando habria sitio; seguido, no */
}

/* El nucleo integrado: el campo de movimiento a la mitad, que es como si el juego dibujara a la mitad de su tamano. Cuanto se le puede quitar
 * de menos al juego, con lo mismo que se le pidio al recorte de 592: que quepa todo en el peor momento, que el juego pueda pedir 128 MiB mas por
 * su cuenta, y que no se niegue nada en 5.000 paradas y cambios de resolucion, empiece por la que empiece */
static int cabe_integrado(uint32_t recorte, uint32_t mas, uint32_t ancho, uint32_t alto)
{
    for (int cuando = 0; cuando < MOMENTOS; cuando++) {
        const struct caso c = { recorte, cuando, 0, 1, ancho / 2, alto / 2, mas };
        const struct salida s = corre(&c);
        if (!entero(&c, &s) || s.juego_negado || s.final < MARGEN)
            return 0;
    }
    return 1;
}
static uint32_t negadas_integrado(uint32_t recorte, int ultimo_hueco)
{
    static const uint32_t lados[][2] = { { 1280, 720 }, { 960, 540 }, { 640, 360 }, { 1120, 630 } };
    uint32_t azar = 1, negadas = 0;
    prepara(recorte);
    directa.ultimo_hueco = ultimo_hueco;
    arranca_juego(AL_FINAL);
    EXPECT(trozo_nucleo(&fgng) == 0);
    const uint64_t mayor = dir_mayor(DOS), suma = dir_suma_libre();
    for (unsigned i = 0; i < 5000; i++) {
        azar = azar * 1664525u + 1013904223u;
        const uint32_t *l = lados[azar >> 28 & 3];
        negadas += !trozo_movimiento(l[0], l[1]);
        if (azar >> 27 & 1)
            negadas += !trozo_interfaz();
        if (azar >> 26 & 1)
            para();
    }
    para();
    EXPECT(dir_mayor(DOS) == mayor && dir_suma_libre() == suma && directa.malas == 0);
    return negadas;
}
static void prueba_integrado(const char *carpeta)
{
    static const uint32_t recortes[] = { 304, 312, 320, 352, 384, 416, 448, 480, 512, 592 };
    /* antes, que el simulador acierte: con 592, la consola dijo 400 MiB de hueco con los bloques y el nucleo ya tomados, y 46 del campo */
    prepara(RECORTE_ENTERO);
    arranca_juego(TRAS_998);
    EXPECT(dir_mayor(DOS) == 400 * MIB && trozo_nucleo(&fgng) == 0 && trozo_movimiento(1280, 720) && fgng.motion_bytes == 46 * MIB);
    FILE *f = abre(carpeta, "integrado.csv", "origen,recorte_mib,cabe_todo,el_juego_puede_pedir_despues_mib,negadas_en_5000_cambios,"
                                             "reserva_del_juego_mib,margen_sobre_el_maximo_con_fgng_mib");
    for (unsigned r = 0; r < sizeof recortes / sizeof recortes[0]; r++) {
        const uint32_t q = recortes[r];
        const int cabe = cabe_integrado(q, 0, 2560, 1440);
        uint32_t mas = 0;
        while (cabe && cabe_integrado(q, mas + 2, 2560, 1440))
            mas += 2;
        const uint32_t una = negadas_integrado(q, 0), otra = negadas_integrado(q, 1), negadas = una > otra ? una : otra;
        if (f)
            fprintf(f, "simulado,%u,%s,%u,%u,%u,%d\n", q, si(cabe), mas, negadas, VIDEO_MIB - q, (int)(VIDEO_MIB - q) - (int)USO_CON_FGNG_MIB);
        printf("  integrado, %u MiB: %s, el juego puede pedir %u mas, %u negadas\n", q, cabe ? "cabe" : "no cabe", mas, negadas);
        EXPECT(cabe == (q >= 312));
        if (q == RECORTE_INTEGRA)
            EXPECT(mas >= 128 && negadas == 0);
    }
    EXPECT(cabe_integrado(RECORTE_INTEGRA, 0, 3840, 2160)); /* aunque el juego dibujara a 4K */
    if (f)
        fclose(f);
}

static void prueba_efectos(void)
{
    const struct caso c = { 448, AL_FINAL, 0, 1, 2560, 1440, 0 };
    int64_t fisica = 0;
    corre(&c);
    const int rc = trozo_efectos(34 * MIB, &fisica); /* el efecto L3+R3, que solo hace falta con otra resolucion */
    printf("  el efecto L3+R3 con 448: %s\n", rc == 0 ? "cabe" : "no cabe (FGNG lo deja sin hacer)");
}

static double ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}
static void prueba_coste(void)
{
    static uint64_t lista[2][4] = { { 1 }, { 2 } }, atributo[8];
    prepara(448);
    arranca_juego(AL_FINAL);
    const double t = ns();
    for (int i = 0; i < 1000000; i++)
        cp_registro(1, 0, 0, DIR(lista), 2, DIR(atributo), 0, 0);
    printf("  la pieza, en este Mac: %.0f ns por registro de pantallas (el juego hace uno al arrancar)\n", (ns() - t) / 1e6);
}

int main(int argc, char **argv)
{
    const char *carpeta = argc > 1 ? argv[1] : 0;
    prueba_como_la_consola();
    prueba_recortes(carpeta);
    prueba_margen(carpeta);
    prueba_errores(carpeta);
    prueba_muchas_veces(carpeta);
    prueba_tramos();
    prueba_integrado(carpeta);
    prueba_efectos();
    prueba_coste();
    dir_termina();
    printf("presupuesto_test: %s\n", fallos ? "FALLOS" : "bien");
    return fallos != 0;
}
