/* metal.mm - las pasadas de FGNG en la GPU de este Mac: cuanto cuesta cada una y como sale la imagen, a 4K. SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   metal <carpeta .metal> <variante> paridad           la imagen contra la de los mismos shaders en CPU (medir.cpp)
 *   metal <carpeta .metal> fgng parejas                las ocho parejas que mide la consola, en esta GPU
 *   metal <carpeta .metal> fgng prueba                 lo anterior, y que la version barata no salga peor que FGNG
 *   metal <carpeta .metal> integrado pruebainterfaz    que la interfaz del juego no salga cortada (la escena, tools/mac/escena_juego.py)
 *   metal <carpeta .metal> integrado pruebamapa [1|2|3] que sepa cuando ha escondido el juego el mapa, y no deje ahi un rastro
 *   metal <carpeta .metal> <variante> <modo> <w> <h> <rw> <rh> <fps> <n> { <par> <paso> <velocidad %> <giro> } ...
 *     coste     lo que tarda cada pasada, n veces           calidad   n pares por movimiento, cada <paso> fotogramas
 *     interfaz  n fotogramas seguidos: que elementos da por visibles y que parte sale mal en sus cajas y en el mapa (QUIETOS, INTERFAZ); los dB en
 *               el sitio del mapa, los del fotograma anterior ahi, si lo da por escondido y los votos: del mundo y del mapa
 *     mapa      cuantos pixeles van por el atajo            foto      el generado, el real y la diferencia, en la carpeta <n>
 *   metal <carpeta .metal> <variante> recorrido|parpadeo|pelicula|fotograma <w> <h> <rw> <rh> <fps> seguido|deprisa|giros <primero> <paso> <cuantos>
 *     recorrido la imagen a lo largo de un tramo del prototipo de 28 a 56 (prototipo/vrr), con su misma camara
 *     parpadeo  cuanto cambia el error de un fotograma generado al siguiente (paso 1)
 *     fotograma como foto, del fotograma <primero>; <cuantos> es la carpeta
 *     pelicula  esos fotogramas en rgba8 por la salida: el real, el generado, el real, ...
 *
 * Las variantes de 10 bits (variantes.hpp, diez) usan imagenes como las del juego: el alfa, siempre 3, y la interfaz sin marcar. PQ=n: ademas con la
 * curva de HDR, el blanco a n nits. Las medidas de calidad se hacen igual, con la imagen devuelta a 8 bits.
 *
 * Los shaders son los de FGNG traducidos por tools/mac/glsl2msl.py; la lista de pasadas, la de prototipo/plan.c. Esta GPU no es la de la
 * consola: lo que vale de aqui es que parte del total se lleva cada pasada y cuanto baja al cambiarla, no los milisegundos. */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <array>
#include <map>
#define Size MedirSize /* macOS ya tiene un Size */
#define main medir_main
#include "medir.cpp"
#undef main
#include "variantes.hpp"
#include "../vrr/parejas.h"
#include "../../core/motion_flags.h"

namespace {

const char *const kNombres[PLAN_SHADERS] = { "color", "vectores", "snap", "prep", "clear", "keys", "write", "down", "up", "holes", "resolve" };
constexpr NSUInteger kMuestras = 2 * (PLAN_MAX + 4);
constexpr uint32_t kUiHdr = 256u, kGruposHud = 128u; /* shaders/common/ng_hud.glsl: UI_HDR, HUD_GROUPS */

int del_entorno(const char *n) { const char *const v = std::getenv(n); return v && std::string(v) != "0" ? number(v) : 0; }

/* un color de la escena (0..1, sRGB) como codigo de 10 bits: tal cual, o con la curva PQ y el blanco a `nits` */
class Curva {
public:
    explicit Curva(int nits) : nits_(nits)
    {
        for (size_t i = 0; i < ida_.size(); i++)
            ida_[i] = static_cast<uint16_t>(std::lround(1023.0 * pone(static_cast<double>(i) / static_cast<double>(ida_.size() - 1))));
        for (size_t i = 0; i < vuelta_.size(); i++)
            vuelta_[i] = static_cast<uint8_t>(std::lround(255.0 * std::clamp(quita(static_cast<double>(i) / 1023.0), 0.0, 1.0)));
    }
    int codigo(double v) const { return ida_[static_cast<size_t>(std::clamp(v, 0.0, 1.0) * static_cast<double>(ida_.size() - 1) + 0.5)]; }
    uint8_t ocho(uint32_t c) const { return vuelta_[c & 1023u]; }

private:
    static constexpr double kM1 = 2610.0 / 16384.0, kM2 = 2523.0 / 32.0, kC1 = 3424.0 / 4096.0, kC2 = 2413.0 / 128.0, kC3 = 2392.0 / 128.0;
    double pone(double v) const
    {
        if (nits_ <= 0)
            return v;
        const double luz = (v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4)) * nits_ / 10000.0, m = std::pow(luz, kM1);
        return std::pow((kC1 + kC2 * m) / (1.0 + kC3 * m), kM2);
    }
    double quita(double c) const
    {
        if (nits_ <= 0)
            return c;
        const double n = std::pow(c, 1.0 / kM2), luz = std::pow(std::max(n - kC1, 0.0) / (kC2 - kC3 * n), 1.0 / kM1) * 10000.0 / nits_;
        return luz <= 0.0031308 ? 12.92 * luz : 1.055 * std::pow(luz, 1.0 / 2.4) - 0.055;
    }
    int nits_;
    std::array<uint16_t, 4096> ida_{};
    std::array<uint8_t, 1024> vuelta_{};
};

const movimiento *recorrido = nullptr; /* la camara del prototipo de la consola; si no, la de medir.cpp */

[[noreturn]] void muere(const std::string &que) { std::fprintf(stderr, "metal: %s\n", que.c_str()); std::exit(2); }

struct Programa { id<MTLComputePipelineState> p; std::vector<std::string> buferes, imagenes; };

class Tarjeta {
public:
    Tarjeta(const std::string &carpeta, Size size, const Variante &v) : v_(v), size_(size), campo_(v.campo(size)), carpeta_(carpeta),
        curva_(del_entorno("PQ"))
    {
        d_ = MTLCreateSystemDefaultDevice(), cola_ = [d_ newCommandQueue];
        if (plan_layout(&s_, size.w, size.h, campo_.rw, campo_.rh) != 0)
            muere("tamano no admitido");
        const size_t dibujo = static_cast<size_t>(size.rw) * static_cast<size_t>(size.rh);
        bufer("NgSnap", s_.snap), bufer("NgDil", s_.dilated), bufer("NgKeys", s_.keys), bufer("NgField", s_.field);
        bufer("NgUiBuf", s_.ui_buffer), bufer("NgUiState", s_.ui_state), bufer("EscMotion", dibujo), bufer("EscDepth", dibujo);
        for (const char *n : { "older", "newer", "real", "dst" })
            imagenes_[n] = imagen(v.diez ? MTLPixelFormatRGB10A2Unorm : MTLPixelFormatRGBA8Unorm, size.w, size.h);
        if (v.diez)
            imagenes_["escena"] = imagen(MTLPixelFormatRGBA32Float, size.w, size.h);
        imagenes_["motion"] = imagen(MTLPixelFormatRG16Float, size.rw, size.rh);
        imagenes_["depth"] = imagen(MTLPixelFormatR32Float, size.rw, size.rh);
        MTLCounterSampleBufferDescriptor *c = [MTLCounterSampleBufferDescriptor new];
        for (id<MTLCounterSet> set in d_.counterSets)
            if ([set.name isEqualToString:MTLCommonCounterSetTimestamp])
                c.counterSet = set;
        c.sampleCount = kMuestras, c.storageMode = MTLStorageModeShared;
        horas_ = [d_ newCounterSampleBufferWithDescriptor:c error:nil];
    }

