/* cronologia.c - ver cronologia.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include "busca.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FOTOGRAMAS_MIN   300u /* y al menos uno de cada tres: con menos, los que se juzgan podrian no ser como los demas */
#define FOTOGRAMAS_MAX   16384u /* tres minutos a 90 por segundo */
#define VENTANA_US       5000000u
#define FRENADO          0.93 /* con menos de esta parte de los fotogramas de antes, se mira menos; si sigue, se para */
#define FRENADAS_MAX     2u
#define SIN_LEER_MAX     3u
#define PERIODO_FRENADO_US 1600u
#define VENTANA_FOTOS_MIN 20u /* fotogramas sin huecos para saber a que ritmo va el juego */
#define A_CIEGAS_MAX     3u   /* ventanas seguidas sin poder saberlo */
#define MAPA_CADA_US     10000000u
#define ABIERTO_CADA_US  500000u
#define REPOSO_US        200000u /* sin marca nueva durante este tiempo: un menu o una carga; no cuenta */
#define REPOSO_CADA_US   20000u
#define TOTAL_MAX_US     600000000ull
#define MIRADAS_GUARDADAS 30000u
#define COSTE_MAX_US     20000u /* una mirada que tarda esto no es normal */
#define COSTES_MAX       50u    /* y tantas asi, tampoco */
/* La primera lectura vio abierta la lista del hilo que llama al escalador el 14 % de las veces, mirando en momentos
 * cualesquiera. Un hilo que la tiene abierta casi siempre, o casi nunca, es otro: se cuenta, pero no decide */
#define ABIERTA_MIN      0.02
#define ABIERTA_MAX      0.45

/* Lo que se ve de una lista a lo largo de un fotograma. Una lista que sigue abierta al cambiar de fotograma cuenta en el
 * que empieza, no en los dos: si no, una de cada dos pareceria todas */
struct seguida {
    uint32_t abiertas;
    int vista;
    enum cro_estado en_la_marca;
    uint64_t ultima_abierta; /* la ultima mirada, seguidas desde la marca, en que estaba abierta */
    int cortada;
};
struct foto {
    uint64_t desde, hueco;
    uint32_t miradas;
    struct seguida lista[CRO_CONTEXTOS];
};

struct medida {
    const struct cro_sistema *s;
    struct cro_mapa mapa;
    uint64_t contexto[CRO_CONTEXTOS];
    struct cro_marca marca;
    struct cro_resultado *r;
    struct foto f;
    uint64_t inicio, reposado, ultima, mapa_en, abierto_en, ventana_en;
    uint64_t ventana_us; /* lo que duran los fotogramas sin huecos de esta ventana */
    uint32_t valor, sin_leer, ventana_fotos, frenadas, lentas, guardadas, a_ciegas;
    double coste;        /* de una mirada, media movil */
    uint32_t vistos[CRO_CONTEXTOS], marcados[CRO_CONTEXTOS], tramo[CRO_CONTEXTOS][FOTOGRAMAS_MAX], tramos[CRO_CONTEXTOS];
    uint64_t tiempo[CRO_CONTEXTOS], tiempo_total;
    uint32_t periodo;
    enum cro_estado antes[CRO_CONTEXTOS];
    double base_fps;
    uint8_t mascara[FOTOGRAMAS_MAX]; /* de cada fotograma juzgado, en que hilos se vio abierta */
    int empezado, en_reposo, retrocede, sin_juicio;
    const char *motivo;
};

static uint64_t ahora(const struct medida *m)
{
    return m->s->ahora_us(m->s->ctx);
}

static void fila_fotograma(struct medida *m, uint64_t hasta, int juzgado, unsigned visto)
{
    const struct foto *f = &m->f;
    for (uint32_t c = 0; c < m->r->contextos; c++) {
        const struct seguida *l = &f->lista[c];
        char t[200];
        snprintf(t, sizeof t, "%s,%u,%.1f,%.2f,%u,%.2f,%s,%u,%s,%u,%.2f,%s", m->s->origen, m->r->fotogramas,
                 (double)(f->desde - m->inicio) / 1000, (double)(hasta - f->desde) / 1000, f->miradas, (double)f->hueco / 1000,
                 juzgado ? "si" : "no", c + 1, cro_nombre_estado[l->en_la_marca], l->abiertas,
                 l->ultima_abierta ? (double)(l->ultima_abierta - f->desde) / 1000 : 0.0, visto ? "si" : "no");
        m->s->fotograma(m->s->ctx, t);
    }
}

