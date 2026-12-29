/* integra_test.c - la integracion entera (integra/) contra un juego, un sistema, una GPU y una pantalla con VRR de mentira.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   integra_test <lanza.bin> <stub.bin> <nucleo integrado> <applystub.bin>      VER=1 GPU=32.4: una sola, y su informe
 *
 * Las piezas, el nucleo y el cargador son el codigo de verdad compilado para este ordenador. Los tiempos los ponemos nosotros: sirve para
 * saber que todo encaja, que las cuentas son buenas y que se retira bien, no para saber cuanto tarda GTA VI. */
#define OTRA_GPU
#include "../../integra/bloque.h"
#include "integra_gpu.h"

static uint64_t f_cambio(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f);
static uint64_t f_ritmo(uint64_t pantalla, uint64_t ritmo, uint64_t c, uint64_t d, uint64_t e, uint64_t f);
static uint64_t f_espera(void);
static uint64_t f_estado(uint64_t pantalla, uint64_t st, uint64_t c, uint64_t d, uint64_t e, uint64_t f);
static int32_t f_del_hilo(int32_t pantalla, int32_t cual, int32_t modo, int64_t dato);
static int32_t f_crea(void **h, const void *con, void *(*que)(void *), void *dato, const char *nombre);
static int32_t f_junta(void *h, void **r);
static int32_t f_duerme(uint32_t us);
static void usa_escalador(void);
static int toca_cambio(void);
static void pon_ventana(uint64_t en);
static void al_parar(void);
#define AL_PARAR al_parar
static int lee_cuenta(uint64_t dir, void *a, size_t n);
static void muda_cuenta(uint32_t p, void *a, size_t n);
#define LEE_OTRA_COSA lee_cuenta
#define DESPUES_DE_LEER muda_cuenta
#define OTRO_CAMBIO
#define F_ESTADO f_estado
#define TOCA_CAMBIO toca_cambio()
#define PASA_UN_MS() (pasa(1000000), jg->ms = (unsigned)(reloj_de_prueba / 1000000))
#define ANTES_DEL_CAMBIO usa_escalador
#define LLAMA_ESCALA(...) 0 /* la prueba llama al escalador por su cuenta */
#define PUNTERO_DE_MAS INT_PUNTERO_ESCALA
#define FUNCIONES_DE_MAS \
    F("libSceVideoOut", "sceVideoOutSubmitFlip", f_del_hilo), F("libkernel", "scePthreadCreate", f_crea), \
    F("libkernel", "scePthreadJoin", f_junta), F("libkernel", "sceKernelUsleep", f_duerme),
#include "entrada_juego.h"

#include "../../integra/integra.h"

