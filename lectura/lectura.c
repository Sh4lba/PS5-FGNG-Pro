/* lectura.c - ver lectura.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "../sonda/posiciones.h"
#include "engancha.h"
#include "imagen.h"

#define ESPERA_MS  600000u /* hasta que el juego dibuja su primer fotograma con el escalador */
#define OBSERVA_MS 180000u
#define MIRA_CADA  233u /* mas un poco distinto cada vez: asi se mira en todos los momentos del fotograma */
#define MIRA_VARIA 34u
#define AFINA_MS   500u /* lo que se mide el contador del procesador */
#define EDAD_MAX_US 1000000.0 /* mas vieja, o negativa: el contador del juego y el de este programa no son el mismo */
#define PARTE_MS   30000u /* una linea del informe */
#define PARADAS_MAX 5u    /* veces que se intenta parar el juego para apuntar un contexto */

#define MUESTRAS_MIN 20u
#define BASTA(si, total) ((total) >= MUESTRAS_MIN && (si) * 10ull >= (total) * 9ull) /* nueve de cada diez */

/* la entrada del escalador, como la lee core/applystub.c: una fila de punteros a objetos de imagen */
static const uint8_t en_entrada[LEC_IMAGENES] = { [LEC_COLOR] = 0x00, [LEC_PROFUNDIDAD] = 0x08, [LEC_MOVIMIENTO] = 0x28 };
static const char *const nombre_imagen[LEC_IMAGENES] = { "color", "profundidad", "movimiento" };
#define ENTRADA_CORTE 0x3du
#define ENTRADA_VISTA 0x48u

/* del objeto de la imagen a sus ocho palabras hay tres punteros */
static const uint32_t cadena[] = { 0x08, 0x28, 0x18 };

/* Como esta una lista de ordenes. Las tres primeras son las que FGNG rechaza (core/motion.c, after_apply); las otras
 * dos son mas exigentes que FGNG, para no dar por buenos unos numeros que solo esten en orden por casualidad */
#define LISTA_MAX (64ull << 20)
enum estado_lista { LISTA_BIEN, LISTA_SIN_LEER, LISTA_VACIA, LISTA_DESORDEN, LISTA_GRANDE, LISTA_FUNCION, LISTA_ESTADOS };
static const char *const nombre_estado[LISTA_ESTADOS] = { "bien", "sin leer", "cerrada", "en desorden", "demasiado grande",
                                                          "con otra funcion" };

#define PUNTERO_MIN 0x10000ull
#define PUNTERO_MAX 0x800000000000ull
/* los registros de la GPU, en el mapa del juego: leerlos desde fuera puede tener efectos, asi que no se siguen nunca */
#define REGISTROS_DESDE 0xfe0000000ull
#define REGISTROS_HASTA 0xff0000000ull

#define PALABRAS_FGNG 64u /* de sobra para la orden que FGNG anade; con menos sitio, pide mas a la funcion del juego */

#define LEC_CONTEXTO_BYTES (LEC_LISTA_EN + sizeof(struct lec_lista)) /* lo mas lejos que se lee desde un puntero */

#define FICHAS 12u /* fichas distintas que se cuentan enteras */

#define TRAMOS   10u /* partes del fotograma de 33,3 ms en que se reparte lo visto desde fuera */
#define TRAMO_US 3333.4
#define SITIOS   16u /* direcciones distintas que se cuentan de cada imagen */

