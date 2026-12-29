/* nucleo.c - el nucleo de FGNG a la memoria que tomo la pieza de arranque, y el puntero del cambio de imagen a su pieza.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * FGNG hace que su pieza lea el nucleo de un archivo desde dentro del juego. Aqui lo escribe este programa con el juego
 * parado: la memoria ya esta tomada, y el juego no tiene que abrir ningun archivo. A partir de ahi es lo mismo: su pieza
 * llama una vez a la entrada del nucleo (NG_ST_READY) y despues le deja mirar cada cambio de imagen. */
#include "entrada.h"

#include <inttypes.h>
#include <stddef.h>
#include <string.h>

#define TROZO 0x10000u /* se escribe por trozos, para no necesitar otra copia entera del nucleo */
#define DIRECCION_MAX (1ull << 47)

#define DE_FGNG(campo) offsetof(struct ng_shared, campo)
static const struct {
    const char *biblioteca, *nombre;
    size_t en;
} funciones[] = {
    { "libkernel.sprx", "sceKernelAllocateDirectMemory", DE_FGNG(fn_alloc_direct) },
    { "libkernel.sprx", "sceKernelMapDirectMemory", DE_FGNG(fn_map_direct) },
    { "libkernel.sprx", "sceKernelAvailableDirectMemorySize", DE_FGNG(fn_avail_direct) },
    { "libkernel.sprx", "sceKernelMunmap", DE_FGNG(fn_munmap) },
    { "libkernel.sprx", "sceKernelReleaseDirectMemory", DE_FGNG(fn_release_direct) },
    { "libSceAgc.sprx", "sceAgcCbNop", DE_FGNG(fn_cb_nop) },
    /* las pide para dar por buena la pantalla; con la espera puesta no llega a llamarlas */
    { "libSceVideoOut.sprx", "sceVideoOutGetFlipStatus", DE_FGNG(fn_flip_status) },
    { "libSceVideoOut.sprx", "sceVideoOutSetFlipRate", DE_FGNG(fn_set_flip_rate) },
    { "libSceVideoOut.sprx", "sceVideoOutWaitVblank", DE_FGNG(fn_wait_vblank) },
};

/* los datos compartidos con el nucleo listo para entrar y la espera puesta. 1 = no falta nada */
static int prepara(const struct arr_sistema *s, const struct ent_piezas *p, const struct ent_plan *plan,
                   const struct cp_bloque *b, struct ng_shared *n)
{
    struct ng_core_head h;
    memcpy(&h, p->nucleo, sizeof h); /* ya se comprobo que cabe (engancha.c, nucleo_bueno) */
    memset(n, 0, sizeof *n);
    for (unsigned i = 0; i < sizeof funciones / sizeof funciones[0]; i++) {
        const uint64_t f = s->funcion(s->ctx, funciones[i].biblioteca, funciones[i].nombre);
        if (!f) {
            ent_di(s, "no se encuentra %s en %s", funciones[i].nombre, funciones[i].biblioteca);
            return 0;
        }
        memcpy((uint8_t *)n + funciones[i].en, &f, 8);
    }
    n->magic = NG_SHARED_MAGIC, n->abi = NG_ABI_VERSION;
    n->fn_flip = plan->original[ENT_CAMBIO];
    n->launch_at = s->base + ENT_LANZAMIENTO_EN;
    n->tsc_hz = p->ticks_por_segundo;
    n->stay = 1;    /* que no cuente fotogramas para retirarse: decide este programa */
    n->fg_hold = 1; /* la espera: comprueba y se para antes de generar. Nadie la quita */
    n->hdr_test = NG_HDR_TEST_NONE;
    n->direct_end = s->memoria_fin;
    n->region = b->nucleo_en, n->region_phys = b->nucleo_fisica, n->region_bytes = plan->region_bytes;
    n->image_bytes = h.image_bytes, n->entry_offset = h.entry_offset;
    n->go = 1;
    n->state = NG_ST_READY;
    return 1;
}

/* la memoria del nucleo es la que se pidio y no pisa nada del juego. Se comprueba antes de escribir en ella y de cambiarle
 * el permiso: un dato roto llevaria las dos cosas a otro sitio (loader/access.h, ng_access_region_ok) */
