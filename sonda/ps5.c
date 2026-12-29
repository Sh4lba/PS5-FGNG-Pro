/* ps5.c - la sonda en la consola: encuentra el juego abierto, hace el informe una vez y termina.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Del juego solo usa mdbg_copyout (leer), y antes de cada lectura comprueba en la lista de memoria del sistema que esas
 * paginas se pueden leer y no son ejecutables. Escribe solo sus dos archivos en CARPETA.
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
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>

#define ETIQUETA "[sonda] "
#include "comun_ps5.h"
#include "informe.h"

#define ESPERA_JUEGO_S 600

int64_t sceKernelGetDirectMemorySize(void);
int sceKernelAvailableDirectMemorySize(int64_t desde, int64_t hasta, size_t alineado, int64_t *en, size_t *bytes); /* solo pregunta */

struct consola {
    pid_t pid;
    uint64_t base;
    FILE *informe;
};

/* 1 = todas las paginas de [desde, hasta) se pueden leer y ninguna es ejecutable */
static int son_datos(pid_t pid, uint64_t desde, uint64_t hasta)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, pid };
    size_t bytes = 0;
    uint64_t en = desde;
    uint8_t *b = lista(mib, &bytes);
    for (uint8_t *p = b; b && en < hasta && p + offsetof(struct kinfo_vmentry, kve_path) <= b + bytes;) {
        const struct kinfo_vmentry *v = (const struct kinfo_vmentry *)p;
        if (v->kve_structsize <= 0)
            break;
        if (en >= v->kve_start && en < v->kve_end) {
            if (!(v->kve_protection & KVME_PROT_READ) || (v->kve_protection & KVME_PROT_EXEC))
                break;
            en = v->kve_end;
        }
        p += v->kve_structsize;
    }
    free(b);
    return en >= hasta;
}

static int sigue(void *ctx)
{
    const struct consola *c = ctx;
    return kill(c->pid, 0) == 0 && es_el_juego(c->pid);
}

static int leer(void *ctx, uint64_t en, void *a, size_t n)
{
    const struct consola *c = ctx;
    if (!sonda_es_dato(en, n) || !son_datos(c->pid, c->base + en, c->base + en + n))
        return -1;
    return mdbg_copyout(c->pid, (intptr_t)(c->base + en), a, n);
}

static uint64_t funcion(void *ctx, const char *biblioteca, const char *nombre)
{
    const struct consola *c = ctx;
    uint32_t h = 0;
    if (kernel_dynlib_handle(c->pid, biblioteca, &h) != 0)
        return 0;
    const intptr_t en = kernel_dynlib_dlsym(c->pid, h, nombre);
    return en > 0 ? (uint64_t)en : 0;
}

static void esperar(void *ctx, unsigned ms)
{
    (void)ctx;
    usleep(ms * 1000u);
}

static void linea(void *ctx, const char *texto)
{
    const struct consola *c = ctx;
    klog_printf("[sonda] %s\n", texto);
    if (c->informe) {
        fprintf(c->informe, "%s\n", texto);
        fflush(c->informe);
    }
}

static void guarda_zonas(struct consola *c)
{
    static uint8_t b[SONDA_ZONA_MAX];
    for (unsigned i = 0; i < SONDA_ZONAS; i++) {
        const struct sonda_zona *z = &sonda_zonas[i];
        char texto[96], ruta[96];
        snprintf(ruta, sizeof ruta, CARPETA "/sonda-%08x.bin", (unsigned)z->en);
        FILE *f = z->bytes <= sizeof b && leer(c, z->en, b, z->bytes) == 0 ? fopen(ruta, "wb") : NULL;
        int bien = f && fwrite(b, 1, z->bytes, f) == z->bytes;
        if (f && fclose(f) != 0)
            bien = 0;
        snprintf(texto, sizeof texto, "zona %#x: %s", (unsigned)z->en, bien ? "guardada" : "NO guardada");
        linea(c, texto);
    }
}

