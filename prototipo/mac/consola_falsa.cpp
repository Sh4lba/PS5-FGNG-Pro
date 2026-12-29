/* consola_falsa.cpp - see consola_falsa.hpp. SPDX-License-Identifier: GPL-3.0-or-later */
#include "consola_falsa.hpp"

#include <pthread.h>
#include <sys/mman.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>

#include "glsl.hpp"

extern "C" {
#include "../enlaces.h"
#include "../ps5/consola.h"
struct consola_api consola;

/* the arrays tools/bin2c.py makes for the console, here filled from the files */
#define SHADER(name) unsigned char name[0x10000]; unsigned name##_len;
SHADER(proto_color) SHADER(proto_vectores) SHADER(proto_snap) SHADER(proto_prep) SHADER(proto_clear) SHADER(proto_keys)
SHADER(proto_write) SHADER(proto_down) SHADER(proto_up) SHADER(proto_holes) SHADER(proto_resolve)
#ifdef PROTOTIPO_VRR
SHADER(proto_snap_medio) SHADER(proto_resolve_atajo) SHADER(proto_carga)
#endif
#undef SHADER
}

#define PASS(name) namespace glsl { namespace name { void run(Env &env, int w, int h); } }
PASS(pass_color)
PASS(pass_vectores)
PASS(pass_snap)
PASS(pass_prep)
PASS(pass_clear)
PASS(pass_keys)
PASS(pass_write)
PASS(pass_down)
PASS(pass_up)
PASS(pass_holes)
PASS(pass_resolve)
#ifdef PROTOTIPO_VRR
PASS(pass_snap_medio)
PASS(pass_resolve_atajo)
#endif