uint64_t ng_applystub(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t escala_datos_de_prueba, hilo_de_prueba;
static struct int_medios medios;
static struct int_resultado res;

/* lo que hace el juego de mentira, ademas de lo de entrada_juego.h */
static struct {
    unsigned partida_ms, menu_desde, menu_hasta; /* cuando empieza a usar su escalador; un menu en medio */
    unsigned para_ms, filas, malas, sin_hueco_hilo, cada_cuantos;
    uint32_t mov_w, mov_h, prof_w, prof_h, comas;
    unsigned llamadas, otra_medida_ms;
    void (*a_media)(void);
    unsigned a_media_ms;
    unsigned aviso_ms[2]; /* cuando deja quien juega cada aviso (enum int_senal); 0 = nunca */
    unsigned interpolados_en_pausa, miradas_sigue;
    int suelta_al_conectar; /* alguien quita la espera del nucleo justo antes de que el cargador conecte lo suyo */
} mio;

static int datos_del_nucleo_en_prueba(void)
{
    const uint32_t c = datos_fgng()->copy;
    return c == NG_COPY_NONE || c == NG_COPY_TEST_SENT || c == NG_COPY_TILE_SENT;
}
static int hilo_acaba(void)
{
    return datos_fgng()->stop || datos_fgng()->magic != NG_SHARED_MAGIC;
}
static void pon_ventana(uint64_t en)
{
    for (unsigned i = 0; i < CUANTOS; i++)
        ((struct ngs_header *)(uintptr_t)programa[i].archivo)->address32_hi = (uint32_t)(en >> 32);
    gfx.bloque = en;
}
static int del_juego(uint64_t en, uint64_t bytes)
{
    return (en >= jg->trozo_de_pantalla && en + bytes <= jg->trozo_de_pantalla + 0x8000000) || en == 0x4000000000ull || en == 0x4800000000ull;
}

static void al_parar(void)
{
    if (mio.suelta_al_conectar && datos_fgng()->copy == NG_COPY_HELD && !jg->muerto)
        ((struct ng_shared *)(uintptr_t)datos_fgng())->fg_hold = 0, mio.suelta_al_conectar = 0;
}

/* En la consola la cuenta del reparto esta en la memoria del nucleo. Aqui el nucleo es parte de este programa: el cargador la encuentra al
 * final de esa memoria, donde la consola la podria tener */
static const void *cuenta;
static uint64_t cuenta_en(void)
{
    return datos_fgng()->region + datos_fgng()->region_bytes - ((sizeof(struct int_ritmo) + 63) & ~63ull);
}
static int lee_cuenta(uint64_t dir, void *a, size_t n)
{
    if (!cuenta || !datos_fgng()->region || dir != cuenta_en())
        return 0;
    memcpy(a, cuenta, n);
    return 1;
}
static void muda_cuenta(uint32_t p, void *a, size_t n)
{
    const uint32_t campo = INT_RITMO_EN + offsetof(struct ng_pace, report);
    const uint64_t donde = cuenta_en();
    if (p > campo || p + n < campo + 8)
        return;
    memcpy(&cuenta, (uint8_t *)a + (campo - p), 8);
    if (cuenta)
        memcpy((uint8_t *)a + (campo - p), &donde, 8);
}

/* --- el sistema --- */
static void apunta_pantallas(void)
{
    const struct ng_launch *l = (const void *)((const uint8_t *)datos_fgng() + NG_LAUNCH_OFFSET);
    for (unsigned i = 0; i < 2; i++)
        gp.pantalla_en[i] = l->game_buffer[i];
    for (unsigned i = 0; i < 4 && l->first_index; i++)
        gp.pantalla_en[l->first_index + i] = l->block_at[ng_launch_shown(i)];
}
static uint64_t f_cambio(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    so.cambios++;
    so.malos += a != DIR(&jg->dcb) || b != 77 || c > 5 || d != 1 || e != 5 || f != 6 || gp.pedidos == 8;
    apunta_pantallas();
    if (c >= 2 || gp.pedidos == 0 || gp.pedido[gp.pedidos - 1] >= 2)
        gp.pedido[gp.pedidos++] = (uint32_t)c, gp.cuadro[c] = gp.llamadas;
    gp.cuadro[(gp.llamadas - 1) % 2] = gp.llamadas; /* el suyo, aunque lo ensene el hilo */
    return 42;
}
static uint64_t f_ritmo(uint64_t pantalla, uint64_t ritmo, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    (void)c, (void)d, (void)e, (void)f;
    so.ritmos++;
    so.malos += pantalla != 77 || ritmo > 2;
    if (gp.niega_ritmo)
        return (uint64_t)gp.niega_ritmo;
    gp.ritmo = (int)ritmo, gp.p.cada = (int)ritmo + 1;
    return 0;
}
/* hasta que la pantalla empieza otro refresco: con una imagen nueva, o al cabo de lo mas que espera */
static uint64_t f_espera(void)
{
    const uint64_t vistas = gp.p.vistas, largo = gp.p.vrr ? PV_LARGO : PV_CORTO;
    const uint64_t antes = gp.p.refresco, n = reloj_de_prueba > antes ? (reloj_de_prueba - antes) / largo + 1 : 1;
    so.esperas++;
    while (gp.p.vistas == vistas && reloj_de_prueba < antes + n * largo) {
        const uint64_t falta = antes + n * largo - reloj_de_prueba;
        pasa(falta < 20000 ? falta : 20000);
    }
    return 0;
}
static uint64_t f_estado(uint64_t pantalla, uint64_t st, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    uint64_t *const s = (uint64_t *)(uintptr_t)st;
    unsigned sin_llegar = 0;
    (void)c, (void)d, (void)e, (void)f;
    so.malos += pantalla != 77;
    for (unsigned i = 0; i < gp.p.n; i++)
        sin_llegar += gp.p.cola[i].listo > reloj_de_prueba;
    s[0] = gp.p.vistas, s[2] = gp.p.desde, s[3] = 5, s[4] = gp.vista_listo, s[6] = (uint64_t)gp.p.n << 32 | sin_llegar, s[7] = gp.vista;
    return 0;
}
static int32_t f_del_hilo(int32_t pantalla, int32_t cual, int32_t modo, int64_t dato)
{
    gp.cambios_del_hilo++;
    so.malos += pantalla != 77 || cual < 0 || cual > 5 || modo != 1 || dato != 5 || !hilo.vivo;
    if (gp.niega_cambios_desde && gp.cambios_del_hilo >= gp.niega_cambios_desde)
        return (int32_t)0x80290001;
    return pv_pide(&gp.p, reloj_de_prueba, (struct pv_cambio){ reloj_de_prueba, clave_del_hilo((uint32_t)cual), cual < 2, 1 }) ? (int32_t)0x80290012 : 0;
}
static int32_t f_crea(void **h, const void *con, void *(*que)(void *), void *dato, const char *nombre)
{
    (void)con, (void)que, (void)nombre;
    if (gp.niega_hilo)
        return gp.niega_hilo;
    hilo.paso = (uint64_t(*)(uint64_t))(uintptr_t)((struct ng_pace_report *)dato)->fn_step;
    hilo.toca = reloj_de_prueba, hilo.vivo = 1, hilo.hechos++;
    *h = &hilo;
    return 0;
}
static int32_t f_junta(void *h, void **r)
{
    EXPECT(h == &hilo && !r && hilo_acaba());
    hilo.vivo = 0;
    return 0;
}
static int32_t f_duerme(uint32_t us)
{
    pasa(us * 1000ull);
    return 0;
}

/* --- el juego --- */
static uint8_t contexto[0x12700] __attribute__((aligned(16)));
static uint64_t zona_del_hilo[16];

static void describe(uint32_t *w, uint64_t donde, uint32_t formato, uint32_t ancho, uint32_t alto)
{
    memset(w, 0, 32);
    w[0] = (uint32_t)(donde >> 8), w[1] = (uint32_t)(donde >> 40) | formato << 20 | (ancho - 1) << 30;
    w[2] = (ancho - 1) >> 2 | (alto - 1) << 14, w[3] = 0x91b00000u;
}

uint64_t escalador_de_prueba(uint64_t en_, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    EXPECT(en_ == jg->base + PSSR_FUNCION && a == 11 && b == jg->base + PSSR_OBJETO && c && d == 44 && e == 55 && f == 66);
    mio.llamadas++;
    return 4242;
}

/* el hilo que dibuja llama a su escalador, antes de entregar el fotograma: por su puntero, a la funcion del juego o a la pieza */
static void usa_escalador(void)
{
    static uint32_t palabras[3][8];
    static uint64_t objeto[3][2], medio[3][6], hondo[3][4], entrada[12];
    const uint64_t cual[3] = { 0, 1, 5 }, destino = ve64(INT_PUNTERO_ESCALA);
    const int menu = mio.menu_desde && jg->ms >= mio.menu_desde && jg->ms < mio.menu_hasta;
    const int chica = mio.otra_medida_ms && jg->ms >= mio.otra_medida_ms;
    gp.llamadas++, gp.llamada = reloj_de_prueba;
    gp.entregado[gp.llamadas % 64] = reloj_de_prueba;
    if (!mio.partida_ms || jg->ms < mio.partida_ms || menu)
        return;
    if (mio.cada_cuantos && gp.llamadas % mio.cada_cuantos == 0)
        return;
    describe(palabras[0], 0x4000000000ull, 71, 2560, 1440);
    describe(palabras[1], 0x4800000000ull, 22, chica ? mio.prof_w / 2 : mio.prof_w, chica ? mio.prof_h / 2 : mio.prof_h);
    describe(palabras[2], 0x4000000000ull, 29, chica ? mio.mov_w / 2 : mio.mov_w, chica ? mio.mov_h / 2 : mio.mov_h);
    for (unsigned i = 0; i < 3; i++) {
        hondo[i][3] = DIR(palabras[i]), medio[i][5] = DIR(hondo[i]), objeto[i][1] = DIR(medio[i]);
        entrada[cual[i]] = DIR(objeto[i]);
    }
    struct { uint32_t *bottom, *top, *up, *down; uint64_t grow, grow_arg; uint32_t held; } cb = {
        lista_hilo, lista_hilo + 8192, lista_hilo + 32, mio.sin_hueco_hilo ? lista_hilo + 40 : lista_hilo + 8192, 0, 0, 0 };
    for (unsigned i = 0; i < 32; i++)
        lista_hilo[i] = 0xffff1000u;
    memcpy(contexto + 0x12610, &cb, sizeof cb);
    hilo_de_prueba = DIR(&zona_del_hilo[8]);
    zona_del_hilo[3] = DIR(contexto);
    uint64_t r;
    if (destino == jg->base + PSSR_FUNCION) {
        r = escalador_de_prueba(destino, 11, jg->base + PSSR_OBJETO, DIR(entrada), 44, 55, 66);
    } else {
        EXPECT(destino == jg->base + INT_ESCALA_EN && jg->ejecutable);
        escala_datos_de_prueba = pieza_puesta(INT_ESCALA_EN, medios.escala, medios.escala_bytes, NG_APPLYSTUB_PLACEHOLDER);
        EXPECT(escala_datos_de_prueba == jg->base + INT_APLICA_EN);
        r = ng_applystub(11, jg->base + PSSR_OBJETO, DIR(entrada), 44, 55, 66);
    }
    EXPECT(r == 4242);
    memcpy(&cb, contexto + 0x12610, sizeof cb);
    hilo_hasta = cb.up;
}

/* un fotograma de adelanto: el juego entrega el siguiente cuando la GPU ha acabado el de antes del ultimo y la pantalla no va atrasada */
static int toca_cambio(void)
{
    if (mio.a_media && jg->ms >= mio.a_media_ms) {
        void (*const f)(void) = mio.a_media;
        mio.a_media = NULL;
        f();
    }
    unsigned suyos = 0, repite = 0;
    uint64_t r;
    for (unsigned i = 0; i < gp.p.n; i++)
        suyos += gp.p.cola[i].real;
    /* tiene dos pantallas: no pinta en una hasta que se ha ido de la vista */
    const uint64_t libre = gp.p.n ? pv_cuando(&gp.p, gp.p.cola[0].listo, &r, &repite) : 0;
    const uint64_t pinta = (gp.libre_ns > reloj_de_prueba ? gp.libre_ns : reloj_de_prueba) + (uint64_t)(gp.juego_ms * 0.85e6);
    return reloj_de_prueba >= gp.llamada + (uint64_t)(gp.cpu_ms * 1e6) && gp.fin[0] <= reloj_de_prueba && suyos <= 1 && libre <= pinta;
}

/* --- lo que el cargador pide de mas --- */
static uint64_t reloj(void *ctx)
{
    (void)ctx;
    return reloj_de_prueba;
}
static int piden_parar(void *ctx)
{
    (void)ctx;
    return mio.para_ms && jg->ms >= mio.para_ms;
}
static int senal(void *ctx, enum int_senal cual)
{
    (void)ctx;
    if (cual == INT_JUGANDO)
        EXPECT(!gp.interpolados && !so.ritmos); /* antes de que avise, nada */
    else if (!mio.miradas_sigue++)
        mio.interpolados_en_pausa = gp.interpolados;
    else
        EXPECT(gp.interpolados <= mio.interpolados_en_pausa + 4); /* en pausa hasta que diga que siga: lo que ya iba de camino */
    if (!mio.aviso_ms[cual] || jg->ms < mio.aviso_ms[cual])
        return 0;
    mio.aviso_ms[cual] = 0; /* gastado */
    return 1;
}
static void dato(void *ctx, const char *t)
{
    uint32_t comas = 0;
    (void)ctx;
    for (const char *p = t; *p; p++)
        comas += *p == ',';
    mio.comas = mio.filas++ ? mio.comas : comas;
    mio.malas += comas != mio.comas;
    if (getenv("FILAS"))
        puts(t);
}

/* un juego que usa su escalador desde el segundo 60; quien juega avisa en el 66, y en el 95 de que el primer tramo se ha visto bien. A unos 30 por segundo, en la pantalla de 48 a 60 Hz */
static void prepara(double juego_ms)
{
    memset(&mio, 0, sizeof mio), memset(&gp, 0, sizeof gp), memset(&hilo, 0, sizeof hilo);
    mio.aviso_ms[INT_JUGANDO] = 66000, mio.aviso_ms[INT_SIGUE] = 95000;
    mio.partida_ms = 60000, mio.mov_w = mio.prof_w = 2560, mio.mov_h = mio.prof_h = 1440;
    gp.juego_ms = juego_ms, gp.vaiven_ms = 0.6, gp.ng_ms = 1.5, gp.cpu_ms = 12;
    gp.p = (struct pantalla){ .vrr = 1, .cada = 2, .ve = ve }, gp.ritmo = 1, gp.del_juego = del_juego;
    jg->lee_la_pieza = 1;
    pon64(PASO, 0);
    memcpy(en(PASO), &(uint32_t){ INT_PASO_DE_30 }, 4);
    memcpy(en(INTERVALO), &(int32_t){ 2 }, 4);
    uint32_t *const imagen = (void *)(uintptr_t)jg->trozo_de_pantalla;
    if (mprotect(imagen, 0x8000000, PROT_READ | PROT_WRITE) != 0)
        exit(2);
    for (uint32_t i = 0; i < 0x2000000 / 4; i++) /* de 10 bits: los dos de arriba, a uno */
        imagen[i] = 0xc0000000u | (i * 2654435761u >> 2);
}

static enum ent_final integra(int genera)
{
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion, .parar = parar, .seguir = seguir,
                                   .ejecutable = ejecutable, .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso,
                                   .base = jg->base, .memoria_fin = 13654 * ENT_MIB };
    medios.reloj = reloj, medios.piden_parar = piden_parar, medios.dato = dato, medios.genera = genera, medios.senal = senal;
    const enum ent_final f = int_prueba(&s, &piezas, &medios, &res);
    EXPECT(!jg->fuera_de_sitio && !jg->sin_parar && !jg->parado && !so.malos && !gfx.fuera && !gp.ajenas && !mio.malas);
    if (gp.p.estricta) /* aqui el desorden lo pone el sistema: se tiene que ver poco, el nucleo lo nota y el cargador se retira */
        printf("desorden hasta retirarse: %u, rotas %u\n", gp.desorden, gp.rotas);
    else
        EXPECT(!gp.desorden && !gp.rotas && !gp.a_medias);
    if (!genera) /* sin permiso para generar, ni un cambio de imagen ni un ajuste de la pantalla de mas */
        EXPECT(!gp.interpolados && !so.ritmos && !so.esperas && !hilo.hechos && !res.generado && !datos_fgng()->show_flips);
    return f;
}