struct cuenta {
    uint32_t muestras, buenas, sin_leer, cortes;
    uint32_t miradas;                             /* muestras cuyo contexto ya estaba comprobado */
    uint32_t justas;                              /* de las validas al salir, las que no tienen sitio para la orden de FGNG */
    uint64_t hueco_min, hueco_max;                /* palabras libres al salir, en las validas */
    uint32_t dentro[LEC_VECES][LISTA_ESTADOS];    /* la lista, vista por la pieza */
    uint32_t fuera[LISTA_ESTADOS];                /* la misma, vista desde fuera un rato despues */
    uint32_t tramo[TRAMOS][2];                    /* desde fuera, segun lo que haya pasado: bien, muestras */
    uint32_t sin_edad;
    uint64_t contexto[LEC_CONTEXTOS];
    uint32_t contextos, contextos_de_mas, sin_parar;
    uint64_t sitio[LEC_IMAGENES][SITIOS];
    uint32_t sitios[LEC_IMAGENES];
    double por_us; /* cuantas veces cuenta el procesador por microsegundo */
    float vista_min, vista_max;
    uint32_t fichas;
    uint32_t ficha[FICHAS][LEC_IMAGENES][3]; /* las palabras 1 a 3: tamano y formato, sin la parte de la direccion */
    uint64_t ultima[LEC_GANCHOS];            /* la ultima nota mirada de cada gancho */
};

static int puntero(uint64_t v)
{
    return v >= PUNTERO_MIN && v < PUNTERO_MAX && !(v & 7) && !(v >= REGISTROS_DESDE - LEC_CONTEXTO_BYTES && v < REGISTROS_HASTA);
}

/* una lectura del bloque; 0 = leido */
static int mira(const struct arr_sistema *s, struct lec_bloque *b)
{
    return s->leer(s->ctx, s->base + LEC_BLOQUE_EN, b, sizeof *b) == 0 && b->magia == LEC_MAGIA ? 0 : -1;
}

/* La nota mas nueva de un gancho que ha salido igual en dos lecturas seguidas: el juego sigue escribiendo mientras se
 * lee. NULL = ninguna */
static const struct lec_nota *nota_entera(const struct lec_bloque *a, const struct lec_bloque *b, unsigned gancho)
{
    static const unsigned desde[LEC_GANCHOS + 1] = { 0, LEC_NOTAS_ESCALADOR, 2 * LEC_NOTAS_ESCALADOR,
                                                     2 * LEC_NOTAS_ESCALADOR + LEC_NOTAS_OTRAS, LEC_NOTAS };
    const struct lec_nota *mejor = NULL;
    for (unsigned i = desde[gancho]; i < desde[gancho + 1]; i++)
        if (b->nota[i].numero && !memcmp((const void *)&a->nota[i], (const void *)&b->nota[i], sizeof b->nota[i]) &&
            (!mejor || b->nota[i].numero > mejor->numero))
            mejor = &b->nota[i];
    return mejor;
}

/* las ocho palabras de una imagen, siguiendo los punteros del juego desde fuera. 0 = leidas, y dos veces iguales */
static int lee_imagen(const struct arr_sistema *s, uint64_t objeto, struct lec_imagen *im)
{
    uint32_t otra[8];
    im->objeto = objeto;
    for (int vez = 0; vez < 2; vez++) {
        uint64_t p = objeto;
        for (unsigned i = 0; i < sizeof cadena / sizeof cadena[0]; i++)
            if (!puntero(p) || s->leer(s->ctx, p + cadena[i], &p, 8) != 0)
                return -1;
        if (!puntero(p) || s->leer(s->ctx, p, vez ? otra : im->w, sizeof otra) != 0)
            return -1;
    }
    return memcmp(im->w, otra, sizeof otra) ? -1 : 0;
}

static enum estado_lista estado_de(const struct arr_sistema *s, const struct lec_lista *l)
{
    if (!l->fondo)
        return LISTA_VACIA;
    if (l->fondo > l->sube || l->sube > l->baja)
        return LISTA_DESORDEN;
    if (l->baja - l->fondo > LISTA_MAX)
        return LISTA_GRANDE;
    return l->crece >= s->base && l->crece < s->base + FIN_CODIGO ? LISTA_BIEN : LISTA_FUNCION;
}

/* la lista como se ve desde fuera, como hacia la primera lectura */
static enum estado_lista lista_fuera(const struct arr_sistema *s, uint64_t contexto, struct lec_lista *l)
{
    memset(l, 0, sizeof *l);
    if (!puntero(contexto) || s->leer(s->ctx, contexto + LEC_LISTA_EN, l, sizeof *l) != 0)
        return LISTA_SIN_LEER;
    return estado_de(s, l);
}