namespace falsa {
namespace {

using Pass = void (*)(glsl::Env &, int, int);
constexpr uint64_t kWindow = 1ull << 32;
constexpr double kNsPerMs = 1e6;
constexpr double kTickNs = 10.0;          /* the GPU's clock: 100 MHz */
constexpr uint64_t kOwnTimeOffsetUs = 7777; /* the display's clock does not start with ours */
constexpr uint64_t kClockStepNs = 5000;   /* a look at the clock takes this long, so a loop that waits moves on */
constexpr double kTimeError = 1e-3;

struct Shader {
    const char *file;
    unsigned char *bytes;
    unsigned *length;
    Pass pass;
};
/* in the order of enum plan_shader */
const Shader kShaders[PLAN_SHADERS] = {
    { "prototipo/color", proto_color, &proto_color_len, glsl::pass_color::run },
    { "prototipo/vectores", proto_vectores, &proto_vectores_len, glsl::pass_vectores::run },
    { "motion/snap", proto_snap, &proto_snap_len, glsl::pass_snap::run },
    { "motion/prep", proto_prep, &proto_prep_len, glsl::pass_prep::run },
    { "motion/clear", proto_clear, &proto_clear_len, glsl::pass_clear::run },
    { "motion/keys", proto_keys, &proto_keys_len, glsl::pass_keys::run },
    { "motion/write", proto_write, &proto_write_len, glsl::pass_write::run },
    { "motion/down", proto_down, &proto_down_len, glsl::pass_down::run },
    { "motion/up", proto_up, &proto_up_len, glsl::pass_up::run },
    { "motion/holes", proto_holes, &proto_holes_len, glsl::pass_holes::run },
    { "motion/resolve", proto_resolve, &proto_resolve_len, glsl::pass_resolve::run },
#ifdef PROTOTIPO_VRR
    { "../../vrr/shaders/snap_medio", proto_snap_medio, &proto_snap_medio_len, glsl::pass_snap_medio::run },
    { "../../vrr/shaders/resolve_atajo", proto_resolve_atajo, &proto_resolve_atajo_len, glsl::pass_resolve_atajo::run },
    { "../../vrr/shaders/carga", proto_carga, &proto_carga_len, nullptr },
#endif
};
#ifdef PROTOTIPO_VRR
bool is_snap(int shader) { return shader == PLAN_SNAP || shader == PLAN_SNAP_HALF; }
bool is_resolve(int shader) { return shader == PLAN_RESOLVE || shader == PLAN_RESOLVE_SHORT; }
#else
bool is_snap(int shader) { return shader == PLAN_SNAP; }
bool is_resolve(int shader) { return shader == PLAN_RESOLVE; }
#endif

struct Dispatch {
    int shader;
    const uint8_t *table;
    int w, h;
};
struct Op {
    enum Kind { Run, Value, Clock, Wait } kind;
    Dispatch run;
    uint64_t at;
    uint32_t value;
    uint64_t when; /* the clock's value */
};
struct Work {
    std::vector<Op> ops;
    uint64_t done_ns;
    std::vector<uint64_t> written; /* pictures */
};
struct Flip {
    uint64_t picture, name, asked_at;
};

struct Console {
    int each = 1;               /* refreshes a picture stays at least (the flip rate, plus one) */
    double shown_at = 0.0;      /* the refresh the picture came with */
    Settings settings;
    State state;
    uint64_t now = 1000000000;
    double last_refresh = 1000000000.0;
    std::deque<Work> works;
    std::deque<Flip> queue;
    int asked = 0; /* flips */
    Flip shown{};
    uint64_t shown_us = 0;
    std::vector<uint64_t> pictures;
    bool registered = false; /* the screen holds the pictures */
    double share = 1.0;
    std::map<uint64_t, double> holds;          /* which moment (1/60 s) is in a picture */
    std::map<uint32_t, double> snap, snap_from; /* ... in a snapshot, and the one its vectors lead back to */
    double vectors = -1.0, vectors_from = -1.0;
    int32_t vectors_w = 0, vectors_h = 0;       /* the size the scene wrote its vectors at */
    std::map<uint32_t, int> snap_shader;        /* which copy filled a snapshot */
    uint32_t chance = 1;
    /* the watcher's thread: it and the prototype take turns, by the made-up clock */
    std::mutex lock;
    std::condition_variable turn;
    bool watcher = false, watching = false;
    uint64_t wake = 0;
    pthread_t watcher_id{};
    void *(*watcher_run)(void *) = nullptr;
    std::jmp_buf out;
};
Console *con;
uint32_t window; /* the upper half of the addresses of this Mac's memory for the GPU */

void fault(const char *format, ...) __attribute__((format(printf, 1, 2)));
void fault(const char *format, ...)
{
    char text[400];
    va_list list;
    va_start(list, format);
    std::vsnprintf(text, sizeof text, format, list);
    va_end(list);
    if (con->state.faults.size() < 20)
        con->state.faults.emplace_back(text);
}

/* --- descriptors, taken apart as the GPU reads them (gpu/ng_gpu_words.c says where each field is) --- */

const ngs_header *header(int shader) { return reinterpret_cast<const ngs_header *>(kShaders[shader].bytes); }

const uint32_t *entry(const Dispatch &d, unsigned binding)
{
    const ngs_binding *const b = ng_shader_binding(header(d.shader), binding);
    if (!b) {
        fault("%s has no binding %u", kShaders[d.shader].file, binding);
        std::abort();
    }
    return reinterpret_cast<const uint32_t *>(d.table + b->offset);
}

uint8_t *buffer(const Dispatch &d, unsigned binding)
{
    const uint32_t *const e = entry(d, binding);
    return reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(e[0] | static_cast<uint64_t>(e[1] & 0xffffu) << 32));
}

struct Image {
    uint64_t address;
    int w, h, pitch;
    bool tiled;
};
Image image(const Dispatch &d, unsigned binding)
{
    const uint32_t *const e = entry(d, binding);
    Image i;
    i.address = (e[0] | static_cast<uint64_t>(e[1] & 0xffu) << 32) << 8;
    i.w = static_cast<int>((e[2] & 0xfffu) << 2 | e[1] >> 30) + 1, i.h = static_cast<int>(e[2] >> 14 & 0x3fffu) + 1;
    i.pitch = e[4] ? static_cast<int>(e[4]) + 1 : i.w;
    i.tiled = (e[3] >> 20 & 0x1fu) == 27u;
    return i;
}

/* --- following the frames --- */

bool same(double a, double b) { return std::fabs(a - b) < kTimeError; }
double moment_of(const float cam[4]) { return static_cast<double>(cam[2]) / ESCENA_SPEED * 60.0; }

void follow(const Dispatch &d)
{
    if (d.shader == PLAN_COLOR || d.shader == PLAN_VECTORS) {
        escena_bloque scene;
        std::memcpy(&scene, buffer(d, 0), sizeof scene);
        if (d.shader == PLAN_COLOR)
            con->holds[image(d, 1).address] = moment_of(scene.cam_now);
        else
            con->vectors = moment_of(scene.cam_now), con->vectors_from = moment_of(scene.cam_before),
            con->vectors_w = scene.render[0], con->vectors_h = scene.render[1];
        return;
    }
#ifdef PROTOTIPO_VRR
    if (d.shader == PLAN_LOAD)
        return;
#endif
    plan_motion block;
    std::memcpy(&block, buffer(d, 0), sizeof block);
    if (is_snap(d.shader))
        con->snap[block.cur] = con->vectors, con->snap_from[block.cur] = con->vectors_from, con->snap_shader[block.cur] = d.shader;
#ifdef PROTOTIPO_VRR /* the optimised passes go together: the field at half the vectors' size, copied by the pass that halves it */
    const int part = is_snap(d.shader) ? (d.shader == PLAN_SNAP_HALF ? 2 : 1) : is_resolve(d.shader) ? (d.shader == PLAN_RESOLVE_SHORT ? 2 : 1) : 0;
    if (part && (block.render[0] * part != con->vectors_w || block.render[1] * part != con->vectors_h))
        fault("%s with a field of %d x %d for vectors of %d x %d", kShaders[d.shader].file, block.render[0], block.render[1], con->vectors_w, con->vectors_h);
    if (is_resolve(d.shader) && (con->snap_shader[block.cur] != con->snap_shader[block.prev] ||
                                 (con->snap_shader[block.cur] == PLAN_SNAP_HALF) != (d.shader == PLAN_RESOLVE_SHORT)))
        fault("%s with the other version's vectors", kShaders[d.shader].file);
#endif
    if (!is_resolve(d.shader))
        return;
    const double older = con->holds[image(d, 1).address], newer = con->holds[image(d, 2).address];
    if (!same(con->snap[block.cur], newer) || !same(con->snap[block.prev], older) || !same(con->snap_from[block.cur], older))
        fault("the vectors are not those of the frames: %.2f and %.2f, vectors of %.2f from %.2f, older %.2f", older, newer,
              con->snap[block.cur], con->snap_from[block.cur], con->snap[block.prev]);
    con->holds[image(d, 6).address] = older + (newer - older) * static_cast<double>(block.t);
}

/* a picture's bytes when nothing is drawn: brighter with time, so the prototype's check has something to compare */
void paint(const Dispatch &d)
{
    if (!con->pictures.empty() || (d.shader != PLAN_COLOR && !is_resolve(d.shader)))
        return;
    const Image i = image(d, d.shader == PLAN_COLOR ? 1 : 6);
    ng_image size;
    ng_image_tiled(&size, NG_FMT_RGBA8, static_cast<uint32_t>(i.w), static_cast<uint32_t>(i.h));
    const double value = con->holds[i.address] * 2.0 + (is_resolve(d.shader) ? 1.0 : 0.0);
    std::memset(reinterpret_cast<void *>(static_cast<uintptr_t>(i.address)), static_cast<int>(value), size.bytes);
}

/* --- running the shaders --- */

using Texels = std::vector<glsl::vec4>;

Texels colours(const Image &i)
{
    Texels out(static_cast<size_t>(i.w) * static_cast<size_t>(i.h));
    const uint8_t *const from = reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(i.address));
    for (int y = 0; y < i.h; y++)
        for (int x = 0; x < i.w; x++) {
            const uint8_t *const p = from + ng_tiled_offset(static_cast<uint32_t>(i.w), static_cast<uint32_t>(x), static_cast<uint32_t>(y));
            out[static_cast<size_t>(y) * static_cast<size_t>(i.w) + static_cast<size_t>(x)] =
                glsl::vec4(static_cast<float>(p[0]) / 255.0f, static_cast<float>(p[1]) / 255.0f, static_cast<float>(p[2]) / 255.0f,
                           static_cast<float>(p[3]) / 255.0f);
        }
    return out;
}

