/* prototipo_ps5_test.c - the console prototype's pure parts on the PC: the words of a whole frame from the compiled
 * shaders (prototipo/enlaces.c) and the count of real, generated and shown frames (prototipo/cuenta.c).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   prototipo_ps5_test <build>/release/shaders      reads the .ngs files the console's ELF carries
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../prototipo/cuenta.h"
#include "../../prototipo/enlaces.h"
#include "../../prototipo/titulo.h"

static int fails;
#define CHECK(good, ...) \
    do { \
        if (!(good)) { \
            printf("FAILED line %d: ", __LINE__); \
            printf(__VA_ARGS__); \
            printf("\n"); \
            fails++; \
        } \
    } while (0)

static const char *const files[PLAN_SHADERS] = {
    [PLAN_COLOR] = "prototipo/color", [PLAN_VECTORS] = "prototipo/vectores", [PLAN_SNAP] = "motion/snap",
    [PLAN_PREP] = "motion/prep", [PLAN_CLEAR] = "motion/clear", [PLAN_KEYS] = "motion/keys", [PLAN_WRITE] = "motion/write",
    [PLAN_DOWN] = "motion/down", [PLAN_UP] = "motion/up", [PLAN_HOLES] = "motion/holes", [PLAN_RESOLVE] = "motion/resolve",
};

static struct ngs_header *load(const char *folder, const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.ngs", folder, name);
    FILE *f = fopen(path, "rb");
    if (!f) {
        printf("FAILED: %s is not there\n", path);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    void *p = malloc((size_t)n);
    if (!p || fread(p, 1, (size_t)n, f) != (size_t)n || ng_shader_check(p, (uint32_t)n) != 0) {
        printf("FAILED: %s is not a shader file\n", path);
        exit(1);
    }
    fclose(f);
    return p;
}

#define ARENA (64u * 1024u)
#define GPU   0x240000000ull
#define FENCE 0x250000000ull

static uint32_t words[8192];
static uint8_t arena[ARENA];

static struct cinta tape(struct ngs_header *const shaders[PLAN_SHADERS], uint32_t word_count, uint32_t size)
{
    struct cinta c = { .words = { words, words + word_count, 0 }, .cpu = arena, .gpu = GPU, .size = size, .fence = FENCE };
    for (int i = 0; i < PLAN_SHADERS; i++)
        c.shaders[i] = shaders[i], c.code[i] = 0x260000000ull + (uint64_t)i * 0x10000u;
    return c;
}

static struct enlaces resources(const struct plan_sizes *s)
{
    struct enlaces r;
    memset(&r, 0, sizeof r);
    ng_image_linear(&r.motion, NG_FMT_RG16F, (uint32_t)s->rw, (uint32_t)s->rh), r.motion.address = 0x270000000ull;
    ng_image_linear(&r.depth, NG_FMT_R32F, (uint32_t)s->rw, (uint32_t)s->rh), r.depth.address = 0x271000000ull;
    struct ng_image *const shown[3] = { &r.older, &r.newer, &r.dst };
    for (int i = 0; i < 3; i++)
        ng_image_tiled(shown[i], NG_FMT_RGBA8, (uint32_t)s->w, (uint32_t)s->h), shown[i]->address = 0x280000000ull + (uint64_t)i * 0x2000000u;
    r.snap = (struct enlace_buffer){ 0x290000000ull, s->snap }, r.dilated = (struct enlace_buffer){ 0x298000000ull, s->dilated };
    r.keys = (struct enlace_buffer){ 0x2a0000000ull, s->keys }, r.field = (struct enlace_buffer){ 0x2a8000000ull, s->field };
    r.ui_buffer = (struct enlace_buffer){ 0x2b0000000ull, s->ui_buffer };
    r.ui_state = (struct enlace_buffer){ 0x2b8000000ull, s->ui_state };
    return r;
}

static void frame(struct cinta *c, const struct plan_sizes *s, const struct enlaces *r)
{
    const struct escena_bloque scene = escena_en(1.0, 0.9, s->w, s->h, s->rw, s->rh, r->motion.pitch, 30, 60);
    const struct plan_ui ui = plan_ui_block(s);
    struct plan_pass list[PLAN_MAX], snap;
    cinta_scene(c, PLAN_COLOR, &scene, r);
    cinta_scene(c, PLAN_VECTORS, &scene, r);
    plan_snap(&snap, s, 1);
    cinta_pass(c, &snap, &ui, r);
    const int n = plan_frame(list, s, 0, 1, 0.5f, 1);
    for (int i = 0; i < n; i++)
        cinta_pass(c, &list[i], &ui, r);
}

/* the dispatches in the words: PACKET3 DISPATCH_DIRECT, 0x15 */
static uint32_t dispatches(const uint32_t *at, const uint32_t *end, uint32_t *last_x, uint32_t *last_y)
{
    uint32_t n = 0;
    while (at < end) {
        const uint32_t body = (at[0] >> 16 & 0x3fffu) + 1u;
        CHECK(at[0] >> 30 == 3u && at + 1 + body <= end, "word %ld is no packet header", (long)(at - words));
        if (at[0] >> 30 != 3u)
            return n;
        if ((at[0] >> 8 & 0xffu) == 0x15u)
            n++, *last_x = at[1], *last_y = at[2];
        at += 1 + body;
    }
    return n;
}