/* al acabar, el juego como estaba: sus dos punteros, el ritmo de su pantalla, y devuelta toda la memoria */
static void recogido(void)
{
    const struct ng_shared *n = datos_fgng();
    EXPECT(ve64(ENLACE_CAMBIO) == DIR(f_cambio) && ve64(INT_PUNTERO_ESCALA) == jg->base + PSSR_FUNCION);
    EXPECT(n->state == NG_ST_STOPPED && (n->released & 3) == 3 && !n->release_rc && (!n->motion_base || (n->released & 8)));
    EXPECT(gp.ritmo == 1 && !hilo.vivo);
    unsigned quedan = 0;
    for (unsigned i = 0; i < 16; i++)
        quedan += so.tomada[i].en != 0;
    EXPECT(quedan == NG_LAUNCH_BLOCKS); /* las seis pantallas de FGNG, que se registraron con las del juego */
    EXPECT(cp_bloque_de_prueba->recortadas == 1 && cp_bloque_de_prueba->recorte == 448 * ENT_MIB); /* integra/recorte.h, y no el de antes */
}

static double por_s(double cuanto, const struct int_suma *t)
{
    return t->segundos > 0 ? cuanto / t->segundos : 0;
}

static double latencia_simulada(int con)
{
    return gp.latencias[con] ? gp.latencia_ns[con] / 1e6 / (double)gp.latencias[con] : 0;
}

