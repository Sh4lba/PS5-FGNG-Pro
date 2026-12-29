/* integra_gpu.h - la GPU, la pantalla y el hilo del reparto de mentira para la prueba de la integracion. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La GPU hace una cosa detras de otra y tarda; lee cada orden del nucleo y comprueba que su programa es uno de los de FGNG, que solo
 * escribe en memoria de FGNG y que lo que lee existe. No calcula las imagenes: de como salen se ocupa el banco del Mac con su GPU de
 * verdad (tools/mac/). La pantalla es la de pantalla_vrr.h. Lo que tarda cada cosa se lo damos nosotros: esto dice que las piezas encajan y
 * que las cuentas son buenas, no cuanto tarda GTA VI. */
#ifndef INTEGRA_GPU_H
#define INTEGRA_GPU_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define gpu_lanza prueba_lanza /* las comprobaciones del nucleo al entrar, con sus imagenes de verdad */
#define gpu_ejecuta prueba_ejecuta
#include "entrada_gpu.h"
#undef gpu_lanza
#undef gpu_ejecuta
#include "pantalla_vrr.h"

extern uint64_t reloj_de_prueba;

#define PROGRAMAS(P) \
    P(ng_probe_fill, 0) P(ng_probe_copy, 0) P(ng_probe_blend, 6) P(ng_motion_snap, 4) P(ng_motion_clear, 2) P(ng_motion_prep, 5) \
    P(ng_motion_keys, 6) P(ng_motion_write, 6) P(ng_motion_down, 1) P(ng_motion_up, 1) P(ng_motion_holes, 5) P(ng_motion_guard_ref, 1) \
    P(ng_motion_guard_mask, 3) P(ng_motion_guard_grow, 3) P(ng_motion_guard_rec, 3) P(ng_motion_guard_apply, 8) P(ng_motion_resolve, 40) \
    P(ng_motion_resolve_hdr, 40) P(ng_motion_ui_mask, 1) P(ng_motion_ui_check, 1) P(ng_motion_ui_hud0, 9) P(ng_motion_ui_hud1, 9) \
    P(ng_motion_ui_motion0, 1) P(ng_motion_ui_motion1, 1) P(ng_text_text, 1) P(ng_text_text_hdr, 1) P(ng_probe_overlay, 2) \
    P(ng_probe_overlay_hdr, 2) P(ng_post_sharpen, 6) P(ng_post_sharpen_hdr, 6)
#define P(n, peso) extern const uint8_t n[];
PROGRAMAS(P)
#undef P
enum {
#define P(n, peso) DE_##n,
    PROGRAMAS(P)
#undef P
    CUANTOS
};
static const struct { const uint8_t *archivo; double peso; const char *nombre; } programa[CUANTOS] = {
#define P(n, peso) { n, peso, #n },
    PROGRAMAS(P)
#undef P
};
#define PESO_DE_TODO 100.0 /* lo de un fotograma normal suma mas o menos eso */

static struct {
    struct pantalla p;
    uint64_t libre_ns, fin[2]; /* cuando acaba lo que tiene la GPU; lo mismo, de los dos ultimos fotogramas */
    double juego_ms, vaiven_ms, pesado_ms, ng_ms, cpu_ms;
    uint64_t pesado_desde, pesado_hasta;
    struct { uint64_t cuando, en, valor; uint32_t bytes; } escritura[1024];
    unsigned escrituras;
    uint32_t pedido[8]; /* las pantallas que cambia el fotograma que se esta montando */
    unsigned pedidos;
    unsigned lanzados[CUANTOS];
    double gastado_ns; /* en los programas de FGNG que el nucleo se mide */
    int (*del_juego)(uint64_t en, uint64_t bytes);
    uint64_t pantalla_en[8]; /* la memoria de cada pantalla, por su numero */
    struct { uint64_t desde, hasta; } pinta[8];
    uint64_t cuadro[8]; /* que fotograma hay en cada una */
    uint64_t llamada, llamadas, ejecutados; /* el ultimo cambio de imagen del juego */
    uint64_t entregado[64], hecho[64]; /* por fotograma: cuando lo entrega el juego, y cuando acaba la GPU */
    uint64_t ultima_clave, vista_listo, vista_desde;
    uint32_t vista;
    unsigned reales, interpolados, desorden, rotas, a_medias, rotas_ng, ajenas, sin_dato;
    double latencia_ns[2]; /* de los reales, de la entrega a la pantalla: sin y con interpolado delante */
    uint64_t latencias[2];
    int anterior_interpolado;
    unsigned callada_desde; /* la GPU se para */
    unsigned interfaz, interfaz_mal; /* las pasadas que tratan la interfaz del juego; las que no llevan los ajustes de mira_interfaz */
    int32_t niega_hilo, niega_ritmo;
    unsigned niega_cambios_desde, cambios_del_hilo;
    int ritmo;
} gp;