Texels rows(const Image &i, bool pairs)
{
    Texels out(static_cast<size_t>(i.w) * static_cast<size_t>(i.h));
    const uint32_t *const from = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(i.address));
    for (int y = 0; y < i.h; y++)
        for (int x = 0; x < i.w; x++) {
            const uint32_t word = from[y * i.pitch + x];
            const glsl::vec2 two = pairs ? glsl::unpackHalf2x16(word) : glsl::vec2(glsl::uintBitsToFloat(word), 0.0f);
            out[static_cast<size_t>(y) * static_cast<size_t>(i.w) + static_cast<size_t>(x)] = glsl::vec4(two.x, two.y, 0.0f, 1.0f);
        }
    return out;
}

void store(const Image &i, const std::vector<uint8_t> &from)
{
    uint8_t *const to = reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(i.address));
    for (int y = 0; y < i.h; y++)
        for (int x = 0; x < i.w; x++)
            std::memcpy(to + ng_tiled_offset(static_cast<uint32_t>(i.w), static_cast<uint32_t>(x), static_cast<uint32_t>(y)),
                        &from[4 * (static_cast<size_t>(y) * static_cast<size_t>(i.w) + static_cast<size_t>(x))], 4);
}

/* which binding is what: the shaders' own sources, not prototipo/enlaces.c's list */
void execute(const Dispatch &d)
{
    glsl::Env env{};
    Texels one, two;
    std::vector<uint8_t> out;
    Image to{};
    const auto words = [&](unsigned binding) { return reinterpret_cast<uint32_t *>(buffer(d, binding)); };
    const auto draw_into = [&](unsigned binding) {
        to = image(d, binding);
        out.assign(static_cast<size_t>(to.w) * static_cast<size_t>(to.h) * 4, 0);
        env.dst = glsl::image2D{ out.data(), to.w, to.h };
        if (!to.tiled)
            fault("%s draws into a picture that is not tiled", kShaders[d.shader].file);
    };
    const auto sample = [&](unsigned binding, Texels &texels, bool pairs) {
        const Image i = image(d, binding);
        texels = i.tiled ? colours(i) : rows(i, pairs);
        return glsl::sampler2D{ texels.data(), i.w, i.h };
    };
    env.Escena = env.NgMotion = buffer(d, 0);
    env.Escena_size = sizeof(escena_bloque), env.NgMotion_size = sizeof(plan_motion);
    switch (d.shader) {
    case PLAN_COLOR:   draw_into(1); break;
    case PLAN_VECTORS: env.EscMotion = words(2), env.EscDepth = words(3); break;
#ifdef PROTOTIPO_VRR
    case PLAN_LOAD:    return;
    case PLAN_SNAP_HALF:
#endif
    case PLAN_SNAP:    env.motion = sample(1, one, true), env.depth = sample(2, two, false), env.NgSnap = words(3); break;
    case PLAN_PREP:    env.NgKeys = words(1), env.NgField = words(2), env.NgSnap = words(3), env.NgDil = words(4); break;
    case PLAN_CLEAR:   env.NgKeys = words(1), env.NgField = words(2); break;
    case PLAN_KEYS:    env.NgDil = words(1), env.NgKeys = words(2); break;
    case PLAN_WRITE:   env.NgDil = words(1), env.NgKeys = words(2), env.NgField = words(3); break;
    case PLAN_DOWN:
    case PLAN_UP:      env.NgField = words(1); break;
    case PLAN_HOLES:   env.NgSnap = words(1), env.NgKeys = words(2), env.NgField = words(3); break;
#ifdef PROTOTIPO_VRR
    case PLAN_RESOLVE_SHORT:
#endif
    case PLAN_RESOLVE:
        env.older = sample(1, one, false), env.newer = sample(2, two, false);
        env.NgSnap = words(3), env.NgKeys = words(4), env.NgField = words(5);
        draw_into(6);
        env.NgUiBuf = words(7), env.NgUi = buffer(d, 8), env.NgUi_size = sizeof(plan_ui), env.NgUiState = words(9);
        break;
    default: break;
    }
    kShaders[d.shader].pass(env, d.w, d.h); /* whole groups, as the GPU */
    if (!out.empty())
        store(to, out);
}

