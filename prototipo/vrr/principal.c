/* principal.c - prototipo independiente de FGNG: de 28 a 56 imagenes por segundo con VRR, FGNG tal cual contra FGNG optimizado.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * NO es la adaptacion a un juego: dibuja su propia calle y no toca ningun otro proceso. La GPU lleva ademas un trabajo inutil que dura lo
 * que tardo GTA VI en cada fotograma, medido antes en la consola (cargas.h): asi FGNG trabaja con el tiempo que tendria en el juego.
 * Primero hace unas parejas de fotogramas con cada version y las compara con el de verdad; despues ensena los tramos de pruebas.h y mide
 * lo que la pantalla ha ensenado. Todo queda en la carpeta de consola_folder(). La version de 30 a 60 (prototipo/ps5/principal.c) sigue igual.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "../ps5/pantalla.h"
#include "bucle.h"
#include "pruebas.h"

#ifndef PROTOTIPO_VERSION
#define PROTOTIPO_VERSION "sin version"
#endif

#define CARTEL      TRAMOS_N   /* el cartel del tramo n lleva el nombre CARTEL + n */
#define CARTEL_REFRESCOS 60
#define CORTO_MIN   14e6       /* ns: un refresco de 60 Hz */
#define CORTO_MAX   19e6
#define VRR_MINIMO  1.10       /* sin nada que ensenar, el refresco tiene que alargarse al menos esto */
#define MEJOR_DB    3.0        /* el generado, contra repetir el anterior */
#define UNO_DE      3u         /* cuenta_psnr mira uno de cada tres puntos, como en la version 3 */
#define VECES       6          /* cada pareja, para medir lo que tarda; la primera no cuenta */
#define MAL_PARTE   0.01       /* un tramo es regular con menos de esto de imagenes repetidas o tiradas */
#define MAX_TIRON   1.5        /* ms: y si cada paso se aparta menos que esto, de media, de lo que avanza la escena */

struct tamano { int32_t w, h, rw, rh; };
static const struct tamano tamanos[] = { { 3840, 2160, 2560, 1440 }, { 1920, 1080, 1280, 720 } };

enum { ANTERIOR = 0, NUEVO = 1, VERDAD = 2, HECHO = TALLER_REAL }; /* las imagenes de una pareja; HECHO + 1: la optimizada */

struct nota { double db, sombra, mal, gpu[GPU_GROUPS]; };

/* --- los archivos de datos --- */

static FILE *abre(const char *nombre)
{
    char ruta[128];
    snprintf(ruta, sizeof ruta, "%s/%s", consola_folder(), nombre);
    FILE *const f = fopen(ruta, "w");
    if (!f)
        consola_log("No se puede escribir %s: %s", ruta, strerror(errno));
    return f;
}

static void cierra(FILE *f, const char *nombre)
{
    if (f && fclose(f) != 0)
        consola_log("%s ha quedado incompleto", nombre);
}

/* --- las parejas --- */

static uint32_t dibuja(struct taller *t, const struct pareja *p, double cuando, struct encargo e)
{
    const struct plan_sizes *const s = &t->sizes;
    const int32_t tam[5] = { s->w, s->h, s->rw, s->rh, (int32_t)t->links.motion.pitch };
    const struct movimiento m = pareja_movimiento(p);
    const struct escena_bloque escena = movimiento_en(&m, cuando / p->fps, (cuando - 1.0) / p->fps, tam, 28, 56);
    e.scene = &escena;
    const uint32_t n = taller_frame(t, &e);
    gpu_wait(n);
    return n;
}

static void suma_tiempos(struct nota *a, uint32_t fotograma, double tics_por_ms)
{
    const struct gpu_ticks k = gpu_ticks(fotograma);
    uint64_t antes = k.start;
    for (int g = 0; g < GPU_GROUPS; g++) {
        if (k.end[g] <= antes)
            continue;
        a->gpu[g] += (double)(k.end[g] - antes) / tics_por_ms / (VECES - 1);
        antes = k.end[g];
    }
}

