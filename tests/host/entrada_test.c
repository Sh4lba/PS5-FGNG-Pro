/* entrada_test.c - la prueba de entrada (entrada/) contra un juego, un sistema y una GPU de mentira. Las dos piezas y el nucleo de
 * FGNG son los de verdad, compilados para este ordenador (tools/nucleo_nativo.py). SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   entrada_test <lanza.bin> <stub.bin> <core.img>
 *
 * No demuestra nada de la consola: ni que deje ejecutar el nucleo, ni que su GPU haga lo que aqui se supone. */
#include "entrada_juego.h"

static uint8_t *lee_archivo(const char *ruta, uint32_t *n)
{
    FILE *f = fopen(ruta, "rb");
    if (!f || fseek(f, 0, SEEK_END) != 0)
        exit(2);
    *n = (uint32_t)ftell(f);
    rewind(f);
    uint8_t *p = malloc(*n);
    if (!p || fread(p, 1, *n, f) != *n)
        exit(2);
    fclose(f);
    return p;
}

/* el cambio de imagen, como antes de la prueba */
static int cambio_suyo(void)
{
    return ve64(ENLACE_CAMBIO) == DIR(f_cambio);
}
/* el juego entero como antes: sus punteros, su cola vacia y sin permiso */
static int intacto(void)
{
    int bien = !jg->ejecutable && cambio_suyo() && ve64(ENLACE_AMPR_GIVE) == DIR(f_ampr) && ve64(ENLACE_REGISTRO) == DIR(f_registro);
    for (uint32_t p = FIN_DATOS; p < FIN_PAGINA; p++)
        bien = bien && *en(p) == 0;
    return bien;
}
static int dice(const char *t)
{
    return strstr(jg->texto, t) != NULL;
}
static unsigned tomadas(void)
{
    unsigned n = 0;
    for (unsigned i = 0; i < 16; i++)
        n += so.tomada[i].en != 0;
    return n;
}

/* con lo que haya quedado dentro, el juego sigue cambiando de imagen */
static void sigue_jugando(void)
{
    const unsigned antes = so.cambios;
    esperar(NULL, 5000);
    EXPECT(so.cambios > antes + 100 && !so.ritmos && !datos_fgng()->extra_flips && !so.malos);
}

static void normal(unsigned ver)
{
    EXPECT(prueba() == ENT_CONSEGUIDO && jg->avisos == 2);
    EXPECT(gfx.dibujos == 100 && gfx.copias == 1 && gfx.repartos == 1);
    EXPECT(cambio_suyo() && jg->ejecutable);
    /* el nucleo ha devuelto lo suyo: quedan los seis bloques, que estan registrados como pantallas */
    EXPECT(tomadas() == 6 && datos_fgng()->state == NG_ST_STOPPED && datos_fgng()->released == 3 && !datos_fgng()->release_rc);
    EXPECT(!datos_fgng()->extra_flips && !datos_fgng()->show_flips && datos_fgng()->fg_hold == 1);
    EXPECT(dice("dibujos: 100 bien de 100") && dice("fotogramas generados: 0") && dice("maximo 4890 MiB de 5644, rechazos 0"));
    /* la reserva que ve el sistema: 592 MiB menos; y las pantallas del juego registradas con cuatro detras */
    const struct cp_bloque *b = (const void *)en(ENT_LANZAMIENTO_EN);
    EXPECT(b->recortadas == 1 && b->l.expanded && b->l.first_index == 2);
    EXPECT(so.libre == (592 + 5) * ENT_MIB - 6 * ENT_BLOQUE_BYTES);
    if (ver)
        printf("%s", jg->texto);
}

/* las escrituras de una prueba entera, para fallar en cada una */
#define DE_ARRANQUE 5u /* el bloque, dos piezas y dos punteros */
#define DEL_NUCLEO  (9u + 2u + 2u) /* nueve trozos de imagen, dos de ceros, los datos y el puntero */
#define DE_SALIDA   2u /* acaba, y el puntero de vuelta */

