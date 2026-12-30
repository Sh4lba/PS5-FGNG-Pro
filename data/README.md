# The tables / Las tablas

*[Español](#español)*

34 CSV files. Column names are in Spanish; the [glossary](#column-glossary) translates them. Paths below start at the root of the repository.

## Start here

| I want to know… | Open |
|---|---|
| Any single number, with its unit and where it comes from | [`mediciones.csv`](mediciones.csv) |
| How the game ran, second by second, while FGNG generated | [`integracion-consola-genera-corregida.csv`](integracion-consola-genera-corregida.csv) |
| How much GPU time GTA VI leaves free | [`carga-bloques.csv`](carga-bloques.csv) |
| What the cheaper passes cost on a real PS5 Pro | [`vrr-consola-tramos.csv`](vrr-consola-tramos.csv) |
| How much video memory FGNG needs, and what happens with less | [`recortes.csv`](recortes.csv), [`integrado.csv`](integrado.csv) |
| How good a generated frame is at each speed and turn | [`movimiento.csv`](movimiento.csv), [`vrr-calidad-variantes.csv`](vrr-calidad-variantes.csv) |

## Where a number comes from

- **Console**: measured on one PS5 Pro. This is the only kind that says how the game or the console behaves.
- **Mac GPU**: FGNG's passes run on a Mac, on the prototype's own scene. Compare rows with each other; the milliseconds are not the console's.
- **Simulated**: real FGNG code against a pretend game, GPU, screen or memory.
- **Calculated**: arithmetic.

Most files say it in their first column, `origen`. Where there is no such column, the lists below say it. Some rows name a source file under `registros/` or `resultados/`: the logs are in [`registros/`](../registros); what is under `resultados/` is not published, but its tables are the ones in this folder.

## Measured on the console

| Table | One row is | What it answers | Explained in |
|---|---|---|---|
| [`integracion-consola-genera-corregida.csv`](integracion-consola-genera-corregida.csv) | one second | FGNG generating inside GTA VI, second run, 201 s interpolating | [Benchmarks 15](../BENCHMARKS.md) |
| [`integracion-consola-genera.csv`](integracion-consola-genera.csv) | one second | First run, stopped because the picture was cut at the sides | Benchmarks 13 |
| [`integracion-consola-sin-generar.csv`](integracion-consola-sin-generar.csv) | one second | The same loader with generation held off | [Research](../RESEARCH.md) |
| [`carga-bloques.csv`](carga-bloques.csv) | one block of frames | Whether the game's frames still arrive on time with a known extra GPU load, and the free time that leaves | Benchmarks 4 |
| [`vrr-consola-tramos.csv`](vrr-consola-tramos.csv) | one stretch of about 8 s | Prototype version 4: pacing, latency and cost, stock against cheaper | Benchmarks 10 |
| [`vrr-consola-parejas.csv`](vrr-consola-parejas.csv) | one frame pair | Quality of a single generated frame on the console, next to the Mac's | Benchmarks 10 |
| [`primera-lectura-resumen.csv`](primera-lectura-resumen.csv) | one figure | First reading of the game's picture descriptors | Research |
| [`tests/host/ritmo_traza.csv`](../tests/host/ritmo_traza.csv) | one frame | GPU and screen times of 8,734 frames of GTA VI. The simulations run on it, and you can use it for yours | Benchmarks 6 |

## Mixed

| Table | What it answers |
|---|---|
| [`mediciones.csv`](mediciones.csv) | Index of the main figures. `origen` and `ambito` say where each comes from and what it is about |
| [`memoria-de-video-v2.csv`](memoria-de-video-v2.csv) | What FGNG's video memory is spent on |

## Mac GPU

`make build/host/prototipo_test.ok && prototipo/mac/metal.sh` comes first.

| Table | What it answers | Made by |
|---|---|---|
| [`vrr-calidad-variantes.csv`](vrr-calidad-variantes.csv) | Quality of each cheaper variant, by speed and turn | `herramientas/medir_variantes.sh calidad` |
| [`vrr-coste-variantes.csv`](vrr-coste-variantes.csv) | Cost of each pass, timed alternately with stock FGNG | `herramientas/medir_variantes.sh coste` |
| [`vrr-calidad-30-y-28.csv`](vrr-calidad-30-y-28.csv) | What dropping from 30 to 28 real FPS costs in quality | `herramientas/medir_calidad.sh` |
| [`vrr-sombra.csv`](vrr-sombra.csv) | The ground around the car's shadow only | `herramientas/medir_sombra.sh` |
| [`vrr-ruido.csv`](vrr-ruido.csv) | How much the shortcut still saves when the picture is noisy | `herramientas/medir_ruido.sh` |
| [`vrr-recorridos.csv`](vrr-recorridos.csv) | Quality along a whole camera path | `herramientas/medir_recorridos.sh` |
| [`vrr-parpadeo.csv`](vrr-parpadeo.csv) | Flicker between consecutive generated frames | `herramientas/medir_parpadeo.sh` |
| [`integracion-calidad-10bits-mac.csv`](integracion-calidad-10bits-mac.csv) | Quality with 10-bit pictures, as the game's are | `metal … calidad` |
| [`integracion-coste-10bits-mac.csv`](integracion-coste-10bits-mac.csv) | Cost with 10-bit pictures, integrated passes against the prototype's | `metal … coste` |
| [`integracion-corte-lateral-mac.csv`](integracion-corte-lateral-mac.csv) | The picture cut at the sides, before and after the correction | `metal … interfaz` |
| [`integracion-minimapa-escondido-mac.csv`](integracion-minimapa-escondido-mac.csv) | The trail where the minimap hides, before and after | `metal … interfaz` |
| [`integracion-coste-minimapa-mac.csv`](integracion-coste-minimapa-mac.csv) | What that correction costs | `metal … coste` |

"como se ejecuto a las 21:08" means the version of the second generating run on the console.

## Simulated or calculated

| Table | What it answers | Made by |
|---|---|---|
| [`movimiento.csv`](movimiento.csv) | FGNG against blending and repeating, by speed and turn, 1080p | `herramientas/medir_movimiento.sh` |
| [`tiempos-de-gpu.csv`](tiempos-de-gpu.csv) | How long the prototype keeps a regular 59.94 as the GPU load grows | `prototipo/mac/barrer.cpp` |
| [`vrr-ritmo.csv`](vrr-ritmo.csv) | Pacing of 28 → 56 on a VRR screen, stock and even | `tests/host/ritmo_vrr_test.c`, then `herramientas/junta_ritmo.sh` |
| [`vrr-prototipo-simulado.csv`](vrr-prototipo-simulado.csv) | The forecast for prototype version 4, before it ran on the console | `prototipo/mac/barrer_vrr.cpp` |
| [`integracion-barrido-simulado.csv`](integracion-barrido-simulado.csv) | Shown FPS by the game's GPU time and FGNG's cost | `herramientas/integra_barrido.py` |
| [`recortes.csv`](recortes.csv) | Whether FGNG fits, for every memory cut, order and resolution | `build/host/presupuesto_test <folder>` |
| [`minimos.csv`](minimos.csv) | The smallest cut that works in each case | same |
| [`presion.csv`](presion.csv) | How much the game can still ask for afterwards | same |
| [`cambios-de-resolucion.csv`](cambios-de-resolucion.csv) | Refusals after 5,000 resolution changes | same |
| [`errores.csv`](errores.csv) | What is left behind if the system refuses each request | same |
| [`integrado.csv`](integrado.csv) | The same questions with the half-size motion field | same |
| [`hipotesis-primera-lectura.csv`](hipotesis-primera-lectura.csv) | Which explanations fitted the first reading. Both turned out wrong | not included |
| [`alternativas.csv`](alternativas.csv) | Which pieces fit in the free space of this version | `herramientas/medir_espacio.sh` |

Repeated from this repository on 30 December 2026: the six memory tables, `vrr-ritmo` and `alternativas` came out the same (`alternativas` without its `origen` column, added by hand); `vrr-sombra` within 0.01 dB; `integracion-barrido-simulado` within 0.02 shown FPS, with slightly different latency, because the code is newer than the table. The others were not repeated that day.

## Column glossary

| Column | Meaning |
|---|---|
| `origen` | where the number comes from: `consola`, `Mac`, `simulado`, `calculado` |
| `reales`, `fps_reales` | frames drawn by the game (or by the prototype's scene), per second |
| `interpolados` | frames computed by FGNG, per second |
| `copias` | repeats of a real frame, per second. **They do not count as interpolated** |
| `mezclas` | plain blends of two real frames, per second. They do not count either |
| `mostrados` | everything the screen showed, per second |
| `tramo` | stretch of the test: `espera` = waiting |
| `segundo`, `minuto`, `fotograma`, `par` | second, minute, frame, frame pair |
| `variante`, `version`: `fgng`, `tal cual` | stock FGNG |
| `campo2` | half-size motion field |
| `atajo8`, `atajo16`, `atajo250` | shortcut in the last pass, with different thresholds |
| `campo2atajo16`, `optimizado` | the cheaper version: both together |
| `integrado` | the 10-bit version that goes in the game |
| `diez` | stock FGNG with 10-bit pictures |
| `cortado`, `sinmirarmapa` | the versions of the first and second generating runs |
| other variant names | explained in [`prototipo/mac/variantes.hpp`](../prototipo/mac/variantes.hpp) |
| `corregido` | with the correction being tested |
| `velocidad_pct` | street speed: 100 = 61 km/h |
| `giro_grados_s` | camera turn, degrees per second |
| `psnr_…`, `db…` | likeness to the true frame in dB; higher is better |
| `ssim_…` | the same from 0 to 1; higher is better |
| `…_mezcla`, `…_repetir`, `…_repetido` | the same measure for blending the two real frames, or repeating the previous one |
| `mal_pct` and others with `mal` | share of the picture that is plainly wrong: 32 × 32 blocks under 20 dB |
| `hud_distintos`, `interfaz_mal` | interface pixels that differ from the true ones |
| `sombra` | only the ground around the car's shadow |
| `gpu_ms`, `fgng_ms` | GPU time FGNG takes per real frame |
| `gpu_capa_ms` … `gpu_guard_ms` | the same, split by FGNG's own groups of passes |
| `carga_pedida_us`, `carga_medida_ms` | extra GPU load asked for, and measured |
| `libre_estimado_ms` | GPU time left free, estimated |
| `latencia_ms` | from the game handing over a picture to the screen showing it. Not the whole delay from the controller |
| `espera_ms`, `de_pedir_a_ver_ms` | from asking for a real frame to seeing it |
| `paso_ms`, `entre_imagenes_ms` | time from one picture to the next |
| `desviacion_ms` | how much that time varies; lower is more regular |
| `repetidas`, `refrescos_repetidos` | pictures held longer than they should |
| `desorden`, `desordenados` | pictures shown out of order |
| `sin_mostrar`, `negados`, `rechazado` | pictures not shown; requests refused |
| `escalador_por_s` | calls the game makes to its upscaler, per second |
| `en_uso_mib`, `maximo_mib` | the game's video memory: in use, and highest so far |
| `recorte_mib` | video memory taken from the game |
| `reserva_del_juego_mib` | what the game keeps |
| `cabe`, `cabe_todo` | whether it fits: `si` / `no` |

---

## Español

34 archivos CSV. Las rutas parten de la raíz del repositorio.

### Por dónde empezar

| Quiero saber… | Abre |
|---|---|
| Un dato suelto, con su unidad y su procedencia | [`mediciones.csv`](mediciones.csv) |
| Cómo fue el juego, segundo a segundo, mientras FGNG generaba | [`integracion-consola-genera-corregida.csv`](integracion-consola-genera-corregida.csv) |
| Cuánto tiempo de GPU deja libre GTA VI | [`carga-bloques.csv`](carga-bloques.csv) |
| Cuánto cuestan las pasadas baratas en una PS5 Pro de verdad | [`vrr-consola-tramos.csv`](vrr-consola-tramos.csv) |
| Cuánta memoria de vídeo necesita FGNG y qué pasa con menos | [`recortes.csv`](recortes.csv), [`integrado.csv`](integrado.csv) |
| Cómo sale un fotograma generado según la velocidad y el giro | [`movimiento.csv`](movimiento.csv), [`vrr-calidad-variantes.csv`](vrr-calidad-variantes.csv) |

### De dónde sale cada número

- **Consola**: medido en una PS5 Pro. Es lo único que dice cómo se comportan el juego o la consola.
- **GPU del Mac**: las pasadas de FGNG en un Mac, con la escena propia del prototipo. Sirve para comparar filas entre sí; los milisegundos no son los de la consola.
- **Simulado**: el código real de FGNG contra un juego, una GPU, una pantalla o una memoria de mentira.
- **Calculado**: aritmética.

Casi todos lo dicen en su primera columna, `origen`. Si no la tienen, lo dicen estas listas. Algunas filas nombran un archivo de `registros/` o `resultados/`: los registros están en [`registros/`](../registros); lo de `resultados/` no se publica, pero sus tablas son las de esta carpeta.

### Medido en la consola

| Tabla | Cada fila es | A qué responde | Se explica en |
|---|---|---|---|
| [`integracion-consola-genera-corregida.csv`](integracion-consola-genera-corregida.csv) | un segundo | FGNG generando dentro de GTA VI, segunda prueba, 201 s interpolando | [Mediciones 15](../BENCHMARKS.md) |
| [`integracion-consola-genera.csv`](integracion-consola-genera.csv) | un segundo | La primera prueba, parada porque la imagen salía cortada por los lados | Mediciones 13 |
| [`integracion-consola-sin-generar.csv`](integracion-consola-sin-generar.csv) | un segundo | El mismo cargador con la generación en espera | [Investigación](../RESEARCH.md) |
| [`carga-bloques.csv`](carga-bloques.csv) | un bloque de fotogramas | Si los fotogramas del juego siguen llegando a tiempo con una carga de GPU conocida, y el tiempo libre que eso indica | Mediciones 4 |
| [`vrr-consola-tramos.csv`](vrr-consola-tramos.csv) | un tramo de unos 8 s | Versión 4 del prototipo: ritmo, latencia y coste, tal cual contra barata | Mediciones 10 |
| [`vrr-consola-parejas.csv`](vrr-consola-parejas.csv) | una pareja de fotogramas | Calidad de un fotograma generado en la consola, junto a la del Mac | Mediciones 10 |
| [`primera-lectura-resumen.csv`](primera-lectura-resumen.csv) | un dato | Primera lectura de los descriptores de imagen del juego | Investigación |
| [`tests/host/ritmo_traza.csv`](../tests/host/ritmo_traza.csv) | un fotograma | Tiempos de GPU y de pantalla de 8.734 fotogramas de GTA VI. Las simulaciones parten de ahí, y sirve para las tuyas | Mediciones 6 |

### Mezcla de procedencias

| Tabla | A qué responde |
|---|---|
| [`mediciones.csv`](mediciones.csv) | Índice de las cifras principales. `origen` y `ambito` dicen de dónde sale cada una y de qué trata |
| [`memoria-de-video-v2.csv`](memoria-de-video-v2.csv) | En qué gasta FGNG su memoria de vídeo |

### GPU del Mac

Antes hay que ejecutar `make build/host/prototipo_test.ok && prototipo/mac/metal.sh`.

| Tabla | A qué responde | La hace |
|---|---|---|
| [`vrr-calidad-variantes.csv`](vrr-calidad-variantes.csv) | Calidad de cada versión barata, según velocidad y giro | `herramientas/medir_variantes.sh calidad` |
| [`vrr-coste-variantes.csv`](vrr-coste-variantes.csv) | Coste de cada pasada, alternándola con FGNG tal cual | `herramientas/medir_variantes.sh coste` |
| [`vrr-calidad-30-y-28.csv`](vrr-calidad-30-y-28.csv) | Qué calidad se pierde al bajar de 30 a 28 FPS reales | `herramientas/medir_calidad.sh` |
| [`vrr-sombra.csv`](vrr-sombra.csv) | Solo el suelo alrededor de la sombra del coche | `herramientas/medir_sombra.sh` |
| [`vrr-ruido.csv`](vrr-ruido.csv) | Cuánto ahorra el atajo si la imagen tiene ruido | `herramientas/medir_ruido.sh` |
| [`vrr-recorridos.csv`](vrr-recorridos.csv) | Calidad a lo largo de un recorrido entero de cámara | `herramientas/medir_recorridos.sh` |
| [`vrr-parpadeo.csv`](vrr-parpadeo.csv) | Parpadeo entre fotogramas generados seguidos | `herramientas/medir_parpadeo.sh` |
| [`integracion-calidad-10bits-mac.csv`](integracion-calidad-10bits-mac.csv) | Calidad con imágenes de 10 bits, como las del juego | `metal … calidad` |
| [`integracion-coste-10bits-mac.csv`](integracion-coste-10bits-mac.csv) | Coste con 10 bits, las pasadas integradas contra las del prototipo | `metal … coste` |
| [`integracion-corte-lateral-mac.csv`](integracion-corte-lateral-mac.csv) | La imagen cortada por los lados, antes y después de corregirla | `metal … interfaz` |
| [`integracion-minimapa-escondido-mac.csv`](integracion-minimapa-escondido-mac.csv) | El rastro donde se esconde el minimapa, antes y después | `metal … interfaz` |
| [`integracion-coste-minimapa-mac.csv`](integracion-coste-minimapa-mac.csv) | Lo que cuesta esa corrección | `metal … coste` |

«como se ejecuto a las 21:08» es la versión de la segunda prueba generando en la consola.

### Simulado o calculado

| Tabla | A qué responde | La hace |
|---|---|---|
| [`movimiento.csv`](movimiento.csv) | FGNG contra mezclar y repetir, según velocidad y giro, a 1080p | `herramientas/medir_movimiento.sh` |
| [`tiempos-de-gpu.csv`](tiempos-de-gpu.csv) | Hasta qué carga de GPU mantiene el prototipo 59,94 regular | `prototipo/mac/barrer.cpp` |
| [`vrr-ritmo.csv`](vrr-ritmo.csv) | Ritmo de 28 → 56 en una pantalla con VRR, tal cual y regular | `tests/host/ritmo_vrr_test.c` y luego `herramientas/junta_ritmo.sh` |
| [`vrr-prototipo-simulado.csv`](vrr-prototipo-simulado.csv) | La previsión de la versión 4 del prototipo, antes de ejecutarla en la consola | `prototipo/mac/barrer_vrr.cpp` |
| [`integracion-barrido-simulado.csv`](integracion-barrido-simulado.csv) | FPS mostrados según la GPU que gasta el juego y lo que cuesta FGNG | `herramientas/integra_barrido.py` |
| [`recortes.csv`](recortes.csv) | Si FGNG cabe, con cada recorte de memoria, orden y resolución | `build/host/presupuesto_test <carpeta>` |
| [`minimos.csv`](minimos.csv) | El recorte más pequeño que sirve en cada caso | la misma |
| [`presion.csv`](presion.csv) | Cuánto puede pedir todavía el juego después | la misma |
| [`cambios-de-resolucion.csv`](cambios-de-resolucion.csv) | Peticiones negadas tras 5.000 cambios de resolución | la misma |
| [`errores.csv`](errores.csv) | Qué queda sin devolver si el sistema niega cada petición | la misma |
| [`integrado.csv`](integrado.csv) | Lo mismo con el campo de movimiento a la mitad | la misma |
| [`hipotesis-primera-lectura.csv`](hipotesis-primera-lectura.csv) | Qué explicaciones encajaban con la primera lectura. Las dos resultaron falsas | no se incluye |
| [`alternativas.csv`](alternativas.csv) | Qué piezas caben en el espacio libre de esta versión | `herramientas/medir_espacio.sh` |

Repetidas desde este repositorio el 30 de diciembre de 2026: las seis de memoria, `vrr-ritmo` y `alternativas` salieron iguales (`alternativas`, sin su columna `origen`, que se añadió a mano); `vrr-sombra`, con 0,01 dB de diferencia como mucho; `integracion-barrido-simulado`, a menos de 0,02 FPS mostrados y con una latencia algo distinta, porque el código es posterior a la tabla. Las demás no se repitieron ese día.