/* --- the command words --- */

int shader_at(uint64_t code)
{
    for (int i = 0; i < PLAN_SHADERS; i++)
        if (!std::memcmp(reinterpret_cast<const void *>(static_cast<uintptr_t>(code)), kShaders[i].bytes + header(i)->header_bytes,
                         header(i)->code_bytes))
            return i;
    return -1;
}

#ifdef PROTOTIPO_VRR
double cost_ms(const Dispatch &d)
{
    const Settings &s = con->settings;
    const double part = con->vectors_w ? static_cast<double>(d.w) * d.h / (static_cast<double>(con->vectors_w) * con->vectors_h) : 1.0;
    switch (d.shader) {
    case PLAN_COLOR:         return s.scene_ms * con->share;
    case PLAN_VECTORS:       return s.vectors_ms * con->share;
    case PLAN_SNAP:          return s.snap_ms * con->share;
    case PLAN_SNAP_HALF:     return s.snap_ms * con->share;
    case PLAN_HOLES:         return s.field_ms * part * con->share; /* for the whole field */
    case PLAN_RESOLVE:       return s.resolve_ms * con->share;
    case PLAN_RESOLVE_SHORT: return s.short_resolve_ms * con->share;
    case PLAN_LOAD: {
        int32_t turns;
        std::memcpy(&turns, buffer(d, 0) + offsetof(enlace_carga, turns), sizeof turns);
        return turns / s.turns_per_ms;
    }
    default: return 0.0;
    }
}
#else
double cost_ms(const Dispatch &d)
{
    const int shader = d.shader;
    const double passes = shader <= PLAN_VECTORS ? con->settings.scene_ms / 2.0 : con->settings.make_ms / (PLAN_MAX + 1.0);
    return passes * con->share;
}
#endif