static void falla_una(unsigned k)
{
    jg->falla_escritura = k;
    const enum ent_final f = prueba();
    if (k <= DE_ARRANQUE)
        EXPECT(f == ENT_DESHECHO && intacto());
    else if (k <= DE_ARRANQUE + DEL_NUCLEO)
        EXPECT(f == ENT_NUCLEO_FUERA && cambio_suyo() && !datos_fgng()->core_flip);
    else /* las de la salida se repiten: que falle una no cambia nada */
        EXPECT(f == ENT_CONSEGUIDO && cambio_suyo() && datos_fgng()->state == NG_ST_STOPPED &&
               jg->escrituras == DE_ARRANQUE + DEL_NUCLEO + DE_SALIDA + (k <= DE_ARRANQUE + DEL_NUCLEO + DE_SALIDA));
}

/* desde la k no entra ninguna mas: el juego tiene que seguir funcionando con lo que haya quedado dentro */
static void fallan_todas(unsigned k)
{
    jg->falla_escritura = k, jg->sigue_fallando = 1;
    const enum ent_final f = prueba();
    if (k <= DE_ARRANQUE - 1)
        EXPECT(f == ENT_DESHECHO);
    else if (k == DE_ARRANQUE)
        EXPECT(f == ENT_A_MEDIAS);
    else if (k <= DE_ARRANQUE + DEL_NUCLEO)
        EXPECT(f == ENT_NUCLEO_FUERA && cambio_suyo());
    else
        EXPECT(f == ENT_A_MEDIAS && !cambio_suyo());
    sigue_jugando();
}

static void gpu_mal(unsigned modo)
{
    static const char *const por_que[GPU_MODOS] = { "", "un dibujo de prueba", "la GPU no ha contestado", "la GPU no ha contestado",
                                                    "la copia de un bloque", "el reparto de la imagen", "el reparto de la imagen" };
    gfx.modo = (enum gpu_modo)modo;
    EXPECT(prueba() == ENT_NUCLEO_MAL && dice(por_que[modo]) && dice("comprobaciones: MAL"));
    EXPECT(cambio_suyo() && datos_fgng()->state == NG_ST_STOPPED && jg->avisos == 1);
    /* si la GPU puede escribir aun, su memoria no se devuelve; la del nucleo, siempre */
    const int callada = modo == GPU_CALLADA || modo == GPU_COPIA_CALLADA;
    EXPECT(datos_fgng()->released == (callada ? 1u : 3u) && tomadas() == (callada ? 7u : 6u));
}

static void no_encuentra(unsigned n)
{
    static const char *const f[] = { "sceKernelAllocateDirectMemory", "sceKernelMapDirectMemory", "sceKernelMunmap",
                                     "sceKernelReleaseDirectMemory", "sceKernelAvailableDirectMemorySize", "sceAgcCbNop",
                                     "sceVideoOutGetFlipStatus", "sceVideoOutSetFlipRate", "sceVideoOutWaitVblank" };
    jg->no_encuentra = f[n];
    const enum ent_final r = prueba();
    if (n < 4)
        EXPECT(r == ENT_NADA_ESCRITO && !jg->escrituras && intacto());
    else
        EXPECT(r == ENT_NUCLEO_FUERA && cambio_suyo() && dice(f[n]) && jg->escrituras == DE_ARRANQUE);
}

static void no_escribe(unsigned n)
{
    const uint64_t dentro = jg->base + FIN_DATOS;
    if (n == 0)
        pon64(PSSR_TABLA + ENTRADA_EJECUTAR * 8, jg->base + PSSR_FUNCION + 0x100);
    else if (n == 1)
        pon64(ENLACE_CAMBIO, dentro); /* otro programa ya esta en el cambio de imagen */
    else if (n == 2)
        pon64(ENLACE_REGISTRO, dentro);
    else if (n == 3)
        pon64(ENLACE_AMPR_GIVE, DIR(f_ampr) + 0x10);
    else if (n == 4)
        pon64(ENLACE_MAP_DIRECT, 0);
    else if (n == 5)
        *en(FIN_PAGINA - 1) = 1;
    else if (n == 6)
        jg->no_para_desde = 1;
    else
        pon64(ENLACES_VIDEO, ve64(ENLACES_VIDEO) + 8); /* una vecina que no guarda la distancia */
    jg->no_reserva = jg->no_registra = 1;
    EXPECT(prueba() == ENT_NADA_ESCRITO && !jg->escrituras && !jg->ejecutable);
}