static void ve(uint64_t cuando, const struct pv_cambio *c)
{
    const uint32_t cual = c->fotograma & 7, antes = gp.vista;
    const uint64_t clave = c->fotograma >> 3;
    const unsigned rotas_antes = gp.rotas;
    if (clave <= gp.ultima_clave && gp.desorden++ < 5 && getenv("FILAS"))
        printf("desorden en %.3f ms: %llu (del hilo %d) despues de %llu\n", (double)cuando / 1e6, (unsigned long long)clave, c->del_hilo,
               (unsigned long long)gp.ultima_clave);
    gp.ultima_clave = clave;
    gp.a_medias += (gp.pinta[cual].desde < cuando && gp.pinta[cual].hasta > cuando) || gp.hecho[clave / 2 % 64] > cuando;                                     /* se ve sin acabar */
    gp.rotas += antes != cual && gp.pinta[antes].desde > gp.vista_desde && gp.pinta[antes].desde < cuando; /* pintan en la que se ve */
    gp.rotas_ng += gp.rotas != rotas_antes && antes >= 2;
    gp.vista = cual, gp.vista_desde = cuando, gp.vista_listo = c->listo;
    if (c->real) {
        gp.reales++;
        const int con = gp.anterior_interpolado; /* el que se veia era el interpolado de este */
        gp.latencia_ns[con] += (double)(cuando - gp.entregado[clave / 2 % 64]), gp.latencias[con]++;
    } else {
        gp.interpolados++;
    }
    gp.anterior_interpolado = !c->real;
}

static uint32_t clave_de(uint32_t cual)
{
    return (uint32_t)(gp.cuadro[cual] * 2 + (cual < 2)) << 3 | cual;
}

/* el que ensena el hilo: el ultimo acabado de los que han ido a esa pantalla. El juego puede haber entregado ya el siguiente */
static uint32_t clave_del_hilo(uint32_t cual)
{
    uint64_t n = gp.cuadro[cual];
    while (n > 2 && (n > gp.ejecutados || gp.hecho[n % 64] > reloj_de_prueba))
        n -= 2;
    return (uint32_t)(n * 2 + (cual < 2)) << 3 | cual;
}

/* --- el hilo del reparto: su funcion de un paso, a sus horas (core/pace.c) --- */
static struct {
    uint64_t (*paso)(uint64_t);
    uint64_t toca, pasos;
    int vivo, hechos;
} hilo;
static uint32_t azar = 12345;
static uint64_t al_azar(uint32_t hasta)
{
    azar = azar * 1664525u + 1013904223u;
    return (azar >> 8) % hasta;
}

static void gpu_avanza(void)
{
    unsigned quedan = 0;
    for (unsigned i = 0; i < gp.escrituras; i++) {
        if (gp.escritura[i].cuando <= reloj_de_prueba) {
            if (gfx.suya(gp.escritura[i].en, gp.escritura[i].bytes)) /* la memoria sigue siendo de FGNG */
                memcpy((void *)(uintptr_t)gp.escritura[i].en, &gp.escritura[i].valor, gp.escritura[i].bytes);
            else
                gfx.fuera++;
        } else {
            gp.escritura[quedan++] = gp.escritura[i];
        }
    }
    gp.escrituras = quedan;
}

static int datos_del_nucleo_en_prueba(void); /* 1 = esta con sus comprobaciones de entrada */
static int hilo_acaba(void); /* 1 = se ha pedido parar: el hilo de verdad sale solo */

/* el tiempo pasa: la GPU, la pantalla y el hilo hacen lo suyo a su hora */
static void pasa(uint64_t ns)
{
    const uint64_t hasta = reloj_de_prueba + ns;
    for (;;) {
        const int toca = hilo.vivo && hilo.toca <= hasta;
        reloj_de_prueba = !toca ? hasta : hilo.toca > reloj_de_prueba ? hilo.toca : reloj_de_prueba;
        gpu_avanza();
        pv_hasta(&gp.p, reloj_de_prueba);
        if (!toca)
            return;
        if (hilo_acaba()) {
            hilo.toca = ~0ull;
            continue;
        }
        const uint64_t otra = hilo.paso(reloj_de_prueba);
        /* a la hora de un cambio llega con pocos microsegundos de error; lo demas lo duerme, y el sistema se pasa */
        hilo.toca = (otra & ~1ull) + (otra & 1 ? al_azar(8000) : al_azar(90000)) + 500;
        hilo.toca = hilo.toca > reloj_de_prueba ? hilo.toca : reloj_de_prueba + 500;
        hilo.pasos++;
    }
}
void pausa_de_prueba(void);
void pausa_de_prueba(void)
{
    pasa(2000);
}