    /* los dos fotogramas del juego, el de en medio y sus vectores; `otra`: la interfaz que dibuja el juego desde el mas nuevo de los dos */
    void prepara(int nuevo, const char *otra = nullptr)
    {
        dibuja(nuevo - 1, "older");
        if (otra)
            cambia_interfaz(otra);
        dibuja(nuevo, "newer"), dibuja(nuevo - 0.5, "real");
        if (!v_.diez)
            ensucia("older", 1u), ensucia("newer", 2u);
        cuadro_++;
        for (int f : { nuevo - 1, nuevo }) {
            const id<MTLCommandBuffer> b = [cola_ commandBuffer];
            pasada(b, "vectores", size_.rw, size_.rh, nullptr, escena(f), "dst", -1);
            corre(b);
            sube("motion", "EscMotion"), sube("depth", "EscDepth");
            plan_pass p;
            plan_snap(&p, &s_, static_cast<uint32_t>(f % PLAN_SLOTS));
            const id<MTLCommandBuffer> c = [cola_ commandBuffer];
            pasada(c, "snap", p.width, p.height, &p.block, {}, "dst", -1);
            corre(c);
        }
    }

    /* el fotograma de en medio; los ms de cada pasada, sumados por nombre */
    std::map<std::string, double> genera(int nuevo)
    {
        plan_pass lista[PLAN_MAX];
        const int n = plan_frame(lista, &s_, static_cast<uint32_t>((nuevo - 1) % PLAN_SLOTS), static_cast<uint32_t>(nuevo % PLAN_SLOTS), kMiddle, 1);
        for (plan_pass &p : lista)
            p.block.flags = (p.block.flags & ~motion_rule_flags(0, 63, 0)) | motion_rule_flags(0, v_.hold, 0);
        struct Hecha { std::string nombre; int w, h; const plan_motion *bloque; };
        std::vector<Hecha> pasadas;
        for (int i = 0; i < n; i++) {
            if (v_.diez && lista[i].shader == PLAN_RESOLVE) /* core/ui.c, ui_passes: antes del resolve, una vez por fotograma del juego */
                pasadas.push_back({ "hud0", 1, 1, &lista[i].block }), pasadas.push_back({ "hud1", static_cast<int>(kGruposHud) * 8, 8, &lista[i].block });
            pasadas.push_back({ kNombres[lista[i].shader], lista[i].width, lista[i].height, &lista[i].block });
        }
        instantanea_ = lista[n - 1].block.cur;
        const id<MTLCommandBuffer> b = [cola_ commandBuffer];
        int m = 0;
        for (const Hecha &p : pasadas)
            pasada(b, p.nombre, p.w, p.h, p.bloque, {}, "dst", m++);
        corre(b);
        std::map<std::string, double> ms;
        NSData *const datos = [horas_ resolveCounterRange:NSMakeRange(0, static_cast<NSUInteger>(2 * m))];
        const auto *const t = static_cast<const MTLCounterResultTimestamp *>(datos.bytes);
        for (int i = 0; i < m; i++)
            ms[pasadas[static_cast<size_t>(i)].nombre] += static_cast<double>(t[2 * i + 1].timestamp - t[2 * i].timestamp) / 1e6;
        ms["todo"] = static_cast<double>(t[2 * m - 1].timestamp - t[0].timestamp) / 1e6;
        return ms;
    }

    Picture lee(const std::string &nombre)
    {
        Picture p(static_cast<size_t>(size_.w) * static_cast<size_t>(size_.h) * 4);
        [imagenes_[nombre] getBytes:p.data() bytesPerRow:static_cast<NSUInteger>(size_.w) * 4
                         fromRegion:MTLRegionMake2D(0, 0, static_cast<NSUInteger>(size_.w), static_cast<NSUInteger>(size_.h)) mipmapLevel:0];
        for (size_t i = 0; v_.diez && i < p.size(); i += 4) { /* de vuelta a 8 bits; la marca del real, aparte: en la imagen no esta */
            uint32_t c;
            std::memcpy(&c, &p[i], 4);
            for (size_t k = 0; k < 3; k++)
                p[i + k] = curva_.ocho(c >> (10 * k));
            p[i + 3] = nombre == "real" ? marca_[i / 4] : 0;
        }
        return p;
    }

    /* con el campo a la mitad: la copia tiene, de cada 2 x 2, el vector del mas cercano, a la mitad */
    int copia_mal(int nuevo)
    {
        const auto *const d = static_cast<const float *>(buferes_["EscDepth"].contents);
        const auto *const m = static_cast<const __fp16 *>(buferes_["EscMotion"].contents);
        const auto *const c = static_cast<const uint32_t *>(buferes_["NgSnap"].contents) + static_cast<uint32_t>(nuevo % PLAN_SLOTS) * s_.snap_slot;
        int mal = 0;
        for (int y = 0; y < s_.rh; y++)
            for (int x = 0; x < s_.rw; x++) {
                const int primero = 2 * y * size_.rw + 2 * x, cuatro[4] = { primero, primero + 1, primero + size_.rw, primero + size_.rw + 1 };
                const int cerca = *std::max_element(cuatro, cuatro + 4, [&](int a, int b) { return d[a] < d[b]; });
                float z;
                __fp16 v[2];
                std::memcpy(&z, &c[2 * (y * s_.rw + x) + 1], 4), std::memcpy(v, &c[2 * (y * s_.rw + x)], 4);
                const bool cielo = m[2 * cerca] < -9000.0;
                mal += z != d[cerca] || (!cielo && (std::abs(v[0] - m[2 * cerca] / 2) > 0.02 || std::abs(v[1] - m[2 * cerca + 1] / 2) > 0.02));
            }
        return mal;
    }

    /* los elementos de la interfaz que FGNG da por visibles, un bit cada uno: dinero, barras, vehiculo, telefono, avisos (ng_hud.glsl) */
    unsigned elementos()
    {
        const auto *const w = static_cast<const uint32_t *>(buferes_["NgUiState"].contents);
        unsigned si = 0;
        for (unsigned e = 0; e < 5; e++) {
            const unsigned nv = w[1 + e] & 0xffffu, nh = w[1 + e] >> 16;
            si |= (e == 1 ? nv >= 4 && nh >= 1 : nv >= 6 && nh >= 3) || (w[6] >> (6 * e) & 63u) ? 1u << e : 0u;
        }
        return si;
    }

