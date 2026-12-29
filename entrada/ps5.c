/* ps5.c - la prueba de entrada en la consola: espera a que se abra GTA VI, la hace una vez y termina.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Hay que enviarla con el juego cerrado: la pieza de arranque tiene que estar antes de que el juego pida su memoria.
 * En la consola escribe un solo archivo, CARPETA/entrada.txt.
 */
#ifndef ETIQUETA
#define ETIQUETA "[entrada] "
#endif
#include "../arranque/consola.h"
#include "entrada.h"

int64_t sceKernelGetDirectMemorySize(void);
uint64_t sceKernelGetTscFrequency(void);

extern const uint8_t ent_lanza_bin[], ng_stub_bin[], ng_core_img[];
extern const uint32_t ent_lanza_bin_len, ng_stub_bin_len, ng_core_img_len;

/* sceAgcCbNop no siempre sale por su nombre: FGNG lleva tambien su numero (loader/inject.c) */
static uint64_t funcion_fgng(void *ctx, const char *biblioteca, const char *nombre)
{
    struct consola *c = ctx;
    uint32_t h = 0;
    const uint64_t f = funcion(ctx, biblioteca, nombre);
    if (f || strcmp(nombre, "sceAgcCbNop") || !sigue_parado(c) || !ficha_buena(c->pid) ||
        kernel_dynlib_handle(c->pid, biblioteca, &h) != 0)
        return f;
    const intptr_t en = kernel_dynlib_resolve(c->pid, h, "LtTouSCZjHM");
    return en > 0 ? (uint64_t)en : 0;
}

/* ejecutable() de consola.h y, si no sale, que contesta el sistema: es una de las preguntas de esta prueba */
static int ejecutable_fgng(void *ctx, uint64_t dir, size_t n, int si)
{
    struct consola *c = ctx;
    char t[160];
    if (ejecutable(ctx, dir, n, si) == 0)
        return 0;
    if (!sigue_parado(c) || !ficha_buena(c->pid)) {
        linea(ctx, "permiso: el juego no sigue parado");
        return -1;
    }
    errno = 0;
    const int rc = kernel_mprotect(c->pid, (intptr_t)dir, n, PROT_READ | PROT_WRITE | (si ? PROT_EXEC : 0)), e = errno;
    const int visto = permiso(c->pid, dir, dir + n, si);
    snprintf(t, sizeof t, "permiso: en %#llx, %zu bytes, el sistema contesta %d (%s); el mapa del juego %s", (unsigned long long)dir, n, rc,
             strerror(e), visto ? "lo muestra" : "no lo muestra");
    linea(ctx, t);
    return rc == 0 && visto ? 0 : -1;
}

#ifndef ENT_SOLO_CONSOLA /* carga/ps5.c usa lo demas de este archivo */
static const char *texto_final(enum ent_final f)
{
    switch (f) {
    case ENT_CONSEGUIDO:    return "Prueba FGNG: superada. El nucleo se ejecuta y la GPU le responde";
    case ENT_MEMORIA_JUSTA: return "Prueba FGNG: el nucleo funciona, pero al juego le falta memoria. Cierra el juego";
    case ENT_NUCLEO_MAL:    return "Prueba FGNG: terminada. Una comprobacion del nucleo ha fallado";
    case ENT_NUCLEO_FUERA:  return "Prueba FGNG: terminada. Hay memoria, pero el nucleo no ha entrado";
    case ENT_SIN_MEMORIA:   return "Prueba FGNG: terminada. No queda sitio para FGNG";
    case ENT_SIN_REGISTRO:  return "Prueba FGNG: terminada. No he visto las pantallas del juego";
    case ENT_CERRADO:       return "Prueba FGNG: el juego se ha cerrado. El motivo esta en entrada.txt";
    case ENT_A_MEDIAS:      return "Prueba FGNG: ha fallado a medias. CIERRA EL JUEGO";
    case ENT_DESHECHO:      return "Prueba FGNG: no se pudo aplicar. El juego sigue como estaba";
    case ENT_NADA_ESCRITO:  break;
    }
    return "Prueba FGNG: no he tocado el juego. El motivo esta en entrada.txt";
}
#endif

/* 0 = no se ha abierto, o no se deja localizar */
static uint64_t espera_juego(struct consola *c)
{
    for (unsigned t = 0; t < ESPERA_JUEGO_MS && (c->pid = busca_juego()) < 0; t += ESPERA_CADA_MS)
        espera_ms(ESPERA_CADA_MS);
    for (unsigned t = 0; c->pid > 0 && t < ESPERA_BASE_MS && !c->base && !cerrandose(c->pid); t += 10) {
        if (ficha_buena(c->pid))
            c->base = (uint64_t)kernel_dynlib_mapbase_addr(c->pid, 0);
        if (!c->base)
            espera_ms(10);
    }
    return c->base;
}

#ifndef ENT_SOLO_CONSOLA
int main(void)
{
    struct consola *c = &consola;
    permisos_propios();
    if (busca_juego() > 0) {
        avisa("Prueba FGNG: el juego ya esta abierto. Cierralo y enviame otra vez");
        return 1;
    }
    avisa("Prueba FGNG: lista. Abre GTA VI ahora");
    if (!espera_juego(c)) {
        avisa("Prueba FGNG: no he encontrado GTA VI abierto. Fin");
        return 1;
    }
    mkdir(CARPETA, 0777);
    c->informe = fopen(CARPETA "/entrada.txt", "w");
    if (!c->informe)
        klog_printf(ETIQUETA "no se puede crear el informe: %s; queda en este registro\n", strerror(errno));
    const struct ent_piezas p = { ent_lanza_bin, ng_stub_bin, ng_core_img, ent_lanza_bin_len, ng_stub_bin_len, ng_core_img_len,
                                  sceKernelGetTscFrequency() };
    const struct arr_sistema s = { .leer = leer, .escribir = escribir, .funcion = funcion_fgng, .parar = parar, .seguir = seguir,
                                   .ejecutable = ejecutable_fgng, .abierto = abierto, .esperar = esperar, .linea = linea, .aviso = aviso,
                                   .ctx = c, .base = c->base, .memoria_fin = (uint64_t)sceKernelGetDirectMemorySize() };
    const enum ent_final final = ent_prueba(&s, &p);
    if (c->informe)
        fclose(c->informe);
    avisa(texto_final(final));
    return final == ENT_CONSEGUIDO ? 0 : 1;
}
#endif