/* --- la GPU --- */
static int busca_programa(uint64_t codigo)
{
    static struct { uint64_t en; int cual; } visto[64];
    for (unsigned i = 0; i < 64; i++)
        if (visto[i].en == codigo)
            return visto[i].cual;
    for (int i = 0; i < CUANTOS; i++) {
        const struct ngs_header *sh = (const void *)programa[i].archivo;
        if (!gfx.suya(codigo, sh->code_bytes) || memcmp((const void *)(uintptr_t)codigo, programa[i].archivo + sh->header_bytes, sh->code_bytes))
            continue;
        for (unsigned k = 0; k < 64; k++)
            if (!visto[k].en) {
                visto[k].en = codigo, visto[k].cual = i;
                break;
            }
        return i;
    }
    return -1;
}

/* las imagenes que un programa declara de almacenamiento pero solo lee (readonly en su .comp): su cabecera no lo dice */
static int solo_lee(int cual, unsigned enlace)
{
    if (cual == DE_ng_probe_blend)
        return enlace == 1 || enlace == 2;
    return enlace == 1 && (cual == DE_ng_probe_copy || cual == DE_ng_post_sharpen || cual == DE_ng_post_sharpen_hdr);
}

/* con las imagenes de 10 bits del juego, las pasadas que tratan su interfaz: el mapa, el grande (8192), y las cajas de los elementos (64). Son
 * las que comprueban que elementos hay y la que hace la imagen; sin el primero, la parte del mapa que no tiene el pequeno sale cortada */
#define INTERFAZ_DE_GTA (8192u | 256u | 64u | 16u)
static void mira_interfaz(int cual, unsigned enlace, const uint32_t *bloque)
{
    if (enlace != (cual == DE_ng_motion_resolve_hdr ? 8u : cual == DE_ng_motion_ui_hud0 || cual == DE_ng_motion_ui_hud1 ? 0u : ~0u))
        return;
    gp.interfaz++;
    gp.interfaz_mal += (bloque[0] & INTERFAZ_DE_GTA) != INTERFAZ_DE_GTA;
}

/* lo que un programa lee y escribe. 0 = todo en su sitio */
static int gpu_mira_datos(int cual, const struct ngs_header *sh, const uint8_t *tabla, uint64_t desde, uint64_t hasta)
{
    const struct ngs_binding *b = (const void *)((const uint8_t *)sh + sizeof *sh);
    for (uint32_t i = 0; i < sh->binding_count; i++) {
        uint32_t w[8] = { 0 };
        memcpy(w, tabla + b[i].offset, b[i].type == NGS_UNIFORM_BUFFER || b[i].type == NGS_STORAGE_BUFFER ? 16 : 32);
        if (b[i].type == NGS_UNIFORM_BUFFER || b[i].type == NGS_STORAGE_BUFFER) {
            const uint64_t en = w[0] | (uint64_t)(w[1] & 0xffff) << 32, paso = w[1] >> 16 & 0x3fff;
            if (!gfx.suya(en, (paso ? paso : 1) * (uint64_t)w[2]))
                return -100 - (int)i;
            mira_interfaz(cual, b[i].binding, (const void *)(uintptr_t)en);
            continue;
        }
        const struct gpu_imagen m = gpu_lee_imagen(w);
        const int escribe = b[i].type == NGS_STORAGE_IMAGE && !solo_lee(cual, b[i].binding);
        if (gfx.suya(m.en, gpu_ocupa(&m))) {
            for (unsigned k = 0; escribe && k < 8; k++)
                if (gp.pantalla_en[k] == m.en)
                    gp.pinta[k].desde = desde, gp.pinta[k].hasta = hasta;
        } else if (escribe) {
            gfx.fuera++;
            return -200 - (int)i;
        } else if (!gp.del_juego(m.en, gpu_ocupa(&m))) {
            gp.ajenas++;
            return -300 - (int)i;
        }
    }
    return 0;
}

static int gpu_lanza(const uint32_t *r, const uint32_t *grupos, int del_nucleo)
{
    const uint64_t codigo = ((uint64_t)r[(0xb834u - 0xb800u) / 4] << 32 | r[(0xb830u - 0xb800u) / 4]) << 8;
    const int cual = busca_programa(codigo);
    if (cual < 0)
        return -1;
    const struct ngs_header *sh = (const void *)programa[cual].archivo;
    if (r[(0xb848u - 0xb800u) / 4] != sh->rsrc1 || memcmp(&r[(0xb81cu - 0xb800u) / 4], sh->workgroup, sizeof sh->workgroup) || !grupos[0] ||
        !grupos[1] || grupos[2] != 1)
        return -2;
    gp.lanzados[cual]++;
    if (cual == DE_ng_probe_fill || (cual == DE_ng_probe_copy && codigo == gfx.bloque + OFF_CODE2 && del_nucleo == 2))
        return prueba_lanza(r, grupos);
    const uint64_t desde = gp.libre_ns, gasta = (uint64_t)(gp.ng_ms * 1e6 * programa[cual].peso / PESO_DE_TODO);
    gp.libre_ns += gasta;
    gp.gastado_ns += del_nucleo ? (double)gasta : 0;
    return gpu_mira_datos(cual, sh, (const uint8_t *)(uintptr_t)((uint64_t)sh->address32_hi << 32 | r[(0xb900u - 0xb800u) / 4 + sh->table_user_word]),
                          desde, gp.libre_ns);
}

