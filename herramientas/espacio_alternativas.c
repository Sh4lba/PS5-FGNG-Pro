/* espacio_alternativas.c - que cabe y que no en los dos sitios de la 01.003.000, con el colocador de FGNG (loader/place.c).
 * Los tamanos son los de los archivos compilados. Escribe un CSV.
 *   espacio_alternativas <carpeta core de FGNG> <carpeta de las mismas con -Oz> <lanza.bin> <bytes de cp_reserva> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arranque/bloque.h"
#include "compacto/bloque.h"
#include "loader/place.h"

/* sonda/posiciones.h: el hueco del codigo y la cola de datos */
#define HUECO_DESDE 0x8ec78acu
#define HUECO_HASTA 0x8ec8000u
#define COLA_DESDE  0x0e6ddb28u
#define COLA_HASTA  0x0e6e0000u
#define ALINEA(n)   (((n) + NG_PLACE_ALIGN - 1) / NG_PLACE_ALIGN * NG_PLACE_ALIGN)

static uint32_t mide(const char *carpeta, const char *nombre)
{
    char ruta[1024];
    snprintf(ruta, sizeof ruta, "%s%s", carpeta, nombre);
    FILE *f = fopen(ruta, "rb");
    if (!f || fseek(f, 0, SEEK_END) != 0)
        exit(2);
    const long n = ftell(f);
    fclose(f);
    return (uint32_t)n;
}

/* piezas, y al final del sitio los datos que tengan que ir con ellas */
static void prueba(const char *nombre, int cola, const uint32_t *tamano, unsigned n, uint32_t datos, const char *codigo)
{
    const uint32_t desde = cola ? COLA_DESDE : HUECO_DESDE, hasta = cola ? COLA_HASTA : HUECO_HASTA;
    uint32_t total = datos, ultimo = desde;
    struct ng_place_piece p[NG_PLACE_PIECES] = { { 0 } };
    for (unsigned i = 0; i < n; i++)
        p[i].name = "pieza", p[i].bytes = tamano[i], total += tamano[i];
    const uint32_t para_datos = ALINEA(datos), libre = hasta - desde;
    int primero = 0, cabe = para_datos < libre;
    if (cabe) {
        const struct ng_game g = { .pad_lo = desde, .pad_hi = hasta - para_datos };
        uint8_t *vacio = calloc(1, libre);
        if (!vacio)
            exit(2);
        cabe = ng_place_plan(&g, vacio, vacio, 1, p, NG_PLACE_PIECES, &primero);
        free(vacio);
    }
    for (unsigned i = 0; i < n; i++)
        if (cabe && p[i].at + p[i].bytes > ultimo)
            ultimo = p[i].at + p[i].bytes;
    char sobra[32] = "";
    if (cabe)
        snprintf(sobra, sizeof sobra, "%u", hasta - para_datos - ultimo);
    printf("%s,%s,%u,%u,%u,%u,%s,%s,%s\n", nombre, cola ? "cola de datos" : "hueco del codigo", libre, total - datos, datos, total,
           cabe ? "si" : "no", sobra, codigo);
}

int main(int argc, char **argv)
{
    if (argc != 5)
        return 2;
    const uint32_t lanza = mide(argv[3], ""), solo_reserva = (uint32_t)atoi(argv[4]);
    uint32_t f[2][4]; /* FGNG 1.0.0 y -Oz: arranque, cambio de imagen, escalador con el tamano, recorte de la reserva */
    for (int i = 0; i < 2; i++) {
        const char *fin = i ? ".oz.bin" : ".bin";
        char n[64];
        snprintf(n, sizeof n, "/regstub%s", fin), f[i][0] = mide(argv[1 + i], n);
        snprintf(n, sizeof n, "/stub%s", fin), f[i][1] = mide(argv[1 + i], n);
        snprintf(n, sizeof n, "/applystub%s", fin), f[i][2] = ALINEA(mide(argv[1 + i], n));
        snprintf(n, sizeof n, "/sizestub%s", fin), f[i][2] += mide(argv[1 + i], n);
        f[i][3] = solo_reserva;
    }
    const uint32_t propio = (uint32_t)(sizeof(struct cp_bloque) - offsetof(struct cp_bloque, fn_reserva));
    const uint32_t con_prueba[4] = { f[0][0], f[0][1], f[0][2], 972 };
    printf("alternativa,sitio,bytes_del_sitio,bytes_de_piezas,bytes_de_datos,bytes_en_total,cabe,bytes_libres,escribe_en_el_codigo_del_juego\n");
    prueba("FGNG 1.0.0 tal cual", 0, f[0], 3, 0, "si");
    prueba("FGNG 1.0.0 compilado con -Oz", 0, f[1], 3, 0, "si");
    prueba("pieza unica", 0, &lanza, 1, 0, "si");
    prueba("FGNG 1.0.0 + recorte de la prueba de arranque", 1, con_prueba, 4, CP_COMPARTIDO + (uint32_t)sizeof(struct arr_bloque), "no");
    prueba("FGNG 1.0.0 + recorte minimo", 1, f[0], 4, CP_COMPARTIDO + propio, "no");
    prueba("FGNG 1.0.0 con -Oz + recorte minimo", 1, f[1], 4, CP_COMPARTIDO + propio, "no");
    prueba("pieza unica (incluye el recorte)", 1, &lanza, 1, (uint32_t)CP_DATOS, "no");
    return 0;
}
