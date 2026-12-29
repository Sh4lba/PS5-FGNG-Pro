/* consola.c - see consola.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The prototypes, the memory type and protection and the cache rule are those of ps5-opengl (GPL-3.0-or-later) and of
 * FGNG's own core and loader; none of it was run on firmware 14.23 by this project.
 */
#include "consola.h"
#include "../titulo.h"

#include <dlfcn.h>
#include <emmintrin.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <time.h>
#include <unistd.h>

#define CACHE_LINE      64u
#define MEMORY_TYPE     12
#define MEMORY_PROT     0x33 /* read and write, CPU and GPU */
#define MEMORY_ALIGN    0x200000u
#define TABLE_WINDOW    2u /* the upper half of the addresses the shaders were compiled for */
#define NOTICE_TEXT     3075
#ifdef PROTOTIPO_APP
#define STAY_US 100000
#endif

int sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *);
int sceKernelAllocateMainDirectMemory(size_t, size_t, int, int64_t *);
int sceKernelMapDirectMemory(void **, size_t, int, int, int64_t, size_t);
int sceKernelReleaseDirectMemory(int64_t, size_t);
int64_t sceKernelGetDirectMemorySize(void);
int sceKernelMunmap(void *, size_t);

typedef struct notify_request { /* as loader/main.c */
    char useless1[45];
    char message[NOTICE_TEXT];
} notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);
int sceKernelDebugOutText(int, const char *);

typedef struct app_info { /* as loader/inject.c: the size counts, the title is looked for in all of it (titulo.h) */
    uint32_t app_id;
    uint64_t unknown1;
    uint32_t app_type;
    char title_id[10];
    char unknown2[0x3c];
} app_info_t;
int sceKernelGetAppInfo(pid_t pid, app_info_t *info);

struct consola_api consola;
static FILE *log_file;
static const char *folder = CONSOLA_FOLDER;

/* --- the log --- */

void consola_log_open(void)
{
    mkdir(CONSOLA_FOLDER, 0777);
    log_file = fopen(CONSOLA_FOLDER "/log.txt", "w");
    if (!log_file && CONSOLA_APP) {
        folder = CONSOLA_FOLDER_OWN;
        log_file = fopen(CONSOLA_FOLDER_OWN "/log.txt", "w");
    }
    if (!log_file)
        printf("No se puede escribir en %s: el registro solo sale por aqui\n", folder);
}

const char *consola_folder(void)
{
    return folder;
}

static void log_line(const char *format, va_list list)
{
    char line[1024];
    vsnprintf(line, sizeof line, format, list);
    printf("%s\n", line);
    fflush(stdout);
#ifdef PROTOTIPO_APP /* its folder is not seen from outside: the lines go to the system's log as well */
    char told[sizeof line + 16];
    snprintf(told, sizeof told, "[FGNG] %s\n", line);
    (void)sceKernelDebugOutText(0, told);
#endif
    if (!log_file)
        return;
    fprintf(log_file, "%s\n", line);
    fflush(log_file);
    fsync(fileno(log_file)); /* a line stays if the console stops right after it */
}

void consola_log(const char *format, ...)
{
    va_list list;
    va_start(list, format);
    log_line(format, list);
    va_end(list);
}

void consola_note(const char *format, ...)
{
    static notify_request_t request;
    va_list list, again;
    va_start(list, format);
    va_copy(again, list);
    memset(&request, 0, sizeof request);
    vsnprintf(request.message, sizeof request.message, format, list);
    va_end(list);
    log_line(format, again);
    va_end(again);
    (void)sceKernelSendNotificationRequest(0, &request, sizeof request, 0);
}

/* --- libraries --- */

struct wanted {
    void **to;
    const char *library, *name;
    void (*linked)(void); /* where the system put it, in an application */
};

#ifdef PROTOTIPO_APP /* an application names what it needs in its file, and the system has linked it before main */
#define WANTED(LIBRARY, NAME) LIBRARY, #NAME, NAME
void sceAgcInit(void), sceAgcDcbAcquireMem(void), sceAgcSuspendPoint(void), sceAgcDriverSubmitDcb(void);
void sceVideoOutOpen(void), sceVideoOutClose(void), sceVideoOutSetFlipRate(void), sceVideoOutSetBufferAttribute2(void);
void sceVideoOutRegisterBuffers2(void), sceVideoOutUnregisterBuffers(void), sceVideoOutSubmitFlip(void);
void sceVideoOutIsFlipPending(void), sceVideoOutGetFlipStatus(void), sceVideoOutWaitVblank(void);
void sceSystemServiceHideSplashScreen(void);