    /* las cajas de la interfaz donde el mundo se mueve segun FGNG (los bits 0..4 de ST_SIZE), contra los vectores de la escena mirados uno a uno.
     * Donde se mueve entre un tercio y dos tercios, o casi todo es cielo, no se dice nada. Devuelve las que estan mal; `vistas`, las miradas */
    unsigned cajas_mal(unsigned &vistas)
    {
        static const int caja[5][4] = { { 3495, 48, 3785, 205 }, { 60, 45, 540, 215 }, { 60, 1387, 675, 1627 }, { 2990, 1560, 3780, 2112 }, { 3150, 760, 3800, 1060 } };
        const auto *const m = static_cast<const __fp16 *>(buferes_["EscMotion"].contents);
        const unsigned dice = static_cast<const uint32_t *>(buferes_["NgUiState"].contents)[20];
        unsigned mal = 0;
        for (unsigned e = 0; e < 5; e++) {
            long todos = 0, con = 0, van = 0;
            for (int y = caja[e][1] * size_.rh / 2160; y < caja[e][3] * size_.rh / 2160; y++)
                for (int x = caja[e][0] * size_.rw / 3840; x < caja[e][2] * size_.rw / 3840; x++, todos++) {
                    const double a = m[2 * (y * size_.rw + x)], b = m[2 * (y * size_.rw + x) + 1];
                    con += a > -9000.0, van += a > -9000.0 && std::hypot(a, b) * 3840 / size_.rw >= 4.0;
                }
            const double parte = con ? static_cast<double>(van) / static_cast<double>(con) : 0.5;
            if (con * 20 < todos || (parte > 0.33 && parte < 0.67))
                continue;
            vistas |= (parte > 0.5 ? 1u : 256u) << e;
            mal |= (dice >> e & 1u) != (parte > 0.5 ? 1u : 0u) ? 1u << e : 0u;
        }
        return mal;
    }

