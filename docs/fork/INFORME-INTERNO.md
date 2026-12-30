# FGNG 30 → 60 en GTA VI PPSA01547 01.003.000 (PS5 Pro, firmware 14.23)

> **Cuaderno de trabajo completo**, del 29 y 30 de diciembre de 2026. Recoge las pruebas en el orden en que se hicieron, con los errores y las hipótesis que resultaron falsas. Si buscas el resumen, está en el [informe general](INFORME.md); para repetirlo, en la [guía](REPLICAR.md).
>
> «Quien jugaba» es la persona dueña de la consola, que jugó durante las pruebas y autorizó cada envío. Los programas que se nombran están en la [página de descargas](https://github.com/Sh4lba/PS5-FGNG-Pro/releases), algunos con un nombre más corto; los registros, en [`registros/`](../../registros). Las copias de trabajo que se citan y no están aquí no se han publicado.
>
> *English: this is the full working notebook, in Spanish. The [general report](REPORT.md) and the [replication guide](REPLICATE.md) are in English.*

Informe de compatibilidad y limitaciones. 29 de diciembre de 2026.

## 1. Resultado

- **FGNG ha generado fotogramas dentro de GTA VI, pero no es una adaptación terminada:** dos pruebas de minutos, con defectos pendientes.
- **Sí hay un prototipo independiente** que dibuja una calle propia, genera los fotogramas intermedios con los shaders de FGNG y los muestra a 60 Hz. Compila para PS5 y pasa las pruebas en el Mac. **En la PS5 Pro funciona: 30 FPS reales + 30 interpolados = 60 mostrados en 4K, sin un solo fotograma tarde** en los 10 segundos medidos (29 de diciembre, 03:20, versión 3). Es la escena del prototipo, no GTA VI.
- **El obstáculo:** FGNG lee y escribe en el código de GTA VI. En la 01.003.000 no se conocen esas posiciones y, además, en la consola ese código es «solo ejecutable» y no se puede leer.
- **Hay una vía sin tocar el código** (apartado 7.3): engancharse por punteros que el juego guarda en sus datos. Comprobado en la consola: los puntos de enganche, que las piezas funcionan dentro del juego, que el juego admite que le quiten parte de su memoria y que el escalador entrega el color, la profundidad y el movimiento donde FGNG los busca.
- **El espacio para las piezas está resuelto** (apartado 7.4): una sola pieza de 1.253 bytes en lugar de las 4.208. **Funciona en la consola** (09:21).
- **Los 448 MiB no bastan con seguridad** (apartado 7.4). La simulación pide 592, y el juego funcionó con 592 menos en la prueba de las 09:21.
- **La lista de órdenes está confirmada en la consola:** abierta en las 22.292 llamadas miradas dentro del juego, sumando la lectura y el seguimiento (apartado 7.3).
- **El núcleo de FGNG se ha ejecutado dentro de GTA VI y la GPU le ha respondido bien** (29-dic, 09:21, segunda prueba de entrada, apartado 7.3): 100 dibujos de prueba de 100, la copia y el reparto de la imagen, exactos. Estaba con la generación en espera: **no generó ni mostró ningún fotograma.**
- **Tiempo de GPU: medido, y no cabe siempre** (29-dic, 10:01–10:11, apartado 7.3). En las escenas ligeras hay sitio de sobra. En las intensas al juego le queda alrededor de 1 ms por fotograma y FGNG necesita unos 3,15: el juego bajaría de 30 a unos 28 FPS reales.
- **28 → 56 con VRR: regular en la simulación** (apartado 7.3), con los tiempos reales de la partida y sin repetir imágenes. Un FGNG más barato, con la misma calidad en el Mac, costaría entre 1,7 y 2,7 ms (estimado): ayuda, pero no llega a 60 fijos. Después se midió con el prototipo (línea siguiente).
- **28 → 56 con VRR: medido en la consola con el prototipo** (versión 4, 16:49, apartado 7.3), con la carga de la partida. FGNG optimizado: 29,06 reales + 29,06 generados = 58,11 mostrados, sin repetir ninguna imagen, y 1,78 ms de GPU en lugar de 3,43. Añade 19 ms de espera. **Es la escena del prototipo, no GTA VI.** En giros bruscos, farolas y líneas del carril se siguen rompiendo.
- **GTA VI ya ha mostrado fotogramas generados por FGNG en la consola, dos veces** (29 de diciembre; apartado 7.3, «La integración preparada», puntos 10 y 12). En la segunda, 201 segundos interpolando: 29,96 reales + 29,86 interpolados = 59,89 mostrados, con 1,49 ms de GPU de media.
- **La primera vez la imagen salía cortada por los lados. Con la corrección, quien jugaba dijo que se veía bien** y la prueba siguió hasta el final. Queda un defecto que vio quien jugaba: cuando el juego esconde el minimapa, en su sitio queda un rastro (punto 12). **Corregido en el Mac, sin probar en la consola** (punto 13).
- **La memoria del juego casi se llenó:** 5.605 de 5.644 MiB, sin rechazos. La versión nueva le devuelve 144 MiB: simulado, sin probar en la consola (punto 13). **No es una adaptación terminada.**
- **Una hora después de esa prueba el juego se cerró con el error CE-108255-1,** en la misma partida. Causa sin demostrar; lo más probable es que la prueba tuviera que ver (punto 14). Tras cada prueba hay que cerrar el juego y abrirlo de nuevo.
- **Falta:** comprobar en la consola las dos correcciones del punto 13 y medir una escena que se sepa intensa. Todo cambia la memoria RAM del juego hasta que se cierra. El 29 de diciembre el dueño de la consola aceptó ese cambio para la adaptación; cada envío sigue necesitando su permiso. Las conclusiones están en el apartado 7.

## 2. Archivos

| Archivo | Qué es | ¿Genera fotogramas? |
|---|---|---|
| `PPSA99360/` | El prototipo como aplicación con su propio icono. **Es la que hay que usar** | Sí, en su escena. No en GTA VI |
| `PPSA99361/` | El prototipo de 28 → 56 con VRR, versión 4, con otro icono (apartado 7.3). Compara FGNG tal cual y optimizado. **Ejecutada en la consola el 29 de diciembre a las 16:49: completa y regular** | Sí, en su escena. No en GTA VI |
| `FGNG-PROTOTIPO-30a60/eboot.elf` | El mismo prototipo para websrv. En 14.23 se cierra al empezar | – |
| `FGNG-PPSA01547-01.003.000-DIAGNOSTICO.elf` | Cargador de FGNG que reconoce esta versión y se detiene | No |
| `SONDA-FGNG-01.003.000-solo-lectura.elf` | Lee los datos del juego abierto y no cambia nada. Ya ejecutada dos veces | No |
| `PRUEBA-ARRANQUE-FGNG-01.003.000.elf` | Prueba si el juego funciona dejando memoria para FGNG (apartado 7.3). **Superada en la consola el 29 de diciembre** | No |
| `LECTURA-IMAGENES-FGNG-01.003.000.elf` | Lee cómo describe el juego su color, su profundidad y su movimiento (apartado 7.3). **Ejecutada el 29 de diciembre: las tres imágenes, bien; la lista de órdenes, sin confirmar entonces (lo hizo después `LECTURA-LISTA`)** | No |
| `MEDICION-FGNG-01.003.000.elf` | Medición que solo lee, desde fuera del juego (apartado 7.3). Cuarta y última versión, **ejecutada: no encontró el hilo de dibujo** | No |
| `LECTURA-LISTA-FGNG-01.003.000.elf` | Mira la lista de órdenes dentro del juego (apartado 7.3). **Ejecutada el 29 de diciembre con permiso: confirmada.** Cambia la RAM del juego hasta que se cierra | No |
| `SEGUIMIENTO-FGNG-01.003.000.elf` | Sigue fotograma a fotograma lo que cuentan las piezas de `LECTURA-LISTA` (apartado 7.3). Solo lee. **Ejecutado el 29 de diciembre con permiso** | No |
| `PRUEBA-ENTRADA-FGNG-01.003.000.elf` | Mete el núcleo de FGNG en el juego con la generación en espera, comprueba si se ejecuta y si la GPU le responde, y lo saca (apartado 7.3). **Segunda versión, superada en la consola el 29 de diciembre a las 09:21;** la primera se paró antes de meterlo. Cambia la RAM del juego hasta que se cierra: no la envíes sin decidirlo | No |
| `PRUEBA-TIEMPO-GPU-FGNG-01.003.000.elf` | Mide cuánto tiempo de GPU deja libre el juego, con trabajo inútil de duración conocida. No lleva el núcleo de FGNG ni genera nada (apartado 7.3). **Ejecutada el 29 de diciembre a las 09:58.** Después corregí en el Mac su forma de contar retrasos con VRR; los datos de aquella ejecución siguen valiendo | No |
| `PRUEBA-INTEGRACION-FGNG-01.003.000-SIN-GENERAR.elf` | Conecta al juego todo lo que FGNG necesita para generar, lo mide 30 segundos con la generación en espera y lo retira (apartado 7.3, «La integración preparada»). No lleva dentro el código que quita la espera. **Ejecutado una vez, bien.** Cambia la RAM del juego hasta que se cierra: no la envíes sin decidirlo | No |
| [`data/`](../../data) | Los CSV. `mediciones.csv` reúne lo principal; su columna `origen` dice si es `consola`, `simulado` o `calculado` | – |
| `FGNG-PPSA01547-01.003.000.patch` | Todos los cambios sobre FGNG `d0417f5` | – |
| `comparacion-30_vs_30a60-rotulada.mp4` | Vídeo: 30 FPS frente a 30 → 60, hecho en el Mac | – |
| `vrr-recorridos.mp4` | Vídeo: FGNG tal cual frente a optimizado conduciendo y girando, hecho en el Mac | – |
| `medidas.csv`, `imagenes/` | Medidas de calidad e imágenes | – |
| `registros/` | Registros de compilación y pruebas | – |
| `SHA256SUMS.txt` | SHA-256 de todos los archivos | – |

El código modificado completo es este repositorio. Las dos aplicaciones se recompilan con `herramientas/empaqueta_app.sh`; lo demás, con `make` (está en la [guía](REPLICAR.md)).

## 3. FPS reales, interpolados y mostrados

- **Reales:** los que dibuja el juego (o la escena), con su simulación y el mando.
- **Interpolados:** los que FGNG calcula entre dos reales. Suavizan el movimiento, pero no responden antes al mando.
- **Mostrados:** la suma, lo que cambia en la tele.

| Tramo del prototipo | Reales | Interpolados | Mostrados |
|---|---|---|---|
| 30 FPS sin generar | 29,97 | 0 | 29,97 |
| 30 → 60 con FGNG | 29,97 | 29,97 | 59,94 |
| 60 FPS reales (referencia) | 59,94 | 0 | 59,94 |
| Versión 4, con la carga de una escena intensa del juego: FGNG tal cual | 27,71 | 27,71 | 55,43 |
| Versión 4, la misma carga: FGNG optimizado | 29,06 | 29,06 | 58,11 |

**Medido en la PS5 Pro.** Las dos últimas filas, a las 16:49 (apartado 7.3). Las tres primeras, el 29 de diciembre a las 03:20, en 3840 x 2160, con la hora que da la propia pantalla. La consola simulada del Mac había dado las mismas cifras.

- **Regularidad del 30 → 60:** 16,68 ms de media entre imágenes, 16,70 ms la peor. 598 cambios de imagen, ninguno tarde ni fuera de orden.
- **GPU por fotograma real:** escena 5,56 ms, copia de vectores 0,12 ms, FGNG 3,03 ms.
- La escena es mucho más ligera que GTA VI. Estos tiempos no dicen si al juego le sobrarían esos 3 ms.

**¿Le quedaría tiempo a FGNG con una escena pesada?** Pasé el prototipo por la consola simulada con muchos tiempos de GPU ([`data/tiempos-de-gpu.csv`](../../data/tiempos-de-gpu.csv), simulado):

- Mantiene 59,94 regular a 4K mientras escena y FGNG juntos no pasen de unos 28 ms por fotograma real. Por encima, baja solo a 1080p o se detiene.
- Con el límite de ViceTuner en 60, el juego iba a unos 40 FPS, unos 25 ms por fotograma. Sumando los 3,15 de FGNG salen 28,15: **cabe, pero justo**. Es un cálculo, no una medida: esos 25 ms pueden ser del procesador y no de la GPU.
- **Corrección (29-dic):** la medida dentro del juego dice que en las escenas intensas **no cabe**: la GPU hace unos 32,4 ms por fotograma y no 25 (apartado 7.3).
- En las escenas donde el juego sin límite baje de 33 FPS no cabría, y habría tirones.

### Latencia

Para calcular el fotograma intermedio hay que tener ya el siguiente real, así que cada fotograma real se enseña más tarde.

- **Coste mínimo: un refresco más, 16,7 ms** a 60 Hz (medido en la PS5 Pro: de 17,2 a 33,9 ms desde que empieza el fotograma hasta que la consola lo muestra). No incluye el mando ni el retardo de la tele.
- Si escena y FGNG juntos pasan de 12,5 ms de GPU, el prototipo añade otro refresco de margen en todos los tramos para que la cadencia siga siendo regular.

## 4. Calidad medida en el Mac

El fotograma generado se compara con el que la escena habría dibujado de verdad en ese instante. Más dB es mejor.

| Medida | FGNG | Mezclar los dos | Repetir el anterior |
|---|---|---|---|
| 1080p, media de 24 pares | **29,65 dB** | 21,13 dB | 18,60 dB |
| 4K, un par | **27,83 dB** | 19,84 dB | 17,54 dB |

**Defectos visibles:** los postes finos y cercanos se parten y aparecen rayas junto a ventanas y esquinas. Son objetos que se mueven entre 33 y 140 píxeles de un fotograma real al siguiente. Alteré a propósito los vectores y la profundidad para descartar un error mío, y cualquier cambio empeoró el resultado (de 28,36 a entre 25,5 y 27,3 dB). Es de esperar algo parecido en GTA VI al conducir rápido desde 30 FPS.

La escena no tiene personaje. Por eso no usa la pasada de FGNG que protege la silueta del jugador.

**Con movimiento rápido la calidad cae mucho** (simulado en el Mac, seis pares por caso, 1080p, [`data/movimiento.csv`](../../data/movimiento.csv)):

| Movimiento | FGNG | Mezclar los dos | Repetir el anterior |
|---|---|---|---|
| Calle a 30 km/h | 34,75 dB | 24,53 | 21,66 |
| Calle a 61 km/h (la escena normal) | 30,36 dB | 21,40 | 18,76 |
| Calle a 122 km/h | 22,40 dB | 17,77 | 16,06 |
| Calle a 183 km/h | 19,34 dB | 16,19 | 14,90 |
| 61 km/h girando la cámara a 90°/s | 25,92 dB | 16,90 | 15,33 |
| 61 km/h girando a 180°/s | 21,45 dB | 15,83 | 14,27 |
| 61 km/h girando a 360°/s | 18,07 dB | 15,02 | 13,56 |

FGNG siempre queda por encima de las otras dos opciones, pero por debajo de unos 22 dB los defectos se ven a simple vista. En persecuciones y giros bruscos hay que esperarlos. No es un fallo del prototipo: a 30 FPS faltan datos de lo que pasa entre dos fotogramas.

## 5. Comprobado y por comprobar

### Comprobado

- Las versiones publicadas de FGNG 1.0.0 no arrancan en 14.23, porque se compilaron con un SDK que llega a 14.10 (PR 309 e incidencia 304 de FGNG). Los dos ELF de aquí usan un SDK que incluye 14.23.
- Ni FGNG, ni las ramas y PR abiertas que he revisado hoy, tienen un perfil de la 01.003.000. Lo más próximo es la 01.003.001.
- El registro de ViceTuner 2.4.2, copiado el 26 de diciembre, muestra que en la consola, con la generación de fotogramas activada, respondió: «eboot bytes do not match supported build. Nothing changed».
- ViceTuner 2.4.4 (27 de diciembre) ya admite la 01.003.000 de tienda, pero solo en modo de datos. Sus notas dicen que la generación de fotogramas sigue necesitando el modo completo, con un ejecutable descifrado. Eso no es esta copia original, así que lo he descartado.
- El código de esta copia no se puede leer. El ViceTuner de la consola lo registró en la consola: «.text unreadable via mdbg (vma_prot=0x4, match=-2)», es decir, marcado como solo ejecutable y sin devolver datos.
- El modo 30 → 60 de FGNG no necesita quitar el límite de 30 FPS del juego. Eso elimina uno de los cambios en el código, pero no los demás.
- Los archivos de ViceTuner no han cambiado (mismos SHA-256).
- **Primera ejecución en la consola (29 de diciembre, 02:47): el prototipo se cerró antes de empezar.** El registro dice «sys_dynlib_process_needed_and_relocate: this operation is not supported» y «Unable to initialize rtld». Es un fallo conocido de websrv en 14.2x ([incidencia 62](https://github.com/ps5-payload-dev/websrv/issues/62), abierta): no puede lanzar ningún programa de este tipo. No llegó a usar la GPU ni la pantalla, así que no dice nada sobre FGNG. Registro: `registros/consola-20261229-websrv-fallo.log`.
- **Segunda ejecución (29 de diciembre, 03:07), con icono propio: el sistema rechazó el ejecutable antes de abrirlo.** El registro dice «segment #2 of "eboot.bin" is not page aligned (va 0x20000, offset 0x240f8)». El fallo era del empaquetado: un bloque no empezaba donde exige el sistema. Está corregido, y `herramientas/revisar_ejecutable.py` lo comprueba ahora antes de empaquetar. Tampoco llegó a la GPU, así que sigue sin decir nada sobre FGNG. Registro: `registros/consola-20261229-app-bloque-desalineado.log`.
- **Tercera ejecución (29 de diciembre, 03:13): el prototipo arranca y usa la GPU de la PS5 Pro.** En 3840 x 2160:
  - Fotograma generado frente al real: 26,07 dB. Repetir el anterior: 17,31 dB. El mismo cálculo, hecho en el Mac por las órdenes de GPU de la consola, da 26,16 y 17,31 dB, así que la GPU hace lo previsto. (El registro compara con 27,83 y 17,54 dB, que son de otro par de fotogramas: esa referencia está mal puesta.)
  - Escena + FGNG: 8,52 ms por fotograma, dentro de los 16,7 ms de un refresco.
  - Se ven fallos en la farola cercana, que sale partida en el fotograma generado.
  - Se cerró al medir 47,91 Hz en la pantalla. La consola tenía el VRR activo, con un margen de 48 a 60 Hz, y el prototipo medía sin enviar imágenes. Con ese VRR simulado en el Mac, el programa se cerraba igual. La versión 3 envía una imagen en cada refresco y pasa esa prueba.
  - Datos: `registros/consola-20261229-primera-ejecucion/`.
- **Cuarta ejecución (29 de diciembre, 03:20), versión 3: completa.** 30 → 60 regular, con las cifras del apartado 3.
  - La pantalla va a 59,95 Hz con una imagen en cada refresco y a 47,91 Hz sin enviar nada, con el VRR activo. Eso confirma la causa del cierre anterior.
  - El fotograma generado vuelve a dar 26,07 dB. Entre las dos ejecuciones cambia el 0,08 % de sus píxeles, casi siempre en un nivel de color. No he buscado la causa. La imagen real sale idéntica.
  - Datos: `registros/consola-20261229-version3/`.
- **Quinta ejecución (29 de diciembre, 16:49), versión 4: completa.** 28 → 56 con VRR y FGNG optimizado, regular a 4K (apartado 7.3).

### Hipótesis descartada

- Que las direcciones de la 01.003.001 sirvieran en la 01.003.000 sumando un desplazamiento fijo. **No sirve para el código:** las dos funciones de escalado conocidas se mueven 0xa40 bytes, y el final del código, al menos 0x195a.

## 6. Vías reales de integración

| Vía | Qué permite | Qué falta o la impide |
|---|---|---|
| Opción oficial de Rockstar o Sony | Sería la mejor | No he encontrado ninguna. La prensa recoge que Rockstar fija 30 FPS también en PS5 Pro, y que Sony solo ha dicho que una biblioteca así llegará «en algún momento» |
| Escribir solo en los datos del juego (el ViceTuner de la consola) | Límite de FPS, desenfoque, nivel de detalle y, en la 2.4.4, más ajustes gráficos | No ejecuta código en el juego, así que no puede insertar fotogramas |
| FGNG tal como está diseñado | 30 → 60 completo | Lee y escribe en el código del juego (sección 7) |
| **FGNG enganchado solo por datos (apartado 7.3)** | 30 → 60 completo, sin leer ni cambiar el código del juego | Enganches, sitio e imágenes del escalador comprobados en la consola. La lista de órdenes, también. **La vía elegida:** el 29 de diciembre generó fotogramas en la consola, con la imagen cortada por los lados (apartado 7.3, puntos 10 y 11) |
| Un programa aparte que capture el juego y muestre su propia imagen | En teoría, no tocaría el código | No he encontrado nada así en FGNG ni en ViceTuner. Tendría que leer las imágenes de otro proceso y quedarse la pantalla que ya usa el juego. Sin comprobar |
| Interpolación de la propia tele | 30 → 60 sin tocar la consola | Añade retardo, y muchas teles la quitan en modo juego. Depende del modelo |

**Lo que se puede tener hoy en el juego sin escribir en su código son FPS reales**, no interpolados: con el límite de ViceTuner en 60, unos 40. Para usar FGNG 30 → 60 habría que volver a fijarlo en 30: más fluidez, pero con menos FPS reales y más latencia.

## 7. Qué falta para la integración

Esto es lo que hace FGNG tal como está publicado. La vía del apartado 7.3 evita todo menos el último punto. Líneas de `loader/inject.c` en FGNG `d0417f5`:

| Lo que FGNG hace en el juego | Línea | Para la 01.003.000 |
|---|---|---|
| Lee la función con la que el juego registra sus imágenes de pantalla | 1095 | Dirección desconocida, está en el código |
| Busca hueco libre en el código | 1144 | **No cabe:** hay 1.876 bytes y necesita al menos 4.208 (sección 7.1) |
| Comprueba y baja el presupuesto de memoria de GPU | 1175 | Direcciones desconocidas, están en el código. Sin esto FGNG no reserva memoria (1185) |
| Escribe sus enlaces en ese hueco | 1298, 2002 | Modifica el código del juego |
| Redirige dos llamadas del juego | 1326, 2011 | Direcciones desconocidas |
| Hace ejecutable su memoria dentro del juego | 2168 | Cambia las protecciones del proceso |

**Sobre la condición de no tocar las protecciones:** la vía por datos no cambia el ejecutable, ni en disco ni en memoria. Sí necesita que una zona de datos del juego, solo en la memoria RAM y hasta que se cierra, se pueda ejecutar. Las dos pruebas de arranque ya lo hicieron así, y una versión que genere fotogramas también lo necesitará, además para la memoria propia de FGNG.

### 7.1. Qué aporta el paquete original

Revisado el 29 de diciembre, solo en lectura, sobre los archivos de la instalación original (01.003.000). El paquete de instalación no se ha abierto.

**Lo que se puede leer sin descifrar:** los ajustes de `param.json` y la cabecera de `eboot.bin`, que contiene el mapa del ejecutable. El código, los datos y la lista de funciones importadas están cifrados. No se han descifrado.

| Dato para el perfil | De dónde sale | Valor en la 01.003.000 |
|---|---|---|
| Final del código | Cabecera | 0x8ec78ac |
| Hueco libre tras el código | Cabecera | 0x8ec78ac–0x8ec8000, 1.876 bytes |
| Final de los datos | Cabecera | 0xe6ddb28 |
| Tablas y funciones de los dos escaladores | El ViceTuner de la consola | 0xa2a4558 → 0x61f4d40 y 0xa2a45f8 → 0x61f8f40 |
| Intervalo de pantalla, ajustes y tiempo por fotograma | El ViceTuner de la consola | 0xe2d76d4, 0xe6879c0, 0xaafdfe0 |
| Enlaces de imagen, de registro de pantalla y del mando | Cifrado | Falta |
| Límites de memoria de GPU | Cifrado | Falta |
| Límite de 30 FPS en el código y comprobación de PS5 Pro | Cifrado | Falta |

Las direcciones del ViceTuner de la consola caen todas en la zona que les toca según la cabecera, así que las dos fuentes concuerdan.

**Dato nuevo: FGNG 1.0.0 no cabe en esta versión.** Coloca sus piezas en el hueco que queda tras el código. En la 01.002.001 y la 01.003.001 ese hueco es de 11.520 bytes; en la 01.003.000, de 1.876. Las tres piezas imprescindibles suman 4.208, y la mayor, de 1.924, no entra ni sola. Está comprobado con el código de colocación del propio FGNG (`herramientas/cabe_en_hueco.c`). Aunque se conocieran todas las direcciones, FGNG se detendría ahí.

Habría que llevar esas piezas a otro sitio. La `libc.prx` del juego tiene 9.890 bytes libres al final de su código, y la [PR 148](https://github.com/Swordpdf/ps5-fgng/pull/148) hizo algo así para otra versión, pero se cerró sin incorporarse. Seguiría siendo escribir en la memoria de código del juego.

Datos: `registros/paquete-original-cabeceras.log`.

### 7.2. Novedades a 29 de diciembre

- **Segunda revisión, el mismo día:** FGNG sigue sin cambios desde el 20 de diciembre. Bifurcaciones nuevas (`BlackBeardd67`, `esershnr`) añaden la 01.003.001, ninguna la 01.003.000. Los datos de esta versión están publicados en la incidencia 263 de FGNG, aún sin respuesta.
- **ViceFX** admite la 01.002.001 y la 01.003.001. Su autor escribe en la incidencia 45 que no tiene la 01.003.000 y no puede añadirla. Retiró la 1.1.3-test3 porque cerró dos consolas en 14.42: **no la uses.**
- **ViceTuner 2.4.4** dice expresamente que la generación de fotogramas no funciona en copias de tienda.

- **FGNG:** sigue en la 1.0.0. El 20 de diciembre su autor dijo que preparaba la última versión del juego; desde entonces no ha publicado nada. Las ramas y PR revisadas admiten la 01.002.001 y la 01.003.001, ninguna la 01.003.000.
- **PR 314 de FGNG (27 de diciembre):** añade otra forma de leer el código con el juego en marcha. Probada en 14.40 con la 01.003.001. No dice si era una copia de tienda y no añade esta versión.
- **ViceTuner 2.4.4:** admite esta versión de tienda solo en modo de datos. La generación de fotogramas sigue exigiendo un ejecutable descifrado.
- **Actualizar el juego no sirve sin subir de firmware:** el `param.json` del paquete 01.003.001 pide el sistema 14.40. El del 01.003.000 pide 14.23.
- Circulan ELF de prueba «1.0.1» de FGNG en las incidencias, sin código fuente localizado. No los he descargado.
- `PS5-60FPS-Patch-For-GTAVI` no contiene ningún parche: solo una imagen y un programador de cambios automáticos.

### 7.3. Posible solución: engancharse solo por datos

**Estado: los puntos de enganche están confirmados y las piezas ya han funcionado dentro del juego. El juego funcionó diez minutos con 256 MiB menos y FGNG tuvo sus seis bloques, pero eso no cubre toda su memoria: hacen falta unos 438 (apartado 7.4). Falta unir las piezas de FGNG a esos enganches. Todavía no genera fotogramas en GTA VI.**

FGNG toca el código del juego por costumbre, no siempre por necesidad. Para 30→60 hay un sustituto en datos para cada uso obligatorio:

| FGNG necesita | Cómo lo hace hoy | Sustituto por datos | Seguridad |
|---|---|---|---|
| Interceptar el registro de pantalla y el cambio de imagen | Comprueba el código y cambia un puntero en datos | Buscar ese puntero por su valor: apunta a una función del sistema conocida | **Confirmado en el juego:** aparecen una sola vez cada uno |
| Interceptar el escalador | Puntero en una tabla de datos | El mismo; el ViceTuner de la consola ya conoce las dos tablas | **Confirmado en el juego:** usa PSSR |
| Sitio para sus piezas (4.208 bytes) | Hueco del código | Cola de los datos: 9.432 bytes. Medido con el recorte de memoria incluido en el apartado 7.4 | **Confirmado en el juego:** está vacía y la consola deja ejecutar ahí |
| Reservar memoria de GPU | Cambia una constante en diez puntos del código | Interceptar, por su puntero en datos, la petición con la que el juego reserva su memoria, y pedir algo menos | **Confirmado en el juego** (05:08–05:18). Ver «segunda versión» |
| Quitar el límite de 30 FPS | Cambia el código | No hace falta en 30→60 | Resuelto |

**Primera lectura en la consola (29 de diciembre, 03:37–03:49, solo lectura, con la partida en marcha):**

| Dato | Posición en la 01.003.000 | Distancia a la 01.003.001 |
|---|---|---|
| Puntero de registro de pantalla | 0xa342ad8 | 0x4048 |
| Puntero de cambio de imagen | 0xa343770 | 0x4048 |
| Puntero del mando | 0xa342830 | 0x4048 |
| Escalador en uso | 0xb32ac18 → 0xb32b650 (PSSR) | 0x4100 |
| Objeto del otro escalador (TAA2U) | 0xb32b890 | 0x4100 |
| Memoria de vídeo en uso | 0xe4757d0: 2.775 MiB | 0x42a0 |
| Máximo alcanzado | 0xe2d57f8: 4.545 MiB | 0x4280 |
| Cola de datos | 0xe6ddb28–0xe6e0000, 9.432 bytes, todo a cero | — |

**Corrección:** yo había supuesto una distancia única de 0x4280 para toda la zona, y no lo es. Por eso la sonda no reconoció el escalador ni la cuenta de memoria y dio «falta algo». Los dos se localizaron después en el Mac, en los volcados que guardó.

En esa sesión el juego iba sin su límite de 30 FPS (paso de 0,333 ms), como lo deja el ViceTuner de la consola.

**Segunda lectura (29 de diciembre, 03:52–03:53, solo lectura, en una escena de disparos y explosiones):** todo confirmado. La cuenta de memoria se comporta como tal en las 30 muestras: cambia 22 veces, entre 2.984 y 3.541 MiB, sin ninguna petición rechazada. El máximo de la sesión siguió en 4.545 MiB.

**La memoria.**

- *Comprobado:* la consola tiene 13.654 MiB de memoria directa. El juego tiene 7.411 MiB a la vista en su mapa y queda un tramo de 6.241,6 MiB que no aparece en él.
- *Deducción, muy probable:* ese tramo no está libre. Es la reserva de vídeo del juego: en las otras versiones mide 6.236 MiB, y si acaba donde acaba el tramo, empieza en un múltiplo exacto de 2 MiB (0x1c6600000). Sobrarían 5,6 MiB. Coincide con lo que anota FGNG: a un juego en marcha apenas le queda memoria.
- *Consecuencia:* FGNG necesita 191 MiB para sus seis imágenes, más su zona de trabajo, y no los puede pedir sin más. Pero el juego no ha pasado de 4.545 de sus 6.236 MiB: 1.691 MiB de su reserva no se usaron en esa sesión, ni con explosiones.
- *Solución propuesta:* las funciones con las que el juego pide esa memoria también se alcanzan por punteros en datos. Una pieza de FGNG recibiría la petición de 6.236 MiB y pediría unos 256 menos, antes de que el juego cargue nada.
- *Corrección:* yo había señalado dos funciones (punteros 0xa342338 y 0xa342360). Hay una tercera más probable, `sceAmprAmmGiveDirectMemory`, que entrega la memoria a un gestor del sistema; eso explicaría que no aparezca en el mapa. La sonda no la buscó. Está en 0xa3434b0 (ver la primera ejecución de la prueba).
- *Resuelto el 29 de diciembre:* la pide por esa tercera función, una sola vez y de 6.236 MiB, como se había deducido. Con 256 MiB menos el juego arranca y funciona (ver la segunda versión de la prueba).

#### La prueba de arranque: primera ejecución (29 de diciembre, 04:59–05:02)

- **Comprobado: la consola deja ejecutar piezas en la cola de datos.** 13.662 llamadas del juego pasaron por ellas en tres minutos y el juego siguió abierto.
- **Comprobado: convive con ViceTuner,** que se cargó solo en ese arranque. No es garantía para los siguientes: los dos detienen el juego al abrirse.
- **No se vio la reserva de vídeo.** El juego pidió 1.207, 3.143, 998 y 1.043 MiB, y después 68 y 66. Ninguna es la de unos 6.236. Por tanto no se recortó nada ni se tomaron los bloques de FGNG.
- **Por qué no se vio:** fallo de mi prueba. No encontró `sceAmprAmmGiveDirectMemory` por su nombre mientras el juego arrancaba, lo anotó y siguió sin vigilarla.
- **Ya está localizada,** sin ejecutar nada más: la lista de funciones de `libSceAmpr` de esta consola coincide con 20 de los 20 punteros de esa biblioteca guardados por la sonda. El suyo es 0xa3434b0. El sistema anota además que el juego usa ese gestor (`[Amm] pid=393`).
- **Dato a favor:** el juego usa `sceAmprAmmCommandBufferAllocatePaForPrt`, con la que es el sistema quien elige las páginas físicas. Si es así, una reserva menor solo se notaría al agotarla. Es una deducción: falta verlo.

#### La prueba de arranque, segunda versión: superada (29 de diciembre, 05:08–05:18)

- **Comprobado: el juego acepta una reserva menor.** La pide una sola vez, por `sceAmprAmmGiveDirectMemory`: pidió 6.236 MiB, se le dieron 5.980 y siguió con normalidad.
- **Comprobado: hay sitio para los seis bloques de FGNG,** no para toda su memoria (apartado 7.4). La prueba tomó sus seis bloques (191 MiB), los puso a la vista de la CPU y la GPU, y escribió y leyó en ellos desde la CPU.
- **Comprobado: aguantó los diez minutos** de la vigilancia, jugando misiones. El juego usó como máximo 4.890 de los 5.980 MiB, sin ninguna petición rechazada: quedaron 1.090 de margen.
- **Lo que no demuestra:** no hubo tiroteos ni explosiones, diez minutos no son todo el juego, y nadie ha usado esos bloques desde la GPU. La zona de trabajo de FGNG, aparte de los seis bloques, tampoco se ha pedido todavía.
- ViceTuner estaba cargado, con su objetivo de 60 FPS. No afecta a esta prueba, pero sí a la generación: ver «Límites».


`PRUEBA-ARRANQUE-FGNG-01.003.000.elf` intercepta esa función por su puntero, y lo da por bueno solo si las ocho funciones vecinas guardan entre sí las distancias de la biblioteca. **No genera fotogramas ni cambia los FPS.**

**Qué hace.** Se envía con el juego cerrado y espera a que lo abras. Con el juego recién cargado:

1. Comprueba la versión, los punteros y que la cola de datos esté vacía. Si algo no coincide, no escribe nada.
2. Detiene el juego un instante, copia sus piezas en la cola y cambia cuatro punteros de funciones de memoria. Si falla una escritura, lo devuelve todo.
3. Cuando el juego pide su reserva (entre 6.000 y 6.400 MiB), pide 256 MiB menos. Con ellos toma los seis bloques de FGNG y comprueba que responden. Si el sistema niega la petición recortada, pide la entera.
4. Vigila diez minutos que el juego siga abierto y cuánta memoria usa, y deja el informe en `/data/fgng-prototipo/arranque.txt`.

**Qué cambia en la consola.** Solo la memoria del juego mientras está abierto: al cerrarlo desaparece todo. No toca archivos, licencia, partidas ni código. *Precisión:* el permiso de ejecución no se puede dar a una sola página, como dije antes; el SDK lo da a la zona entera de datos sin iniciar, unos 60 MiB.

**Riesgos.** Lo más probable, si falla, es que el juego se cierre al arrancar. Como cambia un permiso en el núcleo del sistema, no se puede descartar que la consola se reinicie. Conviene no tener cargado ViceTuner en esta prueba: los dos detienen el juego al abrirse. Si se carga solo, la prueba vuelve a parar el juego antes de cada escritura.

**Cómo leer el resultado:**

| Resultado | Significa |
|---|---|
| Superada | Hay memoria para FGNG y el juego funciona sin ella. Se puede pasar a la generación |
| Se cierra con la reserva ya recortada | El juego usa ese tamaño en otro sitio. El informe trae las peticiones grandes que se vieron |
| No se ve la reserva | La pide en varios trozos, o antes de poder engancharse. El informe trae todas las entregas que se vieron |

**Comprobado en el Mac:** pasa contra un juego simulado que llama de verdad a la pieza, con fallos provocados en cada una de sus escrituras; las pruebas detectan los doce errores metidos a propósito (`registros/pruebas-arranque2.log`). La pieza compilada para la consola se ha ejecutado aparte en un emulador, en los casos de reserva concedida y negada (`herramientas/emular_pieza.sh`). En la consola: superada, con el resultado de arriba.

**Límites:** para 30→60 el juego tendría que ir a 30 FPS estables. ViceTuner sigue residente después de cargarlo y vuelve a aplicar sus 60 FPS cada vez que se abre el juego: habrá que reiniciar la consola sin cargarlo, o poner su límite en 30 (sin probar junto a FGNG). Quedarían fuera el menú de FGNG dentro del juego y el cambio de resolución en marcha.

#### La lectura de imágenes (ejecutada el 29 de diciembre, 06:14–06:18)

`LECTURA-IMAGENES-FGNG-01.003.000.elf` responde a esta pregunta: si el escalador de esta versión entrega el color, la profundidad y el movimiento donde FGNG los busca. **No genera fotogramas, no cambia la imagen ni los FPS.**

**Qué lee.** La ficha de cada imagen, no sus píxeles: dirección, tamaño y formato. Es lo que FGNG necesita encontrar; los píxeles los lee después la GPU con esa ficha. Además:

- La lista de órdenes del hilo de dibujo, donde FGNG añade las suyas.
- El tamaño y el formato con los que el juego registra sus pantallas.
- Cuántas veces por segundo trabaja el escalador y cuántas cambia la imagen.

**Cómo.** Se envía con el juego cerrado y espera a que lo abras. Con el juego recién cargado comprueba la versión, 16 punteros y que la cola de datos esté vacía; si algo no coincide, no escribe nada. Después pone cuatro piezas en la cola de datos y cambia cuatro punteros: los dos escaladores, el registro de pantallas y el cambio de imagen. Cada pieza anota la llamada y salta a la función original con los mismos argumentos. Cuando el juego empieza a dibujar, lee durante tres minutos y deja el informe en `/data/fgng-prototipo/lectura.txt`.

Los punteros que hay dentro de las imágenes no los sigue la pieza, sino el programa desde fuera: si uno no lleva a donde espero, da un error de lectura en vez de cerrar el juego. No reserva memoria ni recorta la del juego.

**Qué cambia en la consola.** Lo mismo que la prueba de arranque ya superada: solo la memoria del juego mientras está abierto, y una zona de datos pasa a ser ejecutable.

**Riesgos.** Es la primera vez que se intercepta el escalador, el registro de pantallas y el cambio de imagen en esta versión. Si algo falla, lo más probable es que el juego se cierre. No se puede descartar que la consola se reinicie.

**ViceTuner:** mejor sin cargar. Reconoce el juego por una de las tablas que esta lectura cambia, así que puede avisar de que esta versión no está soportada. En ese caso no hace nada, y al abrir el juego sin la lectura vuelve a funcionar.

| Resultado | Significa |
|---|---|
| Todo donde FGNG lo busca | Se puede preparar la versión que genera fotogramas |
| Imágenes bien, falta la lista de órdenes | Hay que localizar esa lista. El resto vale |
| Las imágenes no están donde esperaba | El informe trae la entrada completa del escalador para buscarlas en el Mac |
| El juego no ha usado el escalador | No se llegó a jugar, o lo llama por otro camino |

**Comprobado en el Mac:** pasa contra un juego simulado, con fallos provocados en cada escritura, y detecta los 23 errores metidos a propósito (`registros/pruebas-lectura.log`). La pieza de la consola, ejecutada en un emulador, anota bien y deja los ocho argumentos y la pila como estaban (`herramientas/emular_lectura.sh`). 

**Resultado en la consola** (una ejecución, sin ViceTuner, jugando tres minutos; el juego siguió abierto y sin fallos en el registro):

| Dato | Medido | Estado |
|---|---|---|
| Escalador en uso | PSSR, 30,0 veces por segundo | Comprobado |
| Color | 2560 × 1440, formato 71 (RGBA de 16 bits flotante) | Comprobado, 679 de 679 muestras |
| Profundidad | 2560 × 1440, formato 22 (32 bits flotante) | Comprobado, 679 de 679 |
| Movimiento | 2560 × 1440, formato 29 (dos canales de 16 bits flotante) | Comprobado, 679 de 679 |
| Pantallas | 2, de 3840 × 2160 y 10 bits (0x81). FGNG exige que sean 2 | Comprobado |
| Lista de órdenes | Válida en 95 de 679 muestras (14 %), vista desde fuera | Confirmada después, mirándola dentro: 4.895 de 4.895 |

**FPS en la prueba:** 30,0 reales, 0 interpolados, 30,0 cambios de imagen por segundo. Sin ViceTuner el juego va a los 30 FPS estables que necesita el 30 → 60.

**La lista de órdenes.** El fallo está en cómo la medí. FGNG la consulta dentro de la llamada del escalador; mi programa la leía desde fuera, hasta 33 ms después. En las 95 muestras válidas los límites están en orden y la función apunta al código del juego (la primera, 0x6fbc10), algo muy difícil de acertar por casualidad. *Hipótesis:* la posición es buena y el juego cierra la lista unos 5 ms después de escalar. No está demostrado, y el informe no guardó qué contenían las otras 584. La próxima versión debe comprobarla dentro de la llamada y no generar nada si no vale; el propio FGNG ya hace esa comprobación (`core/motion.c`, `after_apply`).

Sin cubrir: si la imagen de movimiento sirve para interpolar bien. Se ha leído su ficha, no sus píxeles. Datos en `registros/consola-20261229-lectura/`.

#### Por qué solo valieron 95 de 679

La primera lectura miraba la lista desde fuera, en un momento cualquiera de los 33 ms del fotograma. Hice pasar ese mismo programa por un juego simulado, con cada explicación posible ([`data/hipotesis-primera-lectura.csv`](../../data/hipotesis-primera-lectura.csv)):

| Explicación | Qué daría | ¿Encaja con el 14,0 % medido? |
|---|---|---|
| En esa posición no está la lista | 0 % | No |
| El juego la tiene siempre abierta | 100 % | No |
| La cierra unos 4,7 ms después de escalar | 14,3 % | Sí |
| Solo vale en una de cada siete llamadas | 14,4 % | Sí |

- **Comprobado:** el diagnóstico tenía un defecto de sincronización. Miraba tarde y en momentos distintos.
- **Muy probable:** la posición es la correcta. En las 95 válidas los límites están en orden y la función apunta al código del juego. Además, sus siete campos son los de la lista que usa el prototipo, que es la de la biblioteca de la consola.
- **Sin decidir:** cuál de las dos últimas explicaciones es la buena. Con la primera, FGNG funcionaría siempre; con la segunda, solo en uno de cada siete fotogramas. Los datos antiguos no lo distinguen, porque no guardaban cada muestra ni el motivo del fallo.
- **Color, profundidad y movimiento:** estables. Válidos en 679 de 679, siempre con el mismo tamaño y formato. No se guardó cuántas direcciones distintas usan; la lectura nueva lo cuenta.

#### La medición de solo lectura (cuatro ejecutadas, ninguna ha encontrado la lista)

Mira la lista desde fuera del juego. **No escribe en el juego, no lo detiene y no cambia ninguna protección.** Al compilarla, una comprobación rechaza el programa si contiene alguna función de escritura.

| | Primera, 07:16 | Segunda, 07:23 | Tercera, 07:52 | Cuarta, 07:59 |
|---|---|---|---|---|
| Duración | 36 s | 12 min | 2 min 44 s | 18 s |
| Memoria leída | 166 MiB | 6.563 MiB | 6.563 MiB | 175 MiB: toda menos la directa |
| Candidatos a hilo | 9, ninguno confirmado | 578, sin confirmar | 1.127. Se probaron 512, al menos 12 veces cada uno: ninguno dibuja | Ninguno |
| Lista | Ninguna | Una, siempre abierta y siempre vacía: 0 bytes en 30.000 miradas | Ninguna | Ninguna |
| Marca de fotograma | Sin usar | Equivocada | **Correcta:** `+0x108`, suma uno por fotograma, 29,9 por segundo | Correcta: el mismo contador, 30,0 por segundo |

**Comprobado:**

- Hay un contador de fotogramas que se puede leer desde fuera: `+0x108` del escalador.
- El juego siguió abierto en las cuatro y el registro no muestra ningún cierre. La cuarta coincidió con una misión de conducción muy rápida.

**No comprobado:**

- **Dónde está la lista del escalador.** Ninguna medición ha encontrado su hilo.
- **Si leer mucha memoria frena el juego.** En la tercera, una ventana de 5 segundos bajó a 11 FPS mientras se leía la memoria directa. No se repitió dos veces seguidas, que es lo que para la medición. Pudo ser la lectura o una pausa del juego: no se sabe.

**Los límites fueron de la medición, no una prueba de que la lista falte:**

1. **Las tres primeras se saltaron una zona** de 0,9 MiB en `0x200000000`, junto a las bibliotecas del sistema. Creí que los hilos estaban ahí. **La cuarta la leyó entera y no hay ninguno reconocible:** ese indicio era falso.
2. **Los bloques de la memoria directa casi con seguridad no son hilos.** El mapa muestra unas 66 pilas de hilo, no más de mil. La versión anterior de este informe decía que los hilos estaban allí: era un error.
3. La segunda usó como marca un valor que dejó de cambiar. Sus 19,9 FPS **no valen** y no se usan.
4. En la tercera, el sistema no dio su lista de hilos y hubo que usar una comprobación más débil, que dejó pasar demasiados candidatos.

**Por qué no la encuentra, sin decidir:** o los bloques de los hilos están donde no se ha reconocido ninguno, o no tienen la forma que se comprueba. El sistema tampoco dio la lista de hilos del juego por ninguna de las dos maneras probadas.

**La vía desde fuera queda cerrada. No propongo una quinta.** En las cuatro, las pruebas del Mac pasaban y la consola dijo otra cosa: el juego simulado repite lo que yo suponía de la consola. Otra versión sería otra suposición.

La única comprobación fiable es la de abajo: mirar la lista en el mismo hilo que llama al escalador. Necesita cambios temporales en la RAM del juego.

#### La lectura dentro del juego (ejecutada con permiso: lista confirmada)

`LECTURA-LISTA-FGNG-01.003.000.elf` mira la lista en el mismo hilo y en el mismo instante que FGNG: justo antes y justo después de la función del escalador. Pone cuatro piezas en la cola de datos del juego y la hace ejecutable hasta que se cierra. **No genera fotogramas ni cambia la imagen.**

**Resultado** (29-dic, 08:08; tres minutos, con una cinemática y una escena intensa, sin ViceTuner; el juego siguió abierto):

| Dato | Medido |
|---|---|
| Llamadas del escalador | 4.931 |
| Con la lista mirada dentro | 4.895. Las otras 36 son las primeras, antes de comprobar cada contexto |
| **Lista válida para FGNG al salir** | **4.895 de 4.895** |
| Contextos de dibujo | 4, que se turnan sin un orden fijo |
| Sitio libre en la lista | Entre 22.120 y 26.568 palabras; la orden de FGNG necesita menos de 64 |
| Color, profundidad y movimiento | 650 de 650 muestras |

**Lo que demuestra:** FGNG puede añadir su orden en todos los fotogramas, en el sitio y en el momento en que lo hace.

**Lo que corrige:** ninguna de mis dos explicaciones del 14 % era buena. La lista no se cierra 4,7 ms después: desde fuera ya estaba cerrada en las 62 muestras de los primeros 3,3 ms. Tampoco vale una de cada siete veces. El juego la cierra nada más volver el escalador y la abre de nuevo para el fotograma siguiente.

**Por qué la vía desde fuera no podía verlo:** los contextos están en la memoria directa y son cuatro.

**Lo que no demuestra:** que la GPU ejecute bien la orden de FGNG, que quede tiempo de GPU ni que la memoria alcance.

**Antes de enviarla corregí un fallo mío:** la pieza miraba el contexto de antes de la llamada y FGNG usa el de después. En la consola no cambió ninguna vez. En el Mac detecta 23 de 23 errores metidos a propósito. Datos en `registros/consola-20261229-lista/`.

#### El seguimiento de 14 minutos (ejecutado, solo lectura)

`SEGUIMIENTO-FGNG-01.003.000.elf` siguió desde fuera, fotograma a fotograma, lo que anotaban las piezas de la lectura anterior. **29-dic, 08:20:59–08:35:00, hasta que quien jugaba dijo «ya».** Bombas en un puente, cambio de personaje, viaje por el mar y francotirador desde un helicóptero con tormenta.

| Dato | Medido |
|---|---|
| Fotogramas del escalador seguidos | 17.144, sin perder ninguno |
| Lista válida para FGNG | 17.144 de 17.144. Desde que se abrió el juego, 22.292 de 22.292 |
| Fotogramas tarde | 4 (0,023 %), nunca dos seguidos |
| Tiempo entre fotogramas | Mediana 33,36 ms; el 99 %, por debajo de 34,68 ms; el peor, 53,00 ms |
| Sitio libre en la lista | Entre 21.951 y 26.920 palabras |
| **Tiempo casi sin llamadas al escalador** | **266 s en cuatro tramos**, con la imagen a 30 por segundo |

- **Lo que aporta:** el juego sin FGNG es muy regular. Cualquier tirón que aparezca con FGNG se podrá atribuir a FGNG.
- **Lo que obliga a cambiar:** en esos cuatro tramos FGNG no tendría movimiento con el que interpolar. La versión que genere tiene que apagarse sola ahí. Los dos primeros acabaron justo antes de que quien jugaba avisara de un cambio de escena, así que parecen transiciones; de los otros dos no sé la causa.
- **Lo que no demuestra:** que quede tiempo de GPU, que la GPU ejecute la orden de FGNG ni que la memoria alcance.
- **Error mío, retirado:** durante la lectura usé el sitio libre de la lista para distinguir menú y partida. No sirve para eso.

#### La prueba de entrada: superada en el segundo intento (29 de diciembre, 09:21)

`PRUEBA-ENTRADA-FGNG-01.003.000.elf` es el primer paso con el **núcleo de FGNG de verdad** dentro del juego. **No genera ni muestra fotogramas:** FGNG trae un freno propio (`fg_hold`) que lo deja comprobarse y pararse antes de generar. El programa lo pone y nunca lo quita.

1. Se envía con el juego cerrado. Al abrirlo, pone la pieza única y la del cambio de imagen en la cola de datos, y recorta 592 MiB de la reserva de vídeo.
2. Cuando el juego ha registrado sus pantallas y pedido su reserva, espera 45 segundos en el menú. Solo sigue si las pantallas son dos y de 10 bits: con las de 8 bits FGNG dibujaría su logotipo.
3. Escribe el núcleo en su memoria, la hace ejecutable y lo deja entrar.
4. El núcleo hace 100 dibujos pequeños con la GPU en su propia memoria, una copia de un bloque de pantalla y una comprobación del reparto de la imagen. Tiene que salir todo exacto.
5. Lo saca, devuelve el puntero del cambio de imagen y vigila diez minutos que al juego no le falte memoria.

| Pregunta que contesta | Hoy |
|---|---|
| ¿Deja 14.23 ejecutar la memoria propia de FGNG? | **Sí** (segunda ejecución) |
| ¿Hace la GPU lo que FGNG le pide dentro del juego? | **Sí**, en sus pruebas pequeñas (segunda ejecución) |
| ¿Aguanta el juego con 592 MiB menos? | **Sí**, en los diez minutos vigilados (segunda ejecución) |
| ¿Registra la consola las cuatro pantallas de más? | **Sí** (primera ejecución) |

**No contesta** cuánto tiempo de GPU deja libre el juego ni si el movimiento interpola bien.

**Primera ejecución** (29-dic, 09:15:26–09:15:37, con permiso y sin ViceTuner). Duró segundos y el núcleo no llegó a entrar. El juego siguió abierto.

| Dato | Medido |
|---|---|
| Bloques de FGNG concedidos | 6 de 6 (191 MiB) |
| Memoria del núcleo | Concedida |
| Pantallas | Las 2 del juego y las 4 de FGNG, aceptadas; 3840 × 2160 de 10 bits |
| Reserva recortada | 0 de 0: el juego aún no la había pedido |

- **La causa:** el juego registra sus pantallas **antes** de pedir su reserva de vídeo. Yo lo había supuesto al revés, y mi juego simulado también. El programa juzgó la memoria en cuanto vio las pantallas, creyó que faltaba el recorte y se retiró.
- **Cómo lo comprobé:** al poner ese orden en el juego simulado, la prueba dio el mismo informe que la consola, línea por línea.
- **El arreglo:** espera a las dos cosas, en cualquier orden. El informe dice además dónde cae cada bloque y, si falla el permiso de ejecución, qué contestó el sistema.
- **El reparto de memoria:** repetido con el orden real, en los cuatro sitios posibles. Los 592 MiB siguen bastando y ninguna cifra cambia.
- **Riesgo nuevo que sale de ese orden:** FGNG ya tiene su memoria cuando el juego pide la suya. Si la consola negara el recorte, la petición entera no cabría y el juego se cerraría. Esta vez siguió abierto más de tres minutos, lo que apunta a que se lo concedió; no llegué a leerlo.

**Segunda ejecución** (29-dic, 09:21:18–09:32:29, con permiso y sin ViceTuner). Terminó sola y el juego siguió abierto.

| Dato | Medido |
|---|---|
| Reserva recortada en 592 MiB | Concedida a la primera |
| Pantallas de FGNG | 4 de 4, detrás de las 2 del juego |
| Dibujos de prueba de la GPU | 100 bien de 100; ningún punto mal (diferencia máxima, 1 de 255, el redondeo) |
| Respuesta de la GPU | En 2 cambios de imagen |
| Copia de un bloque de pantalla | 0 palabras mal |
| Reparto de la imagen en memoria | 0 puntos mal y 0 palabras ajenas cambiadas |
| Hueco libre más grande al entrar | 400 MiB; para generar hacen falta 252 |
| Memoria del juego, diez minutos | Máximo 4.789 MiB de 5.644; 0 rechazos en 300 lecturas |
| Fotogramas generados / mostrados por FGNG | 0 / 0 |

- **Lo que demuestra:** en 14.23 la memoria propia de FGNG se puede hacer ejecutable, su núcleo funciona dentro del juego y la GPU hace bien lo que le pide. El modelo de memoria del Mac acertó.
- **Lo que no demuestra:** que quede tiempo de GPU para generar (los dibujos de prueba son de 256 × 256), que el movimiento del juego interpole bien, ni que aguante en una partida larga o en las escenas más cargadas.
- FGNG retiró su núcleo y devolvió su memoria de trabajo. Las piezas y el recorte duran hasta que se cierra el juego.

**Pruebas en el Mac:** el núcleo y las dos piezas reales, compilados para el Mac, contra un juego, un sistema y una GPU simulados. Incluyen fallos en cada escritura, memoria negada, GPU que no contesta o contesta mal, y el juego cerrándose en once momentos. Detectan 39 de 39 errores metidos a propósito, incluido el de esta primera ejecución. Antes de enviarla detectaban 36 de 36 y aun así falló en la consola: el juego simulado repetía mi suposición. Las dos piezas se ejecutan además en un emulador del procesador de la consola. Eso solo no demostraba nada en la consola; lo hizo la segunda ejecución.

#### La medida del tiempo de GPU (29 de diciembre, 09:58:10–10:11:21, con permiso y sin ViceTuner)

`PRUEBA-TIEMPO-GPU-FGNG-01.003.000.elf` entra igual que la prueba anterior, pero en lugar del núcleo de FGNG lleva una pieza pequeña que solo mide. **No generó ni mostró fotogramas.** Terminó sola y el juego siguió abierto.

**Cómo mide.** Durante diez minutos (desde las 10:01) alterna cuatro segundos sin carga y cuatro con trabajo inútil para la GPU, de duración conocida, en el mismo sitio donde FGNG pondría el suyo. En cada fotograma apunta la hora de la GPU y cuándo se mostró la imagen: 17.488 fotogramas, ninguno perdido.

| Carga pedida | Carga medida (mediana) | Minutos 0–4 | Minutos 4–8,7 (intensos) | Minutos 8,7–10 |
|---|---|---|---|---|
| 0 | 0 | 30,0 FPS | 30,0 FPS | 29,9 FPS |
| 2 ms | 1,99 ms | 30,0 | 28,8 | 29,7 |
| **3,2 ms (como FGNG)** | 3,18 ms | 29,9 | **28,1** | 28,4 |
| 4,5 ms | 4,47 ms | 29,9 | 27,1 | 27,7 |
| 6 ms | 5,96 ms | 28,2 | 25,9 | 26,5 |
| 8 ms | 7,95 ms | 28,4 | 24,8 | 25,3 |

Son los FPS reales del juego al final de cada bloque, contados en la GPU.

- **Tiempo libre en los minutos intensos:** entre 0,5 y 1,4 ms, mediana 0,8, en 33 bloques. Las cinco cargas dan lo mismo, así que no depende de cuánta se ponga. En los últimos minutos, entre 1,3 y 1,9.
- **La GPU es quien frena.** El procesador va dos o tres fotogramas por delante. El juego encadena unos 32,4 ms de trabajo de GPU por fotograma, y tiene 33,37.
- **Consecuencia:** con los 3,15 ms de FGNG, el fotograma pasaría a unos 35,5 ms: **unos 28 FPS reales en las escenas intensas, no 30.** Con un fotograma interpolado por cada real serían unos 56 mostrados.
- **La tele estaba en VRR** (48–60 Hz, según el registro de la consola). A 56 la pantalla podría seguir el ritmo sin tirones; en una pantalla fija a 60 Hz no saldría regular. Es un cálculo: **FGNG no se ha probado así en el juego.**
- **Por encima de unos 37,5 ms por fotograma la consola deja de ir suave:** alterna imágenes de 33 y de 54 ms. Hasta ahí quedarían unos 2 ms más de margen.

**Error mío, corregido.** El informe que escribió la propia prueba dice «la mayor carga sin retrasos: 3200 us», y **no es verdad**. Contaba como retraso solo un refresco entero de más (50 ms), que es lo que pasa en una pantalla fija. Con VRR los retrasos son de 1 a 4 ms y se le escaparon. Se ve en su misma tabla: 0 % tarde, pero 34,58 ms de media. Los datos son buenos y las cifras de arriba están recalculadas con ellos (`herramientas/analiza_carga.py`, [`data/carga-bloques.csv`](../../data/carga-bloques.csv)). Mi pantalla simulada tampoco tenía VRR; con él, y con 32,4 ms de juego, da 34,2, 35,4 y 36,8 ms, cerca de los 34,7, 35,7 y 36,9 de la consola. No hace falta repetir la prueba.

**Lo que no dice.** La carga usa cálculo y casi nada de memoria; FGNG usa las dos cosas, así que podría costar algo más. Que el tiempo libre sea casi constante en cinco minutos es llamativo: puede ser que todo ese rato fuera parecido, o que el juego ajuste algo para llenar la GPU. **No lo sé.** Tampoco dice si la interpolación se ve bien.

**Pruebas en el Mac:** `carga_test` pasa, ahora también con VRR, y detecta 25 de 25 errores a propósito. La pieza x86 se ejecutó en el emulador; las instrucciones que este no sabe hacer se comprobaron con la misma pieza compilada sin ellas.

#### 28 → 56 con VRR, y un FGNG más barato (simulado en el Mac, 29 de diciembre)

**Nada de este apartado se ha enviado a la consola ni ejecutado en el juego.** Los tiempos del juego son los medidos el 29 de diciembre; la pantalla, el reparto de imágenes y los fotogramas generados son simulados.

**Corrección.** Antes se dio por hecho que FGNG ya admite VRR. Es verdad solo a medias: reparte las imágenes a intervalos iguales con VRR **únicamente en sus modos de 120 Hz**. En 30 → 60 manda la generada y la real juntas y es la pantalla quien las separa.

**Opción A: aceptar 28 → 56 con VRR.** Se usó el código de reparto real de FGNG (`core/pace.c`) con 8.734 fotogramas medidos en la partida. La pantalla simulada acierta lo que hizo la de verdad: 2.937 imágenes, error mediano de 0,035 ms y ninguna a más de 1 ms con cargas de hasta 3,2 ms. Partida intensa con la carga de FGNG, 28,06 reales → 56,12 mostrados:

| | Entre imágenes (mínimo–máximo) | Cambio de una a la siguiente | Refrescos repetidos | De pedir la imagen a verla |
|---|---|---|---|---|
| Sin FGNG, misma carga (medido) | – | – | – | 49,4 ms |
| FGNG como está | 16,7–20,4 ms | 2,3 ms | 0 | 66,1 ms |
| FGNG repartiendo por igual | 17,1–19,1 ms | 0,14 ms | 0 | 67,2 ms |
| Pantalla fija a 60 Hz | 16,7–33,4 ms | a tirones | 72 de 1.068 | 74,2 ms |

- **Regularidad:** con VRR no se repite ninguna imagen. A 60 Hz fijos se repite el 6,7 %, así que 28 → 56 sin VRR no vale.
- **Latencia:** unos 17–18 ms más que sin FGNG. Se cuenta desde que el juego pide la imagen, no desde el mando: eso no está medido.
- **Hasta dónde aguanta:** como está, hasta unos 26,7 FPS reales; repartiendo por igual, hasta unos 24,4. Por debajo vuelven los tirones.
- **Para repartir por igual hay que cambiar tres cosas de FGNG:** permitirlo fuera de 120 Hz, bajar el umbral desde el que reparte (de 1,10 a 1,02 refrescos) y acortar el margen de su comprobación del orden (de 2 a 0,25 ms), que a 56 por segundo no saltaba nunca. Está probado solo en copias; el núcleo sigue igual.

**Calidad con movimiento rápido** (4K desde 1440p, seis sitios por fila, escena del prototipo). «Mal» es la parte de la imagen claramente equivocada:

| Movimiento | 30 reales | 28 reales | Mal a 30 | Mal a 28 |
|---|---|---|---|---|
| 30 km/h | 36,4 dB | 35,8 dB | 0,1 % | 0,2 % |
| 61 km/h | 30,7 | 30,1 | 1,4 % | 1,7 % |
| 122 km/h | 22,5 | 21,7 | 8,5 % | 9,5 % |
| 183 km/h | 18,9 | 18,6 | 15 % | 16 % |
| 61 km/h y giro de 90°/s | 23,4 | 23,0 | 6,7 % | 7,2 % |
| 61 km/h y giro de 360°/s | 18,0 | 17,7 | 22 % | 23 % |

Bajar de 30 a 28 cuesta entre 0,2 y 0,9 dB. **El problema es la velocidad, no los 28.** En giros bruscos la imagen generada tiene defectos visibles a cualquiera de los dos ritmos.

**Opción B: abaratar FGNG.** Sus pasadas se ejecutaron en la GPU del Mac (la imagen coincide con la de la CPU). La última, que pinta los 8,3 millones de píxeles, se lleva alrededor del 64 % del tiempo. Se probaron dos cambios:

1. **Campo de movimiento a la mitad de tamaño:** el resto de las pasadas baja al 21 % de su coste.
2. **Un atajo en la última pasada:** donde las dos muestras ya coinciden, escribe el resultado sin pasar por todas las reglas. Aparta la interfaz y lo que está quieto encima del mundo.

| | Coste en el Mac | Calidad media a 28 | Mal | Sombra del coche, 61 km/h |
|---|---|---|---|---|
| FGNG | 100 % | 24,5 dB | 9,1 % | 33,4 dB |
| Solo campo a la mitad | 73 % | 24,4 | 9,3 % | 33,4 |
| Solo el atajo | 80 % | 25,0 | 8,4 % | 33,3 |
| **Los dos** | **53 %** | **24,9** | **8,6 %** | **33,3** |
| Los dos, con ruido de ±8 en la imagen | 65 % | igual que FGNG con ese ruido | | |

- **Calidad:** no se pierde. En `resultados/vrr/comparacion.png` se ven, de izquierda a derecha, el fotograma real, FGNG y la versión barata.
- **El ahorro depende de la imagen.** Con ruido el atajo sirve en menos sitios. Un juego de verdad tiene más grano que mi escena.
- **En la consola, estimado: entre 1,7 y 2,7 ms en lugar de 3,15.** Es una estimación, no una medida. La GPU del Mac es otra, y no se sabe qué parte de los 3,03 ms de la consola es la última pasada: supongo entre el 65 y el 93 %.
- **Sigue sin caber en los 0,8 ms libres.** En las escenas intensas el juego iría a unos 28,3–29,1 reales, 57–58 mostrados. **La opción B sola tampoco da 30 → 60 fijos.**

**La regla de la sombra.** Al girar deprisa conduciendo, FGNG rompe líneas de carril y ventanas. Es la regla que sujeta la sombra del coche: confunde una franja fina que cruza rápido con una sombra. Sin ella la media sube 3 dB y cuesta un 20 % menos, pero la sombra empeora de 33,4 a 28,8 dB en línea recta. No la quito. FGNG ya la apaga cuando no se conduce, así que a pie debería costar menos que los 3,03 ms medidos.

**Comparación:**

| | A: 28 → 56 con VRR | B: FGNG más barato |
|---|---|---|
| Arregla las escenas intensas por sí sola | Sí, si la pantalla hace lo simulado | No |
| FPS mostrados ahí (simulado o estimado) | 56 | 57–58, y también con VRR |
| Latencia | Unos 67 ms | Unos 64–66 ms |
| Calidad | La de FGNG a 28 | Igual o algo mejor |
| Trabajo | Poco: tres cambios en el reparto | Más: dos programas de GPU que faltan por compilar y probar en la consola |
| Riesgo | El VRR con una imagen por refresco no está medido | El ahorro real puede ser menor |

**Recomendación: las dos, A primero.** A es la que hace posible el resultado; B añade margen y uno o dos FPS. 60 fijos en las escenas intensas no salen con ninguna.

**Lo que no se sabe:** si la pantalla con una imagen por refresco sigue la misma regla que con dos, si la consola muestra las imágenes del hilo de FGNG en el orden que se supone, lo que cuesta FGNG con la memoria del juego ocupada y cómo queda la imagen con vectores del juego.

**Pruebas:** `ritmo_vrr_test` detecta 9 de 9 errores a propósito y `metal_test` 7 de 7. La primera versión de `metal_test` detectaba solo 3 de 7: no miraba la sombra. Datos en `resultados/vrr/`.

#### El prototipo de 28 → 56 con las dos versiones (lo previsto en el Mac, 29 de diciembre)

**Qué es.** La versión 4 del prototipo, una aplicación aparte (`PPSA99361`). Junta las dos opciones: VRR 28 → 56 y las pasadas optimizadas (campo de movimiento a la mitad y atajo con umbral 16). Dibuja su propia calle, no abre GTA VI y no toca la versión 3. **Copiada a la consola el 29 de diciembre a las 16:48, con permiso, y ejecutada un minuto después.** Este apartado es lo previsto antes de ejecutarla; lo medido está en el siguiente.

**Qué es real y qué es simulado aquí**

| Dato | Origen |
|---|---|
| La carga de cada fotograma (238 de una escena intensa y 238 con sacudidas) | **Consola:** tiempos de la partida |
| Coste de FGNG tal cual, 3,15 ms | **Consola:** prototipo, versión 3 |
| Ritmo, repetidas y latencia | Simulado: el programa de verdad sobre una consola de mentira en el Mac |
| Coste de FGNG optimizado, 1,7–2,7 ms | **Supuesto** cuando se escribió esto. Medido después: 1,65–2,12 ms |
| Calidad de imagen | Calculada en la GPU del Mac, con la escena del prototipo y la misma cámara que usará la consola |

**1. Regularidad y latencia (simulado)**

| Carga | Versión | Reales + generados = mostrados | Entre imágenes: media y desviación | De pedir la imagen a verla |
|---|---|---|---|---|
| Intensa | Sin FGNG | 29,93 + 0 = 29,93 | 33,41 · 0,12 ms | 32,8 ms |
| Intensa | FGNG tal cual, con su ritmo | 27,99 + 27,99 = 55,98 | 17,86 · 1,21 | 52,4 |
| Intensa | FGNG tal cual, ritmo regular | 28,00 + 28,00 = 55,99 | 17,86 · 0,22 | 53,6 |
| Intensa | **FGNG optimizado, ritmo regular** | 29,11 + 29,11 = 58,22 | 17,18 · 0,24 | 51,5 |
| Con sacudidas | Sin FGNG | 29,89 + 0 = 29,89 | 33,46 · 1,38 | 42,8 |
| Con sacudidas | FGNG tal cual, ritmo regular | 29,38 + 29,38 = 58,76 | 17,02 · 1,04 | 51,4 |
| Con sacudidas | **FGNG optimizado, ritmo regular** | 29,80 + 29,80 = 59,61 | 16,78 · 0,98 | 49,8 |

La fila del optimizado supone un coste de 1,79 ms. En la escena intensa no se repite ninguna imagen. En la de sacudidas se repite una, con o sin FGNG: es un fotograma de 40 ms que ya venía así del juego.

- **Latencia: 19–21 ms más que sin FGNG en la escena intensa** y 7–9 ms en la de sacudidas. Generar entre dos fotogramas obliga a esperar al segundo. Optimizar solo devuelve unos 2 ms.
- Estos milisegundos no se comparan con los 49,4 y 67 ms del apartado anterior: aquellos incluyen el fotograma del procesador del juego, y estos no.

**2. Cargas variables (simulado).** FPS mostrados en la escena intensa al añadir o quitar carga, según lo que cueste FGNG:

| Carga añadida | 3,15 ms (tal cual) | 2,7 ms | 2,2 ms | 1,7 ms |
|---|---|---|---|---|
| −2 ms | 59,3 | 59,8 | 59,9 | 59,9 |
| 0 | 56,0 | 56,7 | 57,5 | 58,4 |
| +2 ms | 53,0 | 53,7 | 54,4 | 55,1 |
| +4 ms | 50,4 (1 repetida) | 50,9 | 51,6 | 52,3 |
| +6 ms | 48,0 (64 repetidas) | 48,5 (25) | 49,1 (8) | 49,7 (5) |

- **Las dos versiones son igual de regulares** hasta 3 ms más de carga. A partir de 4 la pantalla se acerca a su mínimo de 48 Hz y el ritmo se rompe: primero con FGNG tal cual, y algo después con la optimizada.
- Son 136 combinaciones de carga, coste, ritmo y despertares tardíos del sistema. En ninguna salió una imagen fuera de orden.

**3. Giros, sombras y conducción (GPU del Mac, 4K, 28,06 FPS reales, 57 fotogramas por recorrido).** Tal cual → optimizado:

| Recorrido | Imagen | Sombra del coche | Claramente mal |
|---|---|---|---|
| 61 km/h | 28,5 → 29,1 dB | 34,6 → 35,1 dB | 2,4 → 2,1 % |
| 122 km/h | 22,0 → 22,2 | 29,2 → 29,7 | 9,7 → 9,3 % |
| Giros de hasta 180°/s | 22,2 → 22,7 | 28,9 → 30,3 | 11,3 → 10,6 % |
| … solo por encima de 135°/s | 20,3 → 20,7 | 24,9 → 26,6 | 14,1 → 13,1 % |

- **La versión optimizada no empeora la imagen de media en ningún recorrido.** Las diferencias son pequeñas, y a 61 km/h la sombra sale algo peor en 16 de los 57 fotogramas (0,35 dB como mucho). El peor caso es un fotograma de los giros: 1,45 dB menos en la sombra.
- **El parpadeo tampoco empeora.** Es cuánto cambia el error de un fotograma generado al siguiente, en 20 seguidos: 15,0 → 14,1 a 61 km/h, 28,1 → 27,3 a 122 km/h y 36,8 → 35,3 en los giros (niveles de 0 a 255).
- **Lo que se ve mal con las dos.** En un giro de 180°/s las farolas cercanas se deshacen por abajo, la línea del carril se rompe en trozos y alguna ventana sale con restos. A 122 km/h, las ventanas y farolas más próximas salen partidas. En el giro, la optimizada conserva más trozo de farola y de línea y deja menos restos en las fachadas. A 122 km/h cada una falla a su manera cerca del borde. **Ninguna arregla el problema.**
- Se ve en `imagenes/vrr-recorridos.png` y, en movimiento, en `vrr-recorridos.mp4`: a la izquierda FGNG tal cual, a la derecha el optimizado.

**4. Conclusión.** Con lo que se puede saber en el Mac, la combinación recomendada es **ritmo regular + FGNG optimizado**: misma regularidad, uno o dos FPS más, unos 2 ms menos de espera y una imagen igual o algo mejor. No da 60 fijos en las escenas intensas ni limpia los giros bruscos.

**5. Qué faltaba por medir, y solo podía medirlo la consola**
- Si la pantalla sigue siendo regular con **una** imagen por refresco. Hasta ahora solo se ha medido con dos.
- **El coste real de las pasadas optimizadas.** Si pasa de unos 2,7 ms, casi no compensan.
- Que la GPU de la consola dé la misma imagen que la del Mac con los dos programas nuevos.

La versión 4 midió las tres (apartado siguiente). Ni así demuestra que FGNG funcione dentro de GTA VI.

**6. Errores encontrados al prepararla**
- Los tramos sin FGNG salían irregulares porque pedían un refresco por imagen. El juego pide dos, y ahora el prototipo también.
- Los primeros fotogramas de cada tramo falseaban la desviación. Se dejan fuera ocho y se dice en el registro.
- La primera ronda de errores a propósito detectó **18 de 24.** Las pruebas no veían, entre otros, una imagen rechazada a mitad ni un cierre sin esperar a la GPU. Reforzadas, detectan 24 de 24.

#### La versión 4 en la PS5 Pro: 28 → 56 medido (29 de diciembre, 16:49–16:51)

**Terminó completa: 12 tramos de 12 a 4K, sin una sola imagen fuera de orden.** Es la escena del prototipo con la carga de la partida. **No es GTA VI y no demuestra que FGNG funcione dentro del juego.** Las cifras del resumen se recalcularon imagen a imagen desde los datos en bruto (`herramientas/analiza_v4.py`) y coinciden.

**1. Regularidad, latencia y coste (medido)**

| Tramo | Reales + generados = mostrados | Entre imágenes: media y desviación | Repetidas | De pedir la imagen a verla | GPU de FGNG |
|---|---|---|---|---|---|
| Intensa, sin FGNG | 29,91 + 0 = 29,91 | 33,43 · 0,20 ms | 0 | 33,0 ms | – |
| Intensa, tal cual con su ritmo | 27,71 + 27,71 = 55,42 | 18,04 · 1,64 | 1 | 52,9 | 3,43 ms |
| Intensa, tal cual con ritmo regular | 27,71 + 27,71 = 55,43 | 18,04 · 0,25 | 0 | 54,1 | 3,43 |
| **Intensa, optimizado con ritmo regular** | **29,06 + 29,06 = 58,11** | **17,21 · 0,28** | **0** | **51,6** | **1,78** |
| Sacudidas, sin FGNG | 29,89 + 0 = 29,89 | 33,46 · 1,38 | 1 | 41,8 | – |
| Sacudidas, tal cual con su ritmo | 29,20 + 29,20 = 58,39 | 17,13 · 1,53 | 2 | 51,2 | 3,40 |
| Sacudidas, tal cual con ritmo regular | 29,20 + 29,20 = 58,41 | 17,12 · 1,44 | 2 | 51,8 | 3,40 |
| **Sacudidas, optimizado con ritmo regular** | 29,76 + 29,76 = 59,51 | 16,80 · 1,00 | 1 | 50,0 | 1,78 |
| Giros rápidos, tal cual | 27,89 + 27,89 = 55,78 | 17,93 · 0,32 | 0 | 53,8 | 3,23 |
| **Giros rápidos, optimizado** | 29,16 + 29,16 = 58,33 | 17,14 · 0,36 | 0 | 51,5 | 1,65 |
| Conducción rápida, tal cual | 27,42 + 27,42 = 54,84 | 18,23 · 0,28 | 0 | 54,8 | 3,82 |
| **Conducción rápida, optimizado** | 28,76 + 28,76 = 57,53 | 17,38 · 0,27 | 0 | 52,1 | 2,12 |

- **La pantalla es regular con una imagen por refresco.** Era la mayor duda, y queda resuelta para esta escena.
- **El ritmo regular hace falta.** Con el suyo, FGNG varía 1,64 ms entre imágenes y llegó a repetir una; con el regular, 0,25 ms y ninguna.
- **La versión optimizada cuesta entre 1,65 y 2,12 ms,** alrededor de la mitad que la normal (3,23–3,82).
- **Latencia: 19 ms más que sin FGNG** en la escena intensa con la optimizada, y 21 con la normal.

**2. Calidad en la GPU de la consola (medida).** Ocho parejas de fotogramas, contra el de verdad:

| Movimiento | Imagen, tal cual → optimizado | Sombra del coche | Claramente mal |
|---|---|---|---|
| 61 km/h | 31,1 → 30,9 dB | 32,6 → 32,5 dB | 1,3 → 1,4 % |
| 122 km/h | 22,1 → 22,3 | 29,7 → 29,5 | 8,2 → 7,6 % |
| 183 km/h | 18,1 → 18,2 | 28,6 → 28,2 | 15,2 → 14,3 % |
| Giro de 45°/s | 27,6 → 28,5 | 28,9 → 29,5 | 3,2 → 2,7 % |
| Giro de 90°/s | 24,3 → 25,2 | 24,3 → 25,1 | 6,3 → 5,4 % |
| Giro de 180°/s | 20,5 → 20,9 | 28,5 → 28,6 | 15,0 → 14,2 % |
| Giro de 360°/s | 17,8 → 18,1 | 26,5 → 26,5 | 23,9 → 22,9 % |

- La pareja que falta en la tabla es la de la versión 3: vuelve a dar 26,07 dB con FGNG tal cual, y 26,34 con el optimizado.
- **En giros la optimizada sale mejor. En línea recta la sombra pierde entre 0,1 y 0,35 dB,** y a 61 km/h también la imagen, 0,2 dB. Son diferencias pequeñas, de un solo fotograma cada una.
- **La consola da casi la misma imagen que la GPU del Mac:** 0,4 dB de diferencia como mucho en las 16 medidas.
- **Lo que viste:** alguna farola «parece que se abre»; el resto, bien. Es el defecto conocido, y sale con las dos versiones. En `imagenes/vrr-consola-giro90.png` se ven la farola con bordes dobles y la línea del carril rota, en fotogramas hechos por la consola.

**3. Lo simulado contra lo medido**

| Escena intensa, ritmo regular | Simulado | Medido |
|---|---|---|
| FPS mostrados, tal cual | 55,99 | 55,43 |
| FPS mostrados, optimizado | 58,22 | 58,11 |
| De pedir la imagen a verla, optimizado | 51,5 ms | 51,6 ms |
| Coste de FGNG optimizado | 1,79 ms (supuesto) | 1,78 ms |
| Coste de FGNG tal cual | 3,15 ms | 3,43 ms |

La simulación acertó, con dos fallos: FGNG tal cual cuesta más en movimiento que en la medida antigua, y en la consola se repitió una imagen más en tres de los tramos.

**4. Lo que esto no demuestra**
- **La carga del prototipo es cálculo inútil:** ocupa la GPU, pero no se disputa la memoria con FGNG como lo haría el juego. Dentro de GTA VI el coste puede ser mayor.
- El prototipo entrega sus imágenes desde el procesador y el juego lo hace desde la GPU.
- La latencia no incluye el fotograma del procesador del juego ni el mando.
- Es una sola ejecución, de unos dos minutos.
- Con 0,8 ms libres en las escenas intensas, 1,65–2,12 ms **siguen sin caber**: ahí saldrían unos 58 FPS con VRR, no 60 fijos.

**5. Fallos del propio programa**
- Su etiqueta «REGULAR» es demasiado generosa: la pone también en tramos con una o dos imágenes repetidas. Hay que mirar la desviación.
- `tramos.csv` escribe los nombres con coma y sin comillas, y descoloca las columnas. [`data/vrr-consola-tramos.csv`](../../data/vrr-consola-tramos.csv) está arreglado.

Datos: `registros/consola-20261229-version4/`.

#### La integración preparada: FGNG optimizado conectado al juego (Mac, 29 de diciembre)

**En la consola se han ejecutado los dos programas:** el que no genera (punto 8) y el que genera, sin la corrección del corte (punto 10) y con ella (punto 12). Los puntos 1 a 7 y el 11 son del Mac. Es el paso que faltaba: el cargador que une las piezas ya probadas dentro del juego con la versión optimizada del prototipo.

**1. Qué hay**

| Programa | Qué hace en el juego |
|---|---|
| `PRUEBA-INTEGRACION-…-SIN-GENERAR.elf` | Entra como la prueba de entrada, conecta el escalador, los ajustes y el reparto regular, espera a que la partida esté en marcha, mide 30 segundos y se retira. No lleva el código que quita la espera, y al compilar se comprueba |
| `build/integra/integra-GENERA.elf` | Lo mismo y después genera, cuando quien juega avisa de que ya está en la partida: 15 segundos, pausa hasta que diga cómo se ha visto y, si dice que siga, cinco tramos de 50 segundos con pausas de 10. Es `INTEGRACION-GENERA-…` en las descargas |

- **Conserva lo del prototipo:** campo de movimiento a mitad de resolución, umbral 16 y reparto regular con VRR.
- **Cada segundo apunta** FPS reales, interpolados, copiados, mezclados y mostrados, coste de GPU por pasada, latencia, memoria y estado del reparto (`integra.csv`, 37 columnas). La latencia va de que el juego entrega el fotograma a que se ve; no incluye el mando ni la tele. El coste no cuenta la copia del movimiento, que en el prototipo eran 0,12 ms.
- **Se retira solo** si la GPU no contesta, si el sistema niega cambios de imagen o los desordena, si el juego baja de 26 FPS reales ocho segundos, si se queda sin memoria de vídeo, si FGNG mezcla en vez de interpolar o si trata la imagen de 10 bits como de 8. También si se deja un archivo `para.txt`. Al retirarse devuelve los dos punteros del juego, el ritmo de la pantalla y la memoria.

**2. Lo que se descubrió al adaptarlo**

- **La optimización del umbral 16 del prototipo no habría servido en el juego.** El prototipo usa imágenes de 8 bits y el juego de 10. Con 10 bits ese atajo no se aplicaba en ningún píxel (0,0 %, en la GPU del Mac). Está rehecho para 10 bits y se aplica en el 62 % de los píxeles a 61 km/h.
- **Faltaban dos pasadas en la cuenta:** con 10 bits FGNG ejecuta además dos para la interfaz del juego. Ya están en las medidas del Mac.
- **Un defecto del reparto regular de FGNG con VRR.** Tras un tramo pesado, si el juego volvía a ir muy sobrado, el reparto se quedaba con el periodo lento: 27,4 FPS reales pudiendo ir a 30. Visto en el simulador y corregido en la copia.
- **La memoria de trabajo baja de 180 a 46 MiB** con el campo a la mitad. Con el resto, unos 304 MiB en total (cálculo). Mantengo los 592 porque es lo comprobado en la consola; bajarlo sería otra prueba.

**3. Coste y calidad con imágenes de 10 bits (medido en la GPU del Mac)**

| Movimiento | Coste frente al del prototipo | Imagen, FGNG tal cual → integrado | Claramente mal |
|---|---|---|---|
| 61 km/h | 0,83 | 28,3 → 28,5 dB | 2,7 → 2,7 % |
| 122 km/h | 0,78 | 22,2 → 22,4 | 9,7 → 9,1 % |
| 61 km/h y giro de 90°/s | 0,90 | 23,9 → 24,4 | 7,1 → 6,6 % |
| Giro de 180°/s | – | 18,9 → 19,2 | 16,9 → 16,5 % |

- Por proporción, los 1,78 ms del prototipo serían **entre 1,4 y 1,6 ms** en el formato del juego. **Es una estimación:** el Mac no es la consola y la memoria estará ocupada por el juego.
- Con otra curva de brillo (PQ, la del HDR) sale parecido. No sé cuál usa el juego.
- **En la interfaz FGNG falla más con 10 bits:** unos 5.300 píxeles mal de la zona de prueba, frente a 0–1.650 con 8 bits. Le pasa igual a FGNG tal cual. El minimapa o los textos podrían temblar.

**4. Rendimiento previsto (simulado)**

El núcleo de FGNG, el cargador y la pantalla con VRR, con un juego simulado que gasta lo que se midió en la partida (32,4 ms en lo intenso, 32,9 en el peor caso):

| Juego, GPU | FGNG a 1,4 ms | 1,8 ms | 2,4 ms | 3,1 ms (sin optimizar) |
|---|---|---|---|---|
| 31,5 ms | 59,94 | 59,94 | 58,91 | 57,53 |
| **32,4 ms** | **59,12** | **58,43** | 57,40 | 56,08 |
| 32,9 ms | 58,26 | 57,58 | 56,59 | 55,31 |

- Son FPS mostrados: la mitad reales y la mitad interpolados. Con 32,4 ms y 1,8 de FGNG, 29,22 + 29,22.
- **Entra en el margen de 56–60 mientras FGNG no pase de unos 2,8 ms** en el peor caso medido, o 3,3 en el típico. Hay sitio para que cueste más de lo previsto.
- **Latencia añadida: entre 6 y 27 ms,** más cuanto más justa va la GPU. En el prototipo se midieron 19.

**5. Estabilidad y recuperación (simulado)**

- 172 casos, cada uno en un proceso aparte, con detección de errores de memoria: el juego se cierra en 13 momentos distintos, falla cada escritura en su memoria, el juego no se deja parar, la GPU se calla, se niega la memoria, cambia la resolución, hay menús largos, entre otros. En todos los que siguen abiertos, el juego queda con sus punteros o el programa avisa de que hay que cerrarlo.
- Las pruebas detectan 39 de 39 errores a propósito. La primera vez fueron 26 de 30; añadí las cuatro comprobaciones que faltaban y, con el cambio del arranque, siete errores más. En esa segunda ronda se escaparon dos, y ya hay un caso para cada uno. Los dos últimos son del corte lateral.
- La pieza del escalador se ejecutó en el emulador con su binario de consola: llama al juego una vez, con sus argumentos, y devuelve su resultado. El emulador hace mal una instrucción de un contador, que se revisó a mano.
- **Un simulador escrito por mí repite lo que supongo.** Ya pasó en la primera prueba de entrada: todo bien en el Mac y fallo en la consola.

**6. Impedimentos para esta copia original**

| Punto | Estado |
|---|---|
| **Cambios en la RAM del juego** | **Sin ellos no hay integración posible.** No toca archivos, licencia, partidas ni firmware. Sí cambia dos punteros del juego y hace ejecutable una zona de sus datos hasta que se cierra. El dueño de la consola lo aceptó el 29 de diciembre |
| 60 FPS fijos en escenas intensas | **No es posible** con el tiempo de GPU que deja el juego. Lo alcanzable es 56–60 con VRR |
| ViceTuner a la vez | **No es compatible en esta prueba.** El programa necesita el juego a su paso de 30 y se niega a entrar si otro lo ha cambiado. El ViceTuner de la consola no se modifica: basta con no cargarlo |
| El orden de los fotogramas | **Funciona en la consola:** 0 imágenes desordenadas en la primera prueba y 5 de 11.230 cambios en la segunda, con 0 negados (puntos 10 y 12). Era la mayor duda técnica: el juego entrega sus imágenes desde la GPU y el reparto regular, desde el procesador |
| Coste real con la memoria del juego ocupada | **Medido:** 1,33 ms de media en la primera prueba y 1,49 en la segunda; el peor segundo, 2,24 (puntos 10 y 12). El margen es de 2,8 ms. No sé si alguna escena fue tan intensa como las que lo fijaron |
| Tramos sin escalador | El juego deja de usarlo entre 26 y 112 segundos a veces. Ahí FGNG repite el fotograma real y vuelve solo (**visto en la consola** durante 7 segundos, punto 10) |
| Imagen cortada por los lados | Con la corrección, quien jugaba dijo que se veía bien (puntos 11 y 12) |
| Rastro en el sitio del minimapa cuando no está | **Visto en la consola, sin corregir** (punto 12) |
| Memoria del juego | **Muy justa:** quedaron 39 MiB libres en el peor momento (punto 12) |
| Si el programa se corta de golpe | El núcleo seguiría generando hasta cerrar el juego: ya no habría quien lo retirase |
| Farolas y objetos finos en giros | Siguen rompiéndose. Aplazado |

**7. ¿Es viable?** Generar de 30 a 60 dentro de esta copia **es posible**: ha ocurrido dos veces, la segunda durante más de tres minutos y jugando normal, con cambios en la RAM. **No está terminado:** queda el rastro del minimapa escondido, la memoria va muy justa y falta medir una escena que se sepa intensa.

**8. En la PS5 Pro, sin generar (medido, 29 de diciembre, 19:12–19:15, una ejecución)**

| Qué | Resultado |
|---|---|
| Memoria | El recorte de 592 MiB y los seis bloques, concedidos; 0 rechazos. Máximo del juego en la prueba, 2.965 MiB |
| Núcleo de FGNG | Dentro, con sus comprobaciones bien |
| **Escalador del juego** | **Conectado:** 1.075 llamadas, 30 por segundo, una por fotograma. Movimiento y profundidad, del mismo tamaño y dentro del límite de FGNG |
| Ritmo del juego | 29,97 FPS en los 30 segundos medidos |
| Retirada | Los dos punteros vuelven a ser los del juego, la memoria devuelta y el juego sigue abierto |
| Fotogramas generados | **0**, como debía |

- **Alcance:** los 30 segundos empezaron solos unos ocho segundos después de conectar, seguramente en el menú o en la carga, porque el juego ya usa ahí su escalador. **No prueba una escena intensa.** Los 10 minutos con partida de verdad son de la prueba de entrada, sin el escalador conectado.
- **Fallo mío que hay que corregir antes de generar:** cinco segundos seguidos de escalador no significan que se esté jugando. El programa que genera habría empezado en el menú. Corregido (punto 9).
- **Lo que no contesta:** el orden de los fotogramas, el coste y cómo se ve. Con la espera puesta, FGNG tampoco hace su prueba de 10 bits.
- **La salida a la tele es HDR (PQ)** según el registro de la consola. No demuestra cómo guarda el juego sus colores.
- **Línea engañosa del informe del programa:** «0,00 mostrados, 30 de 30 segundos con menos de 56» cuenta solo lo que enseña FGNG, que estaba en espera. El juego enseñó sus 30.
- Datos: [`data/integracion-consola-sin-generar.csv`](../../data/integracion-consola-sin-generar.csv).

**9. Cuándo empieza a generar (corregido en el Mac; en la consola funcionó, punto 10)**

- **No lo adivina.** El menú y la partida usan el mismo escalador, y la memoria tampoco los distingue: 2.497–2.965 MiB en esta prueba, y jugando ha bajado hasta 2.579.
- **Espera a que lo diga quien juega,** hasta 15 minutos. Se le avisa desde el Mac con un archivo pequeño, `jugando.txt`, que el programa borra al leerlo. Después comprueba otra vez el escalador cinco segundos seguidos.
- **Primer tramo de 15 segundos,** con las mismas causas de retirada que los demás. Si no sale ningún fotograma interpolado, se retira.
- **Luego se queda en pausa** hasta cinco minutos. Solo sigue si quien juega dice que se ha visto bien (`sigue.txt`); si no, lo deja ahí y se retira. Un aviso dado antes de acabar el tramo no cuenta. Da tiempo a leer los datos antes de decidir.
- **Simulado con 32,4 ms de juego:** primer tramo, 29,57 reales + 29,57 interpolados = 58,92 mostrados. Es del simulador, no de la consola.
- Con ese cambio, el programa sin generar salía idéntico, byte a byte, al que se ejecutó. Desde la corrección del punto 11 ya no: en las descargas está el que se ejecutó.

**10. En la PS5 Pro, generando (medido, 29 de diciembre, 19:35–19:39, una ejecución)**

| Tramo | Reales | Interpolados | Copias | Mostrados | GPU de FGNG |
|---|---|---|---|---|---|
| Primero, 10 s medidos de 15 | 30,01 | 30,01 | 0 | **59,90** | 1,42 ms |
| Los 42 s con el escalador en marcha, sin los arranques | 29,97 | 29,95 | 0 | **59,93** (el peor, 59,78) | 1,33 ms (el peor, 1,58) |
| 7 s en que el juego dejó de usar su escalador | 29,9 | 0–1 | 29–30 | 59,94 | – |
| Pausa entre tramos, 44 s | 29,97 | 0 | 0 | 29,97 | – |

- **La paró quien jugaba:** la imagen se cortaba por los lados. El programa se retiró en dos segundos, devolvió sus punteros y su memoria, y el juego siguió.
- **Orden de las imágenes:** 0 desordenadas, 0 cambios negados. El reparto regular y el atajo de 10 bits funcionaron.
- **Memoria:** el juego llegó a 5.138 de sus 5.644 MiB, con 0 rechazos.
- **Los 7 segundos sin escalador no son 60 FPS de verdad.** Se muestran 60 imágenes, pero cada una dos veces: son 30. Después volvió a interpolar solo.
- **Espera desde que el juego entrega la imagen hasta que se ve:** 40–60 ms generando. **En pausa, 94,6 ms, más que generando.** El simulador daba 61 y no sé explicar la diferencia.
- **Escena ligera.** No dice qué pasa en un tiroteo o con mucho tráfico.
- Datos: [`data/integracion-consola-genera.csv`](../../data/integracion-consola-genera.csv).

**11. El corte lateral: causa probable y corrección (GPU del Mac; en la consola, punto 12)**

Una foto de la pantalla señalaba dos zonas. Coinciden con dos sitios donde FGNG trata aparte la interfaz del juego:

- **Lado derecho.** Con las imágenes de 10 bits del juego, FGNG decide si el teléfono o los avisos están a la vista buscando bordes quietos en su sitio. Con la cámara parada todo está quieto, así que los da por visibles aunque no haya nada, y lo mantiene dos segundos después de que se mueva. Ese rectángulo se queda sin interpolar y se ven sus bordes. No hace falta sacar el teléfono.
- **Minimapa.** El programa no lee la capa de interfaz del juego, y sin ella FGNG supone el mapa pequeño. En la foto es el grande: el resto salía cortado.
- **FGNG tal cual hace lo mismo** en el banco del Mac. No viene de la versión optimizada.

La corrección: los bordes quietos solo cuentan si el mundo se mueve por esa zona, y el mapa se trata como el grande. Porcentaje de imagen claramente mal, después de una parada y sin nada en esas zonas (30 FPS reales, 4K):

| Movimiento | Zona derecha | Zona del mapa | Imagen entera |
|---|---|---|---|
| 61 km/h | 1,48 → 0,72 % | 9,14 → 0,96 % | 2,61 → 0,70 % |
| 61 km/h y giro de 60°/s | 2,26 → 0,51 % | 14,75 → 3,15 % | 4,48 → 1,04 % |
| Giro de 90°/s | 3,95 → 0,45 % | 6,30 → 3,11 % | 3,62 → 1,49 % |
| 153 km/h | 3,90 → 3,41 % | 26,90 → 6,30 % | 10,88 → 7,49 % |

- **No cuesta más:** la GPU del Mac tarda un 1–2 % menos que con lo que se ejecutó.
- **Con un aviso de verdad en el teléfono,** lo sigue detectando y lo deja quieto.
- **Con el mapa pequeño,** esa zona sale como mucho 0,1 puntos peor que con FGNG tal cual, y 0,5 a 153 km/h.
- **Lo que no arregla:** a mucha velocidad el lado derecho apenas mejora. Y el rectángulo del mapa se trata igual aunque el juego lo esconda, por ejemplo en una cinemática.
- **Por qué no lo vi antes:** la escena del Mac no tenía ni el mapa grande ni una cámara que arranca después de estar parada. Ahora tiene las dos cosas y una prueba automática, que detecta 7 de 7 errores a propósito.
- **Que cuadre con la foto no demuestra que sea la única causa.** En la prueba siguiente, quien jugaba dijo que se veía bien (punto 12).
- Datos: [`data/integracion-corte-lateral-mac.csv`](../../data/integracion-corte-lateral-mac.csv).

**12. En la PS5 Pro, generando con la corrección (medido, 29 de diciembre, 21:08–21:16, una ejecución)**

| Tramo | Reales | Interpolados | Mostrados | GPU de FGNG |
|---|---|---|---|---|
| Primero, 10 s medidos de 15 | 30,03 | 29,93 | **59,94** | 1,50 ms |
| 201 s interpolando, sin los arranques | 29,96 | 29,86 | **59,89** (el peor segundo, 57,67) | 1,49 ms (el peor, 2,24) |
| 45 s en que el juego no usó su escalador | 29,97 | 0,55 | 59,91, casi todo repetido | – |

- **Cómo se vio, según quien jugaba:** bien tras el primer tramo; después, un rastro raro donde estaría el minimapa cuando el juego lo esconde.
- **El rastro tiene causa en el código.** Con imágenes de 10 bits, FGNG da siempre el minimapa por visible, y deja quieto su sitio aunque el juego lo esconda. Estaba avisado en el punto 11 como algo sin arreglar. Se puede corregir comprobando si lo que hay ahí se mueve con el mundo (hecho en el Mac, punto 13).
- **Los 45 segundos sin escalador no son 60 FPS de verdad:** cada imagen real sale dos veces.
- **Memoria: 5.605 de 5.644 MiB en el peor momento,** ya en la última pausa. No hubo rechazos, pero quedaron 39 MiB. FGNG gasta unos 304 MiB (cálculo) y le quito 592 al juego: devolverle una parte es lo prudente.
- **5 imágenes desordenadas** de 11.230 cambios, entre los segundos 259 y 282. En la primera prueba no hubo ninguna. No sé la causa.
- **La espera hasta la pantalla fue subiendo:** 52, 57, 67, 68 y 70 ms de media en los cinco tramos. En pausa, 75 ms. No sé por qué sube.
- **Llegó al final y se retiró solo.** El juego siguió abierto y no hay cierres en el registro.
- Datos: [`data/integracion-consola-genera-corregida.csv`](../../data/integracion-consola-genera-corregida.csv).

**13. El rastro del minimapa y la memoria, corregidos en el Mac (29 de diciembre). Nada de esto se ha ejecutado en la consola**

*El rastro.* Reproducido antes de tocar nada: con el mapa escondido, su sitio salía igual que en el fotograma anterior. Ahora FGNG mira 128 puntos dentro del recuadro y compara: ¿lo que hay ahí se queda quieto, o se mueve con el mundo? Si se mueve con el mundo tres fotogramas seguidos, da el mapa por escondido e interpola también ahí. En cuanto lo ve quieto, vuelve a respetarlo.

| Mapa escondido, en su sitio (Mac, media de 9 fotogramas) | Parecido con la imagen real | Parte claramente mal |
|---|---|---|
| 61 km/h | 22,2 → 31,9 dB | 1,21 → 0,16 % |
| 61 km/h y giro de 15°/s | 20,5 → 31,5 dB | 1,86 → 0,19 % |
| 61 km/h y giro de 60°/s | 22,1 → 30,7 dB | 1,66 → 0,37 % |
| 153 km/h | 22,8 → 25,4 dB | 1,83 → 0,67 % |
| Giro de 90°/s | 23,7 → 44,5 dB | 0,87 → 0,07 % |

- **Con el mapa a la vista, la imagen no cambia:** ±0,01 dB en 24 parejas de fotogramas.
- **Coste en la GPU del Mac:** un 2,7 % más con el mapa a la vista y un 2,2 % menos con el mapa escondido (12 medidas de cada, en los dos órdenes; `coste-minimapa-mac.csv`). Si en la consola fuera igual, serían unos 0,04 ms más. Sin medir allí.
- **Lo que sigue igual:** los tres primeros fotogramas tras esconderse el mapa, unos 100 ms, aún dejan rastro. También los tres primeros tras una pausa o un corte de cámara.
- **Probado y descartado:** dejar que las reglas del coche actúen también en esa esquina. Salía igual o algo peor (hasta 0,2 dB).
- **Sin probar:** un mapa muy transparente y liso, que podría confundirse con la carretera.
- Datos: [`data/integracion-minimapa-escondido-mac.csv`](../../data/integracion-minimapa-escondido-mac.csv) y `minimapa-escondido-antes-y-despues.png`.

*La memoria.* Se le quitaban 592 MiB al juego, pensados para el campo de movimiento entero. Con el campo a la mitad basta con quitarle 448. El juego pasa de 5.644 a **5.788 MiB: 144 más.**

| Se le quita al juego (simulado) | ¿Cabe FGNG? | Lo que el juego puede pedir después | Negadas en 5.000 cambios | Le queda al juego |
|---|---|---|---|---|
| 304 | No | – | 1.320 | 5.932 |
| 312 | Sí, es el mínimo | 0 MiB | 495 | 5.924 |
| 384 | Sí | 72 MiB | 0 | 5.852 |
| **448 (elegido)** | **Sí** | **136 MiB** | **0** | **5.788** |
| 592 (el de las 21:08) | Sí | 280 MiB | 0 | 5.644 |

- **Por qué no más:** FGNG también tiene que dejar sitio para lo que el juego pida por su cuenta. 136 MiB es casi el margen que ya tenía el cálculo de 592 (146).
- **El simulador acierta con lo que dijo la consola:** 400 MiB de hueco libre con FGNG dentro y 46 de trabajo.
- **No demuestra que la memoria deje de ir justa.** Con más sitio, el juego puede usar más. Eso solo se ve en la consola.
- Datos: [`data/integrado.csv`](../../data/integrado.csv).

**14. El juego se cerró una hora después de la prueba de las 21:08 (29 de diciembre, 22:17)**

- **Lo que dice la consola:** error CE-108255-1, «Se ha producido un problema con este juego o aplicación». El sistema marca el final como anormal.
- **Era la misma partida de la prueba.** Duró 67 minutos y se cerró unos 61 después de retirarse FGNG.
- **Es la única mala de las 42 partidas de esta copia que el sistema tiene apuntadas.**
- **La causa no está demostrada.** La consola no dejó volcado, y perdí el registro en vivo: mi primera lectura lo vació y solo conté los bytes, sin guardarlos.
- **Lo más probable es que la prueba tuviera que ver.** Al retirarse FGNG, el juego sigue con 592 MiB menos y con las piezas y las pantallas de FGNG en su memoria hasta que se cierra. Durante la prueba ya se había quedado a 39 MiB del límite.
- **En contra:** la partida anterior tenía el mismo recorte, también generó (42 segundos) y duró 92 minutos sin fallo. Un fallo propio del juego tampoco se puede descartar.
- **Qué cambia:** después de cada prueba hay que cerrar el juego y volver a abrirlo antes de seguir jugando. Y en la próxima, el registro del sistema tiene que guardarse hasta que se cierre el juego, no solo mientras corre el programa.
- **La vigilancia ya está preparada en el Mac, sin usar todavía en la consola.** `consola.sh enviar` empieza a guardar el registro antes de mandar nada y sigue hasta que el juego se cierra o falla. Si la conexión se corta, vuelve a conectar. Si el registro no llega, no envía. Al cerrarse el juego, separa el trozo del cierre y copia los errores nuevos. Probada con una consola simulada: 23 pruebas (`herramientas/consola/pruebas/todas.sh`) y errores a propósito (`registros/errores-vigilancia.log`). No distingue un cierre de un apagado si la consola deja de contestar: en ese caso dice que no se sabe.
- **Lo que la vigilancia no puede hacer:** decir la causa si la consola no la escribe, ni guardar nada con el Mac apagado o con la tapa cerrada. No hay ningún fallo real de GTA en los registros guardados, así que no se sabe qué texto dejará.
- **Los 144 MiB devueltos (punto 13) no demuestran que esto quede arreglado.**

### 7.4. El espacio

Las piezas de FGNG ocupan 4.208 bytes y en el hueco del código hay 1.876. Medido con el propio colocador de FGNG (`herramientas/medir_espacio.sh`, [`data/alternativas.csv`](../../data/alternativas.csv)):

| Alternativa | Dónde | Bytes (piezas + datos) | ¿Cabe? | ¿Escribe en el código del juego? |
|---|---|---|---|---|
| FGNG tal cual | Hueco del código | 4.208 | No | Sí |
| FGNG compilado para ocupar menos | Hueco del código | 3.796 | No | Sí |
| Pieza única | Hueco del código | 1.253 | Sí | **Sí: descartada por los condiciones** |
| FGNG tal cual + recorte de la prueba de arranque | Cola de datos, 9.432 | 10.924 | No | No |
| FGNG tal cual + recorte mínimo de memoria | Cola de datos | 8.553 | Sí, sobran 655 | No |
| **Pieza única** (incluye el recorte) | Cola de datos | 5.421 | **Sí, sobran 3.931** | No |

**La pieza única.** De las piezas de FGNG, solo la de arranque tiene que estar antes de que FGNG tenga memoria propia. La nueva (`compacto/`) hace su trabajo, recorta la reserva del juego y toma la memoria del núcleo de FGNG. Las piezas del cambio de imagen y del escalador pasarían a esa memoria, que no tiene ese límite de tamaño.

**Comprobado en el Mac:**

- Hace lo mismo que la de FGNG en 200.000 secuencias de llamadas al azar, con el sistema negando memoria o pantallas en muchas de ellas. Detecta 17 de 17 errores metidos a propósito.
- El prototipo entero, con esa pieza en medio y en la consola simulada, da las mismas cifras línea por línea: 29,97 reales + 29,97 interpolados = 59,94 mostrados.
- Compilada para la consola y ejecutada en el emulador, responde como se espera.

**No comprobado:** nada de esto se ha ejecutado en la consola. Tampoco están escritos el cargador que la usa ni el traslado de las otras dos piezas.

**Corrección sobre la memoria.** Di por resuelta la memoria con el recorte de 256 MiB, y no lo está. Solo conté los seis bloques:

| FGNG necesita (juego a 2560 × 1440) | MiB |
|---|---|
| Seis bloques de imagen | 191,25 |
| Núcleo y su memoria de GPU | 2,6 |
| Zona de trabajo del movimiento | 180 |
| Margen que FGNG exige dejar libre | 64 |
| **Total** | **437,9** |

Con 256, FGNG no podría calcular el movimiento.

**Segunda corrección: 448 tampoco basta con seguridad.** En esa tabla faltan 8 MiB de las máscaras de la interfaz. Además FGNG necesita el espacio seguido, no solo la suma. Ejecuté las funciones con las que FGNG pide memoria, sacadas de su código sin cambiarlas, contra una memoria simulada. Antes comprobé que coloca lo del juego en las mismas direcciones que la consola en las dos pruebas de arranque.

| Recorte (simulado) | ¿Cabe todo a 2560 × 1440? | Lo que el juego puede pedir después | ¿Aguanta cambios de resolución? | Le queda al juego |
|---|---|---|---|---|
| 256 | No, no genera | – | – | 5.980 |
| 446 | Sí, es el mínimo | 0 MiB | No | 5.790 |
| 448 | Sí | 2 MiB | No | 5.788 |
| 512 | Sí | 66 MiB | No | 5.724 |
| **592 (propuesto)** | **Sí** | **146 MiB** | **Sí** | **5.644** |

- **El fallo encontrado:** si FGNG empieza a menos resolución, las máscaras quedan justo encima de su memoria. Al subir a 2560 × 1440 ya no hay un tramo seguido y deja de generar. Con 448 pasó 471 veces en 5.000 cambios; con 592, ninguna.
- En los mediciones el juego estuvo siempre a 2560 × 1440, así que con 448 puede no verse nunca. No quiero depender de eso.
- **Uso de FGNG:** 381,9 MiB, el mismo de máximo y sostenido. En 5.000 paradas y arranques no se pierde memoria.
- **Errores:** negué cada petición de memoria de cuatro maneras, 48 casos. En todos el juego sigue y FGNG devuelve lo que tomó o trabaja sin máscaras.
- **Margen del juego:** 754 MiB sobre su máximo medido, que es de solo diez minutos. Otra zona del mapa podría usar más.
- **Sin probar en la consola.** Tampoco se vio qué hueco elige el sistema cuando hay varios; probé las dos opciones y el resultado es el mismo.

### 7.5. Conclusiones

**¿Se puede llegar a 30 → 60 en una copia original sin escribir nada en la memoria del juego? No.** Cualquier forma de insertar fotogramas necesita código dentro del juego, y eso exige memoria ejecutable y cambiar punteros suyos. Una herramienta que solo lee o que solo escribe datos no puede generarlos.

**¿Hay una vía si aceptas cambios temporales en la RAM? Sí, y ya está demostrada hasta la entrada del núcleo; falta generar.** No modifica archivos, licencia, partidas ni ViceTuner. Cambia, hasta cerrar el juego, punteros de sus datos y el permiso de una zona de datos. Ya se hizo así, con permiso, en las dos pruebas de arranque y en las dos lecturas dentro del juego.

| Obstáculo | Estado |
|---|---|
| El código no se puede leer | Resuelto: enganches por datos, confirmados en la consola |
| Dónde ejecutar las piezas | Resuelto: cola de datos, confirmado en la consola |
| Color, profundidad y movimiento | Resuelto: 679 de 679. Falta ver si el movimiento sirve para interpolar bien |
| Espacio para las piezas | **Resuelto,** confirmado en la consola |
| Lista de órdenes de dibujo | **Resuelto:** abierta en 22.292 de 22.292 llamadas |
| Memoria de vídeo | **Resuelto** con 592 MiB, confirmado en la consola durante diez minutos. Generando quedó muy justa; la versión nueva le quita 448, sin probar en la consola (apartado 7.3, punto 13) |
| Tiempo de GPU del juego | **Medido: no cabe en las escenas intensas.** Queda alrededor de 1 ms y FGNG necesita unos 3,4, o 1,65–2,12 optimizado. Con VRR el prototipo da 58 FPS regulares **en la consola** con esa carga; a 60 fijos no llega. Falta verlo con la memoria del juego ocupada |
| Permiso para escribir en la RAM del juego | Aceptado por el dueño de la consola el 29 de diciembre. Cada envío, y activar la generación, se deciden aparte |
| Tramos sin escalador (transiciones y otros) | Resuelto en el simulador: FGNG repite el fotograma real y vuelve solo. Sin probar en la consola |
| Hacer ejecutable la memoria propia de FGNG en 14.23 | **Resuelto:** el núcleo se ejecutó dentro del juego |
| Que la GPU use los bloques de FGNG dentro del juego | **Resuelto** en las pruebas propias de FGNG: 100 de 100 dibujos, copia y reparto exactos. Falta con la carga real |
| Cargador sin lecturas ni escrituras en el código | Mete el núcleo en espera y **funciona en la consola.** La parte del escalador está hecha y también ha funcionado en la consola, sin generar |

| Alternativa viable | A favor | Riesgos |
|---|---|---|
| **A. Pieza única en la cola de datos** (recomendada) | Sobra casi la mitad del sitio. Las demás piezas dejan de tener límite | Es código nuevo. La memoria propia de FGNG ya se ha podido hacer ejecutable |
| B. Piezas de FGNG sin cambios en la cola de datos | Son las que FGNG ya usa en otras versiones | Solo sobran 655 bytes. El núcleo de FGNG necesita igualmente memoria ejecutable |
| C. Programa aparte que genere y muestre | No pone piezas en el juego | Sin base conocida: tendría que leer las imágenes de otro proceso y disputarle la pantalla. No la recomiendo |

**¿Y Lossless Scaling?** Hay dos formas de usarlo (consultado el 29 de diciembre; nada de esto se ha probado aquí):

| Forma | Qué se sabe | Para este caso |
|---|---|---|
| Dentro de la consola: la versión de FGNG con LSFG 4.0 (rama `lsfg4`) | Solo usa la imagen final. En una PS5 Pro ajena funcionó 77 minutos en 40 → 120 con PSSR al 35 %, y el juego se quedó entre 34 y 38 FPS. En 30 → 60 con HDR hubo tirones de vez en cuando y menús rotos | Tiene los mismos bloqueos de entrada que FGNG, pide más GPU y usa unas 22.000 palabras de la lista por fotograma en 40 → 120, frente a menos de 64. No protege el minimapa ni los cortes de escena. No la recomiendo como primera opción |
| Fuera de la consola: capturadora y PC con Windows | La consola envía la imagen y el PC añade los fotogramas. Hay que desactivar HDCP en la consola | **No toca el juego.** Añade retraso. Digital Foundry, según TweakTown, midió 41,6 ms solo por pasar por otro programa parecido (Veyra) y 62,5 ms generando 30 → 60 |

Fuentes: [notas de LSFG 4 en FGNG](https://github.com/Swordpdf/ps5-fgng/blob/lsfg4/docs/LSFG4.md), [guía de Elgato](https://www.elgato.com/us/en/explorer/products/capture/how-to-play-gta-6-at-60-fps-on-ps5-and-xbox/), [TweakTown](https://www.tweaktown.com/news/115073/gta-6-can-look-like-120-fps-on-ps5-but-the-downside-makes-it-hard-to-recommend/index.html).

En A y en B, un fallo puede cerrar el juego, y no se puede descartar que reinicie la consola. Si la lista no vale en una llamada, FGNG no añade órdenes: ese fotograma sale sin interpolar, no roto.

**Orden propuesto,** una prueba cada vez y con permiso para cada una:

1. ~~Lectura de la lista dentro del juego.~~ Hecha: confirmada.
2. ~~Prueba de entrada: pieza única, 592 MiB y el núcleo de FGNG en espera, sin generar nada.~~ Superada en el segundo intento.
3. ~~Medir el tiempo de GPU que deja libre el juego.~~ Hecho: alrededor de 1 ms en las escenas intensas. 
4. ~~Simular 28 → 56 con VRR y un FGNG más barato, en el Mac.~~ Hecho: se recomiendan los dos, el VRR primero.
5. ~~Con el prototipo, sin el juego: 28 → 56 en la pantalla con VRR y el coste real de la versión optimizada.~~ Hecho: 58,11 mostrados, regulares, y 1,78 ms.
6. ~~Preparar en el Mac la versión que genera, con estadísticas y retirada automática.~~ Hecho (apartado 7.3).
7. ~~Ejecutar en la consola el programa que lo conecta todo **sin generar**.~~ Hecho: conectado y retirado bien.
8. ~~En el Mac, que el programa que genera empiece con la partida en marcha y con un primer tramo corto.~~ Hecho.
9. ~~Ejecutarlo en la consola, con permiso expreso para activarlo.~~ Hecho, dos veces (apartado 7.3, puntos 10 y 12).

## 8. Cómo probar el prototipo

1. Cierra GTA VI del todo, también en segundo plano. No cargues el diagnóstico a la vez.
2. En `/data/homebrew/PPSA99360` de la PS5 Pro está la versión 3, la que ha funcionado. ShadowMountPlus ya la tiene registrada. El icono se llama «Prototipo FGNG 30-60» o «FGNG prototype 30-60», según el idioma que tome la consola.
3. Ábrela desde su icono. No uses websrv.
4. Dura menos de un minuto: tres tramos de 10 segundos (30, 30 → 60 y 60 reales). Después la última imagen se queda en pantalla y la cierras tú con el botón PS.
5. Los resultados salen en un aviso en pantalla, en el registro del sistema (puerto 3232, líneas `[FGNG]`) y en `/data/fgng-prototipo/log.txt`. Si la aplicación no puede escribir ahí, quedan en `/user/download/PPSA99360/download0.dat`.

En el registro mira «FPS reales», «FPS interpolados», «FPS mostrados», «Latencia que anade» y el tiempo de GPU de FGNG.

El programa no abre, lee ni escribe en la memoria de otros procesos. Solo escribe en su propia carpeta. Si algo falla, está hecho para avisar y detenerse. **Al ser la primera vez que se ejecuta en una consola, no puedo descartar que se cuelgue y tengas que reiniciar.** Hazlo sin partidas ni descargas a medias.

La herramienta de empaquetado es la de [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate) (`470695e`). Sus autores la han probado en 6.02 y 12.70, no en 14.23. Lo que sí he comprobado es que la cabecera, los bloques, las tablas y los parámetros del ejecutable siguen las mismas reglas que los de Padrino Store, que se abre en la consola. De las 53 funciones del sistema que pide, 51 las usa también Padrino Store.

### La versión 4 (28 → 56 con VRR)

Está en otra carpeta (`/data/homebrew/PPSA99361`) y con otro icono, «Prototipo FGNG 28-56 VRR», y no sustituye a la 3. Con el juego cerrado y el VRR de la consola activado, dura unos dos o tres minutos: una medida de calidad y de coste, y doce tramos de unos ocho segundos. Guarda el registro y cuatro CSV en `/data/fgng-prototipo-vrr`. Pide unos 67 MiB más que la 3. Si la pantalla no va a 60 Hz con una imagen en cada refresco, lo dice y termina.

Los riesgos son los de la 3: que se cierre, que se cuelgue y haya que reiniciar. No abre ni lee otros procesos y solo escribe en su carpeta.

### El diagnóstico

Se envía a elfldr con el juego cerrado y después se abre GTA VI. Reconoce la versión leyendo dos valores de los datos del juego (16 bytes), lo dice y se detiene. El propio programa bloquea cualquier escritura en el juego y cualquier lectura de su código. Al arrancar sale el aviso general de FGNG («is ready… NG goes in at each start»): en esta versión no significa que genere fotogramas. No aporta ninguna mejora, así que solo sirve para confirmar que la versión se reconoce.

## 9. Pruebas

- 57 de 57 shaders compilan para PS5. Los dos ELF compilan.
- 42 de los 46 grupos de pruebas pasan en el Mac, incluidas las del prototipo, las de su versión con icono, las del modo seguro, las de la segunda lectura y las de la pieza única. Después se añadieron dos, la medición de solo lectura y el presupuesto de memoria, y pasan: 44 de 48.
- Errores metidos a propósito que las pruebas nuevas detectan: 31 de 31 en la medición y 11 de 11 en la memoria. La herramienta comprueba antes que el código sin errores pasa; una primera cuenta de «31 de 31» no valía por eso y se repitió.
- La prueba de entrada tiene su propio grupo (`entrada_test`) y pasa: 113 casos, cada uno en un proceso aparte. Detecta 39 de 39 errores a propósito.
- La medida del tiempo de GPU tiene el suyo (`carga_test`) y pasa. Detecta 25 de 25 errores a propósito. Ni ella ni yo previmos el VRR: el fallo de contar retrasos se vio con los datos de la consola.
- La simulación del VRR (`ritmo_vrr_test`) y las pasadas en la GPU del Mac (`metal_test`) tienen los suyos y pasan: 9 de 9 y 7 de 7 errores a propósito (los 7, repetidos hoy tras ampliar ese programa). En total pasaban 47 de los 51 grupos.
- El prototipo de 28 → 56 tiene el suyo (`prototipo_vrr_test`) y pasa: 24 de 24 errores a propósito, tras reforzarlo (la primera vez, 18 de 24). En la batería general pasan ahora 48 de los 52 grupos. Los cuatro que no pasan son los mismos de antes. `entrada_test` y `carga_test` van aparte y también pasan.
- La integración tiene el suyo (`integra_test`) y pasa: 172 casos y 39 de 39 errores a propósito, tras reforzarlo (la primera vez, 26 de 30). El corte lateral tiene su prueba en la GPU del Mac: 7 de 7, tras reforzarla (la primera vez, 4 de 7). También va aparte. Tras los cambios repetí `entrada_test` y `carga_test`, y pasan.
- El minimapa escondido tiene su prueba en la GPU del Mac: 11 de 11 errores a propósito. La primera vez fueron 10 de 12, y sirvió: uno era un cambio que no ayudaba, y lo quité; para el otro faltaba una prueba. La memoria de la integración está en `presupuesto_test`: 13 de 13. Con los dos cambios repetí las listas del corte lateral (7 de 7) y de los shaders (7 de 7), y `integra_test` pasa sus 172 casos.
- **No se pueden ejecutar en este Mac** `patch` (dos variantes), `antilag`, `sensors` y las de inyección: necesitan un procesador x86 o el enlazador de Linux. Prueban partes de FGNG que no he cambiado, salvo la inyección, donde añadí el bloqueo del modo seguro. Ese bloqueo tiene su propia prueba y pasa.
- Una revisión del código encontró cinco fallos en el prototipo, ya corregidos. El más serio: podía no detectar un juego abierto si 14.23 guarda el título en otra posición. La búsqueda del título está probada en el Mac; la lista de procesos real, no.

## 10. Avisos

- **Modo reposo con ViceTuner:** la incidencia 146 de ViceTuner describe que la 2.4.3b sigue escribiendo en la memoria del juego mientras la consola entra en reposo. Quien la abrió acabó restaurando su consola de fábrica, pero tenía muchos otros programas cargados y dice que no puede culpar a ViceTuner. La corrección (`c86ed8c`) no está en la 2.4.4. Por prudencia, cierra el juego antes de poner la consola en reposo.
- Todo el código usado tiene licencia GPL-3.0. Si compartes los ELF, comparte también el código.

## Fuentes

- [FGNG](https://github.com/Swordpdf/ps5-fgng), [PR 309](https://github.com/Swordpdf/ps5-fgng/pull/309), [incidencia 304](https://github.com/Swordpdf/ps5-fgng/issues/304)
- [ViceTuner](https://github.com/HSgod/ViceTuner), [incidencia 146](https://github.com/HSgod/ViceTuner/issues/146)
- [ps5-opengl](https://github.com/blackbearreloaded/ps5-opengl)
- Rockstar y los 30 FPS: [HotHardware](https://hothardware.com/news/rockstar-breaks-silence-gta-6-will-ever-hit-60-fps-ps5-pro), [Notebookcheck](https://notebookcheck.net/Rockstar-reveals-GTA-6-console-performance-targets-and-PS5-Pro-upgrades.1447121.0.html)
- Sony y la generación de fotogramas: [Notebookcheck](https://www.notebookcheck.net/Frame-Generation-should-be-seen-at-some-point-on-PlayStation-confirms-Mark-Cerny.1257221.0.html)
