/* medir.cpp - FGNG's MOTION passes on the prototype's scene, on the Mac: how close is an added frame to the real one?
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 30 to 60: the scene is drawn at the times of two game frames, 1/30 s apart, and at the time half way. FGNG's passes
 * (their GLSL as C++, tools/glsl2cpp.py) make the frame half way from the two alone, in the order prototipo/plan.c
 * gives, which is also what the console's prototype runs. The drawn one is the reference. Compared with it: FGNG's
 * frame, the two frames mixed, and the older frame shown again (what a 60 Hz screen does with 30 a second).
 * Not measured here: the console's compiler, its precision, its speed.
 *
 *   medir medir <w> <h> <rw> <rh> <first> <count> [step]   one CSV line a pair
 *   medir movimiento <w> <h> <rw> <rh> <first> <count> <step> <speed %> <turn deg/s> [fps]   the same, moving faster: the
 *                                                          street at so many times 61 km/h, the camera turning as well
 *   medir calidad     the arguments of movimiento, fps too: also the share of the picture that is plainly wrong
 *   medir video <w> <h> <rw> <rh> <first> <count> <out>    raw RGB, 60 frames a second: left 30 shown twice, right 30 to 60
 *   medir foto  <w> <h> <rw> <rh> <pair> <folder>          the pictures of one pair as PPM
 *   medir prueba                                           the checks (make test-prototipo)
 */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "glsl.hpp"
#include "../escena.h"
#include "../plan.h"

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

namespace {

using Picture = std::vector<uint8_t>; /* rgba8 */
using Pass = void (*)(glsl::Env &, int, int);

/* in the order of enum plan_shader */
constexpr Pass kPasses[PLAN_SHADERS] = {
    glsl::pass_color::run, glsl::pass_vectores::run, glsl::pass_snap::run, glsl::pass_prep::run, glsl::pass_clear::run,
    glsl::pass_keys::run, glsl::pass_write::run, glsl::pass_down::run, glsl::pass_up::run, glsl::pass_holes::run,
    glsl::pass_resolve::run,
};
double game_fps = 30.0; /* of the real frames: 28 where the game does not keep 30 */
/* how much faster than the console's scene it all moves. The turn passes through the scene's own direction half way
 * between the two frames, so that at any speed the picture in the middle looks at the same place */
struct Movement { double speed = 1.0, turn = 0.0; /* radians a second */ double centre = 0.0; /* in frames */ } movement;
constexpr float kMiddle = 0.5f;
constexpr double kSame = 99.0; /* dB written for two pictures without a difference */

struct Size { int w, h, rw, rh; };

void turn(float *direction, double frame)
{
    if (movement.turn == 0.0)
        return;
    const double by = movement.turn * (frame - movement.centre) / game_fps, s = direction[0], c = direction[1];
    direction[0] = static_cast<float>(s * std::cos(by) + c * std::sin(by));
    direction[1] = static_cast<float>(c * std::cos(by) - s * std::sin(by));
}

/* the scene at a game frame's time, or between two (20.5) */
escena_bloque scene_at(double frame, Size size)
{
    const double fps = game_fps / movement.speed;
    /* at another rate the frame half way still shows the moment it shows at 30, so both look at the same place */
    const double same = game_fps == 30.0 ? 0.0 : movement.centre * (movement.speed / 30.0 - 1.0 / fps);
    escena_bloque b = escena_en(frame / fps + same, (frame - 1.0) / fps + same, size.w, size.h, size.rw, size.rh,
                                static_cast<uint32_t>(size.rw), 30, 60);
    turn(&b.turn[0], frame), turn(&b.turn[2], frame - 1.0);
    return b;
}


/* what is wrong with the vectors on purpose, for the checks: a generator that uses them must do worse */
enum class Vectors { Right, Zero, Reversed };

class Generator {
public:
    explicit Generator(Size size) : size_(size)
    {
        if (plan_layout(&sizes_, size.w, size.h, size.rw, size.rh) != 0) {
            std::fprintf(stderr, "medir: %d x %d from %d x %d is not taken\n", size.w, size.h, size.rw, size.rh);
            std::exit(2);
        }
        snap_.resize(sizes_.snap), dilated_.resize(sizes_.dilated), keys_.resize(sizes_.keys), field_.resize(sizes_.field);
        ui_buffer_.resize(sizes_.ui_buffer), ui_state_.resize(sizes_.ui_state);
        motion_.resize(sizes_.keys), depth_.resize(sizes_.keys);
        env_.NgSnap = snap_.data(), env_.NgDil = dilated_.data(), env_.NgKeys = keys_.data(), env_.NgField = field_.data();
        env_.NgUiBuf = ui_buffer_.data(), env_.NgUiState = ui_state_.data();
        env_.EscMotion = motion_.data(), env_.EscDepth = depth_.data();
        ui_ = plan_ui_block(&sizes_);
        env_.NgUi = &ui_, env_.NgUi_size = sizeof ui_;
    }

