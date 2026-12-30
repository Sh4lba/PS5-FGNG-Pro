# PS5-FGNG-Pro

*[Español](README_ES.md)*

> **Experimental research. This is not a usable frame-generation mod for GTA VI.** It has generated frames inside the game twice, for minutes at a time. The second time the player said it looked right, except for a trail where the minimap is when the game hides it.

A fork of [Swordpdf/ps5-fgng](https://github.com/Swordpdf/ps5-fgng) that studies one question: can FGNG turn 30 FPS into 60 on an **original retail copy** of GTA VI, `PPSA01547` version `01.003.000`, on a PS5 Pro with firmware 14.23?

## Where to find things

| You are looking for | Go to |
|---|---|
| **How to replicate it**, step by step, with what to expect at each one | **[docs/fork/REPLICATE.md](docs/fork/REPLICATE.md)** |
| **The programs**, ready to use, with checksums | **[Releases](https://github.com/Sh4lba/PS5-FGNG-Pro/releases)** |
| The whole story in two pages | [General report](docs/fork/REPORT.md) |
| Every test, in order, with its mistakes | [Full notebook, in Spanish](docs/fork/INFORME-INTERNO.md) |
| The raw logs of the console and of the Mac tests | [`registros/`](registros) |
| **The tables**: what each of the 34 CSV files holds, what its columns mean, what made it | **[`data/README.md`](data/README.md)** |
| The results, explained table by table | [BENCHMARKS.md](BENCHMARKS.md) |
| What works on which console, firmware and game version | [COMPATIBILITY.md](COMPATIBILITY.md) |
| What was proven, what failed and which ideas were wrong | [RESEARCH.md](RESEARCH.md) |
| Known defects | [KNOWN_ISSUES.md](KNOWN_ISSUES.md) |
| What comes next | [ROADMAP.md](ROADMAP.md) · [CHANGELOG.md](CHANGELOG.md) |
| How to help | [CONTRIBUTING.md](CONTRIBUTING.md) |
| How to use FGNG itself (supported games, download, settings) | [the original README](docs/README-FGNG.md) and [Swordpdf/ps5-fgng](https://github.com/Swordpdf/ps5-fgng) |

![The real frame, the one stock FGNG generates and the one the cheaper version generates, in a fast turn and at 122 km/h](docs/fork/recorridos.png)

*Real frame, stock FGNG, cheaper FGNG. Top: a 180°/s turn; bottom: 122 km/h. The prototype's own scene on a Mac GPU, not the game.*

## What you can reuse

| For your own project | File |
|---|---|
| Real timings of 8,734 GTA VI frames, to test pacing without a console | [`tests/host/ritmo_traza.csv`](tests/host/ritmo_traza.csv) |
| Even pacing of one generated frame per real one on a 48–60 Hz VRR screen | [`prototipo/vrr/ritmo.h`](prototipo/vrr/ritmo.h) |
| The shortcut that cuts the cost of the last pass, for 8-bit and 10-bit pictures | [`atajo.glsl`](shaders/prototipo/atajo.glsl), [`atajo10.glsl`](shaders/integra/atajo10.glsl) |
| The half-size motion field | [`snap_medio.comp`](shaders/prototipo/snap_medio.comp) |
| Every change made to FGNG's core for 10-bit pictures, interface edges and the hidden minimap | [`tools/nucleo_integrado.py`](tools/nucleo_integrado.py) |
| Running and timing FGNG's passes on a Mac GPU | [`prototipo/mac/metal.mm`](prototipo/mac/metal.mm), [`tools/mac/glsl2msl.py`](tools/mac/glsl2msl.py) |
| Compiling the shaders without a PSBC build | [`tools/mac/build_shaders.js`](tools/mac/build_shaders.js) |
| A model of the console's direct memory, to see whether something fits | [`presupuesto/`](presupuesto) |
| A check that a console program cannot write to another process | [`tools/check_solo_lee.py`](tools/check_solo_lee.py) |
| A check of the page alignment the console asks of an application | [`herramientas/revisar_ejecutable.py`](herramientas/revisar_ejecutable.py) |
| Sending a test to the console once and keeping its log until the game closes | [`herramientas/consola/`](herramientas/consola) |
| Breaking the code on purpose to see whether the tests notice | [`herramientas/errores_a_proposito.py`](herramientas/errores_a_proposito.py) |

## Status

| Part | State | Evidence |
|---|---|---|
| Stand-alone prototype (its own test scene) | **Works on a PS5 Pro**: 29.97 real + 29.97 interpolated = 59.94 shown, at 4K | Measured on the console |
| FGNG inside GTA VI 01.003.000 | **Generates, with defects left.** 29.96 real + 29.86 interpolated = 59.89 shown over 201 s of normal play, FGNG 1.49 ms on the GPU. The first run had been stopped because the picture was cut at the sides | Measured on the console, two runs |
| Colour, depth and motion descriptors of the game | Readable, 679 of 679 samples | Measured on the console |
| Command list FGNG would write to | Confirmed: open in 22,292 of 22,292 upscaler calls | Measured on the console |
| Video memory for FGNG | **Works with 592 MiB** less for the game, ten minutes, 0 refusals | Measured on the console |
| FGNG's core inside the game, generation held off | **Works.** The core ran, the GPU answered 100 of 100 test drawings and the copy and layout tests were exact. No frame was generated | Measured on the console |
| GPU time left by the game | **Not enough in heavy scenes.** 0.5–1.4 ms free there; FGNG needs about 3.15 ms at 4K. With a load of that size the game fell from 30 to about 28 FPS. Light scenes have room | Measured on the console |
| 28 → 56 on a VRR screen, for those scenes | Regular in simulation, and now with the prototype (below). Not tried in the game. FGNG's even pacing has to be allowed outside 120 Hz modes | Simulated from console timings; prototype measured |
| Cheaper FGNG (half-size motion field and a shortcut in the last pass) | About half the cost at similar quality. Still more than the 0.8 ms free in heavy scenes, so not enough for a fixed 60 | Measured on the console with the prototype, and on a Mac GPU |
| Prototype version 4: 28 → 56 with VRR and the cheaper passes, own test scene under loads timed in the game | **Works on a PS5 Pro**: 29.06 real + 29.06 interpolated = 58.11 shown at 4K, no repeated picture in heavy load. The cheaper passes cost 1.65–2.12 ms, stock 3.23–3.82. In very fast turns both still break nearby thin objects | Measured on the console, one run |
| Integration loader: the cheaper FGNG connected to the game, generation held off | **Works.** The game's upscaler called FGNG's piece once per frame (30 a second) with usable pictures, the game stayed at 29.97 and everything was taken out again. Probably menu or loading, not a heavy scene. No frame generated | Measured on the console, one run |
| Correction for the cut picture | Reproduced and corrected on a Mac GPU. In the next run the player said it looked right | Mac GPU, and the player's word |
| Trail where a hidden minimap would be | **Corrected on a Mac GPU, not tried on the console.** With 10-bit pictures stock FGNG always takes the minimap as visible | Seen on the console; reproduced and corrected on a Mac GPU |
| Game's video memory with FGNG in | **Very tight:** 5,605 of 5,644 MiB at the worst moment, 0 refusals. The next build takes 448 MiB instead of 592, which gives 144 back. Not tried on the console | Measured on the console; the new figure is simulated |
| The game after a test | **It crashed once,** about an hour after the second generating run, in the same session (CE-108255-1). Cause not shown. Close and reopen the game after every test | Console error record |
| Known heavy scenes with generation on | **Not measured.** Expected 57.6–59.1 shown if FGNG costs 1.4–1.8 ms there | Simulated, with the game's measured GPU load |

**Real** frames are drawn by the game. **Interpolated** frames are computed by FGNG between two real ones. **Shown** is their sum. Interpolation makes motion smoother; it does not make the controls respond faster, and it adds at least 16.7 ms of latency at 60 Hz.

## Why stock FGNG does not work in this copy

1. FGNG reads and patches the game's code. On this retail copy the code is execute-only and cannot be read.
2. FGNG's pieces need 4,208 bytes of padding in the code. This version has 1,876.
3. A design that hooks through data pointers avoids both, and is the one that generated frames. It still needs writable hooks and executable memory inside the running game. The programs that do it (`arranque/`, `lectura/`, `entrada/`, `carga/`, `integra/`) are tests, not a mod: they run once, for minutes, and withdraw.

See [RESEARCH.md](RESEARCH.md), including what failed.

## Code map

Folder names, comments and messages are mostly in Spanish. `core/`, `gpu/`, `switches/`, `web/`, `assets/` and FGNG's own shaders are upstream's, unchanged.

| Folder | What it is | Touches the game? |
|---|---|---|
| `prototipo/` | Stand-alone prototype with its own scene; `prototipo/vrr` is version 4 | No |
| `prototipo/mac/` | A stand-in console and the Mac GPU bench | No |
| `presupuesto/` | Model of the console's direct memory | No |
| `sonda/`, `cronologia/`, `seguimiento/` | Read-only measuring | Only reads |
| `arranque/`, `compacto/` | Launch test, and the single merged piece | Yes, in RAM |
| `lectura/` | Reads the picture descriptors and the command list from inside | Yes, in RAM |
| `entrada/` | FGNG's core in the game, generation held off | Yes, in RAM |
| `carga/` | Measures the GPU time the game leaves free | Yes, in RAM |
| `integra/` | The integration loader: connects, measures, watches and withdraws | Yes, in RAM |
| `registros/` | Raw logs, see its index | No |
| `herramientas/` | Scripts that make the tables, package the prototype and talk to the console, deliberate errors, x86 emulation of the pieces | No |
| `tests/host/` | Tests, upstream's and these | No |

Upstream files with changes: `Makefile`, `common/ng_game.h`, `games/games.c`, `loader/inject.c`, `loader/main.c`, `tools/check_blob.py` and four tests. The game's places for 01.003.000 are in `games/gta6/01.003.000/game.c` and `sonda/posiciones.h`.

## Building

Same requirements as upstream, plus an SDK whose start-up code knows firmware 14.23. The [guide](docs/fork/REPLICATE.md#the-versions-used) gives the exact versions of the SDK and the compiler.

```bash
make prototipo-ps5
make vrr-ps5
make cronologia
make test
```

`prototipo-ps5` is the stand-alone prototype. `cronologia` is a read-only measuring tool; its build fails if the program contains a function that writes to another process.

On a Mac, `source herramientas/entorno.sh` first; set `PS5_PAYLOAD_SDK` for the console programs. On Apple Silicon four of upstream's test groups cannot run ([known issue 8](KNOWN_ISSUES.md)), so `make test` stops there.

The compiled programs are on the [releases page](https://github.com/Sh4lba/PS5-FGNG-Pro/releases). To run on a console the prototype also has to be packaged as an application: [`herramientas/empaqueta_app.sh`](herramientas/empaqueta_app.sh) does it with the tool from [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate).

## Licence and credits

GPL-3.0, like the original. FGNG and ps5-mvfg are by [Swordpdf](https://github.com/Swordpdf/ps5-fgng), with the contributors its README names. This fork is not endorsed by them, by Rockstar Games or by Sony. It contains no game files.