/* Un contexto nuevo que se puede leer entero desde fuera: desde ahora la pieza tambien lo lee dentro. Es lo unico que se
 * escribe en el juego despues de enganchar, y va al propio bloque, con el juego parado un instante */
static void comprueba_contexto(const struct arr_sistema *s, struct cuenta *c, unsigned gancho, uint64_t contexto)
{
    struct lec_lista l;
    for (uint32_t i = 0; i < c->contextos; i++)
        if (c->contexto[i] == contexto)
            return;
    if (lista_fuera(s, contexto, &l) == LISTA_SIN_LEER)
        return;
    if (c->contextos == LEC_CONTEXTOS) {
        c->contextos_de_mas++;
        return;
    }
    const uint64_t en = s->base + LEC_BLOQUE_EN + offsetof(struct lec_bloque, gancho) + gancho * sizeof(struct lec_gancho) +
                        offsetof(struct lec_gancho, comprobado) + c->contextos * 8;
    if (c->sin_parar >= PARADAS_MAX)
        return;
    if (s->parar(s->ctx) != 0) {
        c->sin_parar++; /* en la siguiente muestra se vuelve a intentar */
        return;
    }
    const int escrito = s->escribir(s->ctx, en, &contexto, 8) == 0;
    s->seguir(s->ctx);
    if (!escrito)
        return;
    c->contexto[c->contextos++] = contexto;
    lec_di(s, "contexto de dibujo %u: %#" PRIx64 ", se puede leer; la pieza ya mira su lista", c->contextos, contexto);
}

static uint64_t de_entrada(const struct lec_nota *n, unsigned byte)
{
    return n->copia[0][byte / 8] >> (byte % 8 * 8);
}

static float vista_de(const struct lec_nota *n)
{
    const uint32_t bits = (uint32_t)de_entrada(n, ENTRADA_VISTA);
    float v;
    memcpy(&v, &bits, 4);
    return v;
}

static void di_imagen(const struct arr_sistema *s, unsigned cual, const struct lec_imagen *im)
{
    const uint32_t *w = im->w;
    const struct lec_nombre *f = lec_formato_conocido(lec_formato(w));
    lec_di(s, "  %s: %u x %u, formato %u (%s), tipo %u, teselado %u, en %#" PRIx64 "%s", nombre_imagen[cual], lec_ancho(w),
           lec_alto(w), lec_formato(w), f ? f->nombre : "desconocido", lec_tipo(w), lec_teselado(w), lec_direccion(w),
           lec_imagen_vale(w, cual) ? "" : "  <- NO es lo esperado");
    lec_di(s, "    objeto %#" PRIx64 " palabras %08x %08x %08x %08x %08x %08x %08x %08x", im->objeto, w[0], w[1], w[2], w[3],
           w[4], w[5], w[6], w[7]);
}

/* 1 = estas tres fichas (sin sus direcciones) no se habian visto */
static int ficha_nueva(struct cuenta *c, const struct lec_imagen *im)
{
    uint32_t f[LEC_IMAGENES][3];
    for (unsigned i = 0; i < LEC_IMAGENES; i++)
        f[i][0] = im[i].w[1] & ~0xffu, f[i][1] = im[i].w[2], f[i][2] = im[i].w[3];
    for (uint32_t i = 0; i < c->fichas; i++)
        if (!memcmp(c->ficha[i], f, sizeof f))
            return 0;
    if (c->fichas == FICHAS)
        return 0;
    memcpy(c->ficha[c->fichas++], f, sizeof f);
    return 1;
}

/* lo que FGNG exige: las tres validas, y la profundidad y el movimiento del mismo tamano */
static int imagenes_valen(const struct lec_imagen *im)
{
    for (unsigned i = 0; i < LEC_IMAGENES; i++)
        if (!lec_imagen_vale(im[i].w, i))
            return 0;
    return lec_ancho(im[LEC_PROFUNDIDAD].w) == lec_ancho(im[LEC_MOVIMIENTO].w) &&
           lec_alto(im[LEC_PROFUNDIDAD].w) == lec_alto(im[LEC_MOVIMIENTO].w);
}