static void sin_entrar(unsigned n)
{
    static const enum ent_final final[] = { ENT_DESHECHO, ENT_NUCLEO_FUERA, ENT_NUCLEO_FUERA, ENT_NUCLEO_FUERA, ENT_NUCLEO_FUERA,
                                            ENT_SIN_MEMORIA, ENT_SIN_MEMORIA, ENT_SIN_MEMORIA, ENT_SIN_REGISTRO, ENT_SIN_MEMORIA,
                                            ENT_NUCLEO_FUERA };
    if (n == 0)
        jg->falla_permiso = 1;
    else if (n == 1)
        jg->falla_permiso_nucleo = 1;
    else if (n == 2)
        jg->formato = 0x8000070422000000ull; /* de 8 bits: el nucleo pintaria su logotipo */
    else if (n == 3)
        jg->pantallas = 3;
    else if (n == 4)
        so.niega_ampliado = 1;
    else if (n == 5)
        so.niega_map = 7; /* la del nucleo, despues de los seis bloques: se devuelve todo */
    else if (n == 6)
        so.niega_map = 3;
    else if (n == 7)
        so.niega_bytes = RESERVA - CP_RECORTE, jg->reserva_ms = 700, jg->registro_ms = 1500; /* solo da la entera: no hay hueco */
    else if (n == 8)
        jg->no_registra = 1;
    else if (n == 9)
        jg->no_reserva = 1;
    else
        jg->no_para_desde = 2;
    EXPECT(prueba() == final[n]);
    EXPECT(cambio_suyo() && !gfx.dibujos);
    if (n == 0)
        EXPECT(intacto());
    if (!jg->no_registra)
        sigue_jugando();
    if (n >= 5 && n <= 7)
        EXPECT(tomadas() == 0);
}

/* el juego se cierra en cualquier momento: la prueba acaba y no se queda esperando */
static void se_cierra(unsigned n)
{
    static const unsigned a_los[] = { 300, 1000, 1550, 20000, 47000, 48000, 52000, 56900, 57500, 60000, 400000 };
    jg->cierra_ms = a_los[n];
    const enum ent_final f = prueba();
    EXPECT(f == ENT_CERRADO && dice("el juego se cerro a los") && jg->ms <= a_los[n]);
    EXPECT(n != 10 || dice("ya superadas las comprobaciones"));
}

/* El riesgo del orden de la consola: FGNG ya tiene lo suyo cuando el juego pide su reserva. Si el sistema negara la
 * recortada, la entera no cabe, y el juego se cierra solo */
static void niega_el_recorte(unsigned nada)
{
    (void)nada;
    so.niega_bytes = RESERVA - CP_RECORTE;
    EXPECT(prueba() == ENT_CERRADO && !gfx.dibujos && jg->escrituras == DE_ARRANQUE && tomadas() == 7);
}

/* el juego deja de cambiar de imagen con el nucleo dentro (una carga larga) */
static void quieto(unsigned n)
{
    jg->sin_cambios_desde = n == 1 ? 50000 : 40000;
    jg->sin_cambios_hasta = n == 2 ? 80000 : 10000000;
    const enum ent_final f = prueba();
    EXPECT(cambio_suyo());
    if (n == 2)
        EXPECT(f == ENT_CONSEGUIDO); /* una pausa de medio minuto no lo estropea */
    else
        EXPECT(f == ENT_NUCLEO_MAL && dice("SIN CONTESTAR") && dice(n ? "no han acabado a tiempo" : "no ha pasado por la pieza"));
}

static void no_se_para(unsigned n)
{
    jg->no_para_desde = 3 + n; /* la 1 es el arranque, la 2 mete el nucleo */
    EXPECT(prueba() == ENT_A_MEDIAS && !cambio_suyo());
    sigue_jugando();
}

static struct cp_bloque *bloque_escrito(void)
{
    return (struct cp_bloque *)(void *)en(ENT_LANZAMIENTO_EN);
}

