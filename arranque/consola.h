/* consola.h - el lado de la consola que comparten la prueba de arranque y la lectura de imagenes: encontrar el juego en
 * la lista de procesos, pararlo y soltarlo, leer y escribir en sus datos, y el informe.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Las lecturas y escrituras del juego son las de FGNG (loader/access.h): toda escritura se vuelve a leer, y solo hay
 * escrituras con el juego parado. Quien lo incluya define antes ETIQUETA (sonda/comun_ps5.h).
 */
#ifndef ARRANQUE_CONSOLA_H
#define ARRANQUE_CONSOLA_H

#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#include "../loader/access.h"
#include "../loader/hold.h"
#include "../sonda/comun_ps5.h"

#define ESPERA_JUEGO_MS 600000u
#define ESPERA_CADA_MS  30u
#define ESPERA_BASE_MS  15000u
#define PARADA_MS       500
#define PARADA_CADA_MS  2
#define AUTHID_DEBUGGER 0x4800000000010003ull /* el de loader/inject.c */

struct consola {
    pid_t pid;
    uint64_t base;
    FILE *informe;
    int parado; /* parado por esta prueba */
};
static struct consola consola = { .pid = -1 };

static void espera_ms(unsigned ms)
{
    usleep(ms * 1000u);
}

/* --- el juego en la lista de procesos del sistema --- */

/* el estado del proceso: -1 = no esta, o se esta cerrando; si no, su ki_stat */
static int estado(pid_t pid)
{
    static unsigned char b[8192]; /* el registro del sistema puede ser mayor que el del SDK */
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, pid };
    size_t n = sizeof b;
    if (pid <= 0 || sysctl(mib, 4, b, &n, NULL, 0) != 0 || n < sizeof(struct kinfo_proc))
        return -1;
    const struct kinfo_proc *k = (const struct kinfo_proc *)b;
    return k->ki_pid != pid || k->ki_stat == SZOMB || (k->ki_flag & P_WEXIT) ? -1 : k->ki_stat;
}

static int cerrandose(pid_t pid)
{
    return estado(pid) < 0;
}

static int parado_por_mi(pid_t pid)
{
    return consola.parado && pid == consola.pid && estado(pid) == SSTOP;
}

/* El SDK guarda la ficha del proceso la primera vez que se le pregunta. Este programa solo pregunta por un juego, y
 * solo despues de verlo abierto, asi que la ficha es la suya mientras siga vivo */
static int ficha_buena(pid_t pid)
{
    return pid == consola.pid && !cerrandose(pid) && kernel_get_proc(pid) != 0;
}

static const struct ng_access_os acceso_ps5 = { mdbg_copyout, mdbg_copyin, kernel_proc_copyout, kernel_proc_copyin,
                                                parado_por_mi, cerrandose, ficha_buena };
static struct ng_access acceso = { .os = &acceso_ps5 };

static int lee_pid(pid_t pid, uint64_t en, void *a, size_t n)
{
    return ng_access_rd(&acceso, pid, en, a, n);
}

static int leer(void *ctx, uint64_t dir, void *a, size_t n)
{
    const struct consola *c = ctx;
    return cerrandose(c->pid) ? -1 : lee_pid(c->pid, dir, a, n);
}

static int abierto(void *ctx)
{
    const struct consola *c = ctx;
    return !cerrandose(c->pid);
}

/* --- parar y seguir, como loader/inject.c stop() y resume() --- */

/* 1 = todos los hilos parados, 2 = parados o dormidos donde no llega la senal, 0 = alguno corre, -1 = no se sabe */
static int hilos(pid_t pid)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID | KERN_PROC_INC_THREAD, pid };
    size_t bytes = 0;
    int r = -1;
    uint8_t *b = lista(mib, &bytes);
    for (uint8_t *p = b; b && p + sizeof(struct kinfo_proc) <= b + bytes;) {
        const struct kinfo_proc *k = (const struct kinfo_proc *)p;
        if (k->ki_structsize < (int)sizeof(struct kinfo_proc) || k->ki_pid != pid) {
            r = -1;
            break;
        }
        if (k->ki_stat != SSTOP) {
            r = 0;
            break;
        }
        const int dormido = (k->ki_kiflag & KI_LOCKBLOCK) ||
                            (k->ki_wmesg[0] && (!(k->ki_tdflags & TDF_SINTR) || (k->ki_tdflags & TDF_SBDRY)));
        r = dormido || r == 2 ? 2 : 1;
        p += k->ki_structsize;
    }
    free(b);
    return r;
}