static void test_words(const char *folder)
{
    struct ngs_header *shaders[PLAN_SHADERS];
    for (int i = 0; i < PLAN_SHADERS; i++) {
        shaders[i] = load(folder, files[i]);
        CHECK(enlaces_check(shaders[i], (enum plan_shader)i) == 0, "%s asks for a binding the prototype does not give", files[i]);
        CHECK(shaders[i]->address32_hi == 2u, "%s wants its tables at %x_00000000", files[i], shaders[i]->address32_hi);
    }
    CHECK(enlaces_check(shaders[PLAN_RESOLVE], PLAN_COLOR) != 0, "the resolve is taken for the scene");

    struct plan_sizes s;
    CHECK(plan_layout(&s, 3840, 2160, 2560, 1440) == 0, "4K is not taken");
    const struct enlaces r = resources(&s);
    CHECK(r.motion.pitch == r.depth.pitch, "motion and depth have rows of different lengths");
    CHECK(sizeof(struct escena_bloque) == 112u, "the scene's block has gaps: %zu bytes", sizeof(struct escena_bloque));
    struct cinta c = tape(shaders, 8192, ARENA);
    frame(&c, &s, &r);
    uint32_t x = 0, y = 0;
    CHECK(!c.bad && c.passes == 3u + PLAN_MAX, "a frame: %u passes, bad %d", c.passes, c.bad);
    CHECK(dispatches(words, c.words.at, &x, &y) == c.passes, "a dispatch for each pass");
    const uint32_t *const group = shaders[PLAN_RESOLVE]->workgroup;
    CHECK(x == (3840u + group[0] - 1u) / group[0] && y == (2160u + group[1] - 1u) / group[1], "the last pass draws %u x %u groups", x, y);
    printf("      a 4K frame: %u passes, %ld words, %u bytes of blocks and tables\n", c.passes, (long)(c.words.at - words), c.used);

    struct cinta small = tape(shaders, 8192, 4096);
    frame(&small, &s, &r);
    CHECK(small.bad && small.used <= 4096u, "blocks past the end of their memory are not told");
    struct cinta brief = tape(shaders, 300, ARENA);
    frame(&brief, &s, &r);
    CHECK(brief.bad && brief.words.at <= words + 300, "words past the end of their memory are not told");
    for (int i = 0; i < PLAN_SHADERS; i++)
        free(shaders[i]);
}