/* --- los casos --- */
static void en_espera(unsigned n)
{
    prepara(n ? 32.4 : 28);
    EXPECT(integra(0) == ENT_CONSEGUIDO);
    recogido();
    EXPECT(res.sin.medidas >= 28 && !res.con.medidas && por_s(res.sin.reales, &res.sin) > 29 && !res.motivo[0]);
}

static void genera(unsigned n)
{
    static const struct { double ms, mostrados; } v[] = { { 24, 59.5 }, { 30, 59.5 }, { 31.5, 58.5 }, { 32.4, 57 }, { 33.5, 55 } };
    prepara(v[n].ms);
    EXPECT(integra(1) == ENT_CONSEGUIDO && res.generado && !res.motivo[0]);
    recogido();
    const double real = por_s(res.con.reales, &res.con), nuevos = por_s(res.con.interpolados, &res.con);
    EXPECT(res.con.medidas > 200 && res.sin.medidas > 25);
    EXPECT(strstr(jg->texto, " de 5788, rechazos 0") != NULL);
    EXPECT(por_s(res.con.mostrados, &res.con) > v[n].mostrados && nuevos > real - 0.5 && por_s(res.con.mezclas, &res.con) < 0.1);
    EXPECT(por_s(res.sin.interpolados, &res.sin) == 0 && por_s(res.sin.mostrados, &res.sin) < 31);
}

