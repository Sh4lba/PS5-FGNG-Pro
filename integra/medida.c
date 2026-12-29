/* medida.c - de dos lecturas del nucleo, los fotogramas reales, los interpolados y los mostrados, la latencia y lo que cuesta en la GPU.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "integra.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

const char int_cabecera[] =
    "segundo,tramo,reales_fps,interpolados_fps,copias_fps,mezclas_fps,mostrados_fps,gpu_ms,gpu_capa_ms,gpu_campo_ms,gpu_huecos_ms,gpu_hud_ms,"
    "gpu_resolve_ms,gpu_guard_ms,latencia_ms,escalador_por_s,esperan,vrr,reparto,separacion_us,fotograma_us,regulares,rafagas,sin_mostrar,"
    "negados,desordenados,tarde_max_us,estado,diez_bits,diez_bits_motivo,anillo_lleno,fotos_negadas,cortes,sin_movimiento_nuevo,en_uso_mib,"
    "maximo_mib,rechazado";

int int_lee(const struct arr_sistema *s, const struct int_medios *m, struct int_muestra *a)
{
    static uint8_t todo[INT_APLICA_EN - ENT_DATOS_EN + sizeof(struct ng_apply)];
    struct ng_pace r;
    memset(a, 0, sizeof *a);
    if (s->leer(s->ctx, s->base + ENT_DATOS_EN, todo, sizeof todo) != 0)
        return -1;
    a->reloj = m->reloj(s->ctx);
    memcpy(&a->n, todo, sizeof a->n);
    memcpy(&a->escala, todo + NG_APPLY_OFFSET, sizeof a->escala);
    memcpy(&r, todo + NG_PACE_OFFSET, sizeof r);
    if (a->n.magic != NG_SHARED_MAGIC)
        return -1;
    const uint64_t en = ng_pace_report_at(&r, a->n.region, a->n.region_bytes);
    a->hay_ritmo = en && a->n.region + a->n.region_bytes - en >= sizeof a->ritmo && s->leer(s->ctx, en, &a->ritmo, sizeof a->ritmo) == 0;
    if (s->leer(s->ctx, s->base + EN_USO, &a->en_uso, 8) != 0 || s->leer(s->ctx, s->base + MAXIMO, &a->maximo, 8) != 0 ||
        s->leer(s->ctx, s->base + RECHAZADO, &a->rechazado, 1) != 0)
        return -1;
    return 0;
}

static uint64_t vistos(const struct ng_shared *n)
{
    return n->flip_status[0] - n->first_twice; /* sin las repeticiones que hace FGNG a proposito */
}

/* los mostrados, con la hora en que la pantalla cambio de verdad; si el nucleo no la esta leyendo (en espera), no se sabe: 0 */
static double mostrados(const struct ng_shared *a, const struct ng_shared *b, double ticks)
{
    const uint64_t desde = a->flip_status[2], hasta = b->flip_status[2];
    if (!desde || hasta <= desde || vistos(b) < vistos(a))
        return 0;
    return (double)(vistos(b) - vistos(a)) / ((double)(hasta - desde) / ticks);
}

static void la_gpu(const struct ng_shared *a, const struct ng_shared *b, double ticks, struct int_cifras *c)
{
    const uint32_t cuantas = b->mo_gpu_frames - a->mo_gpu_frames;
    c->gpu_ms = -1;
    if (!cuantas || cuantas > 10000 || !b->mo_gpu_span || !b->mo_gpu_span_cpu)
        return;
    const double por_ms = (double)b->mo_gpu_span / ((double)b->mo_gpu_span_cpu / ticks * 1000.0);
    c->gpu_ms = 0;
    for (unsigned i = 0; i < INT_GRUPOS; i++) {
        c->gpu_grupo_ms[i] = (double)(b->mo_gpu[i] - a->mo_gpu[i]) / cuantas / por_ms;
        c->gpu_ms += c->gpu_grupo_ms[i];
    }
}