static struct nota mide(struct taller *t, const struct pareja *p, int barata, double tics_por_ms)
{
    struct nota a = { 0 };
    const uint32_t w = (uint32_t)t->sizes.w, h = (uint32_t)t->sizes.h, hecho = HECHO + (uint32_t)barata;
    dibuja(t, p, -0.5, (struct encargo){ .real = ANTERIOR, .vectors = 1, .slot = 0, .cheap = barata });
    for (int i = 0; i < VECES; i++) {
        const uint32_t n = dibuja(t, p, 0.5, (struct encargo){ .real = NUEVO, .vectors = 1, .slot = 1, .make = 1, .older = ANTERIOR,
                                                               .older_slot = 0, .made = hecho, .cheap = barata });
        if (i > 0)
            suma_tiempos(&a, n, tics_por_ms);
    }
    const uint8_t *const x = taller_picture(t, hecho), *const real = taller_picture(t, VERDAD);
    consola_flush(x, t->pictures[hecho].bytes);
    a.db = cuenta_psnr(x, real, w, h, UNO_DE, ng_tiled_offset);
    a.sombra = medida_zona_db(x, real, w, zona_sombra(w, h), ng_tiled_offset);
    a.mal = medida_mal(x, real, w, h, ng_tiled_offset);
    return a;
}

static void escribe_nota(FILE *f, const struct pareja *p, const char *version, const struct nota *a)
{
    consola_log("  %-9s %6.2f dB, sombra del coche %6.2f dB, mal %5.2f %%. GPU: copia %.2f, campo %.2f, imagen %.2f, FGNG %.2f ms", version, a->db,
                a->sombra, a->mal, a->gpu[GPU_SNAP], a->gpu[GPU_MAKE], a->gpu[GPU_RESOLVE],
                a->gpu[GPU_SNAP] + a->gpu[GPU_MAKE] + a->gpu[GPU_RESOLVE]);
    if (f)
        fprintf(f, "%s,%s,%.2f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f\n", p->nombre, version, p->fps, a->db, a->sombra, a->mal, a->gpu[GPU_SNAP],
                a->gpu[GPU_MAKE], a->gpu[GPU_RESOLVE]);
}

/* 0, o -1 si esta GPU no genera bien: entonces no se ensena nada */
static int revisa(struct taller *t, double tics_por_ms)
{
    FILE *const f = abre("parejas.csv");
    int mal = 0;
    if (f)
        fprintf(f, "pareja,version,fps,db,sombra_db,mal_pct,gpu_copia_ms,gpu_campo_ms,gpu_imagen_ms\n");
    for (size_t i = 0; i < PAREJAS_N; i++) {
        const struct pareja *const p = &PAREJAS[i];
        const uint32_t w = (uint32_t)t->sizes.w, h = (uint32_t)t->sizes.h;
        dibuja(t, p, 0.0, (struct encargo){ .real = VERDAD });
        consola_flush(taller_picture(t, VERDAD), t->pictures[VERDAD].bytes);
        const struct nota tal_cual = mide(t, p, 0, tics_por_ms), barata = mide(t, p, 1, tics_por_ms);
        consola_flush(taller_picture(t, ANTERIOR), t->pictures[ANTERIOR].bytes);
        const double repetir = cuenta_psnr(taller_picture(t, ANTERIOR), taller_picture(t, VERDAD), w, h, UNO_DE, ng_tiled_offset);
        consola_log("Pareja %u: %s. Repetir el anterior: %.2f dB", (unsigned)i + 1u, p->nombre, repetir);
        escribe_nota(f, p, "tal cual", &tal_cual);
        escribe_nota(f, p, "optimizado", &barata);
        if (i == 0)
            mal = tal_cual.db < repetir + MEJOR_DB || barata.db < repetir + MEJOR_DB;
        if (p->giro == 90.0) { /* para mirarlas despues */
            taller_save(t, HECHO, "giro90-tal-cual.ppm");
            taller_save(t, HECHO + 1u, "giro90-optimizado.ppm");
            taller_save(t, VERDAD, "giro90-real.ppm");
        }
        if (mal)
            break;
    }
    cierra(f, "parejas.csv");
    if (mal)
        consola_note("Prototipo FGNG: la GPU no genera bien los fotogramas. No se muestra nada.");
    return mal ? -1 : 0;
}

/* --- los tramos --- */

struct datos { FILE *fotogramas, *imagenes, *tramos; };

static int cartel(struct taller *t, uint32_t n)
{
    const struct encargo e = { .now = 0.03, .before = 0.0, .from_fps = n + 1u, .to_fps = (uint32_t)TRAMOS_N, .real = TALLER_CARD };
    gpu_wait(taller_frame(t, &e));
    if (pantalla_flip(TALLER_CARD, cuenta_nombre((uint32_t)CARTEL + n, 1, 0)) != 0)
        return -1;
    pantalla_settle();
    for (int i = 0; i < CARTEL_REFRESCOS; i++) {
        pantalla_hold();
        pantalla_vblank();
    }
    return 0;
}