static void apunta_sitio(struct cuenta *c, unsigned cual, uint64_t direccion)
{
    for (uint32_t i = 0; i < c->sitios[cual]; i++)
        if (c->sitio[cual][i] == direccion)
            return;
    if (c->sitios[cual] < SITIOS)
        c->sitio[cual][c->sitios[cual]++] = direccion;
}

static void di_lista(const struct arr_sistema *s, const char *cuando, const struct lec_lista *l)
{
    lec_di(s, "  lista %s: %#" PRIx64 " a %#" PRIx64 ", va por %#" PRIx64 ", techo %#" PRIx64 ", funcion %#" PRIx64 ", reserva %u", cuando,
           l->fondo, l->baja, l->sube, l->techo, l->crece ? l->crece - s->base : 0, (uint32_t)l->reserva);
}

/* las palabras libres, contadas como FGNG (core/motion.c, after_apply) */
static uint64_t hueco(const struct lec_lista *l)
{
    const uint64_t libres = l->sube <= l->baja ? (l->baja - l->sube) / 4 : 0, reserva = (uint32_t)l->reserva;
    return libres > reserva ? libres - reserva : 0;
}

static void apunta_hueco(struct cuenta *c, const struct lec_lista *l)
{
    const uint64_t h = hueco(l);
    const int primera = !c->dentro[LEC_DESPUES][LISTA_BIEN];
    c->hueco_min = primera || h < c->hueco_min ? h : c->hueco_min;
    c->hueco_max = primera || h > c->hueco_max ? h : c->hueco_max;
    c->justas += h < PALABRAS_FGNG;
}

/* la lista de ordenes de esta llamada: dentro, antes y despues de la funcion del juego, y desde fuera ahora mismo */
static void muestra_lista(const struct arr_sistema *s, const struct lec_nota *n, double edad_us, struct cuenta *c,
                          enum estado_lista *e)
{
    struct lec_lista l[LEC_VECES + 1];
    e[LEC_VECES] = lista_fuera(s, n->contexto[LEC_DESPUES], &l[LEC_VECES]);
    for (unsigned vez = 0; vez < LEC_VECES; vez++) {
        memcpy(&l[vez], (const void *)n->lista[vez], sizeof l[vez]);
        e[vez] = n->mirada[vez] ? estado_de(s, &l[vez]) : LISTA_SIN_LEER;
    }
    if (!n->mirada[LEC_DESPUES])
        return;
    if (!c->miradas++) {
        di_lista(s, "al entrar", &l[LEC_ANTES]);
        di_lista(s, "al salir", &l[LEC_DESPUES]);
    }
    if (e[LEC_DESPUES] == LISTA_BIEN)
        apunta_hueco(c, &l[LEC_DESPUES]);
    c->dentro[LEC_ANTES][e[LEC_ANTES]]++;
    c->dentro[LEC_DESPUES][e[LEC_DESPUES]]++;
    if (!c->fuera[e[LEC_VECES]]++ && e[LEC_VECES] != LISTA_BIEN)
        di_lista(s, nombre_estado[e[LEC_VECES]], &l[LEC_VECES]);
    if (edad_us < 0 || edad_us > EDAD_MAX_US) {
        c->sin_edad++;
        return;
    }
    const unsigned t = edad_us >= TRAMOS * TRAMO_US ? TRAMOS - 1 : (unsigned)(edad_us / TRAMO_US);
    c->tramo[t][0] += e[LEC_VECES] == LISTA_BIEN;
    c->tramo[t][1]++;
}

#define COLUMNAS "muestra,ms,llamada,edad_ms,dentro_ms,contexto,palabras_libres,lista_al_entrar,lista_al_salir,lista_desde_fuera," \
                 "color,profundidad,movimiento,ancho,alto,formato_color,formato_profundidad,formato_movimiento," \
                 "imagenes_validas,corte,vista"