/* el fotograma que acaba se cuenta; solo se juzga si no hubo un hueco en el que la lista pudiera abrirse sin verla */
static void cierra_foto(struct medida *m, uint64_t hasta)
{
    struct cro_resultado *r = m->r;
    const int juzgado = m->f.miradas && m->f.hueco <= CRO_HUECO_MAX_US;
    unsigned visto = 0;
    for (uint32_t c = 0; c < r->contextos; c++)
        visto |= m->f.lista[c].vista != 0;
    r->fotogramas++;
    if (juzgado) {
        m->ventana_fotos++;
        m->ventana_us += hasta - m->f.desde;
        if (r->juzgados < FOTOGRAMAS_MAX)
            for (uint32_t c = 0; c < r->contextos; c++)
                m->mascara[r->juzgados] |= (uint8_t)((m->f.lista[c].vista != 0) << c);
        r->juzgados++;
    }
    for (uint32_t c = 0; juzgado && c < r->contextos; c++) {
        const struct seguida *l = &m->f.lista[c];
        m->vistos[c] += l->vista != 0;
        m->marcados[c] += l->en_la_marca == CRO_BIEN;
        if (l->ultima_abierta && m->tramos[c] < FOTOGRAMAS_MAX)
            m->tramo[c][m->tramos[c]++] = (uint32_t)(l->ultima_abierta - m->f.desde);
    }
    fila_fotograma(m, hasta, juzgado, visto);
}

static void apunta_mirada(struct medida *m, uint32_t c, enum cro_estado e, const struct lec_lista *l, uint64_t t, uint64_t coste, int nueva)
{
    if (m->guardadas >= MIRADAS_GUARDADAS)
        return;
    m->guardadas++;
    char fila[120];
    snprintf(fila, sizeof fila, "%s,%llu,%llu,%d,%u,%s,%llu", m->s->origen, (unsigned long long)(t - m->inicio), (unsigned long long)coste,
             nueva, c + 1, cro_nombre_estado[e], (unsigned long long)(e == CRO_BIEN ? l->sube - l->fondo : 0));
    m->s->mirada(m->s->ctx, fila);
}

/* La lista, y otra vez si ha cambiado de estado: el juego puede estar escribiendola justo entonces, y una lectura partida
 * por la mitad no es un estado de la lista */
static enum cro_estado mira(struct medida *m, uint32_t c, struct lec_lista *l)
{
    enum cro_estado e = cro_mira_lista(m->s, &m->mapa, m->contexto[c], l);
    if (e != m->antes[c]) {
        const enum cro_estado otra = cro_mira_lista(m->s, &m->mapa, m->contexto[c], l);
        m->r->partidas += otra != e;
        e = otra;
    }
    m->antes[c] = e;
    return e;
}

/* `antes`: como estaba en la mirada anterior. Al llegar una marca, lo que se cierra es del fotograma que acaba */
static void suma(struct seguida *l, enum cro_estado antes, enum cro_estado e, uint64_t t, int nueva)
{
    if (nueva) {
        l->en_la_marca = e;
        l->vista = e == CRO_BIEN;
    }
    if (antes == CRO_BIEN && e != CRO_BIEN && !nueva)
        l->vista = 1;
    if (e != CRO_BIEN) {
        l->cortada = 1;
        return;
    }
    l->abiertas++;
    if (!l->cortada)
        l->ultima_abierta = t;
}

static void empieza_foto(struct medida *m, uint64_t t)
{
    memset(&m->f, 0, sizeof m->f);
    m->f.desde = t;
    m->empezado = 1, m->en_reposo = 0;
}

