# Changelog / Cambios

## 2026-12-30 — first publication / primera publicación

Work done up to 29 December 2026. *Trabajo hecho hasta el 29 de diciembre de 2026.*

**Added / Añadido**
- Compiled programs with checksums, on the [releases page](https://github.com/Sh4lba/PS5-FGNG-Pro/releases). *Programas compilados, con sus sumas.*
- Replication guide, general report and full notebook (`docs/fork/`). *Guía para repetirlo, informe general e informe interno.*
- Exact versions of the SDK and the compiler, in the replication guide. *Versiones exactas del SDK y del compilador, en la guía.*
- Raw logs of the console and of the Mac tests, without identifiers (`registros/`). *Registros en bruto, sin identificadores.*
- Scripts to package the prototype and to send a test to the console once. *Guiones para empaquetar el prototipo y para enviar una prueba a la consola una sola vez.*
- Guide to the tables ([`data/README.md`](data/README.md)) and the scripts that make them (`herramientas/`). *Guía de las tablas y los guiones que las hacen.*
- Stand-alone 30 → 60 prototype with its own scene. *Prototipo independiente con escena propia.*
- Read-only measurement of the command list, with a build check against writing functions. *Medición de solo lectura, con una comprobación que rechaza funciones de escritura.*
- Direct-memory model that runs FGNG's own allocation code. *Modelo de memoria que ejecuta el código de FGNG.*
- Entry test: a loader that puts FGNG's real core in the game with generation held off, checks it and takes it out. *Prueba de entrada: un cargador que mete el núcleo real de FGNG en el juego con la generación en espera, lo comprueba y lo saca.*
- GPU headroom test: puts a known, useless GPU load in the game's frames and checks whether they still arrive on time. Run once on the console: about 1 ms free in heavy scenes. *Prueba de tiempo de GPU libre: mete una carga conocida e inútil y mira si los fotogramas siguen llegando a tiempo. Ejecutada una vez en la consola: alrededor de 1 ms libre en escenas intensas.*
- VRR pacing simulation from console timings, and a Mac GPU bench for FGNG's passes with cheaper variants. FGNG's core and shaders are unchanged. *Simulación del ritmo con VRR a partir de tiempos de la consola, y un banco en la GPU del Mac para las pasadas de FGNG con versiones más baratas. El núcleo y los shaders de FGNG no cambian.*
- Prototype version 4 (`prototipo/vrr`): 28 → 56 with VRR, stock passes against the cheaper ones, under 476 frame loads timed in the game. Run once on a PS5 Pro: complete, 12 of 12 stretches. Version 3 is unchanged, byte for byte. *Versión 4 del prototipo: 28 → 56 con VRR, las pasadas de siempre contra las baratas, con 476 cargas medidas en el juego. Ejecutada una vez en una PS5 Pro: completa, 12 tramos de 12. La versión 3 no cambia ni un byte.*
- Load sweep, and quality along the camera paths of version 4: steady driving, fast driving and turns. *Barrido de cargas, y calidad a lo largo de los recorridos de la versión 4: conducción normal, rápida y giros.*
- Integration loader (`integra/`) with the cheaper passes, even pacing, per-second statistics and automatic withdrawal, and a 10-bit version of the shortcut. Tested against a simulated game, GPU and VRR screen; the build that holds generation off ran once on the console and passed; the one that generates ran twice: stopped the first time because the picture was cut at the sides, complete the second, with the correction. *Cargador de integración con las pasadas baratas, ritmo regular, estadísticas por segundo y retirada automática, y el atajo en versión de 10 bits. Probado contra un juego, una GPU y una pantalla con VRR simulados; la versión que deja la generación en espera se ejecutó una vez en la consola y pasó; la que genera se ejecutó dos veces: la primera se paró porque la imagen salía cortada por los lados; la segunda, con la corrección, llegó al final.*
- Read-only follow-up of 17,144 frames. *Seguimiento de solo lectura de 17.144 fotogramas.*
- Sweeps of GPU time and of fast motion. *Barridos de tiempo de GPU y de movimiento rápido.*

**Changed / Cambiado**
- Proposed memory cut: 256 → 448 → **592 MiB**. *Recorte de memoria propuesto.*
- Integration loader only: **592 → 448 MiB**, because its half-size motion field needs 46 MiB of work memory instead of 180. Simulated, not tried on the console. *Solo en el cargador de integración: 592 → 448 MiB, porque su campo de movimiento a la mitad necesita 46 MiB de trabajo en lugar de 180. Simulado, sin probar en la consola.*

**Fixed / Corregido**
- Trail where the game hides the minimap. The copied core now checks whether that place moves with the world. Mac GPU only, not tried on the console. *Rastro donde el juego esconde el minimapa. La copia del núcleo comprueba ahora si ese sitio se mueve con el mundo. Solo en la GPU de un Mac, sin probar en la consola.*
- Picture cut at the sides in the game. FGNG took a still camera for visible interface (phone, notices) and assumed the small minimap. Corrected in this fork's copy of the core and shaders and checked on a Mac GPU; in the next console run the player said it looked right. *Imagen cortada por los lados en el juego. FGNG tomaba una cámara parada por interfaz visible (teléfono, avisos) y suponía el minimapa pequeño. Corregido en la copia del núcleo y los shaders de este fork, y comprobado en la GPU de un Mac; en la siguiente prueba en la consola, quien jugaba dijo que se veía bien.*
- The generating build would have started in the menu. It now waits for the player's word and starts with a 15-second stretch. Worked on the console. *La versión que genera habría empezado en el menú. Ahora espera a que lo diga quien juega y empieza con un tramo de 15 segundos. Funcionó en la consola.*
- The shortcut of prototype version 4 never applied to 10-bit pictures, which are the game's. Rewritten. *El atajo de la versión 4 del prototipo no se aplicaba nunca a imágenes de 10 bits, que son las del juego. Rehecho.*
- FGNG's even pacing with VRR kept the slow period after a heavy stretch when the game became very light again. Seen in simulation and corrected in this fork's copy of the core. *El ritmo regular de FGNG con VRR se quedaba con el periodo lento tras un tramo pesado si el juego volvía a ir muy sobrado. Visto en simulación y corregido en la copia del núcleo de este fork.*
- GPU headroom test: counted a frame as late only when it slipped a whole refresh, so on a VRR screen it reported room that was not there. The figures were recomputed from the raw data. *La prueba de tiempo de GPU solo contaba retrasos de un refresco entero, y con VRR daba por libre un tiempo que no lo estaba. Las cifras se recalcularon con los datos.*
- Entry test: waited only for the game's screens; the game registers them before it asks for its video memory, so the test gave up. It now waits for both, in any order. *La prueba de entrada solo esperaba a las pantallas del juego, que las registra antes de pedir su memoria de vídeo, y se retiraba. Ahora espera a las dos cosas, en cualquier orden.*
- Read-only measurement: follows a real frame counter, reads the zone next to the system libraries, no longer scans 6.4 GiB of direct memory. *La medición de solo lectura sigue un contador de fotogramas de verdad, lee la zona junto a las bibliotecas del sistema y ya no recorre 6,4 GiB de memoria directa.*
- Prototype 1 was rejected by the system: a segment was not page aligned. *El sistema rechazaba la versión 1: un bloque desalineado.*
- Prototype 2 stopped with VRR on, because it measured the screen without sending pictures. *La versión 2 se detenía con VRR.*
- In-game reader: takes the context after the upscaler, as FGNG does, and up to 16 contexts. *La lectura dentro del juego usa el contexto de después del escalador, como FGNG, y admite 16.*

**Not in the supported builds / Fuera de las versiones admitidas**
- The tools that place pieces inside the game: the launch test, the reading tool, the entry test and the integration loader. All were run with the owner's permission. *Las herramientas que ponen piezas dentro del juego: la prueba de arranque, la lectura, la prueba de entrada y el cargador de integración. Todas se ejecutaron con permiso del dueño.*