Work read_words(const uint32_t *at, uint32_t count)
{
    Work work{};
    std::map<uint32_t, uint32_t> regs;
    const uint32_t *const end = at + count;
    double t = static_cast<double>(con->works.empty() ? con->now : std::max(con->now, con->works.back().done_ns));
    while (at < end) {
        const uint32_t body = (at[0] >> 16 & 0x3fffu) + 1u, code = at[0] >> 8 & 0xffu;
        if (at[0] >> 30 != 3u || at + 1 + body > end) {
            fault("a word that is no packet: %08x", at[0]);
            break;
        }
        const uint64_t address = body >= 4 ? at[3] | static_cast<uint64_t>(at[4]) << 32 : 0;
        if (code == 0x76u) {
            for (uint32_t i = 1; i < body; i++)
                regs[at[1] * 4u + 0xb000u + (i - 1) * 4u] = at[1 + i];
        } else if (code == 0x15u) {
            const uint64_t program = (static_cast<uint64_t>(regs[0xb834]) << 32 | regs[0xb830]) << 8;
            const int shader = shader_at(program);
            if (shader < 0) {
                fault("a dispatch of code that is no shader's");
                break;
            }
            const ngs_header *const h = header(shader);
            const uint64_t table = regs[0xb900 + 4 * h->table_user_word] | static_cast<uint64_t>(window) << 32;
            const Dispatch d{ shader, reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(table)),
                              static_cast<int>(at[1] * h->workgroup[0]), static_cast<int>(at[2] * h->workgroup[1]) };
            if (regs[0xb81c] != h->workgroup[0] || regs[0xb820] != h->workgroup[1])
                fault("%s runs with other groups", kShaders[shader].file);
            if (shader == PLAN_COLOR || is_resolve(shader))
                work.written.push_back(image(d, shader == PLAN_COLOR ? 1 : 6).address);
            t += cost_ms(d) * kNsPerMs;
            work.ops.push_back({ Op::Run, d, 0, 0, 0 });
        } else if (code == 0x49u) {
            const uint32_t data = at[2] >> 29;
            work.ops.push_back({ data == 3u ? Op::Clock : Op::Value, {}, address, at[5], static_cast<uint64_t>(t / kTickNs) });
        } else if (code == 0x93u) {
            work.ops.push_back({ Op::Wait, {}, at[2] | static_cast<uint64_t>(at[3]) << 32, at[4], 0 });
        } else if (code != 0x46u && code != 0x10u) {
            fault("a packet nobody expects: %02x", code);
        }
        at += 1 + body;
    }
    work.done_ns = static_cast<uint64_t>(t);
    return work;
}

void finish(const Work &work)
{
    for (const Op &op : work.ops) {
        void *const at = reinterpret_cast<void *>(static_cast<uintptr_t>(op.at));
        if (op.kind == Op::Run) {
            follow(op.run);
            if (con->settings.run_shaders)
                execute(op.run);
            else
                paint(op.run);
        } else if (op.kind == Op::Value) {
            std::memcpy(at, &op.value, 4);
        } else if (op.kind == Op::Clock) {
            std::memcpy(at, &op.when, 8);
        } else {
            uint64_t fence;
            std::memcpy(&fence, at, 8);
            if (fence < op.value)
                fault("a wait for %u that nothing ends (%llu)", op.value, static_cast<unsigned long long>(fence));
        }
    }
}