static void guarda(const struct datos *a, uint32_t n, const struct bucle_datos *d, const struct cuenta_muestra *m, uint32_t cuantas)
{
    for (uint32_t i = 0; a->fotogramas && i < d->hechos; i++) {
        const struct medida_fotograma *const f = &d->fotograma[i];
        fprintf(a->fotogramas, "%u,%u,%llu,%llu,%u,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f\n", n + 1u, i, (unsigned long long)(f->empieza / 1000u),
                (unsigned long long)(f->acaba / 1000u), f->momento, (double)TRAMOS[n].juego_ms[i], (double)f->gpu_ms[0], (double)f->gpu_ms[1],
                (double)f->gpu_ms[2], (double)f->gpu_ms[3], (double)f->gpu_ms[4]);
    }
    for (uint32_t i = 0; a->imagenes && i < cuantas; i++)
        fprintf(a->imagenes, "%u,%u,%u,%llu,%llu\n", n + 1u, (unsigned)(m[i].nombre >> 1 & 0xffffffffu), (unsigned)(m[i].nombre & 1u),
                (unsigned long long)m[i].own_us, (unsigned long long)(m[i].ns / 1000u));
}

static int regular(const struct medida *m, const struct bucle_datos *d)
{
    return m->desorden == 0 && d->tirados <= MAL_PARTE * d->hechos && m->tiron <= MAX_TIRON && m->repetidas <= MAL_PARTE * m->cambios;
}

static void cuenta(uint32_t n, const struct medida *m, const struct bucle_datos *d, const struct medida *sin)
{
    const struct tramo *const s = &TRAMOS[n];
    consola_log(" ");
    consola_log("Tramo %u: %s", n + 1u, s->nombre);
    consola_log("  FPS reales (dibujados por la escena):   %6.2f", m->reales);
    consola_log("  FPS interpolados (generados por FGNG):  %6.2f", m->generados);
    consola_log("  FPS mostrados en pantalla:              %6.2f", m->mostrados);
    consola_log("  De una imagen a la siguiente: media %.2f ms, desviacion %.2f, minimo %.2f, p99 %.2f, maximo %.2f (%s)", m->media, m->desvio,
                m->minimo, m->p99, m->maximo, m->propia ? "hora de la pantalla" : "hora en que se vio, +-1 ms");
    if (s->genera)
        consola_log("  Hasta la generada %.2f ms, hasta la real %.2f ms", m->antes_generado, m->antes_real);
    consola_log("  Cada paso se aparta de lo que avanza la escena: %.2f ms de media, %.2f en el peor 5 %%", m->tiron, m->tiron95);
    consola_log("  Repetidas %u, fuera de orden %u, reales sin ensenar %u, esperas por una imagen ocupada %u, cambio mas tarde %.2f ms", m->repetidas,
                m->desorden, d->tirados, d->esperas, d->tarde_ms);
    consola_log("  Desde que se pide un fotograma real hasta que se ve: %.1f ms, %.1f en el peor 5 %%", m->espera, m->espera95);
    if (s->genera && sin)
        consola_log("  Latencia que anade frente a no generar, con la misma carga: %+.1f ms", m->espera - sin->espera);
    consola_log("  GPU por fotograma: escena %.2f, carga %.2f, copia %.2f, campo %.2f, imagen %.2f. FGNG entero %.2f ms, todo %.2f ms", m->gpu[0],
                m->gpu[1], m->gpu[2], m->gpu[3], m->gpu[4], m->gpu[2] + m->gpu[3] + m->gpu[4], m->gpu_total);
    consola_log("  %s", regular(m, d) ? "REGULAR" : "IRREGULAR");
}

static void escribe_tramo(FILE *f, uint32_t n, const struct medida *m, const struct bucle_datos *d)
{
    if (f)
        fprintf(f, "%u,%s,%.2f,%.2f,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%u,%.3f,%.2f,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%d\n",
                n + 1u, TRAMOS[n].nombre, m->reales, m->generados, m->mostrados, m->media, m->desvio, m->minimo, m->p99, m->maximo,
                m->antes_generado, m->antes_real, m->tiron, m->tiron95, m->repetidas, m->desorden, d->tirados, d->esperas, d->tarde_ms, m->espera,
                m->espera95, m->gpu[0], m->gpu[1], m->gpu[2], m->gpu[3], m->gpu[4], m->gpu_total95, regular(m, d));
}