    /* the scene at a game frame's time, or between two (20.5) */
    Picture draw(double frame)
    {
        place(frame);
        Picture out(static_cast<size_t>(size_.w) * static_cast<size_t>(size_.h) * 4);
        env_.dst = glsl::image2D{ out.data(), size_.w, size_.h };
        run(PLAN_COLOR, size_.w, size_.h);
        return out;
    }

    /* a game frame's motion and depth into its snapshot slot */
    void snapshot(int frame, Vectors how = Vectors::Right)
    {
        place(frame);
        run(PLAN_VECTORS, size_.rw, size_.rh);
        const float sign = how == Vectors::Right ? 1.0f : how == Vectors::Zero ? 0.0f : -1.0f;
        std::vector<glsl::vec4> motion(motion_.size()), depth(depth_.size());
        for (size_t i = 0; i < motion_.size(); i++) {
            const glsl::vec2 m = glsl::unpackHalf2x16(motion_[i]);
            const float factor = m.x <= -9999.0f ? 1.0f : sign; /* the mark "no vector" stays one */
            motion[i] = glsl::vec4(m.x * factor, m.y * factor, 0.0f, 1.0f);
            depth[i] = glsl::vec4(glsl::uintBitsToFloat(depth_[i]), 0.0f, 0.0f, 1.0f);
        }
        env_.motion = glsl::sampler2D{ motion.data(), size_.rw, size_.rh };
        env_.depth = glsl::sampler2D{ depth.data(), size_.rw, size_.rh };
        plan_pass pass;
        plan_snap(&pass, &sizes_, slot(frame));
        run(pass);
        env_.motion = env_.depth = glsl::sampler2D{};
    }

    /* the frame at t between game frames newer - 1 (a) and newer (b), whose snapshots are taken */
    Picture between(int newer, const Picture &a, const Picture &b, float t)
    {
        const std::vector<glsl::vec4> older = texels(a), newest = texels(b);
        env_.older = glsl::sampler2D{ older.data(), size_.w, size_.h };
        env_.newer = glsl::sampler2D{ newest.data(), size_.w, size_.h };
        Picture out(a.size());
        env_.dst = glsl::image2D{ out.data(), size_.w, size_.h };
        plan_pass list[PLAN_MAX];
        const int n = plan_frame(list, &sizes_, slot(newer - 1), slot(newer), t, 1);
        for (int i = 0; i < n; i++)
            run(list[i]);
        env_.older = env_.newer = glsl::sampler2D{};
        return out;
    }

private:
    static uint32_t slot(int frame) { return static_cast<uint32_t>(frame % PLAN_SLOTS); }

    static std::vector<glsl::vec4> texels(const Picture &p)
    {
        std::vector<glsl::vec4> out(p.size() / 4);
        for (size_t i = 0; i < out.size(); i++)
            out[i] = glsl::vec4(static_cast<float>(p[4 * i]) / 255.0f, static_cast<float>(p[4 * i + 1]) / 255.0f,
                                static_cast<float>(p[4 * i + 2]) / 255.0f, static_cast<float>(p[4 * i + 3]) / 255.0f);
        return out;
    }

    void place(double frame)
    {
        scene_ = scene_at(frame, size_);
        env_.Escena = &scene_, env_.Escena_size = sizeof scene_;
    }

    void run(plan_shader shader, int w, int h) { kPasses[shader](env_, w, h); }
    void run(const plan_pass &pass)
    {
        env_.NgMotion = &pass.block, env_.NgMotion_size = sizeof pass.block;
        run(pass.shader, pass.width, pass.height);
    }