    /* si FGNG da el mapa por escondido, y los votos del ultimo fotograma (tools/nucleo_integrado.py, decide_mapa) */
    struct Mapa { bool escondido; unsigned mundo, mapa; };
    Mapa mapa()
    {
        const auto *const w = static_cast<const uint32_t *>(buferes_["NgUiState"].contents);
        return { w[22] >= 3u, w[23] & 0xffffu, w[23] >> 16 };
    }
    /* el juego dibuja otra interfaz a partir de ahora (tools/mac/escena_juego.py) */
    void cambia_interfaz(const char *escena) { setenv("INTERFAZ", escena, 1), programas_.erase("color"); }
    void para_de_generar() { cuadro_ += 5; } /* unos fotogramas del juego sin generar: las pasadas de la interfaz no se ejecutan */

private:
    void bufer(const std::string &n, size_t palabras) { buferes_[n] = [d_ newBufferWithLength:palabras * 4 options:MTLResourceStorageModeShared]; }
    id<MTLTexture> imagen(MTLPixelFormat f, int w, int h)
    {
        MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:static_cast<NSUInteger>(w) height:static_cast<NSUInteger>(h) mipmapped:NO];
        t.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite, t.storageMode = MTLStorageModeShared;
        return [d_ newTextureWithDescriptor:t];
    }
    void sube(const std::string &a, const std::string &de)
    {
        [imagenes_[a] replaceRegion:MTLRegionMake2D(0, 0, static_cast<NSUInteger>(size_.rw), static_cast<NSUInteger>(size_.rh)) mipmapLevel:0
                          withBytes:buferes_[de].contents bytesPerRow:static_cast<NSUInteger>(size_.rw) * 4];
    }
    std::vector<uint8_t> escena(double cuando)
    {
        const int32_t tam[5] = { size_.w, size_.h, size_.rw, size_.rh, size_.rw };
        const escena_bloque b = recorrido ? movimiento_en(recorrido, cuando / game_fps, (cuando - 1.0) / game_fps, tam, 28, 56) : scene_at(cuando, size_);
        std::vector<uint8_t> v(sizeof b);
        std::memcpy(v.data(), &b, sizeof b);
        return v;
    }
    void dibuja(double cuando, const std::string &donde)
    {
        const id<MTLCommandBuffer> b = [cola_ commandBuffer];
        pasada(b, "color", size_.w, size_.h, nullptr, escena(cuando), v_.diez ? "escena" : donde, -1);
        corre(b);
        if (v_.diez)
            a_diez(donde);
    }
    /* la escena recien dibujada, a la imagen `donde` de 10 bits; con el alfa siempre puesto y, si se pide, RUIDO en los dos del juego */
    void a_diez(const std::string &donde)
    {
        const size_t n = static_cast<size_t>(size_.w) * static_cast<size_t>(size_.h);
        const MTLRegion todo = MTLRegionMake2D(0, 0, static_cast<NSUInteger>(size_.w), static_cast<NSUInteger>(size_.h));
        std::vector<float> de(n * 4);
        std::vector<uint32_t> a(n);
        [imagenes_["escena"] getBytes:de.data() bytesPerRow:static_cast<NSUInteger>(size_.w) * 16 fromRegion:todo mipmapLevel:0];
        const int ruido = donde == "real" ? 0 : del_entorno("RUIDO") * 4;
        uint32_t x = (donde == "older" ? 1u : 2u) * 2654435761u;
        marca_.resize(n);
        for (size_t i = 0; i < n; i++) {
            a[i] = 3u << 30;
            for (size_t k = 0; k < 3; k++) {
                x ^= x << 13, x ^= x >> 17, x ^= x << 5;
                const int sucio = ruido ? static_cast<int>(x % static_cast<uint32_t>(2 * ruido + 1)) - ruido : 0;
                a[i] |= static_cast<uint32_t>(std::clamp(curva_.codigo(static_cast<double>(de[i * 4 + k])) + sucio, 0, 1023)) << (10 * k);
            }
            if (donde == "real")
                marca_[i] = de[i * 4 + 3] > 0.5f ? 255 : 0;
        }
        [imagenes_[donde] replaceRegion:todo mipmapLevel:0 withBytes:a.data() bytesPerRow:static_cast<NSUInteger>(size_.w) * 4];
    }
    /* el bloque de la interfaz: el del prototipo o, con 10 bits, el que escribe el nucleo (core/ui.c, ui_frame y write_block) */
    plan_ui bloque_ui() const
    {
        plan_ui u = plan_ui_block(&s_);
        if (v_.diez) {
            u.flags |= kUiHdr | motion_hud_flags(NG_DEF_hud_fix, 1, u.flags) | v_.interfaz;
            u.frame = cuadro_, u.snapB = instantanea_;
        }
        return u;
    }
    /* RUIDO=n: cada color de cada pixel, hasta n de 255 arriba o abajo, distinto en cada fotograma. La escena es mas limpia que un juego */
    void ensucia(const std::string &cual, uint32_t semilla)
    {
        const char *const n = std::getenv("RUIDO");
        const int r = n && std::string(n) != "0" ? number(n) : 0;
        if (r <= 0)
            return;
        Picture p = lee(cual);
        uint32_t x = semilla * 2654435761u;
        for (size_t i = 0; i < p.size(); i++) {
            x ^= x << 13, x ^= x >> 17, x ^= x << 5;
            if (i % 4 != 3) /* el alfa es la marca de la interfaz */
                p[i] = static_cast<uint8_t>(std::clamp(p[i] + static_cast<int>(x % static_cast<uint32_t>(2 * r + 1)) - r, 0, 255));
        }
        [imagenes_[cual] replaceRegion:MTLRegionMake2D(0, 0, static_cast<NSUInteger>(size_.w), static_cast<NSUInteger>(size_.h)) mipmapLevel:0
                             withBytes:p.data() bytesPerRow:static_cast<NSUInteger>(size_.w) * 4];
    }
    static void corre(id<MTLCommandBuffer> b)
    {
        [b commit], [b waitUntilCompleted];
        if (b.status != MTLCommandBufferStatusCompleted)
            muere(b.error.localizedDescription.UTF8String);
    }
    Programa &programa(const std::string &n)
    {
        const auto ya = programas_.find(n);
        if (ya != programas_.end())
            return ya->second;
        const char *const suya = n == "color" ? std::getenv("INTERFAZ") : nullptr; /* color_juego, color_juego_telefono...: tools/mac/escena_juego.py */
        const std::string archivo = carpeta_ + "/" + (suya ? std::string(suya) : v_.archivo(n)) + ".metal";
        NSError *e = nil;
        NSString *t = [NSString stringWithContentsOfFile:@(archivo.c_str()) encoding:NSUTF8StringEncoding error:&e];
        const id<MTLLibrary> l = t ? [d_ newLibraryWithSource:t options:nil error:&e] : nil;
        if (!l)
            muere(archivo + ": " + e.localizedDescription.UTF8String);
        NSArray<NSString *> *const partes = [[t componentsSeparatedByString:@"\n"][0] componentsSeparatedByString:@"|"];
        Programa p;
        p.p = [d_ newComputePipelineStateWithFunction:[l newFunctionWithName:l.functionNames[0]] error:&e];
        for (int k = 1; k <= 2; k++)
            for (NSString *x in [partes[static_cast<NSUInteger>(k)] componentsSeparatedByString:@" "])
                if (x.length)
                    (k == 1 ? p.buferes : p.imagenes).push_back(x.UTF8String);
        return programas_[n] = p;
    }
    void pasada(id<MTLCommandBuffer> b, const std::string &nombre, int w, int h, const plan_motion *bloque, const std::vector<uint8_t> &esc,
                const std::string &dst, int muestra)
    {
        const Programa &p = programa(nombre);
        MTLComputePassDescriptor *q = [MTLComputePassDescriptor computePassDescriptor];
        if (muestra >= 0) {
            q.sampleBufferAttachments[0].sampleBuffer = horas_;
            q.sampleBufferAttachments[0].startOfEncoderSampleIndex = static_cast<NSUInteger>(2 * muestra);
            q.sampleBufferAttachments[0].endOfEncoderSampleIndex = static_cast<NSUInteger>(2 * muestra + 1);
        }
        const id<MTLComputeCommandEncoder> c = [b computeCommandEncoderWithDescriptor:q];
        [c setComputePipelineState:p.p];
        NSUInteger i = 0;
        for (const std::string &n : p.buferes) {
            const plan_ui ui = bloque_ui();
            if (n == "NgMotion")
                [c setBytes:bloque length:sizeof *bloque atIndex:i];
            else if (n == "NgUi")
                [c setBytes:&ui length:sizeof ui atIndex:i];
            else if (n == "Escena")
                [c setBytes:esc.data() length:esc.size() atIndex:i];
            else if (buferes_[n])
                [c setBuffer:buferes_[n] offset:0 atIndex:i];
            else
                muere(nombre + ": bufer " + n);
            i++;
        }
        i = 0;
        for (const std::string &n : p.imagenes) {
            if (!imagenes_[n == "dst" ? dst : n])
                muere(nombre + ": imagen " + n);
            [c setTexture:imagenes_[n == "dst" ? dst : n] atIndex:i++];
        }
        [c dispatchThreadgroups:MTLSizeMake(static_cast<NSUInteger>(w + 7) / 8, static_cast<NSUInteger>(h + 7) / 8, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
        [c endEncoding];
    }

    const Variante &v_;
    Size size_, campo_;
    std::string carpeta_;
    plan_sizes s_{};
    id<MTLDevice> d_;
    id<MTLCommandQueue> cola_;
    id<MTLCounterSampleBuffer> horas_;
    std::map<std::string, id<MTLBuffer>> buferes_;
    std::map<std::string, id<MTLTexture>> imagenes_;
    std::map<std::string, Programa> programas_;
    Curva curva_;
    std::vector<uint8_t> marca_;
    uint32_t cuadro_ = 2, instantanea_ = 0;
};

int paridad(const std::string &carpeta, const Variante &v)
{
    int mal = 0;
    for (const auto &[par, velocidad, giro] : { std::tuple{ 20, 1.0, 0.0 }, std::tuple{ 40, 2.0, 90.0 } }) {
        const Size size{ 960, 540, 640, 360 };
        movement = { velocidad, giro * 3.14159265358979 / 180.0, par - 0.5 };
        const Pair cpu = make_pair_of(size, par);
        Tarjeta g(carpeta, size, v);
        g.prepara(par), g.genera(par);
        const Picture hecha = g.lee("dst");
        const double base = psnr(g.lee("older"), cpu.a), igual = psnr(hecha, cpu.made), a = psnr(hecha, g.lee("real")), b = psnr(cpu.made, cpu.truth);
        std::printf("par %d: escena GPU contra CPU %.1f dB, generado %.1f dB; contra el real: GPU %.2f, CPU %.2f dB\n", par, base, igual, a, b);
        mal += igual < 38.0 || std::abs(a - b) > 0.1;
    }
    std::printf("paridad: %s\n", mal ? "MAL" : "bien");
    return mal != 0;
}

struct Prueba { int par, paso; double velocidad, giro; };

void mueve(const Prueba &q, int par)
{
    movement.speed = q.velocidad / 100.0, movement.turn = q.giro * 3.14159265358979 / 180.0, movement.centre = par - 0.5;
}

/* la variante y FGNG tal cual, un fotograma cada una: asi las dos van a la misma frecuencia de la GPU, que cambia con el trabajo que tiene */
int coste(const std::string &carpeta, const Variante &v, Size size, int veces, const std::vector<Prueba> &pruebas)
{
    const char *const otra = std::getenv("CONTRA"); /* con que se compara: FGNG en el mismo formato, si no se dice otra */
    const Variante *const contra = busca_variante(otra ? otra : v.diez ? "diez" : "fgng");
    if (!contra)
        muere("CONTRA: no es una variante");
    Tarjeta g(carpeta, size, v), fgng(carpeta, size, *contra);
    for (const Prueba &q : pruebas) {
        mueve(q, q.par), g.prepara(q.par), fgng.prepara(q.par);
        std::map<std::string, std::vector<double>> suya, de_fgng;
        for (int i = 0; i < veces + 5; i++) {
            const auto a = g.genera(q.par), b = fgng.genera(q.par);
            if (i < 5) /* las primeras, con la GPU aun despertando */
                continue;
            for (const auto &[n, ms] : a)
                suya[n].push_back(ms);
            for (const auto &[n, ms] : b)
                de_fgng[n].push_back(ms);
        }
        for (auto &[n, x] : suya) {
            std::vector<double> &y = de_fgng[n];
            std::sort(x.begin(), x.end()), std::sort(y.begin(), y.end());
            if (y.empty()) /* una pasada que la otra version no tiene */
                y.push_back(0.0);
            std::printf("%s,%g,%g,%s,%.3f,%.3f\n", v.nombre, q.velocidad, q.giro, n.c_str(), x[x.size() / 2], y[y.size() / 2]);
        }
    }
    return 0;
}

int calidad(const std::string &carpeta, const Variante &v, Size size, int cuantos, const std::vector<Prueba> &pruebas)
{
    Tarjeta g(carpeta, size, v);
    for (const Prueba &q : pruebas)
        for (int i = 0; i < cuantos; i++) {
            const int n = q.par + i * q.paso;
            mueve(q, n), g.prepara(n), g.genera(n);
            const Picture x = g.lee("dst"), real = g.lee("real"), antes = g.lee("older"), mezcla = mixed(antes, g.lee("newer"));
            std::printf("%s,%g,%g,%g,%d,%.2f,%.2f,%.2f,%.4f,%.4f,%.4f,%.2f,%.2f,%.2f,%d\n", v.nombre, q.velocidad, q.giro, game_fps, n, psnr(x, real),
                        psnr(mezcla, real), psnr(antes, real), ssim(x, real, size), ssim(mezcla, real, size), ssim(antes, real, size),
                        wrong_part(x, real, size), wrong_part(mezcla, real, size), wrong_part(antes, real, size), hud_wrong(x, real));
            std::fflush(stdout);
        }
    return 0;
}

/* el suelo alrededor de la sombra del coche del jugador, que se mueve con el y no con la calle: lo que protege la regla de la sombra */
double sombra(const Picture &x, const Picture &real, Size size)
{
    double suma = 0;
    long n = 0;
    for (int y = size.h * 63 / 100; y < size.h * 70 / 100; y++)
        for (int a = size.w * 37 / 100; a < size.w * 57 / 100; a++)
            for (size_t c = 0; c < 3; c++, n++) {
                const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(size.w) + static_cast<size_t>(a)) * 4 + c;
                const double d = static_cast<double>(x[i]) - real[i];
                suma += d * d;
            }
    return 10.0 * std::log10(255.0 * 255.0 / std::max(suma / static_cast<double>(n), 1e-6));
}