/* una mirada: la marca, y despues cada lista. 0 = leida */
static int una_mirada(struct medida *m)
{
    uint32_t v = 0;
    enum cro_estado antes[CRO_CONTEXTOS], e[CRO_CONTEXTOS];
    struct lec_lista l[CRO_CONTEXTOS];
    const uint64_t t = ahora(m);
    if (t < m->ultima) {
        m->retrocede = 1;
        return -1;
    }
    if (cro_lee(m->s, &m->mapa, m->marca.dir, &v, 4) != 0)
        return -1;
    memcpy(antes, m->antes, sizeof antes);
    for (uint32_t c = 0; c < m->r->contextos; c++)
        if ((e[c] = mira(m, c, &l[c])) == CRO_SIN_LEER)
            return -1;
    const uint64_t hueco = t - m->ultima, coste = ahora(m) - t;
    const int nueva = m->r->miradas && v != m->valor;
    m->valor = v;
    m->r->miradas++;
    if (hueco > m->f.hueco)
        m->f.hueco = hueco;
    for (uint32_t c = 0; nueva && c < m->r->contextos; c++) /* cerrada desde la mirada anterior: del que acaba */
        m->f.lista[c].vista |= antes[c] == CRO_BIEN && e[c] != CRO_BIEN;
    if (nueva) {
        if (m->empezado)
            cierra_foto(m, t);
        empieza_foto(m, t);
    }
    m->f.miradas++;
    m->tiempo_total += hueco;
    for (uint32_t c = 0; c < m->r->contextos; c++) {
        suma(&m->f.lista[c], antes[c], e[c], t, nueva);
        m->tiempo[c] += e[c] == CRO_BIEN ? hueco : 0;
        apunta_mirada(m, c, e[c], &l[c], t, coste, nueva);
    }
    m->ultima = t;
    m->lentas += coste > COSTE_MAX_US;
    m->coste += ((double)coste - m->coste) / 16;
    return 0;
}

/* un menu o una carga: el escalador descansa. Se mira poco y no cuenta ni como fotograma ni como tiempo */
static void reposa(struct medida *m)
{
    const uint64_t t = ahora(m);
    m->en_reposo = 1, m->empezado = 0;
    m->s->esperar_us(m->s->ctx, REPOSO_CADA_US);
    const uint64_t pasado = ahora(m) - t;
    m->reposado += pasado, m->ultima += pasado, m->ventana_en += pasado;
}

/* NULL = el juego va como antes de empezar. El ritmo sale solo de fotogramas sin huecos: si la medicion pierde una marca,
 * eso no es el juego. La primera vez que va lento se mira menos; la segunda se para */
static const char *ritmo(struct medida *m, uint64_t t)
{
    if (t - m->ventana_en < VENTANA_US)
        return 0;
    const uint32_t fotos = m->ventana_fotos;
    const double fps = m->ventana_us ? fotos * 1e6 / (double)m->ventana_us : 0.0;
    m->ventana_en = t, m->ventana_fotos = 0, m->ventana_us = 0;
    if (fotos < VENTANA_FOTOS_MIN) {
        m->sin_juicio = ++m->a_ciegas >= A_CIEGAS_MAX;
        return m->sin_juicio ? "con tantos huecos no se puede vigilar el ritmo del juego" : 0;
    }
    m->a_ciegas = 0;
    if (fps >= m->base_fps * FRENADO) {
        m->frenadas = 0;
        return 0;
    }
    cro_di(m->s, "  a los %.0f s: %.1f fotogramas por segundo, antes %.1f", (double)(t - m->inicio) / 1e6, fps, m->base_fps);
    m->periodo = PERIODO_FRENADO_US;
    return ++m->frenadas >= FRENADAS_MAX ? "el juego va mas lento que antes de medir" : 0;
}

/* todo lo que obliga a parar. NULL = nada */
static const char *anomalia(struct medida *m, int leida)
{
    const uint64_t t = ahora(m);
    m->sin_leer = leida == 0 ? 0 : m->sin_leer + 1;
    if (m->retrocede || t < m->ultima)
        return "el reloj ha retrocedido";
    if (m->sin_leer >= SIN_LEER_MAX)
        return "una direccion que se podia leer ha dejado de poderse";
    if (m->lentas >= COSTES_MAX)
        return "las lecturas tardan demasiado";
    if (t - m->mapa_en >= MAPA_CADA_US) {
        m->mapa_en = t;
        if (cro_actualiza_mapa(m->s, &m->mapa) != 0)
            return "el sistema no da el mapa de memoria del juego";
    }
    return m->en_reposo ? 0 : ritmo(m, t);
}

