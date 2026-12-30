# Informe general

*[English](REPORT.md) · [El cuaderno completo](INFORME-INTERNO.md) · [Cómo repetirlo](REPLICAR.md)*

**Pregunta:** ¿puede FGNG pasar GTA VI de 30 a 60 FPS en una copia original de tienda (`PPSA01547` 01.003.000), en una PS5 Pro con firmware 14.23, sin cambiar los archivos del juego?

**Respuesta corta:** sí genera, y todavía no se puede dar por hecho. Ha funcionado dentro del juego dos veces, durante minutos, escribiendo solo en la memoria RAM. Quedan defectos y falta medir las escenas intensas.

## Lo medido en la consola

*Reales* son los fotogramas que dibuja el juego. *Interpolados*, los que calcula FGNG entre dos reales. *Mostrados*, la suma. Los interpolados suavizan el movimiento; el mando no responde antes.

| Prueba | Reales | Interpolados | Mostrados | GPU de FGNG |
|---|---|---|---|---|
| Prototipo con escena propia, 30 → 60 | 29,97 | 29,97 | **59,94** | 3,03 ms |
| Prototipo con la carga de una escena intensa del juego, FGNG tal cual | 27,71 | 27,71 | 55,43 | 3,43 ms |
| La misma carga, FGNG abaratado | 29,06 | 29,06 | **58,11** | 1,78 ms |
| **Dentro de GTA VI, primera prueba** (42 s) | 29,97 | 29,95 | **59,93** | 1,33 ms |
| **Dentro de GTA VI, segunda prueba** (201 s) | 29,96 | 29,86 | **59,89** | 1,49 ms |

Las dos pruebas dentro del juego son de una sola consola y de partidas normales. No sé si alguna escena fue tan intensa como las que limitan el resultado.

## Cómo se llegó

1. **FGNG tal cual no entra.** Lee y cambia el código del juego. En esta copia ese código no se puede leer y no tiene hueco: hay 1.876 bytes y necesita 4.208.
2. **Los datos sí se pueden usar.** El juego guarda en sus datos punteros a las funciones que FGNG necesita interceptar. Cambiándolos en la RAM no hace falta tocar el código.
3. **Se comprobó cada pieza por separado,** de menos a más: leer, reservar memoria, meter el núcleo en espera, medir el tiempo de GPU, conectarlo todo sin generar y, al final, generar.
4. **Se abarató FGNG.** El campo de movimiento va a la mitad y un atajo evita trabajo en la última pasada. En la consola cuesta casi la mitad (1,78 ms en lugar de 3,43), con una calidad parecida.

## Lo que limita el resultado

- **Tiempo de GPU.** En las escenas intensas al juego le quedan entre 0,5 y 1,4 ms por fotograma. FGNG cuesta más que eso incluso abaratado, así que **60 fijos no es posible** ahí. En una pantalla con VRR se esperan entre 57,6 y 59,1 mostrados: es una simulación, sin medir en el juego.
- **Memoria.** En la segunda prueba el juego llegó a 5.605 de 5.644 MiB. La versión nueva le devuelve 144 MiB. Sin probar en la consola.
- **Latencia.** Como mínimo, un refresco más: 16,7 ms a 60 Hz. En la segunda prueba la espera hasta la pantalla subió de 52 a 70 ms en cuatro minutos, y no sé por qué.

## Lo que falla

| Defecto | Estado |
|---|---|
| Imagen cortada por los lados en la primera prueba | Corregido. En la segunda, quien jugaba dijo que se veía bien |
| Rastro donde estaría el minimapa cuando el juego lo esconde | Corregido en la GPU de un Mac. **Sin probar en la consola** |
| Farolas y objetos finos en giros rápidos | Sin corregir. Le pasa igual a FGNG tal cual |
| El juego se cerró con error una hora después de la segunda prueba (CE-108255-1) | Causa sin demostrar. Lo más probable es que la prueba tuviera que ver |
| 5 imágenes desordenadas de 11.230 | Causa desconocida |
| Tramos en que el juego no usa su escalador | FGNG repite el fotograma real y vuelve solo. Se muestran 60, pero son 30 |

## Lo que no funcionó, para ahorrarte el camino

- **Buscar la lista de órdenes desde fuera del juego.** Cuatro mediciones y ninguna la encontró. Solo se ve en el mismo hilo que llama al escalador.
- **Suponer una distancia fija con la 01.003.001.** Hay al menos cuatro distancias distintas según la zona.
- **Quitarle 256 o 448 MiB al juego con FGNG tal cual.** No es seguro que baste: hacen falta 592. Con el campo de movimiento a la mitad, la simulación dice que sí bastan 448.
- **Fiarse de un simulador propio.** Repite lo que uno supone. Tres veces pasó todo en el Mac y la consola dijo otra cosa: el orden en que el juego registra sus pantallas, el VRR y los hilos.
- **Contar como tarde solo un refresco entero.** Con VRR los retrasos son de 1 a 4 ms y se escapan.
- **websrv en firmware 14.2x.** No puede lanzar este tipo de programa. Hace falta una aplicación con icono.

## Qué falta

1. Ejecutar la versión nueva: minimapa y memoria.
2. Medir un tiroteo o una persecución mientras genera.
3. Saber por qué crece la latencia y por qué se cerró el juego.
4. Repetirlo en otra consola.

La [guía](REPLICAR.md) dice cómo hacer las cuatro cosas. Las cifras salen de [`data/`](../../data/README.md#español) y de [`registros/`](../../registros).