int mide_sombra(const std::string &carpeta, const Variante &v, Size size, int cuantos, const std::vector<Prueba> &pruebas)
{
    Tarjeta g(carpeta, size, v);
    for (const Prueba &q : pruebas)
        for (int i = 0; i < cuantos; i++) {
            const int n = q.par + i * q.paso;
            mueve(q, n), g.prepara(n), g.genera(n);
            const Picture real = g.lee("real");
            std::printf("%s,%g,%g,%g,%d,%.2f,%.2f\n", v.nombre, q.velocidad, q.giro, game_fps, n, sombra(g.lee("dst"), real, size), sombra(g.lee("older"), real, size));
        }
    return 0;
}

/* con las variantes mapa: que parte de los pixeles va por el atajo, y que parte de los grupos de 8 x 4 va entera */
double por_el_atajo(const std::string &carpeta, const Variante &v, Size size, int par)
{
    Tarjeta g(carpeta, size, v);
    g.prepara(par), g.genera(par);
    const Picture x = g.lee("dst");
    long si = 0, grupos = 0, enteros = 0;
    for (int y = 0; y + 4 <= size.h; y += 4)
        for (int a = 0; a + 8 <= size.w; a += 8, grupos++) {
            int n = 0;
            for (int k = 0; k < 32; k++)
                n += x[(static_cast<size_t>(y + k / 8) * static_cast<size_t>(size.w) + static_cast<size_t>(a + k % 8)) * 4] > 127;
            si += n, enteros += n == 32;
        }
    std::printf("pixeles por el atajo %.1f %%, grupos de 32 enteros %.1f %%\n", 100.0 * si / (32.0 * grupos), 100.0 * enteros / grupos);
    return 100.0 * si / (32.0 * grupos);
}

const movimiento *busca_recorrido(const std::string &n)
{
    return n == "seguido" ? &SEGUIDO : n == "deprisa" ? &DEPRISA : n == "giros" ? &GIROS : nullptr;
}

/* a lo largo de un tramo: la imagen entera, la sombra del coche y la parte que esta mal; y lo que gira la camara alli */
int recorre(const std::string &carpeta, const Variante &v, Size size, const std::string &cual, int primero, int paso, int cuantos)
{
    Tarjeta g(carpeta, size, v);
    for (int i = 0; i < cuantos; i++) {
        const int n = primero + i * paso;
        g.prepara(n), g.genera(n);
        const Picture x = g.lee("dst"), real = g.lee("real"), antes = g.lee("older");
        const double giro = (movimiento_angulo(recorrido, n / game_fps) - movimiento_angulo(recorrido, (n - 1) / game_fps)) * game_fps / GRADOS;
        std::printf("%s,%s,%g,%d,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n", v.nombre, cual.c_str(), game_fps, n, giro, psnr(x, real), psnr(antes, real),
                    sombra(x, real, size), sombra(antes, real, size), wrong_part(x, real, size), wrong_part(antes, real, size));
        std::fflush(stdout);
    }
    return 0;
}

/* cuanto cambia el error de un fotograma generado al siguiente: un fallo que esta quieto molesta menos que uno que parpadea. En niveles de 0 a 255 */
int parpadeo(const std::string &carpeta, const Variante &v, Size size, const std::string &cual, int primero, int cuantos)
{
    Tarjeta g(carpeta, size, v);
    std::vector<int16_t> antes, ahora;
    for (int n = primero; n < primero + cuantos; n++) {
        g.prepara(n), g.genera(n);
        const Picture x = g.lee("dst"), real = g.lee("real");
        ahora.resize(x.size());
        double cuadrados = 0.0;
        long mucho = 0;
        for (size_t i = 0; i < x.size(); i++) {
            ahora[i] = i % 4 == 3 ? int16_t{ 0 } : static_cast<int16_t>(x[i] - real[i]);
            const int cambio = antes.empty() ? 0 : ahora[i] - antes[i];
            cuadrados += cambio * cambio, mucho += i % 4 == 0 && std::abs(cambio) > 48;
        }
        if (!antes.empty())
            std::printf("%s,%s,%g,%d,%.3f,%.3f\n", v.nombre, cual.c_str(), game_fps, n, std::sqrt(cuadrados / (static_cast<double>(x.size()) * 0.75)),
                        400.0 * static_cast<double>(mucho) / static_cast<double>(x.size()));
        antes.swap(ahora);
    }
    return 0;
}

int del_entorno_o(const char *n, int si_no) { return std::getenv(n) ? del_entorno(n) : si_no; }