/* cuando empieza a generar, y el primer tramo corto */
static void aun_nada(void)
{
    EXPECT(!gp.interpolados && !so.ritmos);
}
static void solo_el_corto(void)
{
    EXPECT(integra(1) == ENT_CONSEGUIDO && res.generado && !res.motivo[0]);
    recogido();
    EXPECT(gp.interpolados > 300 && gp.interpolados < 16 * 31 && res.con.medidas > 5 && res.con.medidas <= 15);
}
static void empieza(unsigned n)
{
    prepara(30);
    if (n == 0) { /* avisa tarde: se le espera, con el juego usando ya su escalador */
        mio.aviso_ms[INT_JUGANDO] = 400000, mio.aviso_ms[INT_SIGUE] = 440000;
        EXPECT(integra(1) == ENT_CONSEGUIDO && jg->ms > 740000 && res.con.medidas > 200);
        recogido();
    } else if (n == 1) { /* avisa y se mete en un menu: hasta que no sale, nada */
        mio.menu_desde = 65500, mio.menu_hasta = 120000, mio.a_media = aun_nada, mio.a_media_ms = 124000, mio.aviso_ms[INT_SIGUE] = 0;
        solo_el_corto();
    } else if (n == 2) { /* nadie dice que siga */
        mio.aviso_ms[INT_SIGUE] = 0;
        solo_el_corto();
        EXPECT(jg->ms > 380000 && jg->ms < 420000);
    } else { /* lo dice antes de haberlo visto entero: no vale */
        mio.aviso_ms[INT_SIGUE] = 75000;
        solo_el_corto();
    }
}

/* --- los fallos: se retira solo, y el juego queda como estaba --- */
static void se_retira(const char *motivo)
{
    EXPECT(integra(1) == ENT_NUCLEO_MAL);
    EXPECT(strstr(res.motivo, motivo));
    recogido();
}

static void nadie_avisa(unsigned n)
{
    (void)n;
    prepara(30);
    mio.aviso_ms[INT_JUGANDO] = 0;
    se_retira("ya se esta jugando");
    EXPECT(!gp.interpolados && !so.ritmos && jg->ms > 900000);
}

static void vuelve_a_ir_sobrado(unsigned n)
{
    (void)n;
    prepara(28);
    gp.pesado_ms = 35, gp.pesado_desde = 150000000000ull, gp.pesado_hasta = 170000000000ull;
    EXPECT(integra(1) == ENT_CONSEGUIDO);
    recogido();
    EXPECT(por_s(res.con.mostrados, &res.con) > 59 && datos_fgng()->grid_period < 33500000);
}

static void menu_en_medio(unsigned n)
{
    prepara(30);
    mio.menu_desde = 120000, mio.menu_hasta = n ? 128000 : 175000; /* corto, dentro de un tramo; largo, con una pausa en medio */
    EXPECT(integra(1) == ENT_CONSEGUIDO && por_s(res.con.copias, &res.con) > 0.5 && por_s(res.con.mezclas, &res.con) < 0.1);
    recogido();
}

static void otra_medida(unsigned n)
{
    prepara(30);
    if (n == 0) { /* el juego cambia de resolucion a media partida */
        mio.otra_medida_ms = 160000;
        EXPECT(integra(1) == ENT_CONSEGUIDO && por_s(res.con.interpolados, &res.con) > 28);
        recogido();
        return;
    }
    if (n == 1)
        mio.prof_w = 1280, mio.prof_h = 720;
    else
        mio.mov_w = mio.prof_w = 3840, mio.mov_h = mio.prof_h = 2160;
    se_retira(n == 1 ? "no miden lo mismo" : "2560 x 1440");
    EXPECT(!gp.interpolados && !so.ritmos);
}