static void seguir(void *ctx)
{
    struct consola *c = ctx;
    c->parado = 0;
    for (int i = 0; i < 10 && !cerrandose(c->pid); i++) {
        kill(c->pid, SIGCONT);
        espera_ms(4);
        if (estado(c->pid) != SSTOP)
            break;
    }
}

static int parar(void *ctx)
{
    struct consola *c = ctx;
    struct ng_stop_passes p = { 0 };
    if (cerrandose(c->pid) || kill(c->pid, SIGSTOP) != 0)
        return -1;
    for (int ms = 0; ms < PARADA_MS; ms += PARADA_CADA_MS) {
        const int primero = estado(c->pid) == SSTOP;
        ng_stop_pass(&p, primero, primero ? hilos(c->pid) : 0);
        if (p.last == 1 || ng_stop_unreadable(&p))
            break;
        espera_ms(PARADA_CADA_MS);
    }
    if ((p.last == 1 || ng_stop_held(&p)) && !cerrandose(c->pid)) {
        c->parado = 1;
        return 0;
    }
    seguir(c);
    return -1;
}

/* ViceTuner tambien detiene el juego al abrirse, y al soltarlo lo reanuda para todos. Hasta que los punteros entran nada
 * del juego lleva a las piezas, y cada puntero vale por si solo: basta con volver a pararlo. 1 = parado */
static int sigue_parado(struct consola *c)
{
    return c->parado && (parado_por_mi(c->pid) || parar(c) == 0);
}

static int escribir(void *ctx, uint64_t dir, const void *de, size_t n)
{
    struct consola *c = ctx;
    return sigue_parado(c) ? ng_access_wr(&acceso, lee_pid, c->pid, dir, de, n) : -1;
}

/* --- lo demas que pide arranque.c --- */

static uint64_t funcion(void *ctx, const char *biblioteca, const char *nombre)
{
    struct consola *c = ctx;
    uint32_t h = 0;
    if (!sigue_parado(c) || !ficha_buena(c->pid) || kernel_dynlib_handle(c->pid, biblioteca, &h) != 0)
        return 0;
    const intptr_t en = kernel_dynlib_dlsym(c->pid, h, nombre);
    return en > 0 ? (uint64_t)en : 0;
}

/* 1 = todo [desde, hasta) tiene (si) o no tiene (no) permiso de ejecucion, segun la lista del sistema */
static int permiso(pid_t pid, uint64_t desde, uint64_t hasta, int si)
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
            if (((v->kve_protection & KVME_PROT_EXEC) != 0) != (si != 0))
                break;
            en = v->kve_end;
        }
        p += v->kve_structsize;
    }
    free(b);
    return en >= hasta;
}

/* El SDK cambia el permiso de la zona entera del mapa que contiene la direccion: unos 60 MiB de datos sin iniciar */
static int ejecutable(void *ctx, uint64_t dir, size_t n, int si)
{
    struct consola *c = ctx;
    const int p = PROT_READ | PROT_WRITE | (si ? PROT_EXEC : 0);
    if (!sigue_parado(c) || !ficha_buena(c->pid) || kernel_mprotect(c->pid, (intptr_t)dir, n, p) != 0)
        return -1;
    return permiso(c->pid, dir, dir + n, si) ? 0 : -1;
}

static void esperar(void *ctx, unsigned ms)
{
    (void)ctx;
    espera_ms(ms);
}

/* con el juego parado no se espera al disco: el informe queda en el en la linea siguiente */
static void linea(void *ctx, const char *texto)
{
    const struct consola *c = ctx;
    klog_printf(ETIQUETA "%s\n", texto);
    if (!c->informe)
        return;
    fprintf(c->informe, "%s\n", texto);
    fflush(c->informe);
    if (!c->parado)
        fsync(fileno(c->informe));
}

static void aviso(void *ctx, const char *texto)
{
    (void)ctx;
    avisa(texto);
}

static void permisos_propios(void)
{
    static const uint8_t todos[16] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                                       0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    if (kernel_get_ucred_authid(getpid()) != AUTHID_DEBUGGER) {
        kernel_set_ucred_authid(getpid(), AUTHID_DEBUGGER);
        kernel_set_ucred_caps(getpid(), todos);
    }
}

#endif