static int gpu_lee(const uint32_t *w, const uint32_t *fin, int del_nucleo)
{
    static uint32_t registros[0x400 / 4];
    static uint64_t valla_en, valla;
    while (w < fin) {
        const uint32_t cuantas = (w[0] >> 16 & 0x3fff) + 1, orden = w[0] >> 8 & 0xff;
        const uint32_t *d = w + 1;
        int rc = 0;
        if (w[0] == 0xffff1000u) {
            w++;
            continue;
        }
        if (w[0] >> 30 != 3 || d + cuantas > fin)
            return -10;
        if (orden == 0x76) {
            const uint32_t r = d[0] * 4 + 0xb000u;
            if (r < 0xb800u || r + (cuantas - 1) * 4 > 0xbc00u)
                return -11;
            memcpy(&registros[(r - 0xb800u) / 4], d + 1, (cuantas - 1) * 4);
        } else if (orden == 0x15) {
            rc = gpu_lanza(registros, d, del_nucleo);
        } else if (orden == 0x49) {
            const uint64_t en = d[2] | (uint64_t)d[3] << 32;
            const int hora = d[1] >> 29 == 3;
            if (cuantas != 7 || !gfx.suya(en, hora ? 8 : 4) || gp.escrituras == 1024)
                return -12;
            gp.escritura[gp.escrituras].cuando = gp.libre_ns, gp.escritura[gp.escrituras].en = en;
            gp.escritura[gp.escrituras].valor = hora ? gp.libre_ns / 10 + 123456789 : d[4]; /* su reloj va a 100 MHz */
            gp.escritura[gp.escrituras++].bytes = hora ? 8 : 4;
            valla = hora ? valla : d[4], valla_en = hora ? valla_en : en;
        } else if (orden == 0x93) {
            rc = valla_en == (d[1] | (uint64_t)d[2] << 32) && (uint32_t)valla >= d[3] ? 0 : -13; /* la que acaba de pedir */
        } else if (orden != 0x46 && orden != 0x10) {
            return -14;
        }
        if (rc != 0)
            return rc;
        w = d + cuantas;
    }
    return 0;
}

static uint32_t lista_hilo[8192]; /* la lista del hilo que dibuja, donde el nucleo pone su fotografia */
static uint32_t *hilo_hasta;

/* un fotograma del juego: su trabajo, lo del nucleo y sus cambios de imagen, que salen cuando la GPU llega a ellos */
static int gpu_ejecuta(const uint32_t *w, const uint32_t *fin)
{
    const uint64_t ahora = reloj_de_prueba;
    const int pesado = gp.pesado_desde && ahora >= gp.pesado_desde && ahora < gp.pesado_hasta;
    const double juego = (pesado ? gp.pesado_ms : gp.juego_ms) + gp.vaiven_ms * ((double)al_azar(1000) / 500.0 - 1.0);
    const uint32_t suya = (uint32_t)((gp.llamadas - 1) % 2);
    if (gp.callada_desde && gp.llamadas >= gp.callada_desde) {
        gp.pedidos = 0, gp.escrituras = 0;
        return 0;
    }
    gp.libre_ns = (gp.libre_ns > ahora ? gp.libre_ns : ahora) + (uint64_t)(juego * 0.9e6);
    int rc = hilo_hasta ? gpu_lee(lista_hilo, hilo_hasta, 0) : 0;
    hilo_hasta = NULL;
    gp.pinta[suya].desde = gp.libre_ns, gp.libre_ns += (uint64_t)(juego * 0.1e6), gp.pinta[suya].hasta = gp.libre_ns;
    rc = rc ? rc : gpu_lee(w, fin, datos_del_nucleo_en_prueba() ? 2 : 1);
    for (unsigned i = 0; i < gp.pedidos; i++)
        gfx.fuera += pv_pide(&gp.p, ahora, (struct pv_cambio){ gp.libre_ns, clave_de(gp.pedido[i]), gp.pedido[i] < 2, 0 }) != 0;
    gp.pedidos = 0;
    gp.hecho[gp.llamadas % 64] = gp.libre_ns, gp.ejecutados = gp.llamadas;
    gp.fin[0] = gp.fin[1], gp.fin[1] = gp.libre_ns;
    return rc;
}

#endif