static int por_valor(const void *a, const void *b)
{
    return (*(const uint32_t *)a > *(const uint32_t *)b) - (*(const uint32_t *)a < *(const uint32_t *)b);
}

static enum cro_final juzga(const struct cro_resultado *r)
{
    if (r->juzgados < FOTOGRAMAS_MIN || r->juzgados * 3 < r->fotogramas)
        return CRO_MUESTREO;
    if (!r->posibles) /* se han seguido hilos, pero ninguno se parece al del escalador */
        return CRO_DUDOSA;
    const double uno = (double)r->vistos / r->juzgados, alguno = (double)r->vistos_en_alguno / r->juzgados;
    if (uno >= 0.9)
        return CRO_SIEMPRE;
    if (alguno >= 0.9)
        return CRO_REPARTIDA;
    return alguno <= 0.6 ? CRO_A_VECES : CRO_DUDOSA;
}

static void resume(struct medida *m)
{
    struct cro_resultado *r = m->r;
    uint32_t p = 0;
    uint8_t posibles = 0;
    for (uint32_t c = 0; c < r->contextos; c++) {
        const double abierta = m->tiempo_total ? (double)m->tiempo[c] / (double)m->tiempo_total : 0.0;
        if (abierta >= ABIERTA_MIN && abierta <= ABIERTA_MAX)
            posibles |= (uint8_t)(1u << c), r->posibles++;
    }
    for (uint32_t c = 1; c < r->contextos; c++) {
        const int este = posibles >> c & 1, aquel = posibles >> p & 1;
        if (este > aquel || (este == aquel && m->vistos[c] > m->vistos[p]))
            p = c;
    }
    for (uint32_t i = 0; i < r->juzgados && i < FOTOGRAMAS_MAX; i++)
        r->vistos_en_alguno += (m->mascara[i] & (posibles ? posibles : 0xffu)) != 0;
    r->principal = p + 1;
    r->vistos = m->vistos[p], r->en_la_marca = m->marcados[p];
    r->abierta = m->tiempo_total ? (double)m->tiempo[p] / (double)m->tiempo_total : 0.0;
    qsort(m->tramo[p], m->tramos[p], sizeof m->tramo[p][0], por_valor);
    r->tras_la_marca_ms = m->tramos[p] ? m->tramo[p][m->tramos[p] / 2] / 1000.0 : 0.0;
    r->medido_s = (double)(m->ultima - m->inicio - m->reposado) / 1e6;
    r->fps = r->medido_s > 0 ? r->fotogramas / r->medido_s : 0.0;
    r->periodo_ms = r->miradas ? r->medido_s * 1000 / r->miradas : 0.0;
}

static enum cro_final sigue(struct medida *m)
{
    const struct cro_sistema *s = m->s;
    m->inicio = m->ultima = m->mapa_en = m->abierto_en = m->ventana_en = ahora(m);
    while (m->ultima - m->inicio - m->reposado < CRO_MEDIDA_US && m->ultima - m->inicio < TOTAL_MAX_US) {
        const uint64_t t = ahora(m);
        if (t - m->abierto_en >= ABIERTO_CADA_US) {
            m->abierto_en = t;
            if (!s->abierto(s->ctx))
                return CRO_CERRADO;
        }
        const int leida = una_mirada(m);
        if (leida != 0 && !s->abierto(s->ctx))
            return CRO_CERRADO;
        if ((m->motivo = anomalia(m, leida)))
            return m->sin_juicio ? CRO_MUESTREO : CRO_ANOMALIA;
        const uint64_t gastado = ahora(m) - t, minimo = (uint64_t)(m->coste * CRO_CARGA);
        const uint64_t cada = minimo > m->periodo ? minimo : m->periodo;
        if (m->en_reposo || (m->empezado && t - m->f.desde > REPOSO_US))
            reposa(m);
        else
            s->esperar_us(s->ctx, gastado < cada ? (uint32_t)(cada - gastado) : 0);
    }
    return CRO_SIEMPRE; /* lo decide juzga() */
}

