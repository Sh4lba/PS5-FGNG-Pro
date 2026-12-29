/* gpu.c - see gpu.h. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Submission, the acquire at a frame's start and the rule "no answer: end, reuse nothing" follow ps5-opengl
 * (GPL-3.0-or-later); the passes' words are FGNG's (gpu/ng_gpu_words.c).
 */
#include "gpu.h"

#include <emmintrin.h>
#include <stdlib.h>
#include <string.h>

#define SLOTS         2u
#define WORD_COUNT    8192u
#define PIECES_BYTES  0x10000u
#define CODE_ALIGN    0x100u
#define LINE          64u
#define ANSWER_NS     2000000000ull
#define AGC_VERSION   8u
#define ACQUIRE_READS 0x4380u /* drop what the GPU's caches hold of memory the CPU wrote: L2, L1, vector and scalar */
#define ACQUIRE_POLL  0xa0u
#define ACQUIRE_ROOM  32u

/* the shaders as compiled for this GPU, put into the ELF by tools/bin2c.py */
#define SHADER(name) extern const unsigned char name[]; extern const unsigned name##_len;
SHADER(proto_color) SHADER(proto_vectores) SHADER(proto_snap) SHADER(proto_prep) SHADER(proto_clear) SHADER(proto_keys)
SHADER(proto_write) SHADER(proto_down) SHADER(proto_up) SHADER(proto_holes) SHADER(proto_resolve)
#ifdef PROTOTIPO_VRR
SHADER(proto_snap_medio) SHADER(proto_resolve_atajo) SHADER(proto_carga)
#endif

static const struct { const unsigned char *file; const unsigned *bytes; } files[PLAN_SHADERS] = {
    [PLAN_COLOR] = { proto_color, &proto_color_len }, [PLAN_VECTORS] = { proto_vectores, &proto_vectores_len },
    [PLAN_SNAP] = { proto_snap, &proto_snap_len },    [PLAN_PREP] = { proto_prep, &proto_prep_len },
    [PLAN_CLEAR] = { proto_clear, &proto_clear_len }, [PLAN_KEYS] = { proto_keys, &proto_keys_len },
    [PLAN_WRITE] = { proto_write, &proto_write_len }, [PLAN_DOWN] = { proto_down, &proto_down_len },
    [PLAN_UP] = { proto_up, &proto_up_len },          [PLAN_HOLES] = { proto_holes, &proto_holes_len },
    [PLAN_RESOLVE] = { proto_resolve, &proto_resolve_len },
#ifdef PROTOTIPO_VRR
    [PLAN_SNAP_HALF] = { proto_snap_medio, &proto_snap_medio_len },
    [PLAN_RESOLVE_SHORT] = { proto_resolve_atajo, &proto_resolve_atajo_len },
    [PLAN_LOAD] = { proto_carga, &proto_carga_len },
#endif
};

struct command_buffer { /* the library's: words go in at `up` */
    uint32_t *bottom, *top, *up, *down;
    uintptr_t callback;
    void *user;
    uint32_t reserved, padding;
};

struct submission {
    void *words;
    uint32_t count;
    uint8_t flag, padding[3];
};
_Static_assert(sizeof(struct command_buffer) == 56 && sizeof(struct submission) == 16, "the library's records have other sizes");

struct slot {
    uint32_t *words;
    uint8_t *pieces;
    volatile uint32_t *marker;
    uint64_t *stamps; /* at the start, then after each group */
    uint8_t group[GPU_GROUPS];
    uint32_t marks, frame;
    uint64_t submitted_ns;
};

static struct slot slots[SLOTS];
static struct cinta tape;
static struct memoria *memory;
static uint32_t frames, finished;

/* sums for gpu_times. The clock's rate is not known: it is told by our clock between the first frame and the last */
static struct {
    uint64_t ticks[GPU_GROUPS], first_tick, last_tick, first_ns, last_ns;
    uint32_t count[GPU_GROUPS];
} sums;

uint64_t gpu_memory(void)
{
    uint64_t bytes = SLOTS * (WORD_COUNT * 4u + PIECES_BYTES + 4u * LINE) + 0x10000u;
    for (int i = 0; i < PLAN_SHADERS; i++)
        bytes += *files[i].bytes + CODE_ALIGN;
    return bytes;
}