/* QUIETOS=n: antes de moverse, n fotogramas con la camara parada, como quien se para y echa a andar. Lo que las pasadas de la interfaz
 * recuerdan de esos fotogramas (que elementos dan por visibles) llega asi al primero que se mueve */
void parada(Tarjeta &g, int par, int quietos = 0)
{
    const auto guarda = movement;
    movement.centre = par - 1, movement.speed = 0.0, movement.turn = 0.0;
    for (int i = del_entorno_o("QUIETOS", quietos); i > 0; i--)
        g.prepara(par - 1), g.genera(par - 1);
    movement = guarda;
}

/* la parte mal (algun color a mas de 40 de 255) dentro de unas cajas, en posiciones de una imagen de 3840 x 2160 */
struct Caja { int x0, y0, x1, y1; };
double mal_en(const Picture &x, const Picture &real, Size size, const std::vector<Caja> &cajas)
{
    long mal = 0, todos = 0;
    for (const Caja &c : cajas)
        for (int y = c.y0 * size.h / 2160; y < c.y1 * size.h / 2160; y++)
            for (int a = c.x0 * size.w / 3840; a < c.x1 * size.w / 3840; a++, todos++) {
                const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(size.w) + static_cast<size_t>(a)) * 4;
                mal += std::max({ std::abs(x[i] - real[i]), std::abs(x[i + 1] - real[i + 1]), std::abs(x[i + 2] - real[i + 2]) }) > 40;
            }
    return 100.0 * static_cast<double>(mal) / static_cast<double>(todos);
}

/* lo que se parecen dos imagenes dentro de una caja, en dB */
double db_en(const Picture &x, const Picture &real, Size size, const Caja &c)
{
    double suma = 0;
    long n = 0;
    for (int y = c.y0 * size.h / 2160; y < c.y1 * size.h / 2160; y++)
        for (int a = c.x0 * size.w / 3840; a < c.x1 * size.w / 3840; a++)
            for (size_t k = 0; k < 3; k++, n++) {
                const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(size.w) + static_cast<size_t>(a)) * 4 + k;
                const double d = static_cast<double>(x[i]) - real[i];
                suma += d * d;
            }
    return 10.0 * std::log10(255.0 * 255.0 / std::max(suma / static_cast<double>(n), 1e-6));
}
constexpr Caja kPanel{ 64, 1639, 898, 2105 }; /* el mapa grande (ng_hud.glsl, hud_map_side) */

/* las zonas donde FGNG trata la interfaz por su sitio: las tres cajas de la derecha con 160 pixeles alrededor (telefono, avisos, dinero), y el
 * mapa grande con el mismo margen. Con INTERFAZ=color_juego en las de la derecha no hay nada */
int interfaz(const std::string &carpeta, const Variante &v, Size size, int cuantos, const std::vector<Prueba> &pruebas)
{
    const std::vector<Caja> derecha{ { 2830, 1400, 3840, 2160 }, { 2990, 600, 3840, 1220 }, { 3170, 0, 3840, 505 } }, mapa{ { 0, 1479, 1058, 2160 } };
    for (const Prueba &q : pruebas) {
        Tarjeta g(carpeta, size, v);
        for (int i = 0; i < cuantos; i++) {
            const int n = q.par + i;
            mueve(q, q.par);
            if (i == 0)
                parada(g, n);
            g.prepara(n), g.genera(n);
            const Picture x = g.lee("dst"), real = g.lee("real");
            std::printf("%s,%g,%g,%d,%u,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%u,%u\n", v.nombre, q.velocidad, q.giro, n, g.elementos(), psnr(x, real), mal_en(x, real, size, derecha),
                        mal_en(x, real, size, mapa), wrong_part(x, real, size), db_en(x, real, size, kPanel), db_en(g.lee("older"), real, size, kPanel),
                        static_cast<int>(g.mapa().escondido), g.mapa().mundo, g.mapa().mapa);
            std::fflush(stdout);
        }
    }
    return 0;
}

/* la prueba del corte lateral, a media medida: despues de una parada, sin nada en las cajas de la interfaz no se da ningun elemento por visible,
 * con un aviso en la del telefono si, y el mapa grande no sale cortado. Las cotas, entre lo que sale (elementos 0 y 8; mapa 1,1 a 3,4 % mal) y lo
 * que salia (10 y 14; 6 a 15 %) */
int prueba_interfaz(const std::string &carpeta)
{
    const Size size{ 1920, 1080, 1280, 720 };
    const std::vector<Caja> mapa{ { 0, 1479, 1058, 2160 } };
    int mal = 0;
    for (const char *escena : { "color_juego", "color_juego_telefono" }) {
        const bool telefono = std::string(escena) != "color_juego";
        setenv("INTERFAZ", escena, 1);
        for (const Prueba &q : { Prueba{ 30, 1, 100, 0 }, Prueba{ 30, 1, 100, 60 }, Prueba{ 30, 1, 0, 90 } }) {
            Tarjeta g(carpeta, size, *busca_variante("integrado"));
            mueve(q, q.par), parada(g, q.par, 3);
            const unsigned parado = g.elementos();
            g.prepara(q.par), g.genera(q.par);
            const unsigned si = g.elementos();
            const double cortado = mal_en(g.lee("dst"), g.lee("real"), size, mapa);
            const bool bien = !parado && (telefono ? (si & 8u) != 0 : si == 0) && cortado < 5.0;
            std::printf("%s, %g %% y %g grados/s: elementos %u parado y %u en marcha, mapa mal %.2f %%%s\n", escena, q.velocidad, q.giro, parado, si, cortado,
                        bien ? "" : "  MAL");
            mal += !bien;
        }
    }
    setenv("INTERFAZ", "color_juego", 1);
    unsigned vistas = 0; /* cada caja, alguna vez en marcha (1..16) y alguna vez quieta (256..4096) */
    for (const Prueba &q : { Prueba{ 30, 1, 0, 0 }, Prueba{ 34, 1, 0, 0 }, Prueba{ 30, 1, 12, 0 }, Prueba{ 45, 1, 25, 0 }, Prueba{ 30, 1, 100, 0 }, Prueba{ 20, 1, 0, 4 },
                             Prueba{ 20, 1, 0, 60 }, Prueba{ 270, 1, 2, 0 } /* las barras, sobre un 83 % de cielo */ }) {
        Tarjeta g(carpeta, size, *busca_variante("integrado"));
        mueve(q, q.par), g.prepara(q.par), g.genera(q.par);
        const unsigned malas = g.cajas_mal(vistas);
        if (malas)
            std::printf("%g %% y %g grados/s: en las cajas %u se equivoca de si el mundo se mueve  MAL\n", q.velocidad, q.giro, malas);
        mal += malas != 0;
    }
    std::printf("cajas vistas en marcha %u y quietas %u\n", vistas & 31u, vistas >> 8);
    mal += (vistas & 31u) != 31u || vistas >> 8 != 31u;
    std::printf("interfaz: %s\n", mal ? "MAL" : "bien");
    return mal != 0;
}