#define REFRESH 16683333.0

static int near(double a, double b, double by) { return fabs(a - b) <= by; }

static void test_count(void)
{
    static struct cuenta_vista v[600];
    struct cuenta c;
    /* 30 to 60: a picture every refresh, one of two generated */
    for (uint32_t i = 0; i < 600; i++)
        v[i] = (struct cuenta_vista){ .ns = (uint64_t)(i * REFRESH) + 1000u, .momento = i + 1u, .generado = i % 2u };
    CHECK(cuenta_hacer(&c, v, 600, REFRESH, 1) == 0, "600 pictures are not counted");
    CHECK(near(c.mostrados, 59.94, 0.05) && near(c.reales, 29.97, 0.1) && near(c.generados, 29.97, 0.1),
          "30 to 60: %.2f shown, %.2f real, %.2f generated", c.mostrados, c.reales, c.generados);
    CHECK(c.tarde == 0 && c.desorden == 0 && c.holds[0] == 599 && c.desvio_ms < 0.01, "an even run is called uneven");
    /* 30 shown twice each: 30 shown, not 60 */
    for (uint32_t i = 0; i < 300; i++)
        v[i] = (struct cuenta_vista){ .ns = (uint64_t)(i * 2 * REFRESH) + 1000u, .momento = 2u * i + 1u };
    CHECK(cuenta_hacer(&c, v, 300, REFRESH, 2) == 0 && near(c.mostrados, 29.97, 0.05) && c.generados == 0.0 && c.tarde == 0 &&
              c.holds[1] == 299,
          "30 without generation: %.2f shown", c.mostrados);
    /* one held too long, and one out of order */
    for (uint32_t i = 0; i < 100; i++)
        v[i] = (struct cuenta_vista){ .ns = (uint64_t)((i + (i >= 50)) * REFRESH) + 1000u,
                                      .momento = i == 70 ? 5u : i + 1u, .generado = i % 2u };
    CHECK(cuenta_hacer(&c, v, 100, REFRESH, 1) == 0 && c.tarde == 1 && c.holds[1] == 1 && c.desorden == 1,
          "late %u, out of order %u", c.tarde, c.desorden);
    CHECK(cuenta_hacer(&c, v, 2, REFRESH, 1) == -1 && cuenta_hacer(&c, v, 100, 0.0, 1) == -1, "too little is counted");
}

/* samples of three stretches; the middle one's frames start 2 refreshes before they are seen */
static void test_stretch(void)
{
    enum { N = 90, EACH = 30 };
    struct cuenta_muestra m[N];
    struct cuenta_vista v[N];
    uint64_t starts[64] = { 0 };
    for (uint32_t i = 0; i < N; i++) {
        const uint64_t ns = 5000000000u + (uint64_t)(i * REFRESH);
        m[i] = (struct cuenta_muestra){ ns + i % 3u * 700000u, ns / 1000u + 77u, cuenta_nombre(i / EACH, i % EACH + 1u, i % 2u) };
        if (i / EACH == 1 && i % 2u == 0)
            starts[i % EACH + 1u] = m[i].ns - 2u * (uint64_t)REFRESH;
    }
    int own = 0;
    struct cuenta c;
    uint32_t n = cuenta_tramo(v, N, m, N, 1, &own);
    CHECK(n == EACH && own == 1 && v[0].momento == 1 && v[1].generado == 1 && v[29].momento == 30, "a stretch: %u pictures, own %d", n, own);
    CHECK(cuenta_hacer(&c, v, n, REFRESH, 1) == 0 && c.desvio_ms < 0.01, "the display's own times are not used: %.3f ms", c.desvio_ms);
    CHECK(near(cuenta_espera(v, n, starts, 64), 33.37, 0.01), "two refreshes of wait: %.2f ms", cuenta_espera(v, n, starts, 64));
    CHECK(cuenta_espera(v, n, starts, 1) == -1.0, "a wait out of nothing");
    m[40].own_us = 0;
    n = cuenta_tramo(v, N, m, N, 1, &own);
    CHECK(n == EACH && own == 0 && v[3].ns == m[33].ns, "a missing own time is not told");
    CHECK(cuenta_tramo(v, N, m, N, 7, &own) == 0 && own == 0 && cuenta_tramo(v, 4, m, N, 0, &own) == 4, "the bounds of a stretch");
}