    Size size_;
    plan_sizes sizes_{};
    glsl::Env env_{};
    escena_bloque scene_{};
    plan_ui ui_{};
    std::vector<uint32_t> snap_, dilated_, keys_, field_, ui_buffer_, ui_state_, motion_, depth_;
};

Picture mixed(const Picture &a, const Picture &b)
{
    Picture out(a.size());
    for (size_t i = 0; i < a.size(); i++)
        out[i] = static_cast<uint8_t>((a[i] + b[i] + 1) / 2);
    return out;
}

/* peak signal to noise of the colours, in dB. The HUD (alpha 255 in the reference) is left out: it stands still */
double psnr(const Picture &x, const Picture &truth)
{
    double sum = 0.0;
    size_t n = 0;
    for (size_t i = 0; i < truth.size(); i += 4) {
        if (truth[i + 3] == 255)
            continue;
        for (size_t c = 0; c < 3; c++) {
            const double d = static_cast<double>(x[i + c]) - truth[i + c];
            sum += d * d;
        }
        n += 3;
    }
    return sum == 0.0 ? kSame : 10.0 * std::log10(255.0 * 255.0 * static_cast<double>(n) / sum);
}

/* structural similarity of the light: windows of 8 x 8 every 4 pixels, their mean (1 = the same) */
double ssim(const Picture &x, const Picture &truth, Size size)
{
    const auto light = [&size](const Picture &p, int px, int py) {
        const uint8_t *c = &p[(static_cast<size_t>(py) * static_cast<size_t>(size.w) + static_cast<size_t>(px)) * 4];
        return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
    };
    constexpr double c1 = 6.5025, c2 = 58.5225, n = 64.0;
    double sum = 0.0;
    int windows = 0;
    for (int y = 0; y + 8 <= size.h; y += 4)
        for (int px = 0; px + 8 <= size.w; px += 4, windows++) {
            double a = 0.0, b = 0.0, aa = 0.0, bb = 0.0, ab = 0.0;
            for (int j = 0; j < 64; j++) {
                const double u = light(x, px + j % 8, y + j / 8), v = light(truth, px + j % 8, y + j / 8);
                a += u, b += v, aa += u * u, bb += v * v, ab += u * v;
            }
            a /= n, b /= n;
            sum += (2.0 * a * b + c1) * (2.0 * (ab / n - a * b) + c2) /
                   ((a * a + b * b + c1) * (aa / n - a * a + bb / n - b * b + c2));
        }
    return sum / windows;
}

/* pixels of the HUD whose colour is not the reference's */
int hud_wrong(const Picture &x, const Picture &truth)
{
    int n = 0;
    for (size_t i = 0; i < truth.size(); i += 4) {
        bool off = false;
        for (size_t c = 0; c < 3; c++)
            off = off || std::abs(x[i + c] - truth[i + c]) > 1;
        n += truth[i + 3] == 255 && off;
    }
    return n;
}

/* the share of the picture that is plainly wrong, in %: squares of 32 x 32 whose colours are under `bad_db` */
double wrong_part(const Picture &x, const Picture &truth, Size size)
{
    constexpr int side = 32;
    constexpr double bad_db = 20.0;
    const double limit = 255.0 * 255.0 / std::pow(10.0, bad_db / 10.0);
    int bad = 0, all = 0;
    for (int y = 0; y + side <= size.h; y += side)
        for (int px = 0; px + side <= size.w; px += side, all++) {
            double sum = 0.0;
            for (int j = 0; j < side * side; j++)
                for (size_t c = 0; c < 3; c++) {
                    const size_t at = (static_cast<size_t>(y + j / side) * static_cast<size_t>(size.w) + static_cast<size_t>(px + j % side)) * 4 + c;
                    const double d = static_cast<double>(x[at]) - truth[at];
                    sum += d * d;
                }
            bad += sum / (3.0 * side * side) > limit;
        }
    return 100.0 * bad / all;
}

struct Scores { double fgng, mix, repeat, fgng_ssim, mix_ssim, repeat_ssim; int hud; };
struct Pair { Picture a, b, truth, made, mix; };

Pair make_pair_of(Size size, int newer, Vectors how = Vectors::Right)
{
    movement.centre = newer - 0.5;
    Generator g(size);
    Pair p{ g.draw(newer - 1), g.draw(newer), g.draw(newer - 0.5), {}, {} };
    g.snapshot(newer - 1, how), g.snapshot(newer, how);
    p.made = g.between(newer, p.a, p.b, kMiddle), p.mix = mixed(p.a, p.b);
    return p;
}

Scores score(const Pair &p, Size size)
{
    return { psnr(p.made, p.truth), psnr(p.mix, p.truth), psnr(p.a, p.truth), ssim(p.made, p.truth, size),
             ssim(p.mix, p.truth, size), ssim(p.a, p.truth, size), hud_wrong(p.made, p.truth) };
}

int do_measure(Size size, int first, int count, int step)
{
    for (int i = 0; i < count; i++) {
        const int n = first + i * step;
        const Scores s = score(make_pair_of(size, n), size);
        std::printf("%dx%d,%dx%d,%d,%.2f,%.2f,%.2f,%.4f,%.4f,%.4f,%d\n", size.w, size.h, size.rw, size.rh, n, s.fgng, s.mix,
                    s.repeat, s.fgng_ssim, s.mix_ssim, s.repeat_ssim, s.hud);
        std::fflush(stdout);
    }
    return 0;
}

/* as do_measure, with the share of the picture that is plainly wrong: FGNG's, the mix's, the older frame's */
int do_quality(Size size, int first, int count, int step)
{
    for (int i = 0; i < count; i++) {
        const int n = first + i * step;
        const Pair p = make_pair_of(size, n);
        const Scores s = score(p, size);
        std::printf("%d,%.2f,%.2f,%.2f,%.4f,%.4f,%.4f,%.2f,%.2f,%.2f,%d\n", n, s.fgng, s.mix, s.repeat, s.fgng_ssim, s.mix_ssim,
                    s.repeat_ssim, wrong_part(p.made, p.truth, size), wrong_part(p.mix, p.truth, size), wrong_part(p.a, p.truth, size), s.hud);
        std::fflush(stdout);
    }
    return 0;
}

bool write_ppm(const std::string &path, const Picture &p, Size size)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f)
        return false;
    std::vector<uint8_t> rgb;
    rgb.reserve(p.size() / 4 * 3);
    for (size_t i = 0; i < p.size(); i += 4)
        rgb.insert(rgb.end(), { p[i], p[i + 1], p[i + 2] });
    std::fprintf(f, "P6\n%d %d\n255\n", size.w, size.h);
    const bool ok = std::fwrite(rgb.data(), 1, rgb.size(), f) == rgb.size();
    return std::fclose(f) == 0 && ok;
}