static int shader_place(enum plan_shader which)
{
    struct ngs_header *const shader = malloc(*files[which].bytes); /* aligned, as the array in the ELF need not be */
    if (!shader)
        return -1;
    memcpy(shader, files[which].file, *files[which].bytes);
    const int bad = ng_shader_check(shader, *files[which].bytes);
    uint8_t *const code = bad ? NULL : memoria_piece(memory, shader->code_bytes, CODE_ALIGN);
    if (!code || enlaces_check(shader, which) != 0 || shader->address32_hi != (uint64_t)(uintptr_t)code >> 32) {
        consola_log("GPU: el shader %d no se puede usar (%d)", which, bad);
        free(shader);
        return -1;
    }
    memcpy(code, (const uint8_t *)shader + shader->header_bytes, shader->code_bytes);
    consola_flush(code, shader->code_bytes);
    tape.shaders[which] = shader; /* kept for as long as the process runs */
    tape.code[which] = (uint64_t)(uintptr_t)code;
    return 0;
}

int gpu_start(struct memoria *m)
{
    static int started;
    memory = m;
    memset(&tape, 0, sizeof tape);
    memset(slots, 0, sizeof slots);
    memset(&sums, 0, sizeof sums);
    frames = finished = 0;
    const int result = started ? 0 : consola.agc_init(AGC_VERSION);
    if (result != 0) {
        consola_log("GPU: sceAgcInit devuelve 0x%x", (unsigned)result);
        return -1;
    }
    started = 1;
    for (int i = 0; i < PLAN_SHADERS; i++)
        if (shader_place((enum plan_shader)i) != 0)
            return -1;
    uint64_t *const fence = memoria_piece(m, LINE, LINE);
    for (uint32_t i = 0; i < SLOTS; i++) {
        slots[i].words = memoria_piece(m, WORD_COUNT * 4u, 0x1000u);
        slots[i].pieces = memoria_piece(m, PIECES_BYTES, 0x1000u);
        slots[i].stamps = memoria_piece(m, LINE, LINE);
        slots[i].marker = memoria_piece(m, LINE, LINE);
        if (!fence || !slots[i].words || !slots[i].pieces || !slots[i].stamps || !slots[i].marker)
            return -1;
        *slots[i].marker = 0;
        consola_flush((const void *)slots[i].marker, LINE);
    }
    *fence = 0;
    consola_flush(fence, LINE);
    tape.fence = (uint64_t)(uintptr_t)fence;
    return 0;
}

static void sums_add(const struct slot *s)
{
    consola_flush(s->stamps, LINE);
    _mm_lfence();
    for (uint32_t i = 0; i < s->marks; i++) {
        if (s->stamps[i + 1] < s->stamps[i] || !s->stamps[i])
            return; /* not told */
        sums.ticks[s->group[i]] += s->stamps[i + 1] - s->stamps[i];
        sums.count[s->group[i]]++;
    }
    if (!sums.first_tick)
        sums.first_tick = s->stamps[0], sums.first_ns = s->submitted_ns;
    sums.last_tick = s->stamps[0], sums.last_ns = s->submitted_ns;
}

void gpu_wait(uint32_t frame)
{
    if (frame <= finished)
        return;
    struct slot *const s = &slots[frame % SLOTS];
    const uint64_t limit = consola_ns() + ANSWER_NS;
    for (;;) {
        consola_flush((const void *)s->marker, LINE);
        if (*s->marker == frame)
            break;
        if (consola_ns() > limit)
            consola_gpu_lost("fotograma sin terminar en 2 s");
        for (int i = 0; i < 64; i++)
            _mm_pause();
    }
    finished = frame;
    sums_add(s);
}

#ifdef PROTOTIPO_VRR
_Static_assert((GPU_GROUPS + 1u) * 8u <= LINE, "a frame's stamps are one line");

int gpu_done(uint32_t frame)
{
    if (frame <= finished)
        return 1;
    const volatile uint32_t *const marker = slots[frame % SLOTS].marker;
    consola_flush((const void *)marker, LINE);
    if (*marker != frame)
        return 0;
    gpu_wait(frame);
    return 1;
}

