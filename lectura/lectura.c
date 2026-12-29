/* lectura.c - ver lectura.h. SPDX-License-Identifier: GPL-3.0-or-later */
#include <inttypes.h>
#include <string.h>

#include "../sonda/posiciones.h"
#include "engancha.h"
#include "imagen.h"

#define ESPERA_MS  600000u /* hasta que el juego dibuja su primer fotograma con el escalador */
#define OBSERVA_MS 180000u
#define MIRA_CADA  250u
#define PARTE_MS   30000u /* una linea del informe */

#define MUESTRAS_MIN 20u
#define BASTA(si, total) ((total) >= MUESTRAS_MIN && (si) * 10ull >= (total) * 9ull) /* nueve de cada diez */

/* la entrada del escalador, como la lee core/applystub.c: una fila de punteros a objetos de imagen */
static const uint8_t en_entrada[LEC_IMAGENES] = { [LEC_COLOR] = 0x00, [LEC_PROFUNDIDAD] = 0x08, [LEC_MOVIMIENTO] = 0x28 };
static const char *const nombre_imagen[LEC_IMAGENES] = { "color", "profundidad", "movimiento" };
#define ENTRADA_CORTE 0x3du
#define ENTRADA_VISTA 0x48u

/* del objeto de la imagen a sus ocho palabras hay tres punteros */
static const uint32_t cadena[] = { 0x08, 0x28, 0x18 };

/* la lista de ordenes del hilo de dibujo, en su contexto (core/motion.c, struct thread_cb) */
#define CONTEXTO_LISTA 0x12610u
#define LISTA_MAX      (64ull << 20)
struct lista_ordenes {
    uint64_t fondo, techo, sube, baja, crece, crece_arg;
};

#define PUNTERO_MIN 0x10000ull
#define PUNTERO_MAX 0x800000000000ull

#define FICHAS 12u /* fichas distintas que se cuentan enteras */

struct cuenta {
    uint32_t muestras, buenas, sin_leer, contexto, cortes;
    float vista_min, vista_max;
    uint32_t fichas;
    uint32_t ficha[FICHAS][LEC_IMAGENES][3]; /* las palabras 1 a 3: tamano y formato, sin la parte de la direccion */
    uint64_t ultima[LEC_GANCHOS];            /* la ultima nota mirada de cada gancho */
};