static void *address_of(const struct wanted *w)
{
    return (void *)(uintptr_t)w->linked;
}
#else
#define WANTED(LIBRARY, NAME) LIBRARY, #NAME, NULL

static void *address_of(const struct wanted *w)
{
    void *const library = dlopen(w->library, RTLD_LAZY);
    if (!library)
        consola_log("La biblioteca %s no se abre", w->library);
    return library ? dlsym(library, w->name) : NULL;
}
#endif

int consola_libraries(void)
{
#define AGC    "libSceAgc.sprx"
#define DRIVER "libSceAgcDriver.sprx"
#define VIDEO  "libSceVideoOut.sprx"
#define SYSTEM "libSceSystemService.sprx"
    const struct wanted list[] = {
        { (void **)&consola.agc_init, WANTED(AGC, sceAgcInit) },
        { (void **)&consola.agc_acquire, WANTED(AGC, sceAgcDcbAcquireMem) },
        { (void **)&consola.agc_suspend_point, WANTED(AGC, sceAgcSuspendPoint) },
        { (void **)&consola.submit, WANTED(DRIVER, sceAgcDriverSubmitDcb) },
        { (void **)&consola.video_open, WANTED(VIDEO, sceVideoOutOpen) },
        { (void **)&consola.video_close, WANTED(VIDEO, sceVideoOutClose) },
        { (void **)&consola.video_set_flip_rate, WANTED(VIDEO, sceVideoOutSetFlipRate) },
        { (void **)&consola.video_attribute, WANTED(VIDEO, sceVideoOutSetBufferAttribute2) },
        { (void **)&consola.video_register, WANTED(VIDEO, sceVideoOutRegisterBuffers2) },
        { (void **)&consola.video_unregister, WANTED(VIDEO, sceVideoOutUnregisterBuffers) },
        { (void **)&consola.video_flip, WANTED(VIDEO, sceVideoOutSubmitFlip) },
        { (void **)&consola.video_flip_pending, WANTED(VIDEO, sceVideoOutIsFlipPending) },
        { (void **)&consola.video_flip_status, WANTED(VIDEO, sceVideoOutGetFlipStatus) },
        { (void **)&consola.video_wait_vblank, WANTED(VIDEO, sceVideoOutWaitVblank) },
        { (void **)&consola.hide_splash, WANTED(SYSTEM, sceSystemServiceHideSplashScreen) },
    };
    int missing = 0;
    for (size_t i = 0; i < sizeof list / sizeof list[0]; i++) {
        *list[i].to = address_of(&list[i]);
        if (*list[i].to)
            continue;
        consola_log("Falta %s de %s", list[i].name, list[i].library);
        missing = 1;
    }
    return missing ? -1 : 0;
}

/* --- other processes: only the list the system gives --- */