static void sin_partida(unsigned n)
{
    prepara(30);
    mio.partida_ms = 0;
    mio.cada_cuantos = n;
    se_retira("no usa su escalador");
    EXPECT(!gp.interpolados && !so.ritmos);
}

static void muy_lento(unsigned n)
{
    (void)n;
    prepara(30);
    gp.pesado_ms = 41, gp.pesado_desde = 160000000000ull, gp.pesado_hasta = ~0ull;
    se_retira("por debajo de 26");
}

/* la GPU deja de contestar: su memoria se queda, por si acaba escribiendo en ella; los punteros vuelven igual */
static void calla(void)
{
    gp.callada_desde = 1;
}
static void gpu_parada(unsigned n)
{
    (void)n;
    prepara(30);
    mio.a_media = calla, mio.a_media_ms = 160000;
    EXPECT(integra(1) == ENT_NUCLEO_MAL && strstr(res.motivo, "GPU"));
    EXPECT(ve64(ENLACE_CAMBIO) == DIR(f_cambio) && ve64(INT_PUNTERO_ESCALA) == jg->base + PSSR_FUNCION && gp.ritmo == 1 && !hilo.vivo);
    EXPECT(datos_fgng()->state == NG_ST_STOPPED && !(datos_fgng()->released & 10));
}

static void juego_quieto(unsigned n)
{
    prepara(30);
    jg->sin_cambios_desde = 160000, jg->sin_cambios_hasta = n ? 176000 : 165000; /* una carga */
    if (n) {
        se_retira("sin cambiar de imagen");
        return;
    }
    EXPECT(integra(1) == ENT_CONSEGUIDO);
    recogido();
}

static void niega(unsigned n)
{
    prepara(32.4);
    if (n == 0)
        gp.niega_hilo = (int32_t)0x80020023;
    else if (n == 1)
        gp.niega_cambios_desde = 50;
    else if (n == 2)
        gp.niega_ritmo = (int32_t)0x80290002;
    else
        gp.p.estricta = 1;
    static const char *const motivo[] = { "no ha podido empezar", "niega los cambios", "la pantalla no es", "en el orden" };
    if (n == 3)
        gp.juego_ms = 34.5;
    se_retira(motivo[n]);
    EXPECT(jg->ms < 115000); /* en el primer tramo, y los 20 segundos de despues */
}

static void gasta(void)
{
    so.libre = 60 * ENT_MIB;
}
static void sin_memoria(unsigned n)
{
    prepara(30);
    if (n)
        jg->rechaza_desde = 160000;
    else
        mio.a_media = gasta, mio.a_media_ms = 64000;
    se_retira(n ? "sin memoria" : "mezcla");
    EXPECT(n || !datos_fgng()->motion_base);
}

static void imagen_de_8_bits(unsigned n)
{
    (void)n;
    prepara(30);
    uint32_t *const imagen = (void *)(uintptr_t)jg->trozo_de_pantalla;
    for (uint32_t i = 0; i < 0x2000000 / 4; i++)
        imagen[i] |= 0xff000000u;
    se_retira("de 8 bits");
}

static void sin_hueco(void)
{
    mio.sin_hueco_hilo = 1;
}
static void sin_sitio_en_la_lista(unsigned n)
{
    prepara(30);
    if (n) /* en una pausa: el primer tramo ha ido bien y el siguiente ya no interpola */
        mio.a_media = sin_hueco, mio.a_media_ms = 150000;
    else
        sin_hueco();
    se_retira(n ? "quince segundos con movimiento" : "el primer tramo ha pasado sin ningun fotograma interpolado");
    EXPECT(datos_fgng()->snap_refused > 100 && (n || jg->ms < 115000));
}

static void piden(unsigned n)
{
    static const unsigned a_los[] = { 64000, 80000, 90000, 140000, 152000 }; /* en espera; en el primer tramo; en su pausa; generando; en una pausa */
    prepara(30);
    mio.para_ms = a_los[n];
    se_retira("pedido parar");
}

static void se_cierra(unsigned n)
{
    static const unsigned a_los[] = { 300, 1000, 20000, 46000, 47000, 51000, 64000, 80000, 90000, 100000, 120000, 151000, 400000 };
    prepara(32.4);
    jg->cierra_ms = a_los[n];
    EXPECT(integra(1) == ENT_CERRADO);
}

