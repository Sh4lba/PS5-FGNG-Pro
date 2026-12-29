/* carga_test.c - la medida del tiempo de GPU libre (carga/) contra un juego, un sistema, una GPU con reloj y una pantalla de
 * mentira. SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   carga_test <lanza.bin> <stub.bin> <pieza.img>
 */
#define OTRA_GPU
#include "carga_gpu.h"

__asm__(".section __DATA,__archivos\n.balign 16\n.globl _car_shader\n_car_shader:\n.incbin \"" CAR_SHADER "\"\n"
        ".globl _car_shader_fin\n_car_shader_fin:\n.text\n");

static uint64_t f_estado(uint64_t pantalla, uint64_t st, uint64_t c, uint64_t d, uint64_t e, uint64_t f);
#define F_ESTADO f_estado
static int toca_cambio(void)
{
    gpu_avanza();
    return reloj_de_prueba >= gfx.anterior_ns;
}
#define TOCA_CAMBIO toca_cambio()
static void pon_ventana(uint64_t en)
{
    ((struct ngs_header *)(uintptr_t)car_shader)->address32_hi = (uint32_t)(en >> 32);
    gfx.bloque = en;
}
#include "entrada_juego.h"

#include "../../carga/carga.h"

static uint64_t f_estado(uint64_t pantalla, uint64_t st, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    uint64_t *const s = (uint64_t *)(uintptr_t)st;
    (void)c, (void)d, (void)e, (void)f;
    EXPECT(pantalla == 77);
    const int ya = gfx.mostrada_ns <= reloj_de_prueba; /* la ultima que se pidio puede no estar aun */
    s[0] = gfx.mostradas - !ya, s[2] = ya ? gfx.mostrada_ns : gfx.anterior_ns;
    return 0;
}

static struct car_medida med;
static unsigned filas, malas, con_carga;

static void apunta(void *ctx, const char *t)
{
    unsigned comas = 0;
    (void)ctx;
    for (const char *p = t; *p; p++)
        comas += *p == ',';
    malas += comas != 10;
    if (filas++)
        con_carga += strstr(t, ",medida,") && !strstr(t, ",0,0,");
}

static enum ent_final mide(void)
{
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion, .parar = parar, .seguir = seguir,
                                   .ejecutable = ejecutable, .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso,
                                   .base = jg->base, .memoria_fin = 13654 * ENT_MIB };
    jg->lee_la_pieza = 1;
    if (gfx.vuelta_ns == 0)
        gfx.vuelta_ns = 700;
    if (gfx.paso_ns == 0)
        gfx.paso_ns = 10;
    const enum ent_final f = car_prueba(&s, &piezas, apunta, &med);
    EXPECT(!jg->fuera_de_sitio && !jg->sin_parar && !jg->parado && !so.malos && !gfx.fuera && !malas);
    EXPECT(!so.ritmos && !so.esperas);
    return f;
}

/* al acabar, todo lo del juego como estaba: su puntero, y devuelta la memoria de la pieza y la de GPU */
static void recogido(void)
{
    EXPECT(ve64(ENLACE_CAMBIO) == DIR(f_cambio) && datos_fgng()->state == NG_ST_STOPPED && datos_fgng()->released == 3);
    EXPECT(datos_fgng()->show_flips == 0 && datos_fgng()->extra_flips == 0);
}

static const struct { double juego_ms; int libre; } casos[] = {
    { 12, 5 }, { 23, 5 }, { 27, 4 }, { 28.4, 3 }, { 29.6, 2 }, { 31, 1 }, { 31.9, 0 } };
#define CASOS (sizeof casos / sizeof casos[0])

static void cuanto_queda(unsigned n)
{
    static const uint32_t us[CAR_NIVELES] = CAR_US;
    gfx.juego_ms = casos[n].juego_ms;
    EXPECT(mide() == ENT_CONSEGUIDO);
    recogido();
    EXPECT(car_mayor_libre(&med) == casos[n].libre);
    EXPECT(med.perdidas == 0 && con_carga > 1200 * (unsigned)casos[n].libre && med.nivel[0].imagenes > 5000);
    for (unsigned i = 1; i < CAR_NIVELES; i++) { /* lo medido es lo pedido */
        const struct car_cuenta *c = &med.nivel[i];
        const double ms = c->medidas ? c->carga_ms / c->medidas : 0;
        EXPECT((int)i > casos[n].libre + 1 || (ms > us[i] * 0.9e-3 && ms < us[i] * 1.1e-3));
    }
    EXPECT(gfx.vueltas_max < 14000);
    EXPECT(med.nivel[0].carga_max_ms < 0.01 && !med.nivel[0].tarde);
    /* la que lo retrasa mucho se deja de pedir */
    if (casos[n].libre < 1)
        EXPECT(strstr(jg->texto, "ya no se pide") && med.nivel[CAR_NIVELES - 1].imagenes < 800);
    else
        EXPECT(!strstr(jg->texto, "ya no se pide"));
}