/* --- time --- */

/* the next refresh, by what is queued now: with VRR it waits for a picture, up to the longest one (as the PS5 Pro did on
 * 29 December 2026: 47.9 Hz with a range of 48 to 60 and nothing sent) */
bool held(double refresh) { return refresh < con->shown_at + (con->each - 0.5) * con->settings.refresh_ms * kNsPerMs; }
double next_refresh()
{
    const double shortest = con->last_refresh + con->settings.refresh_ms * kNsPerMs;
    if (con->settings.longest_ms <= 0.0 || held(shortest))
        return shortest;
    const double longest = con->last_refresh + con->settings.longest_ms * kNsPerMs;
    return con->queue.empty() ? longest : std::clamp(static_cast<double>(con->queue.front().asked_at), shortest, longest);
}

bool being_written(uint64_t picture)
{
    for (const Work &w : con->works)
        if (std::find(w.written.begin(), w.written.end(), picture) != w.written.end())
            return true;
    return false;
}

/* memory and pictures go back only when the GPU has finished with them */
void gpu_idle(const char *when)
{
    if (!con->works.empty())
        fault("%s while the GPU still works", when);
}

void refresh()
{
    con->last_refresh = next_refresh();
#ifdef PROTOTIPO_VRR
    if (con->settings.stuck_at > 0 && con->state.flips >= con->settings.stuck_at)
        return;
#endif
    if (con->queue.empty() || held(con->last_refresh))
        return;
    con->shown_at = con->last_refresh;
    con->shown = con->queue.front();
    con->queue.pop_front();
    con->shown_us = con->now / 1000u + kOwnTimeOffsetUs;
    con->state.flips++;
    if (being_written(con->shown.picture))
        fault("a picture is shown before the GPU has finished it");
    const double in_it = con->holds[con->shown.picture];
    const double moment = con->settings.moment ? con->settings.moment(con->shown.name) : static_cast<double>(con->shown.name >> 1 & 0xffffffffu);
    if (con->shown.name >> 33 <= 100u && !same(moment, in_it))
        fault("the picture shown as moment %.0f holds %.2f", moment, in_it);
}

/* the GPU's ends and the screen's refreshes up to `to`, each at its time */
void events(uint64_t to)
{
    for (;;) {
        const uint64_t gpu = con->works.empty() ? UINT64_MAX : con->works.front().done_ns, screen = static_cast<uint64_t>(next_refresh());
        const uint64_t next = std::min(gpu, screen);
        if (next > to)
            break;
        con->now = std::max(con->now, next);
        if (gpu <= screen) {
            finish(con->works.front());
            con->works.pop_front();
        } else {
            refresh();
        }
    }
    con->now = std::max(con->now, to);
}

bool on_watcher() { return con->watcher && pthread_equal(pthread_self(), con->watcher_id); }

void advance(uint64_t to)
{
    while (con->watcher && con->wake <= to) {
        events(con->wake);
        std::unique_lock<std::mutex> hold(con->lock);
        con->watching = true;
        con->turn.notify_all();
        con->turn.wait(hold, [] { return !con->watching; });
    }
    events(to);
}

void sleep_until(uint64_t to)
{
    if (!on_watcher()) {
        advance(to);
        return;
    }
    Console *const mine = con; /* `con` may be another by the time it wakes: then this thread waits for good */
    std::unique_lock<std::mutex> hold(mine->lock);
    mine->wake = to;
    mine->watching = false;
    mine->turn.notify_all();
    mine->turn.wait(hold, [mine] { return mine->watching; });
}

void *watcher_main(void *argument)
{
    {
        std::unique_lock<std::mutex> hold(con->lock);
        con->turn.wait(hold, [] { return con->watching; });
    }
    void *const result = con->watcher_run(argument);
    std::unique_lock<std::mutex> hold(con->lock);
    con->watcher = con->watching = false;
    con->turn.notify_all();
    return result;
}

/* --- the libraries --- */

int agc_init(uint32_t version) { return version == 8 ? 0 : -1; }
int no_error() { return 0; }

/* the library's own words are not known here: one packet that does nothing, as long as an acquire */
uint32_t *acquire(void *buffer, uint8_t, uint32_t, uint32_t, uint64_t, uint64_t, uint32_t)
{
    uint32_t **const up = reinterpret_cast<uint32_t **>(buffer) + 2;
    uint32_t *const at = *up;
    std::fill(at, at + 8, 0u);
    at[0] = 0xc0061000u;
    *up = at + 8;
    return at;
}