static void fila(const struct arr_sistema *s, const struct lec_medida *m, uint64_t ms, const struct lec_nota *n, double edad_us,
                 const struct cuenta *c, const enum estado_lista *e, const struct lec_imagen *im, int valen)
{
    char f[400];
    struct lec_lista l;
    memcpy(&l, (const void *)n->lista[LEC_DESPUES], sizeof l);
    snprintf(f, sizeof f, "%u,%" PRIu64 ",%" PRIu64 ",%.3f,%.3f,%#" PRIx64 ",%" PRIu64 ",%s,%s,%s,%#" PRIx64 ",%#" PRIx64 ",%#" PRIx64
             ",%u,%u,%u,%u,%u,%d,%u,%.4f", c->muestras, ms, n->numero, edad_us / 1000,
             (double)(n->reloj[LEC_DESPUES] - n->reloj[LEC_ANTES]) / c->por_us / 1000, n->contexto[LEC_DESPUES], hueco(&l), nombre_estado[e[LEC_ANTES]],
             nombre_estado[e[LEC_DESPUES]], nombre_estado[e[LEC_VECES]], lec_direccion(im[0].w), lec_direccion(im[1].w),
             lec_direccion(im[2].w), lec_ancho(im[0].w), lec_alto(im[0].w), lec_formato(im[0].w), lec_formato(im[1].w),
             lec_formato(im[2].w), valen, (unsigned)(de_entrada(n, ENTRADA_CORTE) & 0xff), (double)vista_de(n));
    m->dato(s->ctx, f);
}

/* una llamada del escalador: sus tres imagenes y su lista de ordenes. La lista va primero: lo que se ve desde fuera
 * depende del momento, y la edad se cuenta hasta aqui */
static void muestra(const struct arr_sistema *s, const struct lec_medida *m, uint64_t ms, unsigned gancho,
                    const struct lec_nota *n, struct cuenta *c, struct lec_nota *mala)
{
    struct lec_imagen im[LEC_IMAGENES];
    enum estado_lista e[LEC_VECES + 1];
    int leidas = 1;
    c->muestras++;
    const double edad_us = (double)(int64_t)(m->reloj() - n->reloj[LEC_DESPUES]) / c->por_us;
    muestra_lista(s, n, edad_us, c, e);
    comprueba_contexto(s, c, gancho, n->contexto[LEC_DESPUES]);
    comprueba_contexto(s, c, gancho, n->contexto[LEC_ANTES]);
    memset(im, 0, sizeof im);
    for (unsigned i = 0; leidas && i < LEC_IMAGENES; i++)
        leidas = lee_imagen(s, n->copia[0][en_entrada[i] / 8], &im[i]) == 0;
    const int valen = leidas && imagenes_valen(im);
    fila(s, m, ms, n, edad_us, c, e, im, valen);
    if (!valen && !mala->numero)
        memcpy((void *)mala, (const void *)n, sizeof *mala);
    if (!leidas) {
        c->sin_leer++;
        return;
    }
    const float vista = vista_de(n);
    c->vista_min = c->vista_max == 0 || vista < c->vista_min ? vista : c->vista_min;
    c->vista_max = c->vista_max == 0 || vista > c->vista_max ? vista : c->vista_max;
    c->cortes += (de_entrada(n, ENTRADA_CORTE) & 0xff) != 0;
    c->buenas += (uint32_t)valen;
    for (unsigned i = 0; valen && i < LEC_IMAGENES; i++)
        apunta_sitio(c, i, lec_direccion(im[i].w));
    if (ficha_nueva(c, im)) {
        lec_di(s, "imagenes, forma %u (vista %.3f):", c->fichas, (double)vista);
        for (unsigned i = 0; i < LEC_IMAGENES; i++)
            di_imagen(s, i, &im[i]);
    }
}