/* un juego que a mitad de la partida pasa a escenas mas pesadas: lo que solo cabe en las ligeras no cuenta como libre */
static void se_pone_pesado(unsigned n)
{
    (void)n;
    gfx.juego_ms = 20, gfx.pesado_ms = 31.2, gfx.pesado_desde_ns = 480000000000ull;
    EXPECT(mide() == ENT_CONSEGUIDO && car_mayor_libre(&med) == 1);
    recogido();
}

/* unas vueltas disparatadas en los datos de la pieza: no pasan de su tope */
static void estropea_vueltas(void)
{
    ((struct car_datos *)(uintptr_t)datos_fgng()->capture_at)->vueltas[1] = 1000000;
}
static void tope(unsigned n)
{
    (void)n;
    gfx.juego_ms = 20, jg->a_los_20 = estropea_vueltas, jg->a_los_ms = 400000;
    EXPECT(mide() == ENT_CONSEGUIDO && gfx.vueltas_max == CAR_VUELTAS_MAX);
}

/* al juego le queda poca memoria libre: la pieza no toma la suya */
static void gasta(void)
{
    so.libre = 60 * ENT_MIB;
}
static void sin_sitio(unsigned n)
{
    (void)n;
    gfx.juego_ms = 20, jg->a_los_20 = gasta;
    EXPECT(mide() == ENT_NUCLEO_MAL && !gfx.cargas && !datos_fgng()->gpu_base && datos_fgng()->released == 1);
    EXPECT(ve64(ENLACE_CAMBIO) == DIR(f_cambio));
}

/* pantalla con VRR, como la de la consola el 29 de diciembre: los retrasos son de uno a cinco milisegundos, sin saltos */
static void con_vrr(unsigned n)
{
    static const struct { double juego_ms; int libre; } v[] = { { 20, 5 }, { 28, 3 }, { 29.6, 2 }, { 32.4, 0 } };
    gfx.vrr = 1, gfx.juego_ms = v[n].juego_ms;
    EXPECT(mide() == ENT_CONSEGUIDO && car_mayor_libre(&med) == v[n].libre && med.nivel[0].tarde < 9);
    recogido();
}

/* otras velocidades de GPU y otro paso de reloj: la calibracion llega igual, o dice que no puede */
static void otra_gpu(unsigned n)
{
    static const struct { double vuelta, paso; int puede; } g[] = { { 150, 10, 1 }, { 60, 10, 0 }, { 9000, 10, 1 }, { 700, 1, 1 }, { 1, 10, 0 }, { 700, 5000, 0 } };
    gfx.juego_ms = 20, gfx.vuelta_ns = g[n].vuelta, gfx.paso_ns = g[n].paso;
    EXPECT(mide() == (g[n].puede ? ENT_CONSEGUIDO : ENT_NUCLEO_MAL));
    recogido();
    EXPECT(g[n].puede ? car_mayor_libre(&med) == 5 : !con_carga);
}

/* la GPU deja de contestar: no se le manda nada mas, y su memoria no se devuelve porque aun podria escribir en ella */
static void gpu_callada(unsigned n)
{
    gfx.juego_ms = 20;
    gfx.callada_desde = n ? 9000 : 1420;
    EXPECT(mide() == ENT_NUCLEO_MAL);
    EXPECT(ve64(ENLACE_CAMBIO) == DIR(f_cambio) && datos_fgng()->released == 1 && datos_fgng()->gpu_keep);
    EXPECT(strstr(jg->texto, n ? "se ha cortado (error de la pieza 2)" : "no se ha podido calibrar"));
}

/* no queda sitio en la lista: se deja de mandar, se espera a lo pendiente y se sale devolviendolo todo */
static void sin_hueco(unsigned n)
{
    gfx.juego_ms = 20, so.sin_hueco = n ? 9000 : 1420;
    if (n) /* y con la GPU tan cargada que siempre le queda algo de la pieza por hacer */
        gfx.pesado_ms = 40, gfx.pesado_desde_ns = 200000000000ull;
    EXPECT(mide() == ENT_NUCLEO_MAL);
    recogido();
}

/* la cuenta de las que llegan tarde, tambien si se miran de dos en dos */
static void cuenta_tarde(unsigned n)
{
    static const struct { uint32_t cuantas; double refrescos; uint32_t tarde; } v[] = {
        { 1, 2, 0 }, { 1, 3, 1 }, { 2, 4, 0 }, { 2, 5, 1 }, { 2, 6, 2 }, { 1, 2.02, 0 }, { 1, 2.1, 1 }, { 2, 4.1, 1 }, { 1, 4, 1 }, { 1, 30, 0 } };
    static struct car_medida m;
    struct car_fila a = { .numero = 9, .tramo = 1, .nivel = 2, .mostradas = 100, .mostrada_reloj = 1000000 }, b = a;
    b.numero = 10, b.mostradas += v[n].cuantas;
    b.mostrada_reloj += (uint64_t)(v[n].refrescos * 16.683 * 1000);
    car_suma(&m, &a, &b, 3, 1000); /* aun con la carga del tramo anterior: no cuenta */
    EXPECT(!m.nivel[2].imagenes);
    car_suma(&m, &a, &b, 20, 1000);
    EXPECT(m.nivel[2].tarde == v[n].tarde && m.nivel[2].imagenes == (n == 9 ? 0 : v[n].cuantas));
}