struct gpu_ticks gpu_ticks(uint32_t frame)
{
    struct gpu_ticks t = { 0 };
    const struct slot *const s = &slots[frame % SLOTS];
    if (s->frame != frame || frame > finished)
        return t;
    t.start = s->stamps[0];
    for (uint32_t i = 0; i < s->marks; i++)
        t.end[s->group[i]] = s->stamps[i + 1];
    return t;
}
#endif

void gpu_drain(void)
{
    gpu_wait(frames);
}

/* what the CPU wrote since the last frame is read anew. Nothing of the GPU's is lost: its last frame has written back */
static int acquire(uint32_t **at)
{
    struct command_buffer buffer = { *at, *at + ACQUIRE_ROOM, *at, *at + ACQUIRE_ROOM, 0, NULL, 0, 0 };
    if (!consola.agc_acquire(&buffer, 0, 0, ACQUIRE_READS, (uint64_t)(uintptr_t)memory->base, memory->bytes, ACQUIRE_POLL) ||
        buffer.up <= *at || buffer.up > *at + ACQUIRE_ROOM)
        return -1;
    *at = buffer.up;
    return 0;
}

struct cinta *gpu_begin(void)
{
    gpu_wait(frames);
    struct slot *const s = &slots[++frames % SLOTS];
    s->frame = frames, s->marks = 0;
    memset(s->stamps, 0, LINE);
    consola_flush(s->stamps, LINE);
    tape.words = (struct ng_words){ s->words, s->words + WORD_COUNT, 0 };
    tape.cpu = s->pieces, tape.gpu = (uint64_t)(uintptr_t)s->pieces;
    tape.used = 0, tape.size = PIECES_BYTES, tape.passes = 0;
    tape.bad = acquire(&tape.words.at) != 0;
    if (tape.bad)
        consola_log("GPU: sceAgcDcbAcquireMem no escribe sus ordenes");
    ng_emit_stamp(&tape.words, (uint64_t)(uintptr_t)s->stamps);
    return &tape;
}

void gpu_mark(struct cinta *c, enum gpu_group group)
{
    struct slot *const s = &slots[frames % SLOTS];
    if (s->marks == GPU_GROUPS)
        return;
    s->group[s->marks++] = (uint8_t)group;
    ng_emit_stamp(&c->words, (uint64_t)(uintptr_t)(s->stamps + s->marks));
}

uint32_t gpu_end(struct cinta *c)
{
    struct slot *const s = &slots[frames % SLOTS];
    ng_emit_done(&c->words, (uint64_t)(uintptr_t)s->marker, s->frame);
    if (c->bad || c->words.overflow) {
        /* nothing was submitted, so nothing of it runs: an ordinary end is safe */
        consola_note("Prototipo FGNG: no se pueden escribir las ordenes de un fotograma%s. Se cierra.",
                     c->words.overflow ? " (no caben)" : "");
        exit(2);
    }
    struct submission submission = { s->words, (uint32_t)(c->words.at - s->words), 0, { 0 } };
    consola_flush(s->words, submission.count * 4u);
    consola_flush(s->pieces, c->used);
    s->submitted_ns = consola_ns();
    const int result = consola.submit(&submission);
    if (result != 0) {
        consola_log("GPU: sceAgcDriverSubmitDcb devuelve 0x%x", (unsigned)result);
        consola_gpu_lost("envio rechazado");
    }
    const int suspend = consola.agc_suspend_point();
    if (suspend != 0) {
        consola_log("GPU: sceAgcSuspendPoint devuelve 0x%x", (unsigned)suspend);
        consola_gpu_lost("fin de envio rechazado");
    }
    return s->frame;
}

void gpu_times(double ms[GPU_GROUPS])
{
    const double ticks = (double)(sums.last_tick - sums.first_tick), span = (double)(sums.last_ns - sums.first_ns) / 1e6;
    for (int i = 0; i < GPU_GROUPS; i++)
        ms[i] = sums.count[i] && ticks > 0.0 ? (double)sums.ticks[i] / sums.count[i] * span / ticks : 0.0;
    memset(&sums, 0, sizeof sums);
}