static void di_registro(const struct arr_sistema *s, const struct lec_nota *n)
{
    const volatile uint64_t *lista = n->copia[0], *a = n->copia[1];
    const uint32_t ancho = (uint32_t)(a[1] >> 32), alto = (uint32_t)a[2], formato = (uint32_t)(a[4] >> 56);
    lec_di(s, "pantallas: %u x %u, formato %#x (%s), %u imagenes desde la %u, conjunto %u", ancho, alto, formato,
           formato == 0x80 ? "8 bits" : formato == 0x81 ? "10 bits" : "FGNG no lo admite", (uint32_t)n->arg[4],
           (uint32_t)n->arg[2], (uint32_t)n->arg[1]);
    lec_di(s, "  en %#" PRIx64 ", %#" PRIx64 ", %#" PRIx64 "; atributo %#" PRIx64 " %#" PRIx64 " %#" PRIx64 " %#" PRIx64 " %#" PRIx64,
           lista[0], lista[4], lista[8], a[0], a[1], a[2], a[3], a[4]);
}

/* lo que haya nuevo en los cuatro ganchos. 1 = el escalador ha trabajado desde la ultima vez */
static int novedades(const struct arr_sistema *s, const struct lec_medida *m, uint64_t ms, struct cuenta *c,
                     struct lec_nota *mala, struct lec_bloque *visto)
{
    static struct lec_bloque a, b;
    int trabaja = 0;
    if (mira(s, &a) != 0 || mira(s, &b) != 0)
        return 0;
    for (unsigned i = 0; i < LEC_GANCHOS; i++) {
        const struct lec_nota *n = nota_entera(&a, &b, i);
        memcpy(&visto->gancho[i], &b.gancho[i], sizeof b.gancho[i]);
        if (!n || n->numero <= c->ultima[i])
            continue;
        const int primera = !c->ultima[i];
        c->ultima[i] = n->numero;
        if (i == LEC_REGISTRO) {
            di_registro(s, n);
        } else if (i == LEC_CAMBIO) {
            if (primera)
                lec_di(s, "cambio de imagen: pantalla %u, imagen %u, modo %u", (uint32_t)n->arg[1], (uint32_t)n->arg[2],
                       (uint32_t)n->arg[3]);
        } else {
            if (primera)
                lec_di(s, "el juego usa el escalador %s", i == LEC_PSSR ? "PSSR" : "TAA2U");
            muestra(s, m, ms, i, n, c, mala);
            trabaja = 1;
        }
    }
    return trabaja;
}

/* lo necesario para buscarlas en el Mac cuando no estan donde FGNG las busca: la entrada entera y sus objetos */
static void vuelca(const struct arr_sistema *s, const struct lec_nota *n)
{
    lec_di(s, "llamada %" PRIu64 ", para estudiarla en el Mac: contexto %#" PRIx64, n->numero, n->contexto[LEC_DESPUES]);
    for (unsigned i = 0; i < 10; i += 2)
        lec_di(s, "  entrada +%02x: %016" PRIx64 " %016" PRIx64, i * 8, n->copia[0][i], n->copia[0][i + 1]);
    for (unsigned i = 0; i < 10; i++) {
        uint64_t o[8];
        if (!puntero(n->copia[0][i]) || s->leer(s->ctx, n->copia[0][i], o, sizeof o) != 0)
            continue;
        lec_di(s, "  objeto +%02x: %" PRIx64 " %" PRIx64 " %" PRIx64 " %" PRIx64 " %" PRIx64 " %" PRIx64 " %" PRIx64 " %" PRIx64, i * 8,
               o[0], o[1], o[2], o[3], o[4], o[5], o[6], o[7]);
    }
}

static double por_segundo(uint32_t n, uint64_t ms)
{
    return ms ? n * 1000.0 / (double)ms : 0;
}