static int sitio_bueno(const struct arr_sistema *s, const struct ent_plan *plan, const struct cp_bloque *b)
{
    const uint64_t en = b->nucleo_en, hasta = en + plan->region_bytes;
    return en && !(en % ENT_NUCLEO_ALIN) && en < DIRECCION_MAX && b->nucleo_bytes == plan->region_bytes &&
           (hasta <= s->base || en >= s->base + FIN_PAGINA);
}

/* la imagen y, detras, ceros hasta el final: el nucleo cuenta con sus datos a cero. 1 = escrito */
static int copia_nucleo(const struct arr_sistema *s, const struct ent_piezas *p, uint64_t en, uint32_t region)
{
    static const uint8_t ceros[TROZO];
    for (uint32_t hecho = 0, n; hecho < region; hecho += n) {
        const int imagen = hecho < p->nucleo_bytes;
        const uint32_t queda = (imagen ? p->nucleo_bytes : region) - hecho;
        n = queda < TROZO ? queda : TROZO;
        if (s->escribir(s->ctx, en + hecho, imagen ? p->nucleo + hecho : ceros, n) != 0)
            return 0;
    }
    return 1;
}

/* El puntero del cambio de imagen a su funcion. Antes se le dice a la pieza que solo deje pasar, por si no se pudiera
 * devolver. 1 = devuelto */
static int devuelve_puntero(const struct arr_sistema *s, const struct ent_plan *plan)
{
    const uint32_t retirado = NG_ST_STOPPED;
    const uint64_t en = s->base + ent_puntero(ENT_CAMBIO);
    uint64_t ahora = 0;
    s->escribir(s->ctx, s->base + ENT_DATOS_EN + DE_FGNG(state), &retirado, sizeof retirado);
    return s->escribir(s->ctx, en, &plan->original[ENT_CAMBIO], 8) == 0 ||
           (s->leer(s->ctx, en, &ahora, 8) == 0 && ahora == plan->original[ENT_CAMBIO]);
}

/* con el juego parado. 0 = dentro */
static int mete(const struct arr_sistema *s, const struct ent_piezas *p, const struct ent_plan *plan, const struct cp_bloque *b,
                enum ent_final *final)
{
    static struct ng_shared n;
    if (ent_reconoce(s, ENT_CAMBIO) != plan->original[ENT_CAMBIO]) {
        ent_di(s, "el puntero del cambio de imagen ya no es el del juego: otro programa lo ha cambiado");
        return -1;
    }
    if (!sitio_bueno(s, plan, b)) {
        ent_di(s, "la memoria del nucleo no es la que se pidio: %#" PRIx64, b->nucleo_en);
        return -1;
    }
    if (!prepara(s, p, plan, b, &n))
        return -1;
    if (!copia_nucleo(s, p, b->nucleo_en, plan->region_bytes)) {
        ent_di(s, "el nucleo no se ha podido escribir en su memoria");
        return -1;
    }
    if (s->ejecutable(s->ctx, b->nucleo_en, plan->region_bytes, 1) != 0) {
        ent_di(s, "la consola no da permiso de ejecucion a la memoria del nucleo");
        return -1;
    }
    const uint64_t giro = s->base + ENT_GIRO_EN;
    if (s->escribir(s->ctx, s->base + ENT_DATOS_EN, &n, sizeof n) == 0 &&
        s->escribir(s->ctx, s->base + ent_puntero(ENT_CAMBIO), &giro, 8) == 0)
        return 0;
    const int devuelto = devuelve_puntero(s, plan);
    ent_di(s, "una escritura ha fallado: el puntero del cambio de imagen %s", devuelto ? "esta como estaba" : "NO se ha podido devolver");
    if (!devuelto)
        *final = ENT_A_MEDIAS;
    return -1;
}

int ent_mete_nucleo(const struct arr_sistema *s, const struct ent_piezas *p, const struct ent_plan *plan,
                    const struct cp_bloque *b, enum ent_final *final)
{
    *final = ENT_NUCLEO_FUERA;
    if (ent_para(s) != 0)
        return -1;
    const int rc = mete(s, p, plan, b, final);
    s->seguir(s->ctx);
    return rc;
}