static void no_lo_hace(unsigned n)
{
    (void)n;
    gfx.juego_ms = 20, gfx.no_hace = 1;
    EXPECT(mide() == ENT_NUCLEO_MAL && !con_carga);
    recogido();
}

static void se_cierra(unsigned n)
{
    static const unsigned a[] = { 300, 1200, 30000, 47500, 52000, 57000, 100000, 300000, 760000 };
    gfx.juego_ms = 20, jg->cierra_ms = a[n];
    EXPECT(mide() == ENT_CERRADO && strstr(jg->texto, "el juego se cerro"));
}

static void no_entra(unsigned n)
{
    gfx.juego_ms = 20;
    if (n == 0)
        jg->falla_permiso_nucleo = 1;
    else if (n == 1)
        jg->formato = 0x8000000022000000ull;
    else if (n == 2)
        so.niega_map = 8; /* la memoria de GPU de la pieza */
    const enum ent_final f = mide();
    EXPECT(f == (n == 2 ? ENT_NUCLEO_MAL : ENT_NUCLEO_FUERA) && !gfx.cargas && ve64(ENLACE_CAMBIO) == DIR(f_cambio));
}

/* una carga del juego en medio: medio segundo sin imagenes no cuenta como retraso */
static void paron(unsigned n)
{
    (void)n;
    gfx.juego_ms = 20, jg->sin_cambios_desde = 400000, jg->sin_cambios_hasta = 401500;
    EXPECT(mide() == ENT_CONSEGUIDO && car_mayor_libre(&med) == 5);
    recogido();
}

static void horario(unsigned n)
{
    unsigned veces[CAR_NIVELES] = { 0 }, tras[CAR_NIVELES][CAR_NIVELES] = { { 0 } };
    (void)n;
    for (uint32_t t = 0; t < 400; t++) {
        const uint32_t v = car_horario(t);
        EXPECT(v < CAR_NIVELES && (t % 2 ? v > 0 : v == 0));
        veces[v]++;
        if (t % 2 && t > 2)
            tras[car_horario(t - 2)][v]++;
    }
    for (unsigned i = 1; i < CAR_NIVELES; i++) {
        EXPECT(veces[i] == 40);
        for (unsigned k = 1; k < CAR_NIVELES; k++)
            EXPECT(tras[i][k] < 25); /* ninguna carga va siempre detras de la misma */
    }
}

static uint8_t *lee_archivo(const char *nombre, uint32_t *bytes)
{
    FILE *f = fopen(nombre, "rb");
    static uint8_t todo[3][1 << 20];
    static unsigned cual;
    uint8_t *const a = todo[cual++];
    if (!f || (*bytes = (uint32_t)fread(a, 1, sizeof todo[0], f)) == 0 || *bytes == sizeof todo[0]) {
        printf("no se puede leer %s\n", nombre);
        exit(2);
    }
    fclose(f);
    return a;
}

int main(int argc, char **argv)
{
    if (argc != 4)
        return 2;
    piezas.lanza = lee_archivo(argv[1], &piezas.lanza_bytes);
    piezas.giro = lee_archivo(argv[2], &piezas.giro_bytes);
    piezas.nucleo = lee_archivo(argv[3], &piezas.nucleo_bytes);
    piezas.ticks_por_segundo = 1000000000;
    if (getenv("VER")) {
        juego_nuevo();
        gfx.juego_ms = atof(getenv("VER"));
        gfx.vrr = getenv("VRR") != NULL;
        mide();
        printf("%s", jg->texto);
        return 0;
    }
    aparte("horario", horario, 0);
    for (unsigned i = 0; i < CASOS; i++)
        aparte("cuanto queda", cuanto_queda, i);
    for (unsigned i = 0; i < 6; i++)
        aparte("otra gpu", otra_gpu, i);
    for (unsigned i = 0; i < 2; i++)
        aparte("gpu callada", gpu_callada, i);
    for (unsigned i = 0; i < 2; i++)
        aparte("sin hueco", sin_hueco, i);
    for (unsigned i = 0; i < 10; i++)
        aparte("cuenta tarde", cuenta_tarde, i);
    aparte("no lo hace", no_lo_hace, 0);
    for (unsigned i = 0; i < 9; i++)
        aparte("se cierra", se_cierra, i);
    for (unsigned i = 0; i < 3; i++)
        aparte("no entra", no_entra, i);
    aparte("paron", paron, 0);
    for (unsigned i = 0; i < 4; i++)
        aparte("con vrr", con_vrr, i);
    aparte("se pone pesado", se_pone_pesado, 0);
    aparte("tope", tope, 0);
    aparte("sin sitio", sin_sitio, 0);
    if (!fallos)
        printf("carga_test: bien\n");
    return fallos != 0;
}