int submit(void *description)
{
    struct { uint32_t *words; uint32_t count; } what;
    std::memcpy(&what, description, 12);
    con->state.submissions++;
    Work work = read_words(what.words, what.count);
    if (con->state.submissions == con->settings.lost_at)
        work.done_ns = UINT64_MAX;
    if (con->state.submissions == con->settings.slow_at)
        work.done_ns += static_cast<uint64_t>(con->settings.slow_ms * kNsPerMs);
    for (const uint64_t picture : work.written) {
        const bool waits = std::any_of(con->queue.begin(), con->queue.end(), [&](const Flip &f) { return f.picture == picture; });
        if (con->shown.picture == picture || waits)
            fault("a picture on the screen or in the queue is drawn over");
    }
    if (!con->works.empty())
        fault("two frames on the GPU at a time");
    con->works.push_back(work);
    return 0;
}

int video_open(int32_t, int32_t, int32_t, const void *) { return 1; }
int video_close(int32_t)
{
    gpu_idle("the display is closed");
    return 0;
}
int video_rate(int32_t, int32_t rate)
{
#ifdef PROTOTIPO_VRR
    if (rate != 0 && rate != 1)
        return -1;
#else
    if (rate != 0)
        return -1;
#endif
    con->each = rate + 1;
    return 0;
}
void video_attribute(void *, uint64_t format, uint32_t tiling, uint32_t, uint32_t, uint64_t, uint32_t, uint64_t)
{
    if (format != 0x8000000022000000ull || tiling != 0)
        fault("the screen is asked for another format");
}
int video_register(int32_t, int32_t, int32_t, void *list, int32_t count, void *, int32_t, void *)
{
    con->pictures.clear();
    for (int32_t i = 0; i < count; i++)
        con->pictures.push_back(static_cast<const uint64_t *>(list)[4 * i]);
    con->registered = true;
    return 0;
}
int video_unregister(int32_t, int32_t)
{
    con->registered = false;
    return 0;
}
int video_flip(int32_t, int32_t index, uint32_t mode, int64_t name)
{
    if (mode != 1 || index < 0 || static_cast<size_t>(index) >= con->pictures.size())
        fault("a flip to picture %d, mode %u", index, mode);
    if (con->settings.flips_refused_at > 0 && ++con->asked >= con->settings.flips_refused_at)
        return -1;
    if (con->settings.repeats_refused && con->queue.empty() && con->state.flips > 0 &&
        con->shown.picture == con->pictures[static_cast<size_t>(index)] && con->shown.name == static_cast<uint64_t>(name))
        return -1;
    con->queue.push_back({ con->pictures[static_cast<size_t>(index)], static_cast<uint64_t>(name), con->now });
    if (being_written(con->queue.back().picture))
        fault("a flip to a picture the GPU has not finished");
    return 0;
}
int video_pending(int32_t) { return static_cast<int>(con->queue.size()); }
int video_status(int32_t, void *to)
{
    uint64_t *const status = static_cast<uint64_t *>(to);
    status[0] = static_cast<uint64_t>(con->state.flips);
    status[1] = con->settings.own_times ? con->shown_us : 0;
    status[3] = con->settings.blind ? 0 : con->shown.name;
    return 0;
}
int video_vblank(int32_t)
{
    advance(static_cast<uint64_t>(next_refresh()));
    return 0;
}

} // namespace

bool load_shaders(const std::string &folder)
{
    void *const probe = mmap(nullptr, 1u << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    munmap(probe, 1u << 20);
    for (const Shader &s : kShaders) {
        std::ifstream in(folder + "/" + s.file + ".ngs", std::ios::binary);
        const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (bytes.size() < sizeof(ngs_header) || bytes.size() > 0x10000)
            return false;
        std::copy(bytes.begin(), bytes.end(), s.bytes);
        *s.length = static_cast<unsigned>(bytes.size());
    }
    return true;
}

State run(const Settings &settings, const std::function<void()> &body)
{
    std::unique_ptr<Console> own = std::make_unique<Console>();
    Console &console = *own;
    con = &console;
    console.settings = settings;
    consola = { agc_init, acquire, no_error, submit, video_open, video_close, video_rate, video_attribute, video_register,
                video_unregister, video_flip, video_pending, video_status, video_vblank, no_error };
    if (setjmp(console.out) == 0) {
        body();
        gpu_idle("the program ends");
    }
    con = nullptr;
    const State state = console.state;
    if (console.watcher)          /* left behind by a lost GPU: its thread still waits on this console */
        static_cast<void>(own.release());
    return state;
}

} // namespace falsa