/* un renglon por tramo, para verlos juntos */
static void resumen(const struct medida m[], const int medido[])
{
    consola_log(" ");
    consola_log("Resumen: reales + interpolados = mostrados | paso, desviacion | se aparta | espera | FGNG");
    for (uint32_t i = 0; i < TRAMOS_N; i++)
        if (medido[i])
            consola_log("%2u. %5.2f + %5.2f = %5.2f | %5.2f, %4.2f | %4.2f | %4.1f | %4.2f  %s", i + 1u, m[i].reales, m[i].generados, m[i].mostrados,
                        m[i].media, m[i].desvio, m[i].tiron, m[i].espera, m[i].gpu[2] + m[i].gpu[3] + m[i].gpu[4], TRAMOS[i].nombre);
        else
            consola_log("%2u. SIN MEDIDA  %s", i + 1u, TRAMOS[i].nombre);
    consola_log("Es la escena del prototipo con la carga medida en el juego. No demuestra que FGNG funcione dentro de GTA VI.");
}

/* con una imagen en pantalla. Tiene que ir a 60 Hz y alargar el refresco cuando no llega nada */
static int con_vrr(double *corto_ns, double *largo_ns)
{
    *largo_ns = pantalla_refresh_ns(0);
    *corto_ns = pantalla_refresh_ns(1);
    consola_log("Pantalla: %.2f Hz con una imagen en cada refresco, %.2f Hz sin enviar nada", 1e9 / *corto_ns, 1e9 / *largo_ns);
    if (*corto_ns < CORTO_MIN || *corto_ns > CORTO_MAX) {
        consola_note("Prototipo FGNG: la pantalla no va a 60 Hz con una imagen en cada refresco (%.1f). No se hace la prueba.", 1e9 / *corto_ns);
        return 0;
    }
    if (*largo_ns < *corto_ns * VRR_MINIMO) {
        consola_note("Prototipo FGNG: el VRR no esta funcionando. Activalo en Ajustes, Pantalla y video, tambien para juegos no compatibles.");
        return 0;
    }
    return 1;
}

/* 0; 1 si no se puede medir (ya dicho); -1 si la pantalla deja de responder */
static int ensena_todo(struct taller *t, struct reloj_gpu *g, const struct datos *a)
{
    static struct bucle_datos datos;
    static struct medida m[TRAMOS_N];
    static int medido[TRAMOS_N];
    double corto = 0.0, largo = 0.0;
    uint32_t sin = 0;
    for (uint32_t i = 0; i < TRAMOS_N; i++) {
        if (cartel(t, i) != 0)
            return -1;
        if (i == 0) {
            consola.hide_splash();
            if (!con_vrr(&corto, &largo))
                return 1;
        }
        const uint32_t cada = TRAMOS[i].genera ? 1u : 2u; /* sin FGNG, como el juego: dos refrescos por imagen */
        if (pantalla_cada(cada) != 0)
            return -1;
        pantalla_watch_clear();
        const enum bucle_fin fin = bucle_tramo(t, g, &TRAMOS[i], i, (uint64_t)corto, &datos);
        const struct cuenta_muestra *vistas;
        const uint32_t cuantas = pantalla_samples(&vistas);
        guarda(a, i, &datos, vistas, cuantas);
        if (pantalla_cada(1) != 0)
            return -1;
        if (fin != BUCLE_BIEN) {
            consola_log("Tramo %u, fotograma %u: %s", i + 1u, datos.hechos, fin == BUCLE_ATASCO ? "la pantalla no suelta ninguna imagen" : "imagen rechazada");
            return -1;
        }
        medido[i] = medida_tramo(&m[i], vistas, cuantas, i, datos.fotograma, datos.hechos,
                                 (largo + (cada - 1u) * corto) / 1e6) == 0;
        if (!TRAMOS[i].genera)
            sin = i;
        if (medido[i]) {
            cuenta(i, &m[i], &datos, medido[sin] && TRAMOS[sin].juego_ms == TRAMOS[i].juego_ms ? &m[sin] : NULL);
            escribe_tramo(a->tramos, i, &m[i], &datos);
        } else
            consola_log("Tramo %u: la pantalla no informa de las imagenes mostradas: sin medida", i + 1u);
    }
    resumen(m, medido);
    if (medido[2] && medido[3])
        consola_note("Prototipo FGNG terminado\nTal cual: %.1f + %.1f = %.1f FPS\nOptimizado: %.1f + %.1f = %.1f FPS", m[2].reales, m[2].generados,
                     m[2].mostrados, m[3].reales, m[3].generados, m[3].mostrados);
    else
        consola_note("Prototipo FGNG terminado, sin medida: la pantalla no dice que imagenes ha mostrado");
    return 0;
}