/* el mapa escondido. Con un mapa a la vista (grande, pequeno o que deja ver el mundo por detras) nunca se da por escondido; sin el, si, al tercer
 * fotograma en marcha, y su sitio sale mejor que el fotograma anterior, que es lo que quedaba ahi. Y los cambios: se va, vuelve, se para todo */
constexpr Prueba kEnMarcha[] = { { 30, 1, 100, 0 }, { 30, 1, 100, 60 }, { 30, 1, 0, 90 }, { 15, 1, 250, 0 }, { 30, 1, 25, 0 }, { 30, 1, 0, 15 } };

int prueba_mapa_quieto(const std::string &carpeta, Size size, const std::vector<const char *> &escenas)
{
    int mal = 0;
    for (const char *escena : escenas) {
        const bool sin = std::string(escena).starts_with("color_juego_sinmapa"), hdr = std::string(escena).ends_with("+hdr");
        setenv("INTERFAZ", std::string(escena).substr(0, std::string(escena).find('+')).c_str(), 1);
        if (hdr)
            setenv("PQ", "394", 1); /* la curva de HDR, con el blanco de la interfaz del juego (hdr.glsl) */
        for (const Prueba &q : kEnMarcha) {
            Tarjeta g(carpeta, size, *busca_variante("integrado"));
            double gana = 1e9;
            int fallos = 0;
            mueve(q, q.par);
            for (int i = 0; i < 6; i++) {
                g.prepara(q.par + i), g.genera(q.par + i);
                fallos += g.mapa().escondido != (sin && i >= 2);
                const Picture real = g.lee("real");
                if (sin && i >= 2)
                    gana = std::min(gana, db_en(g.lee("dst"), real, size, kPanel) - db_en(g.lee("older"), real, size, kPanel));
            }
            const bool bien = !fallos && (!sin || gana > 2.5);
            if (sin || !bien)
                std::printf("%s, %g %% y %g grados/s: %d fotogramas con la respuesta que no es; el sitio del mapa, %.1f dB mejor que el fotograma anterior%s\n",
                            escena, q.velocidad, q.giro, fallos, sin ? gana : 0.0, bien ? "" : "  MAL");
            mal += !bien;
        }
        if (hdr)
            unsetenv("PQ");
    }
    return mal;
}

int prueba_mapa_cambia(const std::string &carpeta, Size size)
{
    int mal = 0;
    setenv("INTERFAZ", "color_juego", 1);
    Tarjeta g(carpeta, size, *busca_variante("integrado"));
    int n = 30;
    const auto pasa = [&](const char *que, const std::string &espera, const char *otra = nullptr) { /* por fotograma: s escondido, n no */
        std::string sale;
        for (size_t i = 0; i < espera.size(); i++, n++)
            g.prepara(n, i == 0 ? otra : nullptr), g.genera(n), sale += g.mapa().escondido ? 's' : 'n';
        std::printf("%s: %s%s\n", que, sale.c_str(), sale == espera ? "" : ("  MAL, se esperaba " + espera).c_str());
        mal += sale != espera;
    };
    mueve({ 30, 1, 100, 0 }, 30);
    pasa("con el mapa", "nnn");
    pasa("se va", "nnnss", "color_juego_sinmapa"); /* en el primero esta en un fotograma del juego y en el otro no */
    pasa("vuelve", "nnn", "color_juego");
    pasa("se va otra vez", "nnnss", "color_juego_sinmapa");
    pasa("vuelve el pequeno", "nnn", "color_juego_pequeno");
    pasa("se va otra vez", "nnnss", "color_juego_sinmapa");
    const auto marcha = movement;
    movement.speed = 0.0, movement.turn = 0.0;
    pasa("todo quieto: como estaba", "sss");
    movement = marcha;
    g.para_de_generar();
    pasa("despues de no generar: a la vista hasta verlo", "nnss");
    movement.speed = 0.0;
    pasa("vuelve con todo quieto", "ss", "color_juego"); /* nada se mueve: no hay con que saberlo, y tampoco se nota */
    movement = marcha;
    pasa("y en cuanto se mueve", "nn");
    return mal;
}

/* con el mapa escondido, su sitio va por el atajo como lo demas (sale algo mejor y cuesta menos); a la vista, nunca. mapaintegrado pinta de blanco
 * los pixeles que van por el */
int prueba_mapa_atajo(const std::string &carpeta, Size size)
{
    const auto parte = [&](const char *escena) {
        setenv("INTERFAZ", escena, 1);
        Tarjeta g(carpeta, size, *busca_variante("mapaintegrado"));
        mueve({ 30, 1, 100, 0 }, 30);
        for (int n = 30; n < 34; n++)
            g.prepara(n), g.genera(n);
        const Picture x = g.lee("dst");
        long si = 0, todos = 0;
        for (int y = kPanel.y0 * size.h / 2160; y < kPanel.y1 * size.h / 2160; y++)
            for (int a = kPanel.x0 * size.w / 3840; a < kPanel.x1 * size.w / 3840; a++, todos++)
                si += x[(static_cast<size_t>(y) * static_cast<size_t>(size.w) + static_cast<size_t>(a)) * 4] > 127;
        return 100.0 * static_cast<double>(si) / static_cast<double>(todos);
    };
    const double vista = parte("color_juego"), escondido = parte("color_juego_sinmapa");
    const bool bien = vista == 0.0 && escondido > 30.0;
    std::printf("el sitio del mapa, por el atajo: a la vista %.1f %%, escondido %.1f %%%s\n", vista, escondido, bien ? "" : "  MAL");
    return !bien;
}

int prueba_mapa(const std::string &carpeta, int parte) /* 1, 2 o 3: solo un tercio; 0: todo */
{
    const Size size{ 1920, 1080, 1280, 720 };
    int mal = 0;
    if (parte == 0 || parte == 1)
        mal += prueba_mapa_quieto(carpeta, size, { "color_juego", "color_juego_pequeno", "color_juego_velado" });
    if (parte == 0 || parte == 2)
        mal += prueba_mapa_quieto(carpeta, size, { "color_juego_sinmapa", "color_juego_sinmapa+hdr" });
    if (parte == 0 || parte == 3)
        mal += prueba_mapa_quieto(carpeta, size, { "color_juego_velado+hdr" }) + prueba_mapa_cambia(carpeta, size) + prueba_mapa_atajo(carpeta, size);
    std::printf("mapa escondido: %s\n", mal ? "MAL" : "bien");
    return mal != 0;
}

int foto(const std::string &carpeta, const Variante &v, Size size, int par, const std::string &donde)
{
    Tarjeta g(carpeta, size, v);
    parada(g, par);
    for (int i = del_entorno("ANTES"); i > 0; i--) /* los que ya se han visto moverse: el mapa escondido tarda tres en darse por tal */
        g.prepara(par - i), g.genera(par - i);
    g.prepara(par), g.genera(par);
    const Picture x = g.lee("dst"), real = g.lee("real");
    return write_ppm(donde + "/generado.ppm", x, size) && write_ppm(donde + "/real.ppm", real, size) &&
                   write_ppm(donde + "/error-x4.ppm", difference(x, real), size) ? 0 : 1;
}