/* lo que se ha visto de la lista de ordenes, dentro y fuera */
static void di_listas(const struct arr_sistema *s, const struct cuenta *c)
{
    static const char *const donde[LEC_VECES + 1] = { "dentro, al entrar", "dentro, al salir", "desde fuera, despues" };
    for (unsigned d = 0; d <= LEC_VECES; d++) {
        const uint32_t *e = d < LEC_VECES ? c->dentro[d] : c->fuera;
        lec_di(s, "lista vista %s: bien %u, cerrada %u, en desorden %u, grande %u, otra funcion %u, sin leer %u", donde[d],
               e[LISTA_BIEN], e[LISTA_VACIA], e[LISTA_DESORDEN], e[LISTA_GRANDE], e[LISTA_FUNCION], e[LISTA_SIN_LEER]);
    }
    lec_di(s, "lista desde fuera segun el tiempo pasado desde la llamada (bien/muestras; sin hora %u):", c->sin_edad);
    for (unsigned i = 0; i < TRAMOS; i++)
        if (c->tramo[i][1])
            lec_di(s, "  %4.1f a %4.1f ms%s: %u/%u", i * TRAMO_US / 1000, (i + 1) * TRAMO_US / 1000, i + 1 == TRAMOS ? " o mas" : "",
                   c->tramo[i][0], c->tramo[i][1]);
}

static enum lec_final concluye(const struct arr_sistema *s, const struct cuenta *c, const struct lec_nota *mala,
                               const struct lec_bloque *visto)
{
    const struct lec_gancho *p = &visto->gancho[LEC_PSSR], *t = &visto->gancho[LEC_TAA2U];
    const uint32_t llamadas = p->llamadas + t->llamadas, miradas = p->miradas[LEC_DESPUES] + t->miradas[LEC_DESPUES],
                   entra = p->bien[LEC_ANTES] + t->bien[LEC_ANTES], sale = p->bien[LEC_DESPUES] + t->bien[LEC_DESPUES];
    lec_di(s, "muestras %u: imagenes validas %u, sin poder leerlas %u", c->muestras, c->buenas, c->sin_leer);
    lec_di(s, "formas distintas %u%s, cortes de camara %u, vista de %.3f a %.3f", c->fichas, c->fichas == FICHAS ? " o mas" : "",
           c->cortes, (double)c->vista_min, (double)c->vista_max);
    lec_di(s, "sitios distintos en memoria: color %u, profundidad %u, movimiento %u", c->sitios[LEC_COLOR],
           c->sitios[LEC_PROFUNDIDAD], c->sitios[LEC_MOVIMIENTO]);
    di_listas(s, c);
    lec_di(s, "contextos %u%s; llamadas %u, con la lista mirada dentro: %u, valida para FGNG al entrar %u, al salir %u; %u cambian de "
           "contexto", c->contextos, c->contextos_de_mas ? " y alguno mas" : "", llamadas, miradas, entra, sale, p->cambios + t->cambios);
    lec_di(s, "palabras libres al salir: de %" PRIu64 " a %" PRIu64 "; con menos de %u, %u muestras", c->hueco_min, c->hueco_max,
           PALABRAS_FGNG, c->justas);
    if (!BASTA(c->buenas, c->muestras)) {
        if (mala->numero)
            vuelca(s, mala);
        lec_di(s, "RESULTADO: %s", c->muestras < MUESTRAS_MIN ? "muy pocas muestras para decidir" :
                                                                "las imagenes no estan donde FGNG las busca");
        return LEC_DISTINTO;
    }
    if (!BASTA(c->dentro[LEC_DESPUES][LISTA_BIEN], c->miradas) || !BASTA(sale, miradas)) {
        lec_di(s, "RESULTADO: las imagenes estan donde FGNG las busca; la lista de ordenes %s",
               miradas < MUESTRAS_MIN ? "no se ha podido mirar: no se sabe nada de ella" : "no vale dentro de la llamada");
        return LEC_SIN_CONTEXTO;
    }
    if (!BASTA(miradas, llamadas)) {
        lec_di(s, "RESULTADO: la lista vale donde se ha mirado, pero solo se ha mirado en %u de %u llamadas", miradas, llamadas);
        return LEC_PARCIAL;
    }
    lec_di(s, "RESULTADO: color, profundidad, movimiento y lista de ordenes estan donde FGNG los busca");
    return LEC_CONFIRMADO;
}