static int puntero(uint64_t v)
{
    return v >= PUNTERO_MIN && v < PUNTERO_MAX && !(v & 7);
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

/* 1 = en el contexto del hilo esta la lista de ordenes donde FGNG la busca, y su funcion es del codigo del juego */
static int contexto_vale(const struct arr_sistema *s, uint64_t contexto, struct lista_ordenes *l)
{
    memset(l, 0, sizeof *l);
    return puntero(contexto) && s->leer(s->ctx, contexto + CONTEXTO_LISTA, l, sizeof *l) == 0 && puntero(l->fondo & ~7ull) &&
           l->fondo <= l->sube && l->sube <= l->baja && l->baja - l->fondo <= LISTA_MAX && l->crece >= s->base &&
           l->crece < s->base + FIN_CODIGO;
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

/* una llamada del escalador: sus tres imagenes y su contexto */
static void muestra(const struct arr_sistema *s, const struct lec_nota *n, struct cuenta *c, struct lec_nota *mala)
{
    struct lec_imagen im[LEC_IMAGENES];
    struct lista_ordenes l;
    int leidas = 1;
    c->muestras++;
    for (unsigned i = 0; leidas && i < LEC_IMAGENES; i++)
        leidas = lee_imagen(s, n->copia[0][en_entrada[i] / 8], &im[i]) == 0;
    const int contexto = contexto_vale(s, n->contexto, &l);
    if (contexto && !c->contexto)
        lec_di(s, "  lista de ordenes: %#" PRIx64 " a %#" PRIx64 ", va por %#" PRIx64 ", funcion del juego %#" PRIx64, l.fondo,
               l.baja, l.sube, l.crece - s->base);
    c->contexto += (uint32_t)contexto;
    if (!leidas) {
        c->sin_leer++;
        if (!mala->numero)
            memcpy((void *)mala, (const void *)n, sizeof *mala);
        return;
    }
    const float vista = vista_de(n);
    c->vista_min = c->vista_max == 0 || vista < c->vista_min ? vista : c->vista_min;
    c->vista_max = c->vista_max == 0 || vista > c->vista_max ? vista : c->vista_max;
    c->cortes += (de_entrada(n, ENTRADA_CORTE) & 0xff) != 0;
    const int valen = imagenes_valen(im);
    c->buenas += (uint32_t)valen;
    if (!valen && !mala->numero)
        memcpy((void *)mala, (const void *)n, sizeof *mala);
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
static int novedades(const struct arr_sistema *s, struct cuenta *c, struct lec_nota *mala, uint32_t *llamadas)
{
    static struct lec_bloque a, b;
    int trabaja = 0;
    if (mira(s, &a) != 0 || mira(s, &b) != 0)
        return 0;
    for (unsigned i = 0; i < LEC_GANCHOS; i++) {
        const struct lec_nota *n = nota_entera(&a, &b, i);
        llamadas[i] = b.gancho[i].llamadas;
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
            muestra(s, n, c, mala);
            trabaja = 1;
        }
    }
    return trabaja;
}

/* lo necesario para buscarlas en el Mac cuando no estan donde FGNG las busca: la entrada entera y sus objetos */
static void vuelca(const struct arr_sistema *s, const struct lec_nota *n)
{
    lec_di(s, "llamada %" PRIu64 ", para estudiarla en el Mac: contexto %#" PRIx64, n->numero, n->contexto);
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

static enum lec_final concluye(const struct arr_sistema *s, const struct cuenta *c, const struct lec_nota *mala)
{
    lec_di(s, "muestras %u: imagenes validas %u, sin poder leerlas %u, lista de ordenes %u", c->muestras, c->buenas, c->sin_leer,
           c->contexto);
    lec_di(s, "formas distintas %u%s, cortes de camara %u, vista de %.3f a %.3f", c->fichas, c->fichas == FICHAS ? " o mas" : "",
           c->cortes, (double)c->vista_min, (double)c->vista_max);
    if (!BASTA(c->buenas, c->muestras)) {
        if (mala->numero)
            vuelca(s, mala);
        lec_di(s, "RESULTADO: %s", c->muestras < MUESTRAS_MIN ? "muy pocas muestras para decidir" :
                                                                "las imagenes no estan donde FGNG las busca");
        return LEC_DISTINTO;
    }
    if (!BASTA(c->contexto, c->muestras)) {
        lec_di(s, "RESULTADO: las imagenes estan donde FGNG las busca; la lista de ordenes del hilo de dibujo, no");
        return LEC_SIN_CONTEXTO;
    }
    lec_di(s, "RESULTADO: color, profundidad, movimiento y lista de ordenes estan donde FGNG los busca");
    return LEC_CONFIRMADO;
}

enum lec_final lec_lectura(const struct arr_sistema *s, uint64_t (*ahora_ms)(void))
{
    static struct cuenta c;
    static struct lec_nota mala;
    uint32_t n[LEC_GANCHOS] = { 0 }, antes[LEC_GANCHOS] = { 0 };
    enum lec_final final;
    memset(&c, 0, sizeof c);
    memset(&mala, 0, sizeof mala);
    lec_di(s, "lectura de imagenes: solo lee sus fichas, no genera fotogramas");
    if (lec_engancha(s, &final) != 0) {
        lec_di(s, "RESULTADO: %s", final == LEC_NADA_ESCRITO ? "no se ha escrito nada en el juego" :
               final == LEC_DESHECHO ? "deshecho, el juego sigue como estaba" : "a medias: cierra el juego");
        return final;
    }
    lec_di(s, "piezas dentro; esperando a que el juego dibuje");
    uint64_t desde = ahora_ms(), parte = 0;
    int dibuja = 0;
    for (;;) {
        const uint64_t ahora = ahora_ms();
        if (!s->abierto(s->ctx)) {
            lec_di(s, "RESULTADO: el juego se cerro tras %u muestras, %u validas", c.muestras, c.buenas);
            return LEC_CERRADO;
        }
        if (dibuja ? ahora - desde >= OBSERVA_MS : ahora - desde >= ESPERA_MS)
            break;
        if (novedades(s, &c, &mala, n) && !dibuja) {
            dibuja = 1;
            desde = parte = ahora_ms();
            memcpy(antes, n, sizeof antes);
            s->aviso(s->ctx, "Lectura FGNG: leyendo las imagenes. Juega 3 minutos con normalidad");
        }
        if (dibuja && ahora_ms() - parte >= PARTE_MS) {
            const uint64_t t = ahora_ms() - parte;
            lec_di(s, "  a los %u s: el escalador trabaja %.1f veces por segundo, cambios de imagen %.1f",
                   (unsigned)((ahora_ms() - desde) / 1000), por_segundo(n[LEC_PSSR] + n[LEC_TAA2U] - antes[LEC_PSSR] - antes[LEC_TAA2U], t),
                   por_segundo(n[LEC_CAMBIO] - antes[LEC_CAMBIO], t));
            memcpy(antes, n, sizeof antes);
            parte = ahora_ms();
        }
        s->esperar(s->ctx, MIRA_CADA);
    }
    if (!dibuja) {
        lec_di(s, "RESULTADO: el juego no ha usado ningun escalador en 10 minutos (llamadas: registro %u, cambio %u)",
               n[LEC_REGISTRO], n[LEC_CAMBIO]);
        return LEC_SIN_LLAMADAS;
    }
    return concluye(s, &c, &mala);
}
