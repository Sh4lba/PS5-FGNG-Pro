# PS5-FGNG-Pro

*[English](README.md)*

> **Investigación experimental. No es un mod de generación de fotogramas que se pueda usar en GTA VI.** Ha generado fotogramas dentro del juego dos veces, durante minutos. La segunda, quien jugaba dijo que se veía bien, salvo un rastro en el sitio del minimapa cuando el juego lo esconde.

Bifurcación de [Swordpdf/ps5-fgng](https://github.com/Swordpdf/ps5-fgng) que estudia una pregunta: ¿puede FGNG pasar de 30 a 60 FPS en una **copia original de tienda** de GTA VI, `PPSA01547` versión `01.003.000`, en una PS5 Pro con firmware 14.23?

## Dónde está cada cosa

| Buscas | Ve a |
|---|---|
| **Cómo repetirlo**, paso a paso y con lo que tiene que salir | **[docs/fork/REPLICAR.md](docs/fork/REPLICAR.md)** |
| **Los programas**, listos para usar y con sus sumas | **[Descargas](https://github.com/Sh4lba/PS5-FGNG-Pro/releases)** |
| Toda la historia en dos páginas | [Informe general](docs/fork/INFORME.md) |
| Cada prueba, en orden y con sus errores | [Informe interno completo](docs/fork/INFORME-INTERNO.md) |
| Los registros en bruto de la consola y de las pruebas del Mac | [`registros/`](registros) |
| **Las tablas**: qué hay en cada uno de los 34 CSV y de dónde sale | **[`data/README.md`](data/README.md#español)** |
| Los resultados, explicados tabla a tabla | [BENCHMARKS.md](BENCHMARKS.md) |
| Qué funciona en cada consola, firmware y versión del juego | [COMPATIBILITY.md](COMPATIBILITY.md) |
| Qué se demostró, qué falló y qué ideas eran falsas | [RESEARCH.md](RESEARCH.md) |
| Defectos conocidos | [KNOWN_ISSUES.md](KNOWN_ISSUES.md) |
| Qué viene después | [ROADMAP.md](ROADMAP.md) · [CHANGELOG.md](CHANGELOG.md) |
| Cómo ayudar | [CONTRIBUTING.md](CONTRIBUTING.md) |
| Cómo usar FGNG (juegos admitidos, descarga y ajustes) | [El README original](docs/README-FGNG.md) y [Swordpdf/ps5-fgng](https://github.com/Swordpdf/ps5-fgng) |

![El fotograma real, el que genera FGNG tal cual y el que genera la versión barata, en un giro rápido y a 122 km/h](docs/fork/recorridos.png)

*Fotograma real, FGNG tal cual y FGNG barato. Arriba, un giro de 180°/s; abajo, 122 km/h. Es la escena propia del prototipo en la GPU de un Mac, no el juego.*

## Qué puedes reutilizar

| Para tu proyecto | Archivo |
|---|---|
| Tiempos reales de 8.734 fotogramas de GTA VI, para probar el ritmo sin consola | [`tests/host/ritmo_traza.csv`](tests/host/ritmo_traza.csv) |
| Ritmo regular con un fotograma generado por cada real, en una pantalla con VRR de 48–60 Hz | [`prototipo/vrr/ritmo.h`](prototipo/vrr/ritmo.h) |
| El atajo que abarata la última pasada, para imágenes de 8 y de 10 bits | [`atajo.glsl`](shaders/prototipo/atajo.glsl), [`atajo10.glsl`](shaders/integra/atajo10.glsl) |
| El campo de movimiento a la mitad | [`snap_medio.comp`](shaders/prototipo/snap_medio.comp) |
| Todos los cambios del núcleo de FGNG para los 10 bits, los bordes de la interfaz y el minimapa escondido | [`tools/nucleo_integrado.py`](tools/nucleo_integrado.py) |
| Ejecutar y cronometrar las pasadas de FGNG en la GPU de un Mac | [`prototipo/mac/metal.mm`](prototipo/mac/metal.mm), [`tools/mac/glsl2msl.py`](tools/mac/glsl2msl.py) |
| Compilar los shaders sin montar PSBC | [`tools/mac/build_shaders.js`](tools/mac/build_shaders.js) |
| Un modelo de la memoria directa de la consola, para ver si algo cabe | [`presupuesto/`](presupuesto) |
| Comprobar que un programa de consola no puede escribir en otro proceso | [`tools/check_solo_lee.py`](tools/check_solo_lee.py) |
| Comprobar la alineación que la consola exige a una aplicación | [`herramientas/revisar_ejecutable.py`](herramientas/revisar_ejecutable.py) |
| Enviar una prueba a la consola una sola vez y guardar su registro hasta que el juego se cierre | [`herramientas/consola/`](herramientas/consola) |
| Romper el código a propósito para ver si las pruebas se enteran | [`herramientas/errores_a_proposito.py`](herramientas/errores_a_proposito.py) |

## Estado

| Parte | Estado | Prueba |
|---|---|---|
| Prototipo independiente (escena propia) | **Funciona en una PS5 Pro**: 29,97 reales + 29,97 interpolados = 59,94 mostrados, a 4K | Medido en la consola |
| FGNG dentro de GTA VI 01.003.000 | **Genera, con defectos pendientes.** 29,96 reales + 29,86 interpolados = 59,89 mostrados durante 201 s jugando normal, con 1,49 ms de GPU para FGNG. La primera prueba se había parado porque la imagen salía cortada por los lados | Medido en la consola, dos ejecuciones |
| Descriptores de color, profundidad y movimiento del juego | Se leen, 679 de 679 muestras | Medido en la consola |
| Lista de órdenes donde escribiría FGNG | Confirmada: abierta en 22.292 de 22.292 llamadas del escalador | Medido en la consola |
| Memoria de vídeo para FGNG | **Funciona con 592 MiB** menos para el juego, diez minutos, 0 rechazos | Medido en la consola |
| Núcleo de FGNG dentro del juego, con la generación en espera | **Funciona.** El núcleo se ejecutó, la GPU hizo bien 100 de 100 dibujos de prueba, y la copia y el reparto salieron exactos. No se generó ningún fotograma | Medido en la consola |
| Tiempo de GPU que deja el juego | **No basta en las escenas intensas.** Ahí quedan 0,5–1,4 ms y FGNG necesita unos 3,15 a 4K. Con una carga de ese tamaño el juego bajó de 30 a unos 28 FPS. En las ligeras hay sitio | Medido en la consola |
| 28 → 56 en una pantalla con VRR, para esas escenas | Regular en la simulación, y ahora con el prototipo (abajo). Sin probar en el juego. Hay que permitir el reparto por igual de FGNG fuera de los modos de 120 Hz | Simulado con tiempos de la consola; prototipo medido |
| FGNG más barato (campo de movimiento a la mitad y un atajo en la última pasada) | Alrededor de la mitad del coste con una calidad parecida. Sigue siendo más que los 0,8 ms libres en escenas intensas, así que no basta para 60 fijos | Medido en la consola con el prototipo, y en la GPU de un Mac |
| Versión 4 del prototipo: 28 → 56 con VRR y las pasadas baratas, escena propia con cargas medidas en el juego | **Funciona en una PS5 Pro**: 29,06 reales + 29,06 interpolados = 58,11 mostrados a 4K, sin imágenes repetidas en carga intensa. Las pasadas baratas cuestan 1,65–2,12 ms, y las de siempre 3,23–3,82. En giros muy rápidos las dos siguen rompiendo los objetos finos cercanos | Medido en la consola, una ejecución |
| Cargador de integración: el FGNG barato conectado al juego, con la generación en espera | **Funciona.** El escalador del juego llamó a la pieza de FGNG una vez por fotograma (30 por segundo) con imágenes que sirven, el juego siguió a 29,97 y todo se retiró. Seguramente en el menú o la carga, no en una escena intensa. Ningún fotograma generado | Medido en la consola, una ejecución |
| Corrección de la imagen cortada | Reproducida y corregida en la GPU de un Mac. En la prueba siguiente, quien jugaba dijo que se veía bien | GPU de un Mac, y la palabra de quien jugaba |
| Rastro donde estaría un minimapa escondido | **Corregido en la GPU de un Mac, sin probar en la consola.** Con imágenes de 10 bits FGNG tal cual da siempre el minimapa por visible | Visto en la consola; reproducido y corregido en la GPU de un Mac |
| Memoria de vídeo del juego con FGNG dentro | **Muy justa:** 5.605 de 5.644 MiB en el peor momento, 0 rechazos. La versión siguiente quita 448 MiB en lugar de 592 y devuelve 144. Sin probar en la consola | Medido en la consola; la cifra nueva es simulada |
| El juego después de una prueba | **Se cerró una vez** por un fallo, alrededor de una hora después de la segunda prueba generando y en la misma partida (CE-108255-1). Causa sin demostrar. Hay que cerrar y volver a abrir el juego después de cada prueba | Registro de errores de la consola |
| Escenas que se sepan intensas, generando | **Sin medir.** Se esperan 57,6–59,1 mostrados si FGNG cuesta allí 1,4–1,8 ms | Simulado, con la carga de GPU medida en el juego |

Los fotogramas **reales** los dibuja el juego. Los **interpolados** los calcula FGNG entre dos reales. Los **mostrados** son la suma. Interpolar suaviza el movimiento, pero el mando no responde antes, y añade al menos 16,7 ms de latencia a 60 Hz.

## Por qué FGNG tal cual no funciona en esta copia

1. FGNG lee y modifica el código del juego. En esta copia de tienda el código es solo ejecutable y no se puede leer.
2. Las piezas de FGNG necesitan 4.208 bytes libres en el código. Esta versión tiene 1.876.
3. Un diseño que se engancha por punteros de datos evita las dos cosas, y es el que generó fotogramas. Necesita cambiar punteros y tener memoria ejecutable dentro del juego en marcha. Los programas que lo hacen (`arranque/`, `lectura/`, `entrada/`, `carga/`, `integra/`) son pruebas, no un mod: se ejecutan una vez, durante minutos, y se retiran.

Los detalles, con lo que falló, están en [RESEARCH.md](RESEARCH.md).

## Mapa del código

`core/`, `gpu/`, `switches/`, `web/`, `assets/` y los shaders propios de FGNG son los del original, sin cambios.

| Carpeta | Qué es | ¿Toca el juego? |
|---|---|---|
| `prototipo/` | Prototipo independiente con su propia escena; `prototipo/vrr` es la versión 4 | No |
| `prototipo/mac/` | Una consola de mentira y el banco de la GPU del Mac | No |
| `presupuesto/` | Modelo de la memoria directa de la consola | No |
| `sonda/`, `cronologia/`, `seguimiento/` | Medición de solo lectura | Solo lee |
| `arranque/`, `compacto/` | Prueba de arranque y la pieza única | Sí, en la RAM |
| `lectura/` | Lee desde dentro los descriptores de imagen y la lista de órdenes | Sí, en la RAM |
| `entrada/` | El núcleo de FGNG en el juego, con la generación en espera | Sí, en la RAM |
| `carga/` | Mide el tiempo de GPU que deja libre el juego | Sí, en la RAM |
| `integra/` | El cargador de integración: conecta, mide, vigila y se retira | Sí, en la RAM |
| `registros/` | Los registros en bruto, con su índice | No |
| `herramientas/` | Los guiones que hacen las tablas, empaquetan el prototipo y hablan con la consola, los errores a propósito y la emulación x86 de las piezas | No |
| `tests/host/` | Las pruebas, las del original y estas | No |

Archivos del original con cambios: `Makefile`, `common/ng_game.h`, `games/games.c`, `loader/inject.c`, `loader/main.c`, `tools/check_blob.py` y cuatro pruebas. Las posiciones del juego en la 01.003.000 están en `games/gta6/01.003.000/game.c` y `sonda/posiciones.h`.

## Compilar

Lo mismo que el original, más un SDK cuyo código de arranque conozca el firmware 14.23. La [guía](docs/fork/REPLICAR.md#las-versiones-usadas) da las versiones exactas del SDK y del compilador.

```bash
make prototipo-ps5
make vrr-ps5
make cronologia
make test
```

`prototipo-ps5` es el prototipo independiente. `cronologia` es una herramienta de medición que solo lee; no compila si el programa contiene una función que escriba en otro proceso.

En un Mac, antes `source herramientas/entorno.sh`; para los programas de consola hay que indicar `PS5_PAYLOAD_SDK`. Con Apple Silicon hay cuatro grupos de pruebas del original que no se pueden ejecutar ([problema 8](KNOWN_ISSUES.md)), y `make test` se para ahí.

Los programas compilados están en la [página de descargas](https://github.com/Sh4lba/PS5-FGNG-Pro/releases). Para ejecutar el prototipo en una consola hay que empaquetarlo además como aplicación: lo hace [`herramientas/empaqueta_app.sh`](herramientas/empaqueta_app.sh) con la herramienta de [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate).

## Licencia y créditos

GPL-3.0, como el original. FGNG y ps5-mvfg son de [Swordpdf](https://github.com/Swordpdf/ps5-fgng), con los colaboradores que nombra su README. Ni ellos, ni Rockstar Games, ni Sony respaldan esta bifurcación. No contiene archivos del juego.