static void informa(const struct medida *m)
{
    const struct cro_resultado *r = m->r;
    const double j = r->juzgados ? r->juzgados / 100.0 : 1.0;
    cro_di(m->s, "medido: %.0f s de juego, %u miradas, una cada %.2f ms, %u lecturas partidas y repetidas", r->medido_s, r->miradas,
           r->periodo_ms, r->partidas);
    cro_di(m->s, "fotogramas: %u (%.1f reales por segundo, 0 interpolados); juzgados %u, sin juicio por huecos %u", r->fotogramas,
           r->fps, r->juzgados, r->fotogramas - r->juzgados);
    for (uint32_t c = 0; c < r->contextos; c++)
        cro_di(m->s, "  hilo %u: abierta en %.1f %% de los fotogramas, en %.1f %% de las marcas, %.1f %% del tiempo", c + 1, m->vistos[c] / j,
               m->marcados[c] / j, m->tiempo_total ? 100.0 * (double)m->tiempo[c] / (double)m->tiempo_total : 0.0);
    cro_di(m->s, "hilos cuya lista podria ser la del escalador: %u de %u", r->posibles, r->contextos);
    cro_di(m->s, "lista del hilo %u abierta: en %.1f %% de los fotogramas, en %.1f %% de las marcas, %.1f %% del tiempo", r->principal,
           r->vistos / j, r->en_la_marca / j, r->abierta * 100);
    cro_di(m->s, "abierta en algun hilo: %.1f %% de los fotogramas; tras la marca sigue abierta %.2f ms (mediana)", r->vistos_en_alguno / j,
           r->tras_la_marca_ms);
    cro_di(m->s, "la primera lectura, mirando una vez y tarde, la vio abierta el 14.0 %% de las veces");
}

const char *cro_texto(enum cro_final f)
{
    static const char *const t[] = {
        [CRO_OTRA_VERSION] = "el juego abierto no es la version 01.003.000 con PSSR; no se ha medido nada",
        [CRO_SIN_LISTA] = "no se ha encontrado el hilo de dibujo; esto no dice nada de su lista",
        [CRO_SIN_MARCA] = "no se ve cuando cambia de fotograma; no se puede juzgar",
        [CRO_MUESTREO] = "no concluyente: demasiados huecos entre miradas (error de muestreo)",
        [CRO_SIEMPRE] = "la lista se abre en todos los fotogramas; el 14 % era un error de muestreo",
        [CRO_REPARTIDA] = "la lista se abre en todos los fotogramas, pero no siempre en el mismo hilo",
        [CRO_A_VECES] = "la lista solo se abre en algunos fotogramas; es del juego, no de la medida",
        [CRO_DUDOSA] = "la lista falta en una parte de los fotogramas; hay que mirar fotogramas.csv",
        [CRO_CERRADO] = "el juego se ha cerrado durante la medida",
        [CRO_ANOMALIA] = "parada por precaucion",
    };
    return t[f];
}

enum cro_final cro_mide(const struct cro_sistema *s, struct cro_resultado *r)
{
    static struct medida m;
    memset(&m, 0, sizeof m);
    memset(r, 0, sizeof *r);
    m.s = s, m.r = r, m.periodo = CRO_PERIODO_US, m.coste = CRO_PERIODO_US;
    enum cro_final f = CRO_OTRA_VERSION;
    cro_di(s, "medicion desde fuera (%s): solo lee; no genera fotogramas ni escribe en el juego", s->origen);
    if (cro_actualiza_mapa(s, &m.mapa) == 0 && cro_version(s, &m.mapa)) {
        f = CRO_SIN_MARCA;
        if (cro_busca_marca(s, &m.mapa, &m.marca) == 0) {
            m.base_fps = m.marca.por_s;
            const int hilos = cro_contextos(s, &m.mapa, &m.marca, m.contexto);
            r->contextos = hilos > 0 ? (uint32_t)hilos : 0;
            if (hilos < 0)
                f = CRO_ANOMALIA, m.motivo = "el juego va mas lento mientras se busca";
            else
                f = hilos ? sigue(&m) : CRO_SIN_LISTA;
        }
    }
    if (!s->abierto(s->ctx))
        f = CRO_CERRADO;
    if (r->miradas) {
        resume(&m);
        informa(&m);
        if (f == CRO_SIEMPRE)
            f = juzga(r);
    }
    cro_di(s, "RESULTADO (%s): %s%s%s", s->origen, cro_texto(f), m.motivo ? ": " : "", m.motivo ? m.motivo : "");
    return f;
}