/* una escritura que falla, una sola vez o desde ahi todas; y el juego que no se deja parar */
static void falla(unsigned n)
{
    prepara(30);
    jg->falla_escritura = n / 2 + 1, jg->sigue_fallando = n % 2;
    const enum ent_final f = integra(1);
    const int bien = ve64(ENLACE_CAMBIO) == DIR(f_cambio) && ve64(INT_PUNTERO_ESCALA) == jg->base + PSSR_FUNCION;
    EXPECT(bien || f == ENT_A_MEDIAS || f == ENT_NADA_ESCRITO || f == ENT_DESHECHO);
    if (jg->sigue_fallando || f == ENT_A_MEDIAS)
        return;
    EXPECT(bien);
    if (f == ENT_CONSEGUIDO)
        recogido();
}
static void no_para(unsigned n)
{
    prepara(30);
    jg->no_para_desde = n + 1;
    const enum ent_final f = integra(1);
    const int bien = ve64(ENLACE_CAMBIO) == DIR(f_cambio) && ve64(INT_PUNTERO_ESCALA) == jg->base + PSSR_FUNCION;
    /* mas alla de las veces que se le para, no se entera */
    EXPECT(bien || f == ENT_A_MEDIAS);
    EXPECT(f != ENT_CONSEGUIDO || jg->paradas < jg->no_para_desde);
}

static void no_encuentra(unsigned n)
{
    static const char *const f[] = { "sceKernelUsleep", "sceVideoOutSubmitFlip", "scePthreadCreate", "scePthreadJoin" };
    prepara(30);
    jg->no_encuentra = f[n];
    se_retira("conectar");
    EXPECT(strstr(jg->texto, f[n]) && !gp.interpolados && !so.ritmos);
}

/* otro programa ha llegado antes: no se conecta nada, y lo suyo se queda */
static void de_otro(void)
{
    pon64(INT_PUNTERO_ESCALA, jg->base + TAA2U_FUNCION);
}
static void hueco_con_algo(void)
{
    *(uint8_t *)en(INT_ESCALA_EN + INT_ESCALA_MAX - 1) = 0x90;
}
static void ya_ocupado(unsigned n)
{
    prepara(30);
    if (n >= 2) {
        mio.suelta_al_conectar = n == 3;
        jg->a_los_20 = n == 2 ? hueco_con_algo : NULL;
        se_retira("conectar");
        EXPECT(strstr(jg->texto, n == 2 ? "no esta vacio" : "ya no esta en espera") && !gp.interpolados && !so.ritmos);
        EXPECT(n != 2 || *(uint8_t *)en(INT_ESCALA_EN + INT_ESCALA_MAX - 1) == 0x90);
        return;
    }
    if (n == 0) {
        memcpy(en(PASO), &(uint32_t){ 0x3c888889u }, 4);
        se_retira("conectar");
        return;
    }
    mio.partida_ms = 0;
    jg->a_los_20 = de_otro;
    EXPECT(integra(1) == ENT_NUCLEO_MAL && strstr(res.motivo, "conectar") && ve64(INT_PUNTERO_ESCALA) == jg->base + TAA2U_FUNCION);
    EXPECT(ve64(ENLACE_CAMBIO) == DIR(f_cambio) && datos_fgng()->state == NG_ST_STOPPED);
}

/* una pantalla de 60 Hz fija: sin hilo, con los dos cambios en la lista */
static void pantalla_fija(unsigned n)
{
    prepara(n ? 32.4 : 28);
    gp.p.vrr = 0;
    EXPECT(integra(1) == ENT_CONSEGUIDO && !hilo.hechos && !datos_fgng()->grid_vrr);
    EXPECT(n || por_s(res.con.mostrados, &res.con) > 59.5);
    recogido();
}

/* las cuentas del cargador contra las de la pantalla de mentira */
static void cuentas(unsigned n)
{
    prepara(n ? 33.5 : 29);
    gp.ng_ms = n ? 1.2 : 1.9;
    EXPECT(integra(1) == ENT_CONSEGUIDO);
    recogido();
    const double con = res.con.latencia_ms / res.con.con_latencia, sin = res.sin.latencia_ms / res.sin.con_latencia;
    const double gpu = res.con.gpu_ms / res.con.con_gpu, de_verdad = gp.gastado_ns / 1e6 / datos_fgng()->show_flips;
    EXPECT(con > latencia_simulada(1) - 2 && con < latencia_simulada(1) + 2 && sin > latencia_simulada(0) - 2 && sin < latencia_simulada(0) + 2);
    EXPECT(gpu > de_verdad * 0.97 && gpu < de_verdad * 1.03);
    const double suman = res.con.reales + res.con.interpolados + res.con.copias + res.con.mezclas;
    EXPECT(res.con.mostrados > suman * 0.99 && res.con.mostrados < suman * 1.01);
    EXPECT(datos_fgng()->rate_restore == 1 && datos_fgng()->rate_restore_own && !datos_fgng()->rate_restore_rc);
    const double vistos = gp.interpolados, hechos = datos_fgng()->warp_frames + datos_fgng()->real_frames + datos_fgng()->mix_frames;
    EXPECT(vistos > hechos * 0.995 && vistos <= hechos);
}

static uint8_t *lee_archivo(const char *nombre, uint32_t *bytes);

/* el corte lateral que se vio el 29 de diciembre de 2026: cada fotograma generado sabe que el mapa es el grande, y las dos comprobaciones de
 * que elementos hay son las nuestras y no las de FGNG, que encienden las cajas con la camara parada (tools/nucleo_integrado.py) */