#ifdef PROTOTIPO_APP
int consola_game_open(char title[16]) /* the system closes the open game before it starts another application */
{
    title[0] = 0;
    return 0;
}
#else
int consola_game_open(char title[16])
{
    int query[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t length = 0;
    if (sysctl(query, 4, NULL, &length, NULL, 0) != 0 || length == 0)
        return -1;
    length += length / 4;
    uint8_t *const list = malloc(length);
    if (!list || sysctl(query, 4, list, &length, NULL, 0) != 0) {
        free(list);
        return -1;
    }
    int found = 0, untold = 0;
    for (const uint8_t *p = list; !found && p + sizeof(int) <= list + length;) {
        const struct kinfo_proc *const process = (const struct kinfo_proc *)p;
        app_info_t info;
        memset(&info, 0, sizeof info);
        if (process->ki_structsize <= 0)
            break;
        p += process->ki_structsize;
        const int closing = process->ki_stat == SZOMB || (process->ki_flag & P_WEXIT) != 0;
        if (closing || process->ki_pid == getpid() || !strstr(process->ki_comm, "eboot"))
            continue;
        if (sceKernelGetAppInfo(process->ki_pid, &info) != 0) {
            consola_log("Proceso %d (%s): el sistema no dice que aplicacion es", (int)process->ki_pid, process->ki_comm);
            untold = 1;
            continue;
        }
        found = titulo_de(&info, sizeof info, title);
        if (!found)
            consola_log("Proceso %d (%s): abierto, sin titulo de juego", (int)process->ki_pid, process->ki_comm);
    }
    free(list);
    return found ? 1 : untold ? -1 : 0;
}
#endif

/* --- clock and caches --- */

uint64_t consola_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

void consola_flush(const void *at, size_t bytes)
{
    const uintptr_t end = (uintptr_t)at + bytes;
    _mm_mfence();
    for (uintptr_t line = (uintptr_t)at & ~(uintptr_t)(CACHE_LINE - 1u); line < end; line += CACHE_LINE)
        _mm_clflush((const void *)line);
    _mm_mfence();
}

_Noreturn void consola_gpu_lost(const char *where)
{
    consola_note("Prototipo FGNG: la GPU no ha respondido (%s). Se cierra sin reutilizar su memoria.", where);
    _exit(3);
}

void consola_stay(void)
{
#ifdef PROTOTIPO_APP
    consola_log("Se puede cerrar desde el boton PS.");
    for (;;)
        usleep(STAY_US);
#endif
}

/* --- memory --- */

static int in_window(const void *at, uint64_t bytes)
{
    const uint64_t first = (uint64_t)(uintptr_t)at;
    return first >> 32 == TABLE_WINDOW && (first + bytes - 1u) >> 32 == TABLE_WINDOW;
}

/* mapped where the tables may lie: the system takes the address as a wish, so what it gave is looked at */
static void *map_in_window(int64_t physical, uint64_t bytes)
{
    static const uint64_t wishes[] = { 0x200000000u, 0x220000000u, 0x240000000u, 0x260000000u, 0x280000000u, 0x2a0000000u, 0x2c0000000u };
    for (size_t i = 0; i < sizeof wishes / sizeof wishes[0]; i++) {
        void *at = (void *)(uintptr_t)wishes[i];
        if (sceKernelMapDirectMemory(&at, bytes, MEMORY_PROT, 0, physical, MEMORY_ALIGN) != 0)
            continue;
        if (in_window(at, bytes))
            return at;
        sceKernelMunmap(at, bytes);
    }
    return NULL;
}

int memoria_take(struct memoria *m, uint64_t bytes)
{
    *m = (struct memoria){ NULL, (bytes + MEMORY_ALIGN - 1u) & ~(uint64_t)(MEMORY_ALIGN - 1u), 0, -1 };
    const int64_t all = sceKernelGetDirectMemorySize();
    int result = all > 0 ? sceKernelAllocateDirectMemory(0, all, m->bytes, MEMORY_ALIGN, MEMORY_TYPE, &m->physical) : -1;
    if (result != 0)
        result = sceKernelAllocateMainDirectMemory(m->bytes, MEMORY_ALIGN, MEMORY_TYPE, &m->physical);
    if (result != 0) {
        consola_log("Memoria: no hay %llu MiB para la GPU (0x%x, total %lld MiB)", (unsigned long long)(m->bytes >> 20),
                    (unsigned)result, (long long)(all >> 20));
        return -1;
    }
    m->base = map_in_window(m->physical, m->bytes);
    if (!m->base) {
        consola_log("Memoria: %llu MiB reservados, pero no en las direcciones que piden los shaders", (unsigned long long)(m->bytes >> 20));
        sceKernelReleaseDirectMemory(m->physical, m->bytes);
        return -1;
    }
    consola_log("Memoria: %llu MiB en %p", (unsigned long long)(m->bytes >> 20), (void *)m->base);
    return 0;
}

void *memoria_piece(struct memoria *m, uint64_t bytes, uint64_t align)
{
    const uint64_t at = (m->used + align - 1u) & ~(align - 1u);
    if (at > m->bytes || bytes > m->bytes - at)
        return NULL;
    m->used = at + bytes;
    memset(m->base + at, 0, bytes);
    consola_flush(m->base + at, bytes);
    return m->base + at;
}

void memoria_give_back(struct memoria *m)
{
    if (!m->base)
        return;
    sceKernelMunmap(m->base, m->bytes);
    sceKernelReleaseDirectMemory(m->physical, m->bytes);
    m->base = NULL;
}