/* cuantas veces cuenta el procesador por microsegundo, contra el reloj del sistema */
static double afina(const struct arr_sistema *s, const struct lec_medida *m)
{
    const uint64_t t = m->ahora_us(), k = m->reloj();
    s->esperar(s->ctx, AFINA_MS);
    const uint64_t dt = m->ahora_us() - t, dk = m->reloj() - k;
    return dt && dk ? (double)dk / (double)dt : 1;
}

static uint32_t escalados(const struct lec_bloque *b)
{
    return b->gancho[LEC_PSSR].llamadas + b->gancho[LEC_TAA2U].llamadas;
}

enum lec_final lec_lectura(const struct arr_sistema *s, const struct lec_medida *m)
{
    static struct cuenta c;
    static struct lec_nota mala;
    static struct lec_bloque n, antes; /* solo sus ganchos: las cuentas de la pieza */
    enum lec_final final;
    memset(&c, 0, sizeof c), memset(&n, 0, sizeof n), memset(&antes, 0, sizeof antes);
    memset((void *)&mala, 0, sizeof mala);
    lec_di(s, "lectura 2: imagenes y lista de ordenes, sin leer pixeles ni generar fotogramas");
    if (lec_engancha(s, &final) != 0) {
        lec_di(s, "RESULTADO: %s", final == LEC_NADA_ESCRITO ? "no se ha escrito nada en el juego" :
               final == LEC_DESHECHO ? "deshecho, el juego sigue como estaba" : "a medias: cierra el juego");
        return final;
    }
    lec_di(s, "piezas dentro; esperando a que el juego dibuje");
    m->dato(s->ctx, COLUMNAS);
    c.por_us = afina(s, m);
#define AHORA_MS() (m->ahora_us() / 1000)
    uint64_t desde = AHORA_MS(), parte = 0;
    int dibuja = 0;
    for (unsigned vuelta = 0;; vuelta++) {
        const uint64_t ahora = AHORA_MS();
        if (!s->abierto(s->ctx)) {
            lec_di(s, "el juego se cerro tras %u muestras, %u con imagenes validas", c.muestras, c.buenas);
            di_listas(s, &c);
            lec_di(s, "RESULTADO: el juego se ha cerrado antes de acabar");
            return LEC_CERRADO;
        }
        if (dibuja ? ahora - desde >= OBSERVA_MS : ahora - desde >= ESPERA_MS)
            break;
        if (novedades(s, m, dibuja ? ahora - desde : 0, &c, &mala, &n) && !dibuja) {
            dibuja = 1;
            desde = parte = AHORA_MS();
            antes = n;
            s->aviso(s->ctx, "Lectura FGNG: leyendo. Juega 3 minutos con normalidad");
        }
        if (dibuja && AHORA_MS() - parte >= PARTE_MS) {
            const uint64_t t = AHORA_MS() - parte;
            lec_di(s, "  a los %u s: el escalador trabaja %.1f veces por segundo, cambios de imagen %.1f",
                   (unsigned)((AHORA_MS() - desde) / 1000), por_segundo(escalados(&n) - escalados(&antes), t),
                   por_segundo(n.gancho[LEC_CAMBIO].llamadas - antes.gancho[LEC_CAMBIO].llamadas, t));
            antes = n;
            parte = AHORA_MS();
        }
        s->esperar(s->ctx, MIRA_CADA + vuelta * 7 % MIRA_VARIA);
    }
    if (!dibuja) {
        lec_di(s, "RESULTADO: el juego no ha usado ningun escalador en 10 minutos (llamadas: registro %u, cambio %u)",
               n.gancho[LEC_REGISTRO].llamadas, n.gancho[LEC_CAMBIO].llamadas);
        return LEC_SIN_LLAMADAS;
    }
    return concluye(s, &c, &mala, &n);
}