static void otras(unsigned n)
{
    if (n == 0) { /* registra dos veces, la segunda en 10 bits */
        jg->formato2 = jg->formato, jg->formato = 0x8000070422000000ull, jg->otro_registro_ms = 20000;
        EXPECT(prueba() == ENT_CONSEGUIDO && so.registros == 2);
    } else if (n == 1) { /* y otra vez con el nucleo dentro, en espera */
        jg->formato2 = jg->formato, jg->otro_registro_ms = 50000;
        EXPECT(prueba() == ENT_CONSEGUIDO && so.registros == 2);
    } else if (n == 2) {
        jg->rechaza_desde = 300000;
        EXPECT(prueba() == ENT_MEMORIA_JUSTA && gfx.dibujos == 100 && cambio_suyo());
    } else if (n == 7) { /* tarda mas en registrar que lo que se espera despues a la reserva */
        jg->registro_ms = 100000, jg->reserva_ms = 130000;
        EXPECT(prueba() == ENT_CONSEGUIDO);
    } else if (n >= 4) { /* el otro orden, a la vez, y una reserva que tarda medio minuto */
        jg->reserva_ms = n == 4 ? 700 : n == 5 ? 1500 : 31500;
        jg->registro_ms = 1500;
        EXPECT(prueba() == ENT_CONSEGUIDO && bloque_escrito()->recortadas == 1 && gfx.dibujos == 100);
    } else {
        pon64(MAXIMO, 5700 * ENT_MIB);
        EXPECT(prueba() == ENT_MEMORIA_JUSTA && cambio_suyo());
    }
}

static uint64_t f_de_otro(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    return f_cambio(a, b, c, d, e, f);
}
static void otro_cambia_el_puntero(void)
{
    pon64(ENLACE_CAMBIO, DIR(f_de_otro));
}
static void nucleo_en_el_juego(void)
{
    bloque_escrito()->nucleo_en = jg->base + 0xb000000;
}
static void nucleo_descolocado(void)
{
    bloque_escrito()->nucleo_en += 0x1000;
}
static void nucleo_de_otro_tamano(void)
{
    bloque_escrito()->nucleo_bytes -= ENT_NUCLEO_ALIN;
}

/* algo cambia mientras se espera: el nucleo no entra, y no se escribe nada mas */
static void cambia_antes(unsigned n)
{
    static void (*const que[])(void) = { otro_cambia_el_puntero, nucleo_en_el_juego, nucleo_descolocado, nucleo_de_otro_tamano };
    if (n < 4) {
        jg->a_los_20 = que[n];
    } else { /* registra tres pantallas: la pieza se aparta y las de FGNG ya no estan */
        jg->formato2 = jg->formato, jg->pantallas2 = 3, jg->otro_registro_ms = 20000;
    }
    EXPECT(prueba() == ENT_NUCLEO_FUERA && jg->escrituras == DE_ARRANQUE && !gfx.dibujos);
    EXPECT(ve64(ENLACE_CAMBIO) == (n ? DIR(f_cambio) : DIR(f_de_otro)));
    sigue_jugando();
}

/* lo que tiene que cortar la prueba, dato a dato */
static void veredictos(unsigned nada)
{
    (void)nada;
    const char *por_que;
    struct ng_shared bien = { .magic = NG_SHARED_MAGIC, .abi = NG_ABI_VERSION, .state = NG_ST_RUNNING, .fg_hold = 1, .copy = NG_COPY_HELD,
                              .probe = NG_PROBE_PASS, .probe_runs = 100, .probe_pass = 100, .tile_tested = 1 };
    EXPECT(ent_juzga(&bien, &por_que) == ENT_BIEN);
    struct ng_shared n = bien;
#define CON(cambio, que) \
    do { \
        n = bien; \
        cambio; \
        EXPECT(ent_juzga(&n, &por_que) == (que) && !*por_que == ((que) != ENT_MAL)); \
    } while (0)
    CON(n.copy = NG_COPY_MEASURE, ENT_SIGUE);
    CON((n.copy = NG_COPY_NONE, n.probe_runs = 41, n.probe_pass = 40), ENT_SIGUE);
    CON((n.copy = NG_COPY_NONE, n.state = NG_ST_READY), ENT_SIGUE);
    CON(n.copy = NG_COPY_SHOWING, ENT_MAL);
    CON(n.copy = NG_COPY_PAUSED, ENT_MAL);
    CON(n.copy = NG_COPY_DONE, ENT_MAL);
    CON(n.copy = NG_COPY_REFUSED, ENT_MAL);
    CON(n.copy = NG_COPY_UNFIT, ENT_MAL);
    CON(n.show_flips = 1, ENT_MAL);
    CON(n.extra_flips = 1, ENT_MAL);
    CON(n.warp_frames = 1, ENT_MAL);
    CON(n.mix_frames = 1, ENT_MAL);
    CON(n.real_frames = 1, ENT_MAL);
    CON(n.fsr3_generated = 1, ENT_MAL);
    CON(n.motion_base = 1, ENT_MAL);
    CON(n.mode_live = 1, ENT_MAL);
    CON(n.fg_hold = 0, ENT_MAL);
    CON(n.magic = 0, ENT_MAL);
    CON(n.abi = 9, ENT_MAL);
    CON(n.state = NG_ST_FAILED, ENT_MAL);
    CON(n.state = NG_ST_STOPPED, ENT_MAL);
    CON(n.probe_pass = 99, ENT_MAL);
    CON(n.probe_runs = 99, ENT_MAL);
    CON(n.tile_tested = 0, ENT_MAL);
    CON(n.tile_wrong = 1, ENT_MAL);
    CON(n.tile_stray = 1, ENT_MAL);
}