int pelicula(const std::string &carpeta, const Variante &v, Size size, int primero, int cuantos)
{
    Tarjeta g(carpeta, size, v);
    for (int n = primero; n < primero + cuantos; n++) {
        g.prepara(n), g.genera(n);
        for (const char *cual : { "older", "dst" }) {
            const Picture p = g.lee(cual);
            if (std::fwrite(p.data(), 1, p.size(), stdout) != p.size())
                return 1;
        }
    }
    return 0;
}

/* las parejas que mide la consola son las del Mac: la misma camara, en los dos fotogramas y en el de en medio */
int misma_camara()
{
    int mal = 0;
    const Size size{ 3840, 2160, 2560, 1440 };
    const int32_t tam[5] = { size.w, size.h, size.rw, size.rh, size.rw };
    for (const pareja &p : PAREJAS) {
        const int n = static_cast<int>(p.centro + 0.5);
        const movimiento m = pareja_movimiento(&p);
        game_fps = p.fps;
        movement.speed = p.velocidad, movement.turn = p.giro * GRADOS, movement.centre = p.centro;
        for (const double cuando : { -0.5, 0.0, 0.5 }) {
            const escena_bloque a = scene_at(n - 0.5 + cuando, size), b = movimiento_en(&m, cuando / p.fps, (cuando - 1.0) / p.fps, tam, 30, 60);
            const float *const x = &a.cam_now[0], *const y = &b.cam_now[0];
            for (int i = 0; i < 4; i++)
                mal += std::abs(x[i] - y[i]) > 1e-3f || std::abs(a.cam_before[i] - b.cam_before[i]) > 1e-3f || std::abs(a.turn[i] - b.turn[i]) > 1e-5f;
        }
    }
    std::printf("camara de la consola: %s\n", mal ? "MAL" : "bien");
    game_fps = 30.0;
    return mal;
}

/* las ocho parejas que mide la consola (prototipo/vrr/parejas.h), en esta GPU: para comparar con su parejas.csv */
int las_parejas(const std::string &carpeta)
{
    const Size size{ 3840, 2160, 2560, 1440 };
    for (const pareja &p : PAREJAS)
        for (const char *cual : { "fgng", "campo2atajo16" }) {
            const int n = static_cast<int>(p.centro + 0.5);
            game_fps = p.fps;
            movement.speed = p.velocidad, movement.turn = p.giro * GRADOS, movement.centre = p.centro;
            Tarjeta g(carpeta, size, *busca_variante(cual));
            g.prepara(n), g.genera(n);
            const Picture x = g.lee("dst"), real = g.lee("real");
            std::printf("Mac,%s,%s,%.2f,%.3f\n", p.nombre, cual, p.fps, psnr(x, real));
        }
    return 0;
}

/* la prueba: la GPU hace la imagen de la CPU, y la version barata no sale peor que FGNG ni toca mas la interfaz */
int prueba(const std::string &carpeta)
{
    const Size size{ 1920, 1080, 1280, 720 };
    int mal = paridad(carpeta, *busca_variante("fgng")) + misma_camara();
    for (const Prueba &q : { Prueba{ 30, 0, 100, 0 }, Prueba{ 15, 0, 200, 0 }, Prueba{ 30, 0, 100, 90 } }) {
        double db[2], suelo[2];
        int hud[2], copia = 0;
        for (int k = 0; k < 2; k++) {
            Tarjeta g(carpeta, size, *busca_variante(k ? "campo2atajo16" : "fgng"));
            mueve(q, q.par), g.prepara(q.par), g.genera(q.par);
            const Picture x = g.lee("dst"), real = g.lee("real");
            db[k] = psnr(x, real), hud[k] = hud_wrong(x, real), suelo[k] = sombra(x, real, size), copia += k ? g.copia_mal(q.par) : 0;
        }
        const double atajo = por_el_atajo(carpeta, *busca_variante("mapa16"), size, q.par);
        std::printf("%g %% y %g grados/s: FGNG %.2f dB, HUD %d, sombra %.2f dB; barata %.2f dB, HUD %d, sombra %.2f dB, copia mal %d\n", q.velocidad, q.giro,
                    db[0], hud[0], suelo[0], db[1], hud[1], suelo[1], copia);
        mal += db[1] < db[0] - 0.5 || hud[1] > hud[0] + 20 || suelo[1] < suelo[0] - 0.5 || atajo < 50 || copia;
    }
    std::printf("metal: %s\n", mal ? "MAL" : "bien");
    return mal != 0;
}

} // namespace

int main(int argc, char **argv)
{
    @autoreleasepool {
        const std::string carpeta = argc > 3 ? argv[1] : "", modo = argc > 3 ? argv[3] : "";
        const Variante *const v = argc > 3 ? busca_variante(argv[2]) : nullptr;
        if (!v)
            muere("uso: al principio de metal.mm");
        if (modo == "paridad")
            return paridad(carpeta, *v);
        if (modo == "parejas")
            return las_parejas(carpeta);
        if (modo == "pruebainterfaz")
            return prueba_interfaz(carpeta);
        if (modo == "pruebamapa")
            return prueba_mapa(carpeta, argc > 4 ? number(argv[4]) : 0);
        if (modo == "prueba")
            return prueba(carpeta);
        if (argc < 13)
            muere("faltan datos");
        const Size size{ number(argv[4]), number(argv[5]), number(argv[6]), number(argv[7]) };
        game_fps = std::strtod(argv[8], nullptr);
        if (modo == "recorrido" || modo == "pelicula" || modo == "parpadeo" || modo == "fotograma") {
            recorrido = busca_recorrido(argv[9]);
            if (!recorrido || argc != 13)
                muere("uso: al principio de metal.mm");
            if (modo == "fotograma")
                return foto(carpeta, *v, size, number(argv[10]), argv[12]);
            if (modo == "parpadeo")
                return parpadeo(carpeta, *v, size, argv[9], number(argv[10]), number(argv[12]));
            return modo == "pelicula" ? pelicula(carpeta, *v, size, number(argv[10]), number(argv[12]))
                                      : recorre(carpeta, *v, size, argv[9], number(argv[10]), number(argv[11]), number(argv[12]));
        }
        std::vector<Prueba> pruebas;
        for (int i = 10; i + 3 < argc; i += 4)
            pruebas.push_back({ number(argv[i]), number(argv[i + 1]), std::strtod(argv[i + 2], nullptr), std::strtod(argv[i + 3], nullptr) });
        if (pruebas.empty())
            muere("faltan datos");
        mueve(pruebas[0], pruebas[0].par);
        if (modo == "coste")
            return coste(carpeta, *v, size, number(argv[9]), pruebas);
        if (modo == "calidad")
            return calidad(carpeta, *v, size, number(argv[9]), pruebas);
        if (modo == "interfaz")
            return interfaz(carpeta, *v, size, number(argv[9]), pruebas);
        if (modo == "sombra")
            return mide_sombra(carpeta, *v, size, number(argv[9]), pruebas);
        if (modo == "mapa")
            return por_el_atajo(carpeta, *v, size, pruebas[0].par) < 0;
        if (modo == "foto")
            return foto(carpeta, *v, size, pruebas[0].par, argv[9]);
        muere("uso: al principio de metal.mm");
    }
}
