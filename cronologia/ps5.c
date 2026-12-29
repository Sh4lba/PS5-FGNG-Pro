/* ps5.c - la medicion desde fuera, en la consola: encuentra el juego abierto, mide tres minutos y termina.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Se envia con el juego ya abierto y en la partida. Del juego solo usa mdbg_copyout (leer) y la lista de memoria del
 * sistema: no escribe en el, no lo para, no cambia ningun permiso suyo y no lee su codigo. Para leer, el SDK sube durante
 * un instante los permisos de ESTE programa, y los deja como estaban; el juego no cambia.
 * Escribe tres archivos en CARPETA, al terminar. No se instala: cuando acaba, desaparece de la memoria.
 */
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <time.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>

#define ETIQUETA "[medicion] "
#include "../sonda/comun_ps5.h"
#include "cronologia.h"

#define ESPERA_JUEGO_S 300
#define PREPARATE_S    5
#define TIPO_DIRECTA   4 /* KVME_TYPE_DEVICE: con este sale la memoria directa en el mapa del 29-dic */
#define FILAS_BYTES    (16u << 20)

/* las filas se guardan en la memoria de este programa y van al archivo al final: escribir mientras se mide abre huecos */
struct filas {
    char *texto;
    size_t usado;
    uint32_t fuera;
};

struct consola {
    pid_t pid;
    FILE *informe;
    struct filas foto, mirada;
};

static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    const struct consola *c = ctx;
    return mdbg_copyout(c->pid, (intptr_t)dir, a, n) == 0 ? 0 : -1;
}

static int mapa(void *ctx, struct cro_zona *z, int max)
{
    const struct consola *c = ctx;
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, c->pid };
    size_t bytes = 0;
    int n = 0;
    uint8_t *b = lista(mib, &bytes);
    if (!b)
        return -1;
    for (uint8_t *p = b; n < max && p + offsetof(struct kinfo_vmentry, kve_path) <= b + bytes; n++) {
        const struct kinfo_vmentry *v = (const struct kinfo_vmentry *)p;
        if (v->kve_structsize <= 0)
            break;
        z[n] = (struct cro_zona){ v->kve_start, v->kve_end, !!(v->kve_protection & KVME_PROT_READ),
                                  !!(v->kve_protection & KVME_PROT_WRITE), !!(v->kve_protection & KVME_PROT_EXEC),
                                  v->kve_type == TIPO_DIRECTA };
        p += v->kve_structsize;
    }
    free(b);
    return n;
}

/* los numeros y nombres de los hilos del juego, de la lista de procesos del sistema. Pedir solo los suyos fallo en la
 * tercera medicion; si vuelve a fallar, se pide la lista entera y se cogen los suyos */
static int hilos_de(pid_t pid, int que, int cual, struct cro_hilo_sistema *h, int max)
{
    int mib[4] = { CTL_KERN, KERN_PROC, que, cual };
    size_t bytes = 0;
    int n = 0;
    uint8_t *b = lista(mib, &bytes);
    if (!b)
        return -1;
    for (uint8_t *p = b; n < max && p + sizeof(struct kinfo_proc) <= b + bytes;) {
        const struct kinfo_proc *k = (const struct kinfo_proc *)p;
        if (k->ki_structsize <= 0)
            break;
        if (k->ki_pid == pid) {
            h[n].numero = (uint32_t)k->ki_tid;
            snprintf(h[n].nombre, sizeof h[n].nombre, "%.*s", (int)sizeof k->ki_tdname, k->ki_tdname);
            n++;
        }
        p += k->ki_structsize;
    }
    free(b);
    return n;
}

static int hilos(void *ctx, struct cro_hilo_sistema *h, int max)
{
    const struct consola *c = ctx;
    const int n = hilos_de(c->pid, KERN_PROC_PID | KERN_PROC_INC_THREAD, c->pid, h, max);
    return n > 1 ? n : hilos_de(c->pid, KERN_PROC_ALL, 0, h, max);
}

static int abierto(void *ctx)
{
    const struct consola *c = ctx;
    return kill(c->pid, 0) == 0 && es_el_juego(c->pid); /* la senal 0 no envia nada: pregunta si existe */
}

static uint64_t ahora_us(void *ctx)
{
    (void)ctx;
    struct timespec t = { 0 };
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}

static void esperar_us(void *ctx, uint32_t us)
{
    (void)ctx;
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

static void guarda(struct filas *f, const char *fila)
{
    const size_t n = strlen(fila);
    if (!f->texto || n + 1 > FILAS_BYTES - f->usado) {
        f->fuera++;
        return;
    }
    memcpy(f->texto + f->usado, fila, n);
    f->texto[f->usado + n] = '\n';
    f->usado += n + 1;
}
static void fotograma(void *ctx, const char *fila) { guarda(&((struct consola *)ctx)->foto, fila); }
static void mirada(void *ctx, const char *fila) { guarda(&((struct consola *)ctx)->mirada, fila); }

static void al_archivo(struct consola *c, const struct filas *f, const char *nombre, const char *columnas)
{
    char ruta[96], texto[160];
    snprintf(ruta, sizeof ruta, CARPETA "/%s", nombre);
    FILE *a = fopen(ruta, "w");
    int bien = a && f->texto && fprintf(a, "%s\n", columnas) > 0 && fwrite(f->texto, 1, f->usado, a) == f->usado;
    if (a && fclose(a) != 0)
        bien = 0;
    snprintf(texto, sizeof texto, "%s: %s, %u filas sin sitio", nombre, bien ? "guardado" : "NO guardado", (unsigned)f->fuera);
    linea(c, texto);
}

int main(void)
{
    static struct consola c = { .pid = -1 };
    avisa("Medicion FGNG: solo lectura. Entra en la partida y juega con normalidad");
    for (int t = 0; t < ESPERA_JUEGO_S && (c.pid = busca_juego()) < 0; t += 2)
        sleep(2);
    if (c.pid < 0) {
        avisa("Medicion FGNG: no se ha abierto GTA VI. Fin");
        return 1;
    }
    sleep(PREPARATE_S);
    uint32_t h = 0;
    const uint64_t base = abierto(&c) && kernel_dynlib_handle(c.pid, "eboot.bin", &h) == 0
                              ? (uint64_t)kernel_dynlib_mapbase_addr(c.pid, h) : 0;
    c.foto.texto = malloc(FILAS_BYTES), c.mirada.texto = malloc(FILAS_BYTES);
    if (!base || !c.foto.texto || !c.mirada.texto) {
        avisa("Medicion FGNG: no se puede empezar. No se ha medido nada");
        return 1;
    }
    mkdir(CARPETA, 0777);
    c.informe = fopen(CARPETA "/medicion.txt", "w");
    if (!c.informe)
        klog_printf(ETIQUETA "no se puede crear el informe: %s; queda en este registro\n", strerror(errno));
    const struct cro_sistema s = { leer, mapa, hilos, abierto, ahora_us, esperar_us, linea, fotograma, mirada, &c, base, "consola" };
    struct cro_resultado r;
    const enum cro_final f = cro_mide(&s, &r);
    al_archivo(&c, &c.foto, "fotogramas.csv", CRO_COLUMNAS_FOTOGRAMA);
    al_archivo(&c, &c.mirada, "miradas.csv", CRO_COLUMNAS_MIRADA);
    if (c.informe)
        fclose(c.informe);
    char aviso[200];
    snprintf(aviso, sizeof aviso, "Medicion FGNG: terminada. %s", cro_texto(f));
    avisa(aviso);
    return f >= CRO_MUESTREO && f <= CRO_DUDOSA ? 0 : 1;
}