/* four times the difference to the reference */
Picture difference(const Picture &x, const Picture &truth)
{
    Picture out(x.size(), 255);
    for (size_t i = 0; i < x.size(); i++)
        if (i % 4 != 3)
            out[i] = static_cast<uint8_t>(std::min(255, 4 * std::abs(x[i] - truth[i])));
    return out;
}

int do_photo(Size size, int newer, const std::string &folder)
{
    const Pair p = make_pair_of(size, newer);
    const std::pair<const char *, Picture> all[] = {
        { "1-anterior", p.a }, { "2-generado-fgng", p.made }, { "3-real", p.truth }, { "4-siguiente", p.b },
        { "5-mezcla", p.mix }, { "6-error-fgng-x4", difference(p.made, p.truth) },
        { "7-error-mezcla-x4", difference(p.mix, p.truth) },
    };
    for (const auto &[name, picture] : all)
        if (!write_ppm(folder + "/" + name + ".ppm", picture, size)) {
            std::fprintf(stderr, "medir: %s/%s.ppm cannot be written\n", folder.c_str(), name);
            return 1;
        }
    const Scores s = score(p, size);
    std::printf("par %d: PSNR FGNG %.2f dB, mezcla %.2f dB, repetir %.2f dB\n", newer, s.fgng, s.mix, s.repeat);
    return 0;
}

bool write_pair(FILE *f, const Picture &left, const Picture &right, Size size)
{
    const size_t w = static_cast<size_t>(size.w), h = static_cast<size_t>(size.h);
    std::vector<uint8_t> row(w * 6);
    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++)
            for (size_t c = 0; c < 3; c++) {
                row[x * 3 + c] = left[(y * w + x) * 4 + c];
                row[(w + x) * 3 + c] = right[(y * w + x) * 4 + c];
            }
        if (std::fwrite(row.data(), 1, row.size(), f) != row.size())
            return false;
    }
    return true;
}

int do_video(Size size, int first, int count, const char *path)
{
    FILE *f = std::fopen(path, "wb");
    if (!f) {
        std::fprintf(stderr, "medir: %s cannot be written\n", path);
        return 1;
    }
    Generator g(size);
    Picture a = g.draw(first - 1);
    g.snapshot(first - 1);
    bool ok = true;
    for (int n = first; ok && n < first + count; n++) {
        Picture b = g.draw(n);
        g.snapshot(n);
        ok = write_pair(f, a, a, size) && write_pair(f, a, g.between(n, a, b, kMiddle), size);
        a = std::move(b);
    }
    return std::fclose(f) == 0 && ok ? 0 : 1;
}

int fails;
void expect(bool good, const char *what)
{
    std::printf("%s %s\n", good ? "ok   " : "FALLO", what);
    fails += !good;
}