/* --- what prototipo/ps5/consola.c gives on the console --- */

using falsa::con;

extern "C" {

void consola_log_open(void) {}
const char *consola_folder(void) { return con->settings.folder.empty() ? CONSOLA_FOLDER : con->settings.folder.c_str(); }

static void say(const char *format, va_list list)
{
    char text[1024];
    std::vsnprintf(text, sizeof text, format, list);
    con->state.log.emplace_back(text);
}
void consola_log(const char *format, ...)
{
    va_list list;
    va_start(list, format);
    say(format, list);
    va_end(list);
}
void consola_note(const char *format, ...)
{
    va_list list;
    va_start(list, format);
    say(format, list);
    va_end(list);
    con->state.notes++;
}
int consola_libraries(void) { return 0; }
int consola_game_open(char title[16])
{
    std::snprintf(title, 16, "%s", con->settings.game ? con->settings.game : "");
    return con->settings.game != nullptr;
}
uint64_t consola_ns(void)
{
    if (!falsa::on_watcher())
        falsa::advance(con->now + falsa::kClockStepNs);
    return con->now;
}
void consola_flush(const void *, size_t) {}
void consola_stay(void)
{
    falsa::gpu_idle("the program stays");
    con->state.stayed++;
    con->state.shown_at_stay = con->registered && con->state.flips > 0;
}
void consola_gpu_lost(const char *where)
{
    con->state.log.emplace_back(where);
    con->state.ended = true;
    std::longjmp(con->out, 1);
}

/* zeroed by the system, inside one window of 4 GiB; the shaders are told that window */
int memoria_take(struct memoria *m, uint64_t bytes)
{
    *m = {};
    if (bytes > con->settings.memory)
        return -1;
    con->state.taken = true;
    con->share = bytes > 300u << 20 ? 1.0 : con->settings.small_share;
    for (int i = 0; i < 8 && !m->base; i++) {
        void *const at = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (at == MAP_FAILED)
            return -1;
        const uint64_t first = reinterpret_cast<uintptr_t>(at);
        if (first / falsa::kWindow == (first + bytes - 1) / falsa::kWindow)
            m->base = static_cast<uint8_t *>(at);
    }
    m->bytes = bytes;
    falsa::window = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m->base) / falsa::kWindow);
    for (const falsa::Shader &s : falsa::kShaders)
        reinterpret_cast<ngs_header *>(s.bytes)->address32_hi = falsa::window;
    return m->base ? 0 : -1;
}
void *memoria_piece(struct memoria *m, uint64_t bytes, uint64_t align)
{
    const uint64_t at = (m->used + align - 1u) & ~(align - 1u);
    if (at > m->bytes || bytes > m->bytes - at)
        return nullptr;
    m->used = at + bytes;
    return m->base + at;
}
void memoria_give_back(struct memoria *m)
{
    if (m->base)
        munmap(m->base, m->bytes);
    m->base = nullptr;
}

/* prototipo/ps5/pantalla.c is compiled with these names for its thread and its pause */
int falsa_thread(pthread_t *id, const pthread_attr_t *, void *(*body)(void *), void *argument)
{
    con->watcher_run = body;
    con->watcher = true;
    con->wake = con->now;
    if (pthread_create(&con->watcher_id, nullptr, falsa::watcher_main, argument) != 0) {
        con->watcher = false;
        return -1;
    }
    *id = con->watcher_id;
    return 0;
}
int falsa_join(pthread_t id, void **result)
{
    while (con->watcher)
        falsa::advance(con->now + 1000000u);
    return pthread_join(id, result);
}
int falsa_usleep(useconds_t us)
{
    double late = 0.0;
    if (con->settings.nap_late_ms > 0.0 && !falsa::on_watcher()) {
        con->chance = con->chance * 1664525u + 1013904223u;
        late = con->settings.nap_late_ms * falsa::kNsPerMs * (con->chance >> 8) / 16777216.0;
    }
    falsa::sleep_until(con->now + static_cast<uint64_t>(us) * 1000u + static_cast<uint64_t>(late));
    return 0;
}

} // extern "C"