static double latencia(const struct int_latencia *a, const struct int_latencia *b)
{
    const uint32_t con = b->con_n - a->con_n + b->lista_n - a->lista_n, sin = b->sin_n - a->sin_n;
    if (con)
        return (double)(b->con_us - a->con_us + b->lista_us - a->lista_us) / con / 1000.0;
    return sin ? (double)(b->sin_us - a->sin_us) / sin / 1000.0 : -1;
}

void int_cifras(const struct int_muestra *antes, const struct int_muestra *ahora, uint64_t ticks_por_segundo, struct int_cifras *c)
{
    const struct ng_shared *a = &antes->n, *b = &ahora->n;
    const double ticks = (double)ticks_por_segundo;
    memset(c, 0, sizeof *c);
    c->gpu_ms = c->latencia_ms = -1;
    if (ahora->reloj <= antes->reloj || !ticks_por_segundo)
        return;
    c->segundos = (double)(ahora->reloj - antes->reloj) / ticks;
    c->reales = (double)(b->flips - a->flips) / c->segundos;
    c->interpolados = (double)(b->warp_frames - a->warp_frames) / c->segundos;
    c->copias = (double)(b->real_frames - a->real_frames) / c->segundos;
    c->mezclas = (double)(b->mix_frames - a->mix_frames) / c->segundos;
    c->mostrados = mostrados(a, b, ticks);
    c->escalador = (double)(ahora->escala.calls - antes->escala.calls) / c->segundos;
    c->esperan = (double)(b->flip_status[6] >> 32);
    la_gpu(a, b, ticks, c);
    if (antes->hay_ritmo && ahora->hay_ritmo)
        c->latencia_ms = latencia(&antes->ritmo.latencia, &ahora->ritmo.latencia);
}

void int_acumula(struct int_suma *t, const struct int_cifras *c)
{
    t->segundos += c->segundos, t->medidas++;
    t->reales += c->reales * c->segundos, t->interpolados += c->interpolados * c->segundos;
    t->copias += c->copias * c->segundos, t->mezclas += c->mezclas * c->segundos;
    t->mostrados += c->mostrados * c->segundos;
    t->flojos += c->mostrados < INT_MOSTRADOS_MIN;
    if (c->gpu_ms >= 0) {
        t->gpu_ms += c->gpu_ms, t->con_gpu++;
        t->gpu_max_ms = c->gpu_ms > t->gpu_max_ms ? c->gpu_ms : t->gpu_max_ms;
    }
    if (c->latencia_ms >= 0)
        t->latencia_ms += c->latencia_ms, t->con_latencia++;
}

/* un numero, o nada si no hay medida */
static size_t celda(char *t, size_t n, size_t en, double v)
{
    if (en >= n)
        return en;
    return en + (size_t)(v < 0 ? snprintf(t + en, n - en, ",") : snprintf(t + en, n - en, ",%.3f", v));
}

void int_fila(char *t, size_t n, unsigned segundo, const char *tramo, const struct int_cifras *c, const struct int_muestra *a)
{
    const struct ng_pace_report *r = &a->ritmo.r;
    const struct ng_shared *b = &a->n;
    size_t en = (size_t)snprintf(t, n, "%u,%s,%.2f,%.2f,%.2f,%.2f,%.2f", segundo, tramo, c->reales, c->interpolados, c->copias, c->mezclas,
                                 c->mostrados);
    en = celda(t, n, en, c->gpu_ms);
    for (unsigned i = 0; i < INT_GRUPOS; i++)
        en = celda(t, n, en, c->gpu_ms < 0 ? -1 : c->gpu_grupo_ms[i]);
    en = celda(t, n, en, c->latencia_ms);
    if (en < n)
        snprintf(t + en, n - en, ",%.2f,%.0f,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%" PRIu64 ",%" PRIu64 ",%u", c->escalador,
                 c->esperan, b->grid_vrr, r->state, r->gap_us, r->frame_us, r->even, r->burst, r->dropped, r->refused, r->behind, r->late_max_us,
                 b->copy, b->hdr_on, b->hdr_why, b->ring_full, b->snap_refused, b->scene_cuts, b->scene_stale, a->en_uso >> 20,
                 a->maximo >> 20, a->rechazado);
}