/* el mapa de memoria del juego segun el sistema (no se lee el juego), y la memoria directa: cuanta hay y cuanta queda */
static void guarda_mapa(struct consola *c)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, c->pid };
    size_t bytes = 0;
    uint64_t gpu = 0, total = 0;
    unsigned n = 0;
    char texto[160];
    FILE *f = fopen(CARPETA "/sonda-mapa.txt", "w");
    uint8_t *b = f ? lista(mib, &bytes) : NULL;
    for (uint8_t *p = b; b && p + offsetof(struct kinfo_vmentry, kve_path) <= b + bytes;) {
        const struct kinfo_vmentry *v = (const struct kinfo_vmentry *)p;
        if (v->kve_structsize <= 0 || p + v->kve_structsize > b + bytes)
            break;
        const int nombre = v->kve_structsize - (int)offsetof(struct kinfo_vmentry, kve_path);
        fprintf(f, "%llx %llx %d %x %x %llx %.*s\n", (unsigned long long)v->kve_start, (unsigned long long)v->kve_end,
                v->kve_type, (unsigned)v->kve_protection, (unsigned)v->kve_flags, (unsigned long long)v->kve_offset,
                nombre > 0 ? nombre : 0, v->kve_path);
        total += v->kve_end - v->kve_start;
        gpu += v->kve_protection & 0x30 ? v->kve_end - v->kve_start : 0; /* 0x10 y 0x20: la GPU lee y escribe */
        n++;
        p += v->kve_structsize;
    }
    free(b);
    if (f)
        fclose(f);
    snprintf(texto, sizeof texto, "mapa: %u zonas, %llu MiB en total, %llu MiB con permiso de GPU", n,
             (unsigned long long)(total >> 20), (unsigned long long)(gpu >> 20));
    linea(c, texto);
    int64_t en = 0;
    size_t libre = 0;
    const int64_t hay = sceKernelGetDirectMemorySize();
    const int rc = sceKernelAvailableDirectMemorySize(0, hay, 0x20000, &en, &libre);
    snprintf(texto, sizeof texto, "memoria directa vista desde la sonda: %lld MiB, el mayor tramo libre %llu MiB (respuesta %#x)",
             (long long)(hay >> 20), (unsigned long long)(libre >> 20), (unsigned)rc);
    linea(c, texto);
}

int main(void)
{
    struct consola c = { .pid = -1 };
    avisa("Sonda FGNG: solo lectura. Abre GTA VI y entra en la partida");
    for (int t = 0; t < ESPERA_JUEGO_S && (c.pid = busca_juego()) < 0; t += 2)
        sleep(2);
    if (c.pid < 0) {
        avisa("Sonda FGNG: no se ha abierto GTA VI. Fin");
        return 1;
    }
    sleep(20); /* que termine de cargar: hasta entonces su lista de modulos cambia */
    uint32_t h = 0;
    if (sigue(&c) && kernel_dynlib_handle(c.pid, "eboot.bin", &h) == 0)
        c.base = (uint64_t)kernel_dynlib_mapbase_addr(c.pid, h);
    if (!c.base) {
        avisa("Sonda FGNG: el juego no se deja localizar. Fin");
        return 1;
    }
    mkdir(CARPETA, 0777);
    c.informe = fopen(CARPETA "/sonda.txt", "w");
    if (!c.informe)
        klog_printf("[sonda] no se puede crear el informe: %s; queda en este registro\n", strerror(errno));
    const struct sonda_sistema s = { leer, funcion, sigue, esperar, linea, &c, c.base };
    struct sonda_resultado r;
    const int todo = sonda_informe(&s, &r);
    if (r.version && sigue(&c))
        guarda_mapa(&c), guarda_zonas(&c);
    if (c.informe)
        fclose(c.informe);
    avisa(todo == 1 ? "Sonda FGNG: terminada, todo confirmado" : "Sonda FGNG: terminada, falta algo. Mira sonda.txt");
    return 0;
}
