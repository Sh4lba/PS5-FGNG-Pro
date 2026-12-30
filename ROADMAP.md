# Roadmap / Hoja de ruta

No dates. Each step depends on the one before. *Sin fechas. Cada paso depende del anterior.*

| Step / Paso | English | Español | State / Estado |
|---|---|---|---|
| 1 | Stand-alone prototype at 30 → 60 | Prototipo independiente a 30 → 60 | Done / Hecho |
| 2 | Confirm the command list FGNG writes to | Confirmar la lista de órdenes donde escribe FGNG | Done, inside the game: open in 22,292 of 22,292 calls / Hecho, dentro del juego: abierta en 22.292 de 22.292 llamadas |
| 3 | Temporary changes in the game's RAM, allowed by the owner one test at a time | Cambios temporales en la RAM del juego, con permiso del dueño prueba a prueba | Ongoing / En curso |
| 4 | Entry test: merged piece, 592 MiB and FGNG's core held off, generating nothing | Prueba de entrada: pieza única, 592 MiB y el núcleo de FGNG en espera, sin generar nada | Passed on the second run / Superada en la segunda ejecución |
| 5 | Measure the GPU time the game leaves free | Medir el tiempo de GPU que deja libre el juego | Done: about 1 ms in heavy scenes, less than FGNG needs / Hecho: alrededor de 1 ms en escenas intensas, menos de lo que FGNG necesita |
| 6 | Simulate 28 → 56 with VRR and a cheaper FGNG | Simular 28 → 56 con VRR y un FGNG más barato | Done on a Mac: regular with VRR; cheaper by about half there, still over the free time / Hecho en un Mac: regular con VRR; allí cuesta cerca de la mitad, y aun así no cabe en el tiempo libre |
| 7 | Prototype with 28 → 56, VRR and the cheaper passes, tried on a Mac | Prototipo con 28 → 56, VRR y las pasadas baratas, probado en un Mac | Done / Hecho |
| 8 | Run it on the console, without the game: pacing at one refresh per picture and the real cost of the cheaper passes | Ejecutarlo en la consola, sin el juego: ritmo con un refresco por imagen y coste real de las pasadas baratas | Done: 58.11 shown, regular; 1.65–2.12 ms / Hecho: 58,11 mostrados, regular; 1,65–2,12 ms |
| 9 | Loader that connects the cheaper FGNG to the game, with statistics and automatic withdrawal | Cargador que conecta el FGNG barato al juego, con estadísticas y retirada automática | Done on a Mac with a simulated game, then used in 10 and 11 / Hecho en un Mac con un juego simulado, y usado después en 10 y 11 |
| 10 | Run it in the game with generation held off | Ejecutarlo en el juego con la generación en espera | Done: upscaler connected, 30 calls a second, taken out cleanly / Hecho: escalador conectado, 30 llamadas por segundo, retirado bien |
| 11 | First frames generated in the game | Primeros fotogramas generados en el juego | Done once: 59.93 shown over 42 s, light scene. The picture was cut at the sides / Hecho una vez: 59,93 mostrados en 42 s, escena ligera. La imagen salía cortada por los lados |
| 12 | Correct the cut picture | Corregir la imagen cortada | Done: 59.89 shown over 201 s; the player said it looked right / Hecho: 59,89 mostrados en 201 s; quien jugaba dijo que se veía bien |
| 13 | Tell when the game hides the minimap, and leave the game more memory | Saber cuándo esconde el juego el minimapa, y dejarle más memoria | Done on a Mac, not tried on the console / Hecho en un Mac, sin probar en la consola |
| 14 | Known heavy scenes with generation on | Escenas que se sepan intensas, generando | Not started / Sin empezar |

**What would reopen it without step 3 / Qué lo reabriría sin el paso 3:** an official frame-generation option from the developer or the console maker. *Una opción oficial de generación de fotogramas del desarrollador o del fabricante.*