static void mapa_y_cajas(unsigned n)
{
    static const char *const de_fgng[2] = { "build/release/shaders/motion/ui_hud0.ngs", "build/release/shaders/motion/ui_hud1.ngs" };
    static const int suyo[2] = { DE_ng_motion_ui_hud0, DE_ng_motion_ui_hud1 };
    uint32_t bytes;
    const uint8_t *const p = lee_archivo(de_fgng[n], &bytes);
    const struct ngs_header *const sh = (const void *)p, *const nuestro = (const void *)programa[suyo[n]].archivo;
    EXPECT(!memmem(piezas.nucleo, piezas.nucleo_bytes, p + sh->header_bytes, sh->code_bytes));
    EXPECT(memmem(piezas.nucleo, piezas.nucleo_bytes, programa[suyo[n]].archivo + nuestro->header_bytes, nuestro->code_bytes));
    prepara(30);
    EXPECT(integra(1) == ENT_CONSEGUIDO && gp.interpolados > 300);
    EXPECT(gp.lanzados[suyo[n]] > 300 && gp.interfaz >= 3 * 300 && !gp.interfaz_mal);
    recogido();
}

static uint8_t *lee_archivo(const char *nombre, uint32_t *bytes)
{
    FILE *f = fopen(nombre, "rb");
    if (!f || fseek(f, 0, SEEK_END) != 0)
        exit(2);
    const long n = ftell(f);
    uint8_t *p = malloc((size_t)n);
    rewind(f);
    if (!p || fread(p, 1, (size_t)n, f) != (size_t)n)
        exit(2);
    fclose(f);
    *bytes = (uint32_t)n;
    return p;
}

int main(int argc, char **argv)
{
    if (argc != 5)
        return 2;
    piezas.lanza = lee_archivo(argv[1], &piezas.lanza_bytes);
    piezas.giro = lee_archivo(argv[2], &piezas.giro_bytes);
    piezas.nucleo = lee_archivo(argv[3], &piezas.nucleo_bytes);
    medios.escala = lee_archivo(argv[4], &medios.escala_bytes);
    piezas.ticks_por_segundo = 1000000000;
    if (getenv("VER")) {
        juego_nuevo();
        prepara(getenv("GPU") ? atof(getenv("GPU")) : 32.4);
        gp.ng_ms = getenv("COSTE") ? atof(getenv("COSTE")) : gp.ng_ms;
        integra(atoi(getenv("VER")));
        printf("%s", jg->texto);
        printf("escrituras %u, paradas %u\n", jg->escrituras, jg->paradas);
        printf("simulado: %u reales, %u interpolados, desorden %u, rotas %u y %u (con FGNG %u), latencia sin %.1f y con %.1f ms, pasos del hilo %llu\n", gp.reales, gp.interpolados,
               gp.desorden, gp.a_medias, gp.rotas, gp.rotas_ng, latencia_simulada(0), latencia_simulada(1), (unsigned long long)hilo.pasos);
        const struct ng_shared *n = datos_fgng();
        printf("rejilla: periodo %.2f ms, juego %.2f, esperas %u, tarde %u, anclas %u, vaciados %u; cola base %u, esperas %u, llena %u; dos veces %u, pagadas %u\n",
               (double)n->grid_period / 1e6, (double)n->grid_game / 1e6, n->grid_waits, n->grid_late, n->grid_anchors, n->grid_drains, n->queue_base,
               n->pace_waits, n->pace_full, n->first_twice, n->first_twice_paid);
        for (int i = 0; i < CUANTOS; i++)
            if (gp.lanzados[i])
                printf("  %s: %u\n", programa[i].nombre, gp.lanzados[i]);
        return 0;
    }
    static const struct { const char *nombre; void (*caso)(unsigned); unsigned cuantos; } lista[] = {
        { "en espera", en_espera, 2 }, { "genera", genera, 5 }, { "cuentas", cuentas, 2 }, { "pantalla fija", pantalla_fija, 2 },
        { "mapa y cajas", mapa_y_cajas, 2 }, { "empieza", empieza, 4 }, { "nadie avisa", nadie_avisa, 1 }, { "vuelve a ir sobrado", vuelve_a_ir_sobrado, 1 }, { "menu en medio", menu_en_medio, 2 }, { "otra medida", otra_medida, 3 },
        { "sin partida", sin_partida, 1 }, { "muy lento", muy_lento, 1 }, { "gpu parada", gpu_parada, 1 }, { "juego quieto", juego_quieto, 2 },
        { "niega", niega, 4 }, { "sin memoria", sin_memoria, 2 }, { "imagen de 8 bits", imagen_de_8_bits, 1 },
        { "sin sitio en la lista", sin_sitio_en_la_lista, 2 }, { "piden parar", piden, 5 }, { "se cierra", se_cierra, 13 },
        { "no encuentra", no_encuentra, 4 }, { "ya ocupado", ya_ocupado, 4 }, { "falla", falla, 88 }, { "no para", no_para, 20 },
    };
    const char *const solo = getenv("CASO");
    for (unsigned k = 0; k < sizeof lista / sizeof lista[0]; k++)
        for (unsigned i = 0; i < lista[k].cuantos && (!solo || !strcmp(solo, lista[k].nombre)); i++)
            aparte(lista[k].nombre, lista[k].caso, i);
    if (!fallos)
        printf("integra_test: bien\n");
    return fallos != 0;
}