void check_plan()
{
    plan_sizes s;
    plan_pass list[PLAN_MAX];
    expect(plan_layout(&s, 3840, 2160, 2560, 1440) == 0 && s.level_w[PLAN_LEVELS - 1] == 5 && s.level_h[PLAN_LEVELS - 1] == 3,
           "plan: 2560x1440 baja en 10 niveles hasta 5x3, como core/motion.c");
    expect(plan_frame(list, &s, 0, 1, kMiddle, 1) == PLAN_MAX && list[0].shader == PLAN_PREP &&
               list[PLAN_MAX - 1].shader == PLAN_RESOLVE && list[PLAN_MAX - 1].width == 3840,
           "plan: 23 pasadas, de la preparacion a la imagen a 4K");
    expect(plan_layout(&s, 640, 360, 1280, 720) == -1, "plan: rechaza un render mayor que la salida");
}

void check_picture()
{
    const Size size{ 960, 540, 640, 360 };
    const int pair = 20;
    const Pair p = make_pair_of(size, pair);
    const Scores right = score(p, size), zero = score(make_pair_of(size, pair, Vectors::Zero), size),
                 reversed = score(make_pair_of(size, pair, Vectors::Reversed), size);
    std::printf("      PSNR: FGNG %.2f, mezcla %.2f, repetir %.2f; con vectores a cero %.2f, al reves %.2f\n", right.fgng,
                right.mix, right.repeat, zero.fgng, reversed.fgng);
    expect(right.fgng > right.mix + 2.0, "el fotograma generado se acerca al real 2 dB mas que la mezcla");
    expect(right.fgng > right.repeat + 2.0, "... y 2 dB mas que repetir el anterior");
    expect(right.fgng_ssim > right.mix_ssim && right.fgng_ssim > right.repeat_ssim, "... tambien en estructura (SSIM)");
    expect(right.fgng > zero.fgng + 1.0 && right.fgng > reversed.fgng + 1.0,
           "la mejora viene de los vectores: a cero o al reves empeora");
    int hud = 0;
    for (size_t i = 3; i < p.truth.size(); i += 4)
        hud += p.truth[i] == 255;
    std::printf("      HUD: %d de %d pixeles distintos\n", right.hud, hud);
    /* not 0: the resolve blends the outermost row of a panel that is neither the minimap nor the compass */
    expect(right.hud * 100 < hud, "el HUD fijo queda igual (cambia menos del 1 % de sus pixeles)");
    expect(make_pair_of(size, pair).made == p.made, "el mismo par da siempre la misma imagen");
}

int do_checks()
{
    check_plan();
    check_picture();
    if (fails)
        std::printf("prototipo: %d fallos\n", fails);
    else
        std::printf("prototipo: ok\n");
    return fails ? 1 : 0;
}

int number(const char *text)
{
    char *end = nullptr;
    const long v = std::strtol(text, &end, 10);
    if (!*text || *end || v < 1 || v > 1000000) {
        std::fprintf(stderr, "medir: not a number from 1 on: %s\n", text);
        std::exit(2);
    }
    return static_cast<int>(v);
}

} // namespace

int main(int argc, char **argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "prueba" && argc == 2)
        return do_checks();
    if (argc >= 8) {
        const Size size{ number(argv[2]), number(argv[3]), number(argv[4]), number(argv[5]) };
        if (mode == "medir" && (argc == 8 || argc == 9))
            return do_measure(size, number(argv[6]), number(argv[7]), argc == 9 ? number(argv[8]) : 1);
        if (mode == "movimiento" && (argc == 11 || argc == 12)) {
            game_fps = argc == 12 ? std::strtod(argv[11], nullptr) : game_fps;
            movement.speed = number(argv[9]) / 100.0;
            movement.turn = std::strtod(argv[10], nullptr) * 3.14159265358979 / 180.0;
            return do_measure(size, number(argv[6]), number(argv[7]), number(argv[8]));
        }
        if (mode == "calidad" && argc == 12) {
            movement.speed = number(argv[9]) / 100.0;
            movement.turn = std::strtod(argv[10], nullptr) * 3.14159265358979 / 180.0;
            game_fps = std::strtod(argv[11], nullptr);
            return do_quality(size, number(argv[6]), number(argv[7]), number(argv[8]));
        }
        if (mode == "foto-movimiento" && argc == 10) {
            movement.speed = number(argv[8]) / 100.0;
            movement.turn = std::strtod(argv[9], nullptr) * 3.14159265358979 / 180.0;
            return do_photo(size, number(argv[6]), argv[7]);
        }
        if (mode == "video" && argc == 9)
            return do_video(size, number(argv[6]), number(argv[7]), argv[8]);
        if (mode == "foto" && argc == 8)
            return do_photo(size, number(argv[6]), argv[7]);
    }
    std::fprintf(stderr, "usage: medir prueba | medir medir|video|foto <w> <h> <rw> <rh> ... (the top of medir.cpp)\n");
    return 2;
}