static uint64_t padded(uint32_t w, uint32_t x, uint32_t y) { return ((uint64_t)y * (w + 1u) + x) * 4u; }

static void test_psnr(void)
{
    /* 8 x 4 pixels and a ninth column of padding that is not on the screen */
    enum { W = 8, H = 4, ALL = (W + 1) * H * 4 };
    uint8_t a[ALL], b[ALL];
    memset(a, 100, sizeof a), memset(b, 100, sizeof b);
    CHECK(cuenta_psnr(a, b, W, H, 1, padded) == 99.0, "the same picture differs");
    for (int i = 0; i < ALL; i += 4)
        a[i] = a[i + 1] = a[i + 2] = 110;
    CHECK(near(cuenta_psnr(a, b, W, H, 1, padded), 28.13, 0.01), "10 off everywhere: %.2f dB", cuenta_psnr(a, b, W, H, 1, padded));
    CHECK(near(cuenta_psnr(a, b, W, H, 3, padded), 28.13, 0.01), "10 off, every third pixel");
    for (uint32_t y = 0; y < H; y++)
        memset(a + padded(W, W, y), 0, 4); /* the padding is no picture */
    CHECK(near(cuenta_psnr(a, b, W, H, 1, padded), 28.13, 0.01), "the padding counts");
    b[3] = 255, a[0] = 0; /* the HUD does not count */
    CHECK(near(cuenta_psnr(a, b, W, H, 1, padded), 28.13, 0.01), "the HUD counts");
    memset(b, 255, sizeof b);
    CHECK(cuenta_psnr(a, b, W, H, 1, padded) == 0.0, "nothing to compare is told as good");
}

/* the title in the system's record, wherever this firmware keeps it */
static void test_title(void)
{
    char record[96], title[TITULO_BYTES];
    int found = 0;
    for (size_t at = 0; at + TITULO_LETRAS <= sizeof record; at++) {
        memset(record, 0, sizeof record);
        memcpy(record + at, "PPSA01547", TITULO_LETRAS);
        found += titulo_de(record, sizeof record, title) == 1 && !strcmp(title, "PPSA01547");
    }
    CHECK(found == 88, "the title is found at %d of 88 places", found);
    memset(record, 0, sizeof record);
    CHECK(titulo_de(record, sizeof record, title) == 0 && title[0] == 0, "a title out of nothing");
    memcpy(record + 20, "FAKE00000", 9);
    CHECK(titulo_de(record, sizeof record, title) == 0, "the homebrew launcher is taken for a game");
    memcpy(record + 40, "PPSA0154", 8);
    CHECK(titulo_de(record, sizeof record, title) == 0, "a title cut short is taken for one");
    memcpy(record + sizeof record - 8, "CUSA0000", 8); /* would run past the end */
    CHECK(titulo_de(record, sizeof record, title) == 0, "read past the record");
    memcpy(record + 60, "CUSA00419", 9);
    CHECK(titulo_de(record, sizeof record, title) == 1 && !strcmp(title, "CUSA00419"), "a PS4 title is not found");
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        printf("usage: prototipo_ps5_test <shaders folder>\n");
        return 2;
    }
    test_words(argv[1]);
    test_count();
    test_stretch();
    test_psnr();
    test_title();
    if (fails)
        printf("prototipo_ps5_test: %d failed\n", fails);
    else
        printf("ok prototipo_ps5_test\n");
    return fails ? 1 : 0;
}