static struct datos abre_datos(void)
{
    const struct datos a = { abre("fotogramas.csv"), abre("imagenes.csv"), abre("tramos.csv") };
    if (a.fotogramas)
        fprintf(a.fotogramas, "tramo,fotograma,pedido_us,acabado_us,momento_us,juego_ms,gpu_escena_ms,gpu_carga_ms,gpu_copia_ms,gpu_campo_ms,gpu_imagen_ms\n");
    if (a.imagenes)
        fprintf(a.imagenes, "tramo,momento_us,generada,hora_pantalla_us,vista_us\n");
    if (a.tramos)
        fprintf(a.tramos, "tramo,nombre,reales,interpolados,mostrados,paso_ms,desviacion_ms,minimo_ms,p99_ms,maximo_ms,hasta_generada_ms,hasta_real_ms,"
                          "se_aparta_ms,se_aparta95_ms,repetidas,desorden,reales_sin_ensenar,esperas,cambio_mas_tarde_ms,espera_ms,espera95_ms,"
                          "gpu_escena_ms,gpu_carga_ms,gpu_copia_ms,gpu_campo_ms,gpu_imagen_ms,gpu_todo95_ms,regular\n");
    return a;
}

/* --- preparar --- */

static int prepara(struct taller *t, struct reloj_gpu *g)
{
    for (size_t i = 0; i < sizeof tamanos / sizeof tamanos[0]; i++) {
        const struct tamano *const s = &tamanos[i];
        consola_log("Probando %d x %d desde %d x %d", s->w, s->h, s->rw, s->rh);
        if (taller_open(t, s->w, s->h, s->rw, s->rh) != 0)
            continue;
        if (bucle_calibra(t, g) != 0) {
            consola_note("Prototipo FGNG: la GPU no da la hora de su trabajo. No se muestra nada.");
            return -1;
        }
        consola_log("GPU: %.0f tics por ms, %.0f vueltas de carga por ms, la escena %.2f ms", g->tics_por_ms, g->vueltas_por_ms, g->escena_ms);
        return revisa(t, g->tics_por_ms);
    }
    consola_note("Prototipo FGNG: sin memoria suficiente para la GPU. Mira %s/log.txt", consola_folder());
    return -1;
}

static int abre_pantalla(const struct taller *t)
{
    void *imagenes[TALLER_COUNT];
    for (uint32_t i = 0; i < TALLER_COUNT; i++)
        imagenes[i] = taller_picture(t, i);
    if (pantalla_open(imagenes, TALLER_COUNT, (uint32_t)t->sizes.w, (uint32_t)t->sizes.h) != 0) {
        consola_note("Prototipo FGNG: sin acceso a la pantalla.");
        return -1;
    }
    if (pantalla_watch() != 0) {
        consola_note("Prototipo FGNG: no se puede medir la pantalla. Mira %s/log.txt", consola_folder());
        return -1;
    }
    return 0;
}

static int prototipo(void)
{
    static struct taller t;
    struct reloj_gpu g = { 0 };
    char titulo[16] = "";
    consola_log_open();
    consola_log("Prototipo FGNG 28 -> 56 con VRR, version %s", PROTOTIPO_VERSION);
    consola_log("Escena propia. No abre, lee ni modifica GTA VI, ViceTuner, partidas ni licencias.");
    const int juego = consola_game_open(titulo);
    if (juego != 0) {
        consola_note(juego > 0 ? "Prototipo FGNG: cierra antes el juego (%s). No se ha hecho nada."
                               : "Prototipo FGNG: no se puede comprobar si hay un juego abierto%s. No se ha hecho nada.", titulo);
        return 1;
    }
    if (consola_libraries() != 0) {
        consola_note("Prototipo FGNG: faltan funciones del sistema. Mira %s/log.txt", consola_folder());
        return 1;
    }
    if (prepara(&t, &g) != 0)
        return 1;
    const struct datos a = abre_datos();
    const int fin = abre_pantalla(&t) != 0 ? 1 : ensena_todo(&t, &g, &a);
    if (fin < 0)
        consola_note("Prototipo FGNG: la pantalla ha dejado de responder como debe. Mira %s/log.txt", consola_folder());
    gpu_drain();
    pantalla_watch_end();
    cierra(a.fotogramas, "fotogramas.csv"), cierra(a.imagenes, "imagenes.csv"), cierra(a.tramos, "tramos.csv");
    if (!CONSOLA_APP) /* en una aplicacion la ultima imagen se queda hasta que el usuario la cierra */
        pantalla_close();
    consola_log("Fin");
    return fin != 0; /* la memoria se devuelve con el proceso, cuando la pantalla ya no la usa */
}

int main(void)
{
    const int resultado = prototipo();
    consola_stay();
    return resultado;
}
