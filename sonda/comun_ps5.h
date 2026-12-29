/* comun_ps5.h - lo que usan las dos herramientas de consola (la sonda y la prueba de arranque): avisar y encontrar el
 * juego. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Quien lo incluya define antes ETIQUETA, el principio de sus lineas en el registro de la consola.
 */
#ifndef SONDA_COMUN_PS5_H
#define SONDA_COMUN_PS5_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>

#include <ps5/klog.h>

#define CARPETA "/data/fgng-prototipo"
#define TITULO  "PPSA01547"

typedef struct {
    char resto[45], message[3075];
} aviso_t;
int sceKernelSendNotificationRequest(int, aviso_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);

static void avisa(const char *texto)
{
    static aviso_t a;
    memset(&a, 0, sizeof a);
    snprintf(a.message, sizeof a.message, "%s", texto);
    klog_printf(ETIQUETA "%s\n", texto);
    sceKernelSendNotificationRequest(0, &a, sizeof a, 0);
}

static uint8_t *lista(int *mib, size_t *bytes)
{
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) != 0 || !n)
        return NULL;
    n += n / 4 + 4096;
    uint8_t *b = malloc(n);
    if (b && sysctl(mib, 4, b, &n, NULL, 0) == 0) {
        *bytes = n;
        return b;
    }
    free(b);
    return NULL;
}

static int es_el_juego(pid_t pid)
{
    uint8_t info[0x100] = { 0 };
    if (sceKernelGetAppInfo(pid, info) != 0)
        return 0;
    for (size_t i = 0; i + sizeof TITULO - 1 <= sizeof info; i++)
        if (!memcmp(info + i, TITULO, sizeof TITULO - 1))
            return 1;
    return 0;
}

static pid_t busca_juego(void)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t bytes = 0;
    pid_t pid = -1;
    uint8_t *b = lista(mib, &bytes);
    for (uint8_t *p = b; b && pid < 0 && p < b + bytes;) {
        const struct kinfo_proc *k = (const struct kinfo_proc *)p;
        if (k->ki_structsize <= 0)
            break;
        if (k->ki_pid > 0 && !strncmp(k->ki_comm, "eboot.bin", 9) && es_el_juego(k->ki_pid))
            pid = k->ki_pid;
        p += k->ki_structsize;
    }
    free(b);
    return pid;
}

#endif