/* las imagenes que lleva dentro el programa, estropeadas: no se escribe nada, o se deshace */
static void piezas_malas(unsigned n)
{
    uint8_t *malo = malloc(piezas.nucleo_bytes);
    if (!malo)
        exit(2);
    if (n < 4) {
        struct ng_core_head h;
        memcpy(malo, piezas.nucleo, piezas.nucleo_bytes);
        memcpy(&h, malo, sizeof h);
        h.magic ^= n == 0, h.image_bytes += n == 1, h.memory_bytes = n == 2 ? 1ull << 40 : h.memory_bytes;
        h.entry_offset = n == 3 ? h.image_bytes : h.entry_offset;
        memcpy(malo, &h, sizeof h);
        piezas.nucleo = malo;
        EXPECT(prueba() == ENT_NADA_ESCRITO && !jg->escrituras);
    } else {
        memset(malo, 0, piezas.nucleo_bytes); /* sin la marca de la direccion */
        *(n == 4 ? &piezas.lanza : &piezas.giro) = malo;
        EXPECT(prueba() == ENT_DESHECHO && intacto());
    }
}

int main(int n, char **a)
{
    if (n != 4)
        return 2;
    piezas.lanza = lee_archivo(a[1], &piezas.lanza_bytes);
    piezas.giro = lee_archivo(a[2], &piezas.giro_bytes);
    piezas.nucleo = lee_archivo(a[3], &piezas.nucleo_bytes);
    piezas.ticks_por_segundo = 1000000000;
    aparte("normal", normal, getenv("VER") != NULL);
    aparte("veredictos", veredictos, 0);
    for (unsigned i = 1; i <= DE_ARRANQUE + DEL_NUCLEO + DE_SALIDA + 1; i++)
        aparte("falla una", falla_una, i);
    for (unsigned i = 1; i <= DE_ARRANQUE + DEL_NUCLEO + DE_SALIDA; i++)
        aparte("fallan todas", fallan_todas, i);
    for (unsigned i = GPU_PUNTO_MAL; i < GPU_MODOS; i++)
        aparte("gpu mal", gpu_mal, i);
    for (unsigned i = 0; i < 9; i++)
        aparte("no encuentra", no_encuentra, i);
    for (unsigned i = 0; i < 8; i++)
        aparte("no escribe", no_escribe, i);
    for (unsigned i = 0; i < 11; i++)
        aparte("sin entrar", sin_entrar, i);
    for (unsigned i = 0; i < 11; i++)
        aparte("se cierra", se_cierra, i);
    aparte("niega el recorte", niega_el_recorte, 0);
    for (unsigned i = 0; i < 3; i++)
        aparte("quieto", quieto, i);
    for (unsigned i = 0; i < 2; i++)
        aparte("no se para", no_se_para, i);
    for (unsigned i = 0; i < 8; i++)
        aparte("otras", otras, i);
    for (unsigned i = 0; i < 5; i++)
        aparte("cambia antes", cambia_antes, i);
    for (unsigned i = 0; i < 6; i++)
        aparte("piezas malas", piezas_malas, i);
    printf("entrada_test: %s\n", fallos ? "MAL" : "bien");
    return fallos != 0;
}
