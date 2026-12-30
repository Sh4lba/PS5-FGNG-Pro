# Benchmarks / Mediciones

What each table holds and what its columns mean: [`data/README.md`](data/README.md). *Qué hay en cada tabla y qué significan sus columnas: [`data/README.md`](data/README.md#español).*

Every CSV in [`data/`](data) made by a simulation has an `origen` column: `consola` = measured on the PS5 Pro, `simulado` = simulated on a computer, `Mac` = computed on a Mac's GPU, `calculado` = arithmetic.
*Los CSV hechos con simulación llevan una columna `origen`: `consola`, `simulado`, `Mac` (calculado en la GPU de un Mac) o `calculado`.*

## 1. Prototype on a PS5 Pro — measured / Prototipo en PS5 Pro — medido

Own scene, 3840 × 2160 from 2560 × 1440, 10 seconds a stretch. *Escena propia, 10 segundos por tramo.*

| | Real | Interpolated / Interpolados | Shown / Mostrados |
|---|---|---|---|
| 30 FPS | 29.97 | 0 | 29.97 |
| **30 → 60, FGNG** | **29.97** | **29.97** | **59.94** |
| 60 FPS real | 59.94 | 0 | 59.94 |

- Between pictures / entre imágenes: 16.68 ms mean, 16.70 ms worst; 0 late of 598.
- GPU per real frame / por fotograma real: scene 5.56 ms, vectors 0.12 ms, FGNG 3.03 ms.
- Added latency / latencia añadida: **+16.7 ms**.
- Generated frame against the real one / generado frente al real: 26.07 dB; repeating the previous / repetir el anterior: 17.31 dB.

The scene is far lighter than GTA VI. *La escena es mucho más ligera que GTA VI.*

## 2. GTA VI — measured / medido

| | |
|---|---|
| Interpolated frames / fotogramas interpolados | **0** |
| Real FPS, stock / FPS reales, de serie | 30.0 |
| Real FPS with a 60 cap set by a third-party tool / con límite de 60 puesto por otra herramienta | about / unos 40 |
| Upscaler frames followed / fotogramas del escalador seguidos | 17,144 in 14 min / en 14 min |
| Late frames / fotogramas tarde | 4 (0.023 %) |
| Between frames: median, 99 %, worst / entre fotogramas: mediana, 99 %, peor | 33.36, 34.68, 53.00 ms |
| Time with almost no upscaler calls / tiempo casi sin llamadas al escalador | 266 s of / de 840 s |
| Peak video memory in ten minutes / máximo de memoria de vídeo en diez minutos | 4,890 MiB |

## 3. Image quality in fast motion — simulated / Calidad con movimiento rápido — simulado

1080p, mean of six pairs / media de seis pares. [`movimiento.csv`](data/movimiento.csv)

| Motion / Movimiento | FGNG | Blend / Mezclar | Repeat / Repetir |
|---|---|---|---|
| 30 km/h | 34.75 dB | 24.53 | 21.66 |
| 61 km/h | 30.36 dB | 21.40 | 18.76 |
| 122 km/h | 22.40 dB | 17.77 | 16.06 |
| 183 km/h | 19.34 dB | 16.19 | 14.90 |
| 61 km/h + camera 90°/s | 25.92 dB | 16.90 | 15.33 |
| 61 km/h + camera 180°/s | 21.45 dB | 15.83 | 14.27 |
| 61 km/h + camera 360°/s | 18.07 dB | 15.02 | 13.56 |

## 4. GPU budget — simulated / Presupuesto de GPU — simulado

[`tiempos-de-gpu.csv`](data/tiempos-de-gpu.csv). The prototype holds a regular 59.94 at 4K while scene + FGNG stay under about 28 ms per real frame. Above that it falls back to 1080p or stops. GTA VI leaves about 0.8 ms free in heavy scenes ([`carga-bloques.csv`](data/carga-bloques.csv)).
*El prototipo mantiene 59,94 regular a 4K mientras escena + FGNG no pasen de unos 28 ms por fotograma real. GTA VI deja libres unos 0,8 ms en escenas intensas.*

## 5. Memory — simulated / Memoria — simulado

FGNG's own allocation code against a model of the console's direct memory. The model first has to place the game's requests at the addresses seen on the console.
*El código de FGNG que pide memoria, contra un modelo de la memoria de la consola que antes tiene que colocar lo del juego donde se vio en la consola.*

| Cut / Recorte | Fits at 2560×1440 / Cabe | Survives resolution changes / Aguanta cambios de resolución | Left for the game / Le queda al juego |
|---|---|---|---|
| 256 MiB | No | – | 5,980 MiB |
| 446 MiB | Yes, the minimum / Sí, el mínimo | No | 5,790 MiB |
| 448 MiB | Yes / Sí | No (471 refusals in 5,000) | 5,788 MiB |
| 512 MiB | Yes / Sí | No (206) | 5,724 MiB |
| **592 MiB** | **Yes / Sí** | **Yes / Sí (0)** | **5,644 MiB** |

## 6. 28 → 56 with VRR — simulated / con VRR — simulado

Heavy play, FGNG's load, 28.06 real FPS. Game timings measured on the console; screen and pacing simulated. [`vrr-ritmo.csv`](data/vrr-ritmo.csv)
*Partida intensa, carga de FGNG, 28,06 FPS reales. Tiempos del juego medidos en la consola; pantalla y reparto simulados.*

| | Between pictures / Entre imágenes | Step to step / De una a otra | Held too long / Repetidas | Request to visible / De pedir a ver |
|---|---|---|---|---|
| FGNG as it is / como está | 16.7–20.4 ms | 2.3 ms | 0 | 66.1 ms |
| Even pacing / reparto por igual | 17.1–19.1 ms | 0.14 ms | 0 | 67.2 ms |
| Fixed 60 Hz / 60 Hz fijos | 16.7–33.4 ms | – | 72 of / de 1,068 | 74.2 ms |
| Without FGNG / sin FGNG (**measured / medido**) | – | – | – | 49.4 ms |

## 7. Cheaper passes — Mac GPU / Pasadas más baratas — GPU de un Mac

4K from 1440p at 28.06 real FPS, mean of eight motions, the prototype's scene. Cost against stock FGNG, alternated frame by frame. These are not console times. [`vrr-calidad-variantes.csv`](data/vrr-calidad-variantes.csv), [`vrr-coste-variantes.csv`](data/vrr-coste-variantes.csv), [`vrr-sombra.csv`](data/vrr-sombra.csv), [`vrr-ruido.csv`](data/vrr-ruido.csv)
*4K desde 1440p a 28,06 FPS reales, media de ocho movimientos, escena del prototipo. Coste contra FGNG, alternado fotograma a fotograma. No son tiempos de la consola.*

| Variant / Variante | Cost / Coste | PSNR | Plainly wrong / Claramente mal | Car shadow / Sombra del coche |
|---|---|---|---|---|
| FGNG | 100 % | 24.5 dB | 9.1 % | 33.4 dB |
| Half-size field / campo a la mitad | 73 % | 24.4 | 9.3 % | 33.4 |
| Shortcut / atajo | 80 % | 25.0 | 8.4 % | 33.3 |
| **Both / los dos** | **53 %** (65 % with noise / con ruido) | 24.9 | 8.6 % | 33.3 |
| Blend / mezclar | – | 18.0 | 30 % | – |

## 8. Prototype version 4 — simulated / Versión 4 del prototipo — simulado

The forecast, made before the console run in section 10. Loads and stock cost (3.15 ms) come from the console; the cheaper cost (1.79 ms) is an assumption. Request to visible leaves out the game's CPU frame, so it does not compare with section 6. [`vrr-prototipo-simulado.csv`](data/vrr-prototipo-simulado.csv)
*La previsión, hecha antes de la ejecución en la consola del apartado 10. Las cargas y el coste de FGNG tal cual (3,15 ms) salen de la consola; el de la versión barata (1,79 ms) es supuesto. De pedir a ver no incluye el fotograma del procesador del juego, así que no se compara con el apartado 6.*

| Load / Carga | Version / Versión | Real + generated = shown / Reales + generados = mostrados | Step, deviation / Paso, desviación | Request to visible / De pedir a ver |
|---|---|---|---|---|
| Heavy / Intensa | No FGNG / Sin FGNG | 29.93 + 0 = 29.93 | 33.41, 0.12 ms | 32.8 ms |
| Heavy | Stock, own pacing / Tal cual, su ritmo | 27.99 + 27.99 = 55.98 | 17.86, 1.21 | 52.4 |
| Heavy | Stock, even pacing / Tal cual, ritmo regular | 28.00 + 28.00 = 55.99 | 17.86, 0.22 | 53.6 |
| Heavy | **Cheaper, even pacing / Barata, ritmo regular** | 29.11 + 29.11 = 58.22 | 17.18, 0.24 | 51.5 |
| Jolts / Sacudidas | No FGNG / Sin FGNG | 29.89 + 0 = 29.89 | 33.46, 1.38 | 42.8 |
| Jolts | Stock, even pacing / Tal cual, ritmo regular | 29.38 + 29.38 = 58.76 | 17.02, 1.04 | 51.4 |
| Jolts | **Cheaper, even pacing / Barata, ritmo regular** | 29.80 + 29.80 = 59.61 | 16.78, 0.98 | 49.8 |

Shown FPS in the heavy scene as load is added, by FGNG's cost; pictures held too long in brackets.
*FPS mostrados en la escena intensa al añadir carga, según el coste de FGNG; entre paréntesis, imágenes repetidas.*

| Added load / Carga añadida | 3.15 ms | 2.7 ms | 2.2 ms | 1.7 ms |
|---|---|---|---|---|
| −2 ms | 59.3 | 59.8 | 59.9 | 59.9 |
| 0 | 56.0 | 56.7 | 57.5 | 58.4 |
| +2 ms | 53.0 | 53.7 | 54.4 | 55.1 |
| +4 ms | 50.4 (1) | 50.9 | 51.6 | 52.3 |
| +6 ms | 48.0 (64) | 48.5 (25) | 49.1 (8) | 49.7 (5) |

## 9. Turns, shadow and driving — Mac GPU / Giros, sombra y conducción — GPU de un Mac

4K at 28.06 real FPS, 57 generated frames per path, against the true frame. Stock → cheaper. Flicker: how much the error changes from one generated frame to the next, 0–255 levels, 20 in a row. [`vrr-recorridos.csv`](data/vrr-recorridos.csv), [`vrr-parpadeo.csv`](data/vrr-parpadeo.csv)
*4K a 28,06 FPS reales, 57 fotogramas generados por recorrido, contra el de verdad. Tal cual → barata. Parpadeo: cuánto cambia el error de un generado al siguiente, en niveles de 0 a 255, 20 seguidos.*

| Path / Recorrido | PSNR | Car shadow / Sombra del coche | Plainly wrong / Claramente mal | Flicker / Parpadeo |
|---|---|---|---|---|
| 61 km/h | 28.5 → 29.1 dB | 34.6 → 35.1 dB | 2.4 → 2.1 % | 15.0 → 14.1 |
| 122 km/h | 22.0 → 22.2 | 29.2 → 29.7 | 9.7 → 9.3 % | 28.1 → 27.3 |
| Turns up to / Giros de hasta 180°/s | 22.2 → 22.7 | 28.9 → 30.3 | 11.3 → 10.6 % | 36.8 → 35.3 |
| Only above / Solo por encima de 135°/s | 20.3 → 20.7 | 24.9 → 26.6 | 14.1 → 13.1 % | – |

The cheaper passes lose in some frames: the shadow in 16 of 57 at 61 km/h (0.35 dB at most) and by 1.45 dB in one frame of the turns.
*La barata pierde en algunos fotogramas: la sombra en 16 de 57 a 61 km/h (0,35 dB como mucho) y 1,45 dB en un fotograma de los giros.*

## 10. Prototype version 4 on a PS5 Pro — measured / Versión 4 en una PS5 Pro — medido

One run, 3840 × 2160, VRR on (48–60 Hz), about eight seconds per stretch, none out of order. The scene is the prototype's; the GPU load of each frame was timed in the game and is replayed as useless arithmetic, which does not compete for memory as a game would. **This is not GTA VI.** [`vrr-consola-tramos.csv`](data/vrr-consola-tramos.csv)
*Una ejecución, 3840 × 2160, VRR activo (48–60 Hz), unos ocho segundos por tramo, ninguna imagen fuera de orden. La escena es la del prototipo; la carga de GPU de cada fotograma se midió en el juego y se repite como cálculo inútil, que no se disputa la memoria como lo haría un juego. **No es GTA VI.***

| Stretch / Tramo | Real + generated = shown / Reales + generados = mostrados | Step, deviation / Paso, desviación | Repeated / Repetidas | Request to visible / De pedir a ver | FGNG's GPU / GPU de FGNG |
|---|---|---|---|---|---|
| Heavy, no FGNG / Intensa, sin FGNG | 29.91 + 0.00 = 29.91 | 33.43, 0.20 ms | 0 | 33.0 ms | 0.00 ms |
| Heavy, stock, own pacing / Intensa, tal cual, su ritmo | 27.71 + 27.71 = 55.42 | 18.04, 1.64 ms | 1 | 52.9 ms | 3.43 ms |
| Heavy, stock, even / Intensa, tal cual, regular | 27.71 + 27.71 = 55.43 | 18.04, 0.25 ms | 0 | 54.1 ms | 3.43 ms |
| **Heavy, cheaper, even / Intensa, barata, regular** | 29.06 + 29.06 = 58.11 | 17.21, 0.28 ms | 0 | 51.6 ms | 1.78 ms |
| Jolts, no FGNG / Sacudidas, sin FGNG | 29.89 + 0.00 = 29.89 | 33.46, 1.38 ms | 1 | 41.8 ms | 0.00 ms |
| Jolts, stock, own pacing / Sacudidas, tal cual, su ritmo | 29.20 + 29.20 = 58.39 | 17.13, 1.53 ms | 2 | 51.2 ms | 3.40 ms |
| Jolts, stock, even / Sacudidas, tal cual, regular | 29.20 + 29.20 = 58.41 | 17.12, 1.44 ms | 2 | 51.8 ms | 3.40 ms |
| **Jolts, cheaper, even / Sacudidas, barata, regular** | 29.76 + 29.76 = 59.51 | 16.80, 1.00 ms | 1 | 50.0 ms | 1.78 ms |
| Turns, stock / Giros, tal cual | 27.89 + 27.89 = 55.78 | 17.93, 0.32 ms | 0 | 53.8 ms | 3.23 ms |
| **Turns, cheaper / Giros, barata** | 29.16 + 29.16 = 58.33 | 17.14, 0.36 ms | 0 | 51.5 ms | 1.65 ms |
| Fast driving, stock / Conducción rápida, tal cual | 27.42 + 27.42 = 54.84 | 18.23, 0.28 ms | 0 | 54.8 ms | 3.82 ms |
| **Fast driving, cheaper / Conducción rápida, barata** | 28.76 + 28.76 = 57.53 | 17.38, 0.27 ms | 0 | 52.1 ms | 2.12 ms |

Quality of single generated frames against the true one, stock → cheaper. [`vrr-consola-parejas.csv`](data/vrr-consola-parejas.csv)
*Calidad de fotogramas generados sueltos contra el de verdad, tal cual → barata.*

| Motion / Movimiento | PS5 Pro | Mac GPU | Car shadow / Sombra del coche | Plainly wrong / Claramente mal |
|---|---|---|---|---|
| version 3 pair / la de la versión 3 | 26.1 → 26.3 dB | 26.0 → 26.2 dB | 33.3 → 33.2 dB | 3.5 → 3.4 % |
| 61 km/h | 31.1 → 30.9 dB | 30.8 → 30.9 dB | 32.6 → 32.5 dB | 1.3 → 1.4 % |
| 122 km/h | 22.1 → 22.3 dB | 22.0 → 22.2 dB | 29.7 → 29.5 dB | 8.2 → 7.6 % |
| 183 km/h | 18.1 → 18.2 dB | 18.1 → 18.1 dB | 28.6 → 28.2 dB | 15.2 → 14.3 % |
| 61 km/h, turn / giro 45°/s | 27.6 → 28.5 dB | 27.4 → 28.2 dB | 28.9 → 29.5 dB | 3.2 → 2.7 % |
| 61 km/h, turn / giro 90°/s | 24.3 → 25.2 dB | 24.2 → 25.0 dB | 24.3 → 25.1 dB | 6.3 → 5.4 % |
| 61 km/h, turn / giro 180°/s | 20.5 → 20.9 dB | 20.5 → 20.9 dB | 28.5 → 28.6 dB | 15.0 → 14.2 % |
| 61 km/h, turn / giro 360°/s | 17.8 → 18.1 dB | 17.8 → 18.0 dB | 26.5 → 26.5 dB | 23.9 → 22.9 % |

Straight ahead the cheaper passes lose 0.1–0.35 dB in the shadow; in turns they win. *En línea recta la barata pierde 0,1–0,35 dB en la sombra; en los giros gana.*

## 11. Integration with the game's 10-bit pictures — Mac GPU / Integración con imágenes de 10 bits — GPU de un Mac

The game's screens are 10-bit; the prototype's were 8-bit. Four frame pairs per motion at 28 real FPS, 4K. Cost is the ratio between the integrated passes and the prototype's cheaper ones, timed alternately. [`integracion-coste-10bits-mac.csv`](data/integracion-coste-10bits-mac.csv), [`integracion-calidad-10bits-mac.csv`](data/integracion-calidad-10bits-mac.csv)
*Las pantallas del juego son de 10 bits; las del prototipo, de 8. Cuatro parejas por movimiento a 28 FPS reales, 4K. El coste es la proporción entre las pasadas integradas y las baratas del prototipo, medidas alternándolas.*

| Motion / Movimiento | Cost / Coste | PSNR, stock → integrated / tal cual → integrado | Plainly wrong / Claramente mal |
|---|---|---|---|
| 61 km/h | 0.83 | 28.3 → 28.5 dB | 2.7 → 2.7 % |
| 122 km/h | 0.78 | 22.2 → 22.4 dB | 9.7 → 9.1 % |
| 61 km/h, turn / giro 90°/s | 0.90 | 23.9 → 24.4 dB | 7.1 → 6.6 % |
| Turn / Giro 180°/s | – | 18.9 → 19.2 dB | 16.9 → 16.5 % |

## 12. Integration loader — simulated / Cargador de integración — simulado

FGNG's real core and the loader against a simulated game, GPU and 48–60 Hz VRR screen. The game's GPU time per frame was measured on the console: about 32.4 ms in heavy scenes, 32.9 at worst. **Nothing here ran in GTA VI.** Shown FPS, half of them interpolated. [`integracion-barrido-simulado.csv`](data/integracion-barrido-simulado.csv)
*El núcleo real de FGNG y el cargador contra un juego, una GPU y una pantalla con VRR de 48–60 Hz simulados. El tiempo de GPU del juego sí se midió en la consola: unos 32,4 ms en lo intenso y 32,9 en el peor caso. **Nada de esto se ejecutó en GTA VI.** FPS mostrados, la mitad interpolados.*

| Game's GPU / GPU del juego | FGNG 1.4 ms | 1.8 ms | 2.4 ms | 3.1 ms |
|---|---|---|---|---|
| 31.5 ms | 59.94 | 59.94 | 58.91 | 57.53 |
| **32.4 ms** | 59.12 | 58.43 | 57.40 | 56.08 |
| 32.9 ms | 58.26 | 57.58 | 56.59 | 55.31 |

Added latency from the game's hand-over to the screen: 6–27 ms. *Latencia añadida desde que el juego entrega la imagen hasta que se ve: 6–27 ms.*

## 13. Generating inside GTA VI — PS5 Pro, one run / Generando dentro de GTA VI — PS5 Pro, una ejecución

**Measured on the console, light scene.** The picture was cut at the sides and the run was stopped: these are pacing and cost figures, not a working result. [`integracion-consola-genera.csv`](data/integracion-consola-genera.csv)
***Medido en la consola, escena ligera.** La imagen salía cortada por los lados y se paró: son cifras de ritmo y coste, no un resultado que funcione.*

| Stretch / Tramo | Real + interpolated = shown / Reales + interpolados = mostrados | Repeated / Copias | FGNG on the GPU / FGNG en la GPU | Hand-over to screen / Entrega a pantalla |
|---|---|---|---|---|
| First, 10 s / Primero, 10 s | 30.01 + 30.01 = 59.90 | 0 | 1.42 ms | 44 ms |
| 42 s with the upscaler running / con el escalador en marcha | 29.97 + 29.95 = 59.93 (min 59.78) | 0 | 1.33 ms (max 1.58) | 40–60 ms |
| 7 s without it / sin él | 29.9 + 0–1 = 59.94 | 29–30 | – | 65 ms |
| Paused, 44 s / En pausa, 44 s | 29.97 + 0 = 29.97 | 0 | – | 94.6 ms |

The 7 seconds without the upscaler show each real frame twice: that is 30 FPS, not 60. Out-of-order pictures: 0. Game video memory: 5,138 of 5,644 MiB at most, 0 refusals.
*En los 7 segundos sin escalador cada fotograma real se ve dos veces: son 30 FPS, no 60. Imágenes desordenadas: 0. Memoria de vídeo del juego: 5.138 de 5.644 MiB como máximo, 0 rechazos.*

## 14. The cut picture — Mac GPU / La imagen cortada — GPU de un Mac

Own scene with the game's interface places, large minimap, nothing on the phone or notices, four still frames before moving. 30 real FPS, 4K, 10 bits. Share of the picture plainly wrong, as it first ran → corrected. [`integracion-corte-lateral-mac.csv`](data/integracion-corte-lateral-mac.csv)
*Escena propia con los sitios de la interfaz del juego, minimapa grande, nada en el teléfono ni en los avisos y cuatro fotogramas parado antes de moverse. 30 FPS reales, 4K, 10 bits. Parte de la imagen claramente mal, como se ejecutó la primera vez → corregido.*

| Motion / Movimiento | Right side / Lado derecho | Minimap / Minimapa | Whole picture / Imagen entera |
|---|---|---|---|
| 61 km/h | 1.48 → 0.72 % | 9.14 → 0.96 % | 2.61 → 0.70 % |
| 61 km/h, turn / giro 60°/s | 2.26 → 0.51 % | 14.75 → 3.15 % | 4.48 → 1.04 % |
| Turn / Giro 90°/s | 3.95 → 0.45 % | 6.30 → 3.11 % | 3.62 → 1.49 % |
| 153 km/h | 3.90 → 3.41 % | 26.90 → 6.30 % | 10.88 → 7.49 % |

Cost on the same GPU: 0.98–0.99 of what ran. *Coste en la misma GPU: 0,98–0,99 de lo que se ejecutó.*

## 15. Generating inside GTA VI, corrected — PS5 Pro, one run / Generando dentro de GTA VI, corregido — PS5 Pro, una ejecución

**Measured on the console, normal play.** The player said it looked right, except for a trail where the minimap is when the game hides it. [`integracion-consola-genera-corregida.csv`](data/integracion-consola-genera-corregida.csv)
***Medido en la consola, jugando normal.** Quien jugaba dijo que se veía bien, salvo un rastro en el sitio del minimapa cuando el juego lo esconde.*

| Stretch / Tramo | Real + interpolated = shown / Reales + interpolados = mostrados | FGNG on the GPU / FGNG en la GPU | Hand-over to screen / Entrega a pantalla |
|---|---|---|---|
| First, 10 s / Primero, 10 s | 30.03 + 29.93 = 59.94 | 1.50 ms | 44.5 ms |
| 201 s interpolating / interpolando | 29.96 + 29.86 = 59.89 (min 57.67) | 1.49 ms (max 2.24) | 63 ms (44–80) |
| 45 s without the upscaler / sin el escalador | 29.97 + 0.55 = 59.91, mostly repeats / casi todo repetido | – | 58 ms |

Out of order: 5 in 11,230 changes. Game video memory: 5,605 of 5,644 MiB at most, 0 refusals. *Desordenadas: 5 en 11.230 cambios. Memoria de vídeo del juego: 5.605 de 5.644 MiB como máximo, 0 rechazos.*

## 16. The hidden minimap — Mac GPU / El minimapa escondido — GPU de un Mac

**Not run on the console.** Own scene without the minimap, 30 real FPS, 1080p, 10 bits, mean of 9 pictures, inside the minimap's place only. As it ran on the console → corrected. [`integracion-minimapa-escondido-mac.csv`](data/integracion-minimapa-escondido-mac.csv)
***Sin ejecutar en la consola.** Escena propia sin minimapa, 30 FPS reales, 1080p, 10 bits, media de 9 imágenes, solo en el sitio del minimapa. Como se ejecutó en la consola → corregido.*

| Motion / Movimiento | PSNR | Plainly wrong / Claramente mal |
|---|---|---|
| 61 km/h | 22.2 → 31.9 dB | 1.21 → 0.16 % |
| 61 km/h, turn / giro 15°/s | 20.5 → 31.5 dB | 1.86 → 0.19 % |
| 61 km/h, turn / giro 60°/s | 22.1 → 30.7 dB | 1.66 → 0.37 % |
| 153 km/h | 22.8 → 25.4 dB | 1.83 → 0.67 % |
| Turn / Giro 90°/s | 23.7 → 44.5 dB | 0.87 → 0.07 % |

With the minimap in view the picture is the same (±0.01 dB, 24 pairs, 4K). Cost on the same GPU: +2.7 % with the minimap in view, −2.2 % with it hidden ([`integracion-coste-minimapa-mac.csv`](data/integracion-coste-minimapa-mac.csv)). *Con el minimapa a la vista la imagen es la misma (±0,01 dB, 24 parejas, 4K). Coste en la misma GPU: +2,7 % con el minimapa a la vista y −2,2 % con él escondido.*

## 17. Memory taken from the game, half-size motion field — simulated / Memoria que se le quita al juego, campo a la mitad — simulado

FGNG's own allocation code against a model of the console's direct memory. The model gives the 400 MiB free hole the console reported. [`integrado.csv`](data/integrado.csv)
*El código con que FGNG pide memoria, contra un modelo de la memoria directa de la consola. El modelo da el hueco libre de 400 MiB que dijo la consola.*

| Taken / Quitado | FGNG fits / Cabe | The game can still ask for / El juego aún puede pedir | Refused in 5,000 changes / Negadas en 5.000 cambios | Left to the game / Le queda al juego |
|---|---|---|---|---|
| 304 MiB | No | – | 1,320 | 5,932 |
| 312 | Yes / Sí | 0 | 495 | 5,924 |
| 384 | Yes / Sí | 72 | 0 | 5,852 |
| **448, chosen / elegido** | **Yes / Sí** | **136** | **0** | **5,788** |
| 592, as run / como se ejecutó | Yes / Sí | 280 | 0 | 5,644 |
