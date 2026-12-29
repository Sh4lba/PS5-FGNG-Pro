/* ps5.c - el seguimiento en la consola: se envia con el juego abierto y con la lectura ya dentro.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Del juego solo usa mdbg_copyout (leer). No escribe en el, no lo para y no cambia ningun permiso suyo. Termina cuando
 * aparece el archivo PARA, cuando se cierra el juego o a los treinta minutos. No se instala.
 */
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#define ETIQUETA "[seguimiento] "
#include "../sonda/comun_ps5.h"
#include "seguimiento.h"

#define PARA         CARPETA "/para.txt"
#define VACIA_FILAS  300u /* cada cuantas filas van al archivo: unos diez segundos */

struct consola {
    pid_t pid;
    FILE *informe, *datos;
    unsigned filas;
};

static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    const struct consola *c = ctx;
    return mdbg_copyout(c->pid, (intptr_t)dir, a, n) == 0 ? 0 : -1;
}
static int abierto(void *ctx)
{
    const struct consola *c = ctx;
    return kill(c->pid, 0) == 0 && es_el_juego(c->pid); /* la senal 0 no envia nada: pregunta si existe */
}
static int basta(void *ctx)
{
    struct stat e;
    (void)ctx;
    return stat(PARA, &e) == 0;
}
static uint64_t ahora_us(void *ctx)
{
    struct timespec t = { 0 };
    (void)ctx;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}
static uint64_t reloj(void *ctx)
{
    (void)ctx;
    return __builtin_ia32_rdtsc();
}
static void esperar_us(void *ctx, uint32_t us)
{
    (void)ctx;
    for (; us >= 1000000u; us -= 1000000u)
        sleep(1);
    usleep(us);
}
static void linea(void *ctx, const char *texto)
{
    const struct consola *c = ctx;
    klog_printf(ETIQUETA "%s\n", texto);
    if (c->informe) {
        fprintf(c->informe, "%s\n", texto);
        fflush(c->informe);
    }
}
static void fila(void *ctx, const char *texto)
{
    struct consola *c = ctx;
    if (!c->datos)
        return;
    fprintf(c->datos, "%s\n", texto);
    if (++c->filas % VACIA_FILAS == 0)
        fflush(c->datos);
}

int main(void)
{
    static struct consola c = { .pid = -1 };
    uint32_t h = 0;
    if (basta(&c)) {
        avisa("Seguimiento FGNG: hay un aviso de parar de antes. No empiezo");
        return 1;
    }
    c.pid = busca_juego();
    const uint64_t base = c.pid > 0 && kernel_dynlib_handle(c.pid, "eboot.bin", &h) == 0
                              ? (uint64_t)kernel_dynlib_mapbase_addr(c.pid, h) : 0;
    if (!base) {
        avisa("Seguimiento FGNG: el juego no esta abierto. No he leido nada");
        return 1;
    }
    mkdir(CARPETA, 0777);
    c.informe = fopen(CARPETA "/seguimiento.txt", "w");
    c.datos = fopen(CARPETA "/seguimiento.csv", "w");
    if (!c.informe || !c.datos)
        klog_printf(ETIQUETA "no se puede crear algun archivo; el resumen queda en este registro\n");
    fila(&c, SEG_COLUMNAS);
    avisa("Seguimiento FGNG: solo leo. Juega con normalidad");
    const struct seg_sistema s = { leer, abierto, basta, ahora_us, reloj, esperar_us, linea, fila, &c, base };
    struct seg_cuenta n;
    const enum seg_final f = seg_sigue(&s, &n);
    if (c.datos && fclose(c.datos) != 0)
        linea(&c, "seguimiento.csv: NO se ha guardado entero");
    if (c.informe)
        fclose(c.informe);
    char aviso[200];
    snprintf(aviso, sizeof aviso, "Seguimiento FGNG: terminado, %s", seg_texto(f));
    avisa(aviso);
    return f == SEG_PEDIDO || f == SEG_TIEMPO ? 0 : 1;
}
