/* prototipo_vrr_test.cpp - el prototipo de 28 a 56 (prototipo/vrr) sobre la consola de mentira. SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   prototipo_vrr_test <build>/release/shaders [imagen | medida | programa | tropiezos | rechazos | faltas [carpeta de salida]]
 *
 * 1. Un fotograma de cada version por las ordenes de GPU de la consola, con los shaders en C++.
 * 2. El programa entero en una pantalla con VRR: lo que cuenta tiene que ser lo que ha pasado, sin dibujar en una imagen que se ve.
 * 3. Lo que puede fallar: fotogramas lentos, siestas largas, la pantalla que rechaza o se para, sin VRR, la GPU que no responde.
 */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>

#include "../../prototipo/mac/un_tramo.hpp"

extern "C" int prototipo_main(void);

namespace {

int fallos;
std::string carpeta = "build/vrr/salida";

void espera(bool bien, const std::string &que)
{
    std::printf("  %s  %s\n", bien ? "ok " : "MAL", que.c_str());
    fallos += !bien;
}

void limpio(const falsa::State &s, const std::string &que)
{
    espera(s.faults.empty(), que + ": sin escribir en imagenes a la vista, sin mezclar fotogramas ni versiones");
    for (size_t i = 0; i < s.faults.size() && i < 5; i++)
        std::printf("       %s\n", s.faults[i].c_str());
}

bool dice(const falsa::State &s, const std::string &texto)
{
    for (const std::string &linea : s.log)
        if (linea.find(texto) != std::string::npos)
            return true;
    return false;
}

/* el numero que sigue a `que` en el tramo n (desde 1) */
double numero(const falsa::State &s, unsigned n, const std::string &que)
{
    bool dentro = false;
    for (const std::string &linea : s.log) {
        if (linea.rfind("Tramo ", 0) == 0)
            dentro = std::atoi(linea.c_str() + 6) == static_cast<int>(n);
        const size_t donde = linea.find(que);
        if (dentro && donde != std::string::npos)
            return std::atof(linea.c_str() + donde + que.size());
    }
    return -1.0;
}

bool cerca(double a, double b, double cuanto) { return std::fabs(a - b) < cuanto; }

/* el momento de la escena (en 1/60 s a velocidad 1) que tiene que haber en una imagen con ese nombre */
double momento(uint64_t nombre)
{
    const uint64_t tramo = (nombre >> 33) - 1u; /* cuenta_nombre */
    if (tramo >= TRAMOS_N)
        return 0.03 * 60.0;
    const movimiento &m = *TRAMOS[tramo].mueve;
    return m.velocidad * ((static_cast<double>(nombre >> 1 & 0xffffffffu) - 1e6) / 1e6 + m.sitio) * 60.0;
}

falsa::Settings consola_normal()
{
    falsa::Settings a;
    a.scene_ms = 5.0;
    a.longest_ms = kLargo;
    a.moment = momento;
    a.folder = carpeta;
    return a;
}

falsa::State entero(const falsa::Settings &ajustes, int quiero)
{
    int resultado = -1;
    const falsa::State s = falsa::run(ajustes, [&] { resultado = prototipo_main(); });
    espera(s.ended || resultado == quiero, "el programa termina con " + std::to_string(quiero));
    return s;
}

const std::string kReales = "FPS reales (dibujados por la escena):", kGenerados = "FPS interpolados (generados por FGNG):",
                  kMostrados = "FPS mostrados en pantalla:", kDesvio = "desviacion ", kMaximo = ", maximo ", kRepetidas = "Repetidas ",
                  kDesorden = "fuera de orden ", kAnade = "con la misma carga: ", kFgng = "FGNG entero ";

/* --- 1 --- */

double nota(taller *t, const pareja &p, int barata)
{
    const plan_sizes &s = t->sizes;
    const int32_t tam[5] = { s.w, s.h, s.rw, s.rh, static_cast<int32_t>(t->links.motion.pitch) };
    const movimiento m = pareja_movimiento(&p);
    const auto dibuja = [&](double cuando, encargo e) {
        const escena_bloque b = movimiento_en(&m, cuando / p.fps, (cuando - 1.0) / p.fps, tam, 28, 56);
        e.scene = &b;
        gpu_wait(taller_frame(t, &e));
    };
    encargo e{};
    e.vectors = 1, e.cheap = barata;
    dibuja(-0.5, e);
    e.real = 1, e.slot = 1, e.make = 1, e.made = TALLER_REAL + 1u;
    dibuja(0.5, e);
    encargo verdad{};
    verdad.real = 2;
    dibuja(0.0, verdad);
    return cuenta_psnr(static_cast<const uint8_t *>(taller_picture(t, TALLER_REAL + 1u)), static_cast<const uint8_t *>(taller_picture(t, 2)),
                       static_cast<uint32_t>(s.w), static_cast<uint32_t>(s.h), 1, ng_tiled_offset);
}

void prueba_imagen()
{
    std::printf("Un fotograma de cada version por las ordenes de GPU de la consola, 640 x 360:\n");
    falsa::Settings ajustes;
    ajustes.run_shaders = true;
    static taller t;
    for (const size_t i : { size_t{ 0 }, size_t{ 5 } }) {
        double tal_cual = 0.0, barata = 0.0;
        int abierto = -1;
        const falsa::State s = falsa::run(ajustes, [&] {
            abierto = taller_open(&t, 640, 360, 426, 240);
            if (abierto == 0)
                tal_cual = nota(&t, PAREJAS[i], 0), barata = nota(&t, PAREJAS[i], 1);
            taller_close(&t);
        });
        std::printf("       %s: tal cual %.2f dB, optimizado %.2f dB\n", PAREJAS[i].nombre, tal_cual, barata);
        espera(abierto == 0 && tal_cual > 26.0 && barata > tal_cual - 0.5 && barata != tal_cual, "las dos generan, y no son la misma");
        limpio(s, PAREJAS[i].nombre);
    }
}

/* las medidas, con una pantalla inventada de la que se sabe todo */
uint64_t fila(uint32_t w, uint32_t x, uint32_t y) { return 4ull * (static_cast<uint64_t>(y) * w + x); }

void prueba_medida()
{
    std::printf("Las cuentas de medida.c, con numeros sabidos:\n");
    constexpr uint32_t kReales = 108; /* los 8 primeros no cuentan */
    static medida_fotograma f[kReales];
    static cuenta_muestra m[2 * kReales];
    uint32_t n = 0;
    uint64_t hora = 500000; /* la de la pantalla, en us, 3 s por detras de la del programa */
    for (uint32_t i = 0; i < kReales; i++) {
        f[i].momento = 1000000u + 35600u * i;
        f[i].gpu_ms[0] = 30.0f, f[i].gpu_ms[3] = i % 2 ? 2.0f : 1.0f;
        hora += 18000u;
        m[n++] = { (hora + 3000000u + (i == 50 ? 0u : 400u)) * 1000u, hora, cuenta_nombre(7, f[i].momento - 17800u, 1) };
        hora += i == 60 ? 37600u : 17600u;
        m[n++] = { (hora + 3000000u + 700u) * 1000u, hora, cuenta_nombre(7, f[i].momento, 0) };
        f[i].empieza = (hora + 3000000u - (i % 10 ? 50000u : 60000u)) * 1000u;
    }
    medida r;
    espera(medida_tramo(&r, m, n, 7, f, kReales, kLargo) == 0 && r.propia == 1, "hay medida, con la hora de la pantalla");
    /* 100 reales y 100 generados; el primero que cuenta es el real 8 menos su generado: 199 cambios */
    espera(r.cambios == 199 || r.cambios == 198, "quita el arranque");
    espera(cerca(r.reales + r.generados, r.mostrados, 1e-9) && cerca(r.reales, 1000.0 / (35.6 + 20.0 / 99.5), 0.1) && cerca(r.generados, r.reales, 0.3),
           "reales, generados y mostrados por segundo");
    espera(cerca(r.antes_generado, 18.0, 1e-6) && cerca(r.antes_real, 17.6 + 20.0 / 99.5, 0.05), "hasta la generada y hasta la real");
    espera(r.repetidas == 1 && r.desorden == 0 && cerca(r.maximo, 37.6, 1e-6) && cerca(r.minimo, 17.6, 1e-6) && cerca(r.p99, 18.0, 1e-6), "una repetida, y los extremos");
    espera(cerca(r.tiron, 0.2 + 19.6 / 199.0, 0.01) && cerca(r.tiron95, 0.2, 1e-6), "lo que se aparta de la escena");
    espera(cerca(r.espera, 50.0, 0.01) && cerca(r.espera95, 60.0, 0.01), "la espera, con el desfase de los dos relojes quitado");
    espera(cerca(r.gpu[0], 30.0, 1e-3) && cerca(r.gpu[3], 1.5, 1e-3) && cerca(r.gpu_total95, 32.0, 1e-3), "el tiempo de GPU por grupos");
    std::swap(m[100].nombre, m[102].nombre);
    espera(medida_tramo(&r, m, n, 7, f, kReales, kLargo) == 0 && r.desorden > 0, "ve las que salen fuera de orden");
    espera(medida_tramo(&r, m, n, 6, f, kReales, kLargo) != 0 && medida_tramo(&r, m, n, 7, f, 8, kLargo) != 0, "sin imagenes no hay medida");

    static uint8_t uno[4 * 128 * 64], otro[4 * 128 * 64];
    for (uint32_t y = 0; y < 32; y++)
        for (uint32_t x = 32; x < 64; x++)
            uno[fila(128, x, y)] = 60;
    espera(cerca(medida_mal(uno, otro, 128, 64, fila), 12.5, 1e-9), "la parte mala: 1 cuadro de 8"); /* 60 en un canal: 17,3 dB en ese cuadro */
    espera(cerca(medida_zona_db(uno, otro, 128, { 32, 0, 64, 32 }, fila), 10.0 * std::log10(255.0 * 255.0 * 3.0 / 3600.0), 1e-6) &&
               medida_zona_db(uno, otro, 128, { 64, 0, 128, 64 }, fila) == 99.0, "los dB solo de su zona");

    ritmo regular{ RITMO_REGULAR, 16683333u, 0, 0 }, tal_cual{ RITMO_FGNG, 16683333u, 0, 0 };
    uint64_t fin = 1000000000u, a = 0, b = 0;
    for (int i = 0; i < 60; i++)
        fin += 35636000u, a = ritmo_hueco(&regular, fin), b = ritmo_hueco(&tal_cual, fin);
    espera(a > 17700000u && a < 17830000u && b == 0, "a 28 por segundo solo el regular separa el real: medio intervalo");
    for (int i = 0; i < 60; i++)
        fin += 33366666u, a = ritmo_hueco(&regular, fin);
    espera(a == 0 || a < 17020000u, "a 30 por segundo van seguidos");
}

/* --- 2 --- */

void cuentas(const falsa::State &s, unsigned n, double reales, double margen)
{
    const double r = numero(s, n, kReales), g = numero(s, n, kGenerados), m = numero(s, n, kMostrados);
    char texto[160];
    std::snprintf(texto, sizeof texto, "tramo %u: %.2f reales + %.2f generados = %.2f mostrados", n, r, g, m);
    espera(cerca(r, reales, margen) && (TRAMOS[n - 1].genera ? cerca(g, r, 0.2) : g == 0.0) && cerca(m, r + g, 0.05), texto);
}

void prueba_programa()
{
    std::printf("El programa entero, con los tiempos de FGNG medidos en la consola:\n");
    const falsa::State s = entero(consola_normal(), 0);
    for (const std::string &linea : s.log)
        std::printf("       | %s\n", linea.c_str());
    limpio(s, "todo");
    espera(dice(s, "59.94 Hz") && dice(s, "47.94 Hz"), "dice a cuanto va la pantalla con imagenes y sin ellas");
    const double juego = 32.55; /* la media de CARGA_INTENSA, que casi nunca pasa del tope */
    cuentas(s, 1, 1000.0 / 33.4, 0.3);
    cuentas(s, 2, 1000.0 / (juego + 3.15), 0.4);
    cuentas(s, 3, 1000.0 / (juego + 3.15), 0.4);
    cuentas(s, 4, 1000.0 / (juego + 0.12 + 1.06 / 4 + 1.4), 0.4);
    espera(numero(s, 4, kMostrados) > numero(s, 3, kMostrados) + 0.8, "el optimizado, al gastar menos, ensena mas imagenes");
    espera(cerca(numero(s, 3, kFgng), 3.15, 0.1) && cerca(numero(s, 4, kFgng), 1.785, 0.1), "lo que tarda FGNG es lo que tarda");
    espera(numero(s, 3, kDesvio) < 0.6 && numero(s, 2, kDesvio) > 2.0 * numero(s, 3, kDesvio), "el ritmo regular se nota frente al de FGNG");
    for (unsigned n = 1; n <= TRAMOS_N; n++)
        espera(numero(s, n, kDesorden) == 0.0 && (!TRAMOS[n - 1].genera || numero(s, n, kMaximo) > 0.0), "tramo " + std::to_string(n) + ": en orden");
    espera(numero(s, 1, kDesvio) < 0.5 && numero(s, 1, kRepetidas) == 0.0, "sin FGNG, cada imagen dos refrescos, como en el juego");
    const std::string ve = "hasta que se ve: ";
    for (const auto &[n, sin] : { std::pair{ 3u, 1u }, std::pair{ 7u, 5u } })
        espera(numero(s, n, kAnade) > 5.0 && numero(s, n, kAnade) < 25.0 && cerca(numero(s, n, kAnade), numero(s, n, ve) - numero(s, sin, ve), 0.11),
               "tramo " + std::to_string(n) + ": la latencia que anade, contra el tramo sin FGNG de su misma carga");
    espera(s.notes == 1, "un solo aviso, al final");
}

/* --- 3 --- */

/* de 25 por segundo a la mitad de carga de golpe: el fotograma siguiente acaba antes de que le toque salir al real que espera */
void prueba_carga_que_cae()
{
    std::printf("La carga cae de golpe:\n");
    static float carga[CARGAS_N];
    for (uint32_t i = 0; i < CARGAS_N; i++)
        carga[i] = i / 40 % 2 ? 6.0f : 60.0f;
    falsa::Settings a = consola_normal();
    a.moment = momento_de_un_tramo;
    static bucle_datos d;
    medida m{};
    int resultado = -1;
    const falsa::State s = falsa::run(a, [&] { resultado = un_tramo({ "", 1, 0, RITMO_REGULAR, &SEGUIDO, carga, 0.0 }, &m, &d); });
    std::printf("       %u reales sin ensenar, %u fuera de orden\n", d.tirados, m.desorden);
    espera(resultado == 0 && m.desorden == 0, "ninguna imagen sale detras de otra mas nueva");
    espera(d.tirados >= 1 && d.tirados <= 6, "los reales que ya no llegan se dejan, y se cuentan");
    limpio(s, "carga que cae");
}

void prueba_tropiezos()
{
    std::printf("Un fotograma 40 ms mas lento en medio del tramo 3:\n");
    falsa::Settings a = consola_normal();
    falsa::State s = falsa::run(a, [] { prototipo_main(); });
    const int antes = s.submissions - static_cast<int>((TRAMOS_N - 2) * (CARGAS_N + 1u)) + 100;
    a.slow_at = antes, a.slow_ms = 40.0;
    const falsa::State lento = entero(a, 0);
    limpio(lento, "fotograma lento");
    espera(numero(lento, 3, kRepetidas) >= 1.0 && numero(lento, 3, kRepetidas) <= 3.0 && numero(lento, 3, kDesorden) == 0.0 &&
               numero(lento, 4, kRepetidas) == numero(s, 4, kRepetidas),
           "se ve el tropiezo, en su tramo, y se recupera");
    espera(numero(lento, 3, kMaximo) > 30.0, "la pausa queda en la medida");

    std::printf("Siestas hasta 1 ms mas largas de lo pedido:\n");
    a = consola_normal();
    a.nap_late_ms = 1.0;
    const falsa::State dormido = entero(a, 0);
    limpio(dormido, "siestas largas");
    espera(numero(dormido, 3, kDesvio) < 1.2 && numero(dormido, 3, kRepetidas) == 0.0, "el ritmo aguanta");

    std::printf("Un FGNG tan caro que no da tiempo:\n");
    a = consola_normal();
    a.resolve_ms = 14.0;
    const falsa::State caro = entero(a, 0);
    limpio(caro, "FGNG caro");
    espera(dice(caro, "IRREGULAR") && numero(caro, 3, kRepetidas) > 20.0, "lo dice: irregular, con las repetidas contadas");
}

void prueba_pantallas()
{
    std::printf("Pantallas que no sirven:\n");
    falsa::Settings a = consola_normal();
    a.longest_ms = 0.0;
    falsa::State s = entero(a, 1);
    espera(dice(s, "VRR no esta funcionando") && s.notes == 1, "sin VRR: avisa y no hace la prueba");
    limpio(s, "sin VRR");

    a = consola_normal();
    a.refresh_ms = 1000.0 / 119.88;
    s = entero(a, 1);
    espera(dice(s, "no va a 60 Hz") && s.notes == 1, "a 120 Hz: avisa y no hace la prueba");

}

/* la pantalla deja de aceptar imagenes, o no suelta ninguna; durante la revision del VRR el aviso es otro */
void prueba_rechazos()
{
    std::printf("La pantalla falla a medias:\n");
    falsa::Settings a;
    falsa::State s;
    for (const int en : { 1, 40, 200, 700, 701, 702, 703, 1300, 1301 }) {
        a = consola_normal();
        a.flips_refused_at = en;
        s = entero(a, 1);
        limpio(s, "la pantalla rechaza la imagen " + std::to_string(en));
        espera(s.notes == 1 && dice(s, en == 40 ? "no va a 60 Hz con una imagen en cada refresco" : "ha dejado de responder") && (en < 200 || dice(s, "imagen rechazada")), "avisa y termina");
    }
    for (const int en : { 100, 300, 800, 801 }) {
        a = consola_normal();
        a.stuck_at = en;
        s = entero(a, 1);
        limpio(s, "la pantalla se queda parada en la imagen " + std::to_string(en));
        espera(s.notes == 1 && dice(s, en == 100 ? "no va a 60 Hz con una imagen en cada refresco" : "no suelta ninguna imagen"), "avisa y termina");
    }
}

void prueba_faltas()
{
    std::printf("Lo que puede faltar:\n");
    falsa::Settings a;
    falsa::State s;
    for (const int en : { 1, 60, 500 }) {
        a = consola_normal();
        a.lost_at = en;
        s = entero(a, 3);
        espera(s.ended && s.submissions == en, "la GPU no responde en el trabajo " + std::to_string(en) + ": se cierra sin mandar nada mas");
    }

    a = consola_normal();
    a.blind = true;
    s = falsa::run(a, [] { prototipo_main(); });
    espera(s.notes == 1 && !dice(s, "FPS mostrados en pantalla:"), "la pantalla no dice que ensena: ni cifras ni exito");
    limpio(s, "sin datos de la pantalla");

    a = consola_normal();
    a.game = "PPSA01547";
    s = entero(a, 1);
    espera(s.submissions == 0 && !s.taken && dice(s, "PPSA01547"), "con el juego abierto: avisa, sin tocar memoria ni GPU");

    a = consola_normal();
    a.memory = 350u << 20;
    s = entero(a, 0);
    espera(dice(s, "Probando 1920 x 1080") && dice(s, "Resumen"), "sin memoria para 4K: sigue a 1080p");
    limpio(s, "1080p");
    a.memory = 1u << 20;
    s = entero(a, 1);
    espera(s.submissions == 0 && s.notes == 1, "sin memoria: avisa y no manda nada a la GPU");

    a = consola_normal();
    a.folder = "build/vrr/no-existe";
    s = entero(a, 0);
    espera(dice(s, "No se puede escribir") && dice(s, "Resumen"), "sin donde escribir los datos: lo dice y mide igual");
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2 || !falsa::load_shaders(argv[1])) {
        std::printf("uso: prototipo_vrr_test <carpeta de shaders> [parte [carpeta de salida]]\n");
        return 2;
    }
    const std::string solo = argc > 2 ? argv[2] : "";
    if (argc > 3)
        carpeta = argv[3];
    if (solo.empty() || solo == "imagen")
        prueba_imagen();
    if (solo.empty() || solo == "medida")
        prueba_medida();
    if (solo.empty() || solo == "programa")
        prueba_programa();
    if (solo.empty() || solo == "tropiezos")
        prueba_tropiezos(), prueba_carga_que_cae();
    if (solo.empty() || solo == "rechazos")
        prueba_pantallas(), prueba_rechazos();
    if (solo.empty() || solo == "faltas")
        prueba_faltas();
    std::printf(fallos ? "prototipo_vrr_test: %d fallos\n" : "ok prototipo_vrr_test\n", fallos);
    return fallos != 0;
}
