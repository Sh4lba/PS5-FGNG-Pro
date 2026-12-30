# Cómo repetirlo

*[English](REPLICATE.md)*

Todo lo de aquí se ha ejecutado en **una sola consola**: una PS5 Pro con firmware 14.23 y la copia de tienda de GTA VI `PPSA01547` 01.003.000. En otra puede ir distinto. Los programas están en la [página de descargas](https://github.com/Sh4lba/PS5-FGNG-Pro/releases), con sus sumas en `SHA256SUMS.txt`.

## Antes de empezar

- **Es un experimento.** Puede cerrar el juego, y no se puede descartar que cuelgue o reinicie la consola. En las pruebas hechas aquí el juego se cerró una vez con error, alrededor de una hora después de una prueba (CE-108255-1).
- Guarda la partida y ten una copia de tus partidas guardadas en otro sitio.
- **Cierra el juego del todo y vuelve a abrirlo después de cada prueba**, aunque parezca que va bien. Los programas se retiran, pero el juego sigue con menos memoria hasta que se cierra.
- Una prueba cada vez, y sin otros programas que cambien el juego. Con ViceTuner cargado el juego no va a su paso de 30 y el cargador se niega a entrar.
- Solo se ha probado en el modo historia.
- Los programas no tocan los archivos del juego, la licencia, las partidas ni el firmware. Los que dicen «Sí, en la RAM» cambian punteros del juego en memoria y hacen ejecutable una zona de sus datos, hasta que se cierra.

## Qué necesitas

| Para | Hace falta |
|---|---|
| El prototipo independiente (pasos 1 y 2) | Una PS5 Pro que ya ejecute aplicaciones propias con icono, y una pantalla 4K. Para la versión 4, con VRR de 48 a 60 Hz activado |
| Las pruebas dentro del juego (pasos 3 a 8) | Lo mismo, más un cargador de ELF en el puerto 9021, un servidor FTP y **exactamente** la versión 01.003.000. Con otra, los programas lo dicen y no escriben nada |
| Repetir las tablas sin consola | Un Mac o Linux. Está en [`data/README.md`](../../data/README.md#español) |

## Los programas

| Programa | Qué hace | ¿Toca el juego? | ¿Genera? | En la consola |
|---|---|---|---|---|
| `PPSA99360-prototipo-30a60.zip` | Escena propia, 30 → 60 | No | Sí, en su escena | Completa: 59,94 mostrados |
| `PPSA99361-prototipo-28a56-VRR.zip` | Escena propia, 28 → 56 con VRR, FGNG tal cual contra el barato | No | Sí, en su escena | Completa: 58,11 mostrados |
| `DIAGNOSTICO.elf` | Reconoce la versión del juego y se detiene | Solo lee | No | Sin ejecutar |
| `SONDA-solo-lectura.elf` | Comprueba versión, punteros y memoria | Solo lee | No | Dos veces, bien |
| `MEDICION-solo-lectura.elf` | Busca la lista de órdenes desde fuera | Solo lee | No | Cuatro veces. **No la encuentra: vía descartada** |
| `PRUEBA-ARRANQUE.elf` | Quita 256 MiB al juego y reserva los bloques de FGNG | Sí, en la RAM | No | Superada |
| `LECTURA-IMAGENES.elf` | Lee los descriptores de color, profundidad y movimiento | Sí, en la RAM | No | Superada: 679 de 679 |
| `LECTURA-LISTA.elf` | Mira la lista de órdenes desde dentro | Sí, en la RAM | No | Superada: 4.895 de 4.895 |
| `SEGUIMIENTO.elf` | Sigue fotograma a fotograma lo que anota `LECTURA-LISTA` | Solo lee | No | 17.144 fotogramas |
| `PRUEBA-ENTRADA.elf` | Mete el núcleo de FGNG con la generación en espera | Sí, en la RAM | No | Superada |
| `PRUEBA-TIEMPO-GPU.elf` | Mide el tiempo de GPU que deja libre el juego | Sí, en la RAM | No | Medido con la versión anterior. Esta cuenta mejor los retrasos con VRR y no se ha ejecutado |
| `INTEGRACION-SIN-GENERAR-ejecutada.elf` | Lo conecta todo, mide 30 s y se retira | Sí, en la RAM | No | Superada |
| **`INTEGRACION-GENERA-ejecutada.elf`** | Lo conecta todo y genera | Sí, en la RAM | **Sí, en GTA VI** | **201 s: 59,89 mostrados.** Deja un rastro cuando el juego esconde el minimapa |
| `INTEGRACION-SIN-GENERAR-nueva-SIN-PROBAR.elf` | Como la de arriba, quitando 448 MiB en lugar de 592 | Sí, en la RAM | No | **Nunca ejecutada** |
| `INTEGRACION-GENERA-nueva-SIN-PROBAR.elf` | Con el rastro corregido y 144 MiB más para el juego | Sí, en la RAM | Sí, en GTA VI | **Nunca ejecutada en una consola** |

## Los pasos

Cada paso da un dato que el siguiente necesita. Si uno no sale como aquí, no sigas: lo que hayas visto ya es útil para el proyecto.

**1. El prototipo de 30 a 60, sin el juego.** Descomprime `PPSA99360` en la carpeta de aplicaciones propias (aquí, `/data/homebrew/PPSA99360`) y ábrelo desde su icono con GTA VI cerrado. Dura menos de un minuto. No lo lances con websrv: en 14.2x no puede ([incidencia 62](https://github.com/ps5-payload-dev/websrv/issues/62)). Aquí salió:

```
FPS reales 29,97 · interpolados 29,97 · mostrados 59,94
```

El registro completo: [`consola-20261229-version3/log.txt`](../../registros/consola-20261229-version3/log.txt).

**2. El prototipo de 28 a 56 con VRR.** Igual, con `PPSA99361`. Dura dos o tres minutos y deja cuatro CSV en `/data/fgng-prototipo-vrr`. Compara los tuyos con [estos](../../registros/consola-20261229-version4).

**3. ¿Es tu versión?** Envía `SONDA-solo-lectura.elf` y entra en la partida. Tiene que decir `version: 2 de 2 tablas como en la 01.003.000` y `escalador en uso: PSSR`. [Ejemplo](../../registros/consola-20261229-sonda2/sonda.txt).

**4. La memoria.** Con el juego cerrado envía `PRUEBA-ARRANQUE.elf`, abre el juego y juega diez minutos. [Ejemplo](../../registros/consola-20261229-arranque2/arranque.txt).

**5. Las imágenes y la lista.** `LECTURA-LISTA.elf`, con el juego cerrado; después ábrelo y juega tres minutos. La lista tiene que ser válida en todas las llamadas. [Ejemplo](../../registros/consola-20261229-lista/lista.txt).

**6. El núcleo, sin generar.** `PRUEBA-ENTRADA.elf`. Tiene que acabar en `RESULTADO: el nucleo se ejecuta, la GPU cumple sus ordenes…`. [Ejemplo](../../registros/consola-20261229-entrada2/entrada.txt).

**7. Todo conectado, sin generar.** `INTEGRACION-SIN-GENERAR-ejecutada.elf`. Acaba en `fotogramas interpolados: ninguno` y `RESULTADO: hasta el final, y retirado`. [Ejemplo](../../registros/consola-20261229-integra/integra.txt).

**8. Generar.** `INTEGRACION-GENERA-ejecutada.elf`:

1. Envíalo con el juego cerrado. Cuando el aviso diga «lista, va a GENERAR fotogramas», abre GTA VI.
2. Entra en la partida. Hasta que lo digas no genera: espera un archivo `jugando.txt` en `/data/fgng-prototipo`, como mucho 15 minutos.
3. Genera **15 segundos** y se queda en pausa. Mira la imagen.
4. Si se ve bien, deja un archivo `sigue.txt`: hace cinco tramos de 50 segundos con pausas de 10, para comparar. Si no lo dejas, se retira solo.
5. Para acabar en cualquier momento, deja `para.txt`.
6. Se retira solo si la GPU no contesta, si el juego baja de 26 FPS reales durante ocho segundos, si falta memoria de vídeo o si las imágenes salen desordenadas.
7. Cierra el juego.

Deja `integra.txt` (el resumen) e `integra.csv` (una fila por segundo). [Los de aquí](../../registros/consola-20261229-genera2).

## Enviar, avisar y guardar el registro

Lo mínimo, con la dirección de tu consola en `HOST`:

```bash
nc "$HOST" 9021 < INTEGRACION-GENERA-ejecutada.elf
```

```bash
echo ya | curl -T - "ftp://$HOST:2121/data/fgng-prototipo/jugando.txt"
```

[`herramientas/consola/consola.sh`](../../herramientas/consola/consola.sh) hace lo mismo con más cuidado: comprueba la suma, se niega si el juego no está como hace falta, envía una sola vez y guarda el registro del sistema hasta que el juego se cierra. Copia `consola.env.ejemplo` como `consola.env` y rellénalo. Está escrito para macOS. Pasa sus 23 pruebas contra una consola simulada (`bash herramientas/consola/pruebas/todas.sh`); **con una consola de verdad esta versión no se ha usado todavía.**

El registro del sistema se vacía al leerlo: guarda la primera lectura.

## Compilarlos tú

### Las versiones usadas

| Pieza | Versión |
|---|---|
| SDK | [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk/tree/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0), commit `dfcd88c` (18-12-2026), sin cambios |
| Compilador y enlazador | clang y LLD **18.1.8** (`brew install llvm@18`) |
| Para empaquetar las aplicaciones | [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate), commit `470695e`, y zlib 1.3.2 |
| Ordenador | Un Mac con Apple Silicon |

Con un LLVM más nuevo una de las piezas no cabe en su sitio. El SDK tiene que conocer el firmware de la consola; este llega hasta el 14.42, pero aquí solo se ha probado el 14.23.

### Las órdenes

Desde la carpeta de este repositorio. En un Mac escribe antes `bash`, porque algunos guiones no encuentran su carpeta con la terminal de fábrica (zsh).

```bash
source herramientas/entorno.sh
git clone https://github.com/ps5-payload-dev/sdk.git ../sdk-fuente
git -C ../sdk-fuente checkout dfcd88c
make -C ../sdk-fuente DESTDIR="$PWD/../sdk-ps5" install
export PS5_PAYLOAD_SDK="$PWD/../sdk-ps5"
make loader sonda arranque lectura cronologia seguimiento entrada carga integra
make prototipo-ps5 vrr-ps5
```

Las aplicaciones con icono se empaquetan con [`herramientas/empaqueta_app.sh`](../../herramientas/empaqueta_app.sh), que usa la herramienta de [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate).

## De qué código sale cada programa

| Programa | Commit | Orden | SHA-256 |
|---|---|---|---|
| `DIAGNOSTICO.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make loader` | `29738c1585a552b752b2213ec096e9adcfa8ed7c12005109eee31ea1265ff0a6` |
| `SONDA-solo-lectura.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make sonda` | `21d1d717cd55cc515331368bc919cf245b2d438b394f9d5438d4159f035a91b5` |
| `MEDICION-solo-lectura.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make cronologia` | `0600fafc32784c050dd1018996fb675ab397b15f4c3cdb0e58276bebf9933d14` |
| `PRUEBA-ARRANQUE.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make arranque` | `69031bfe3524cc1c2668cc35c91c838c423a1b370bf1897b125d892a960f6e6b` |
| `LECTURA-IMAGENES.elf` | [`895e471`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/895e471) | `make lectura` | `c737d758e1096d39d93f94de83521b4ba6d7e47c85eb266b274fccfb7778b1df` |
| `LECTURA-LISTA.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make lectura` | `faa1e65d1e20a9ced5ae2648d5d2f843efbbbceb310cb104f96448816a48717e` |
| `SEGUIMIENTO.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make seguimiento` | `058dff46ff650515889f7acfe91dd415951c40e6d0cfe7d67b65b324ea89fc1d` |
| `PRUEBA-ENTRADA.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make entrada` | `e3af4e1e4109ca5f651cc8ab0e233972aa6de525148d14a1efb38c27ca681abe` |
| `PRUEBA-TIEMPO-GPU.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make carga` | `0c49b2f757ec51326ff08d5ca92391efc74410cf9fa4d02933820d2dc913f6ad` |
| `INTEGRACION-SIN-GENERAR-ejecutada.elf` | [`7669928`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/7669928) | `make integra` | `c50b4be151c8e87f141b00d7d5ad6d7e43bfee67fbec47404934796684914ea3` |
| `INTEGRACION-GENERA-ejecutada.elf` | [`15d187c`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/15d187c) | `make integra` | `b647e463fcde31ec682a843f04a67c012f7c535948cd7fb30ba35b36fb8655c5` |
| `INTEGRACION-SIN-GENERAR-nueva-SIN-PROBAR.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make integra` | `c0fa2756898679c6b38bf045dd2aca698f5ddc45cb36fbd19b80f4ac9b171dd6` |
| `INTEGRACION-GENERA-nueva-SIN-PROBAR.elf` | [`0065fc4`](https://github.com/Sh4lba/PS5-FGNG-Pro/tree/0065fc4) | `make integra` | `038b68e2090526fd9c7f6e9b2c8aad1f228f0bd714bb24dc29266cd4b511c87d` |

Los trece se recompilaron el 30 de diciembre de 2026 desde esos commits, en carpetas aparte del mismo Mac, y salieron idénticos byte a byte. Los `eboot.bin` de las dos aplicaciones también, con `herramientas/empaqueta_app.sh`: `58fc78dd…` la 30 → 60 y `25c42c08…` la 28 → 56. Dos programas ejecutados no están en las descargas porque hay otro mejor, y también salen iguales: la primera medida de GPU (`0ca5175`, `5b090813…`) y la primera prueba que generó, con la imagen cortada (`7669928`, `08267e29…`).

No se ha probado en otro ordenador: con otra versión del compilador la suma puede cambiar.

## Llevarlo a otra versión del juego

Todas las posiciones del juego están en dos archivos: [`sonda/posiciones.h`](../../sonda/posiciones.h) y [`games/gta6/01.003.000/game.c`](../../games/gta6/01.003.000/game.c). Son solo posiciones de datos, no de código. Así se encontraron:

1. Los límites de cada zona salen de la cabecera sin cifrar del ejecutable ([`herramientas/leer_cabeceras.py`](../../herramientas/leer_cabeceras.py), que no descifra nada).
2. Los punteros a funciones del sistema se buscan **por su valor** con el juego abierto: apuntan a funciones conocidas y cada uno aparece una vez. Lo hace [`sonda/`](../../sonda).
3. El escalador y la cuenta de memoria se situaron comparando con la 01.003.001, que otras ramas de FGNG ya conocen. **La distancia no es la misma en todas las zonas** (0x4048, 0x4100, 0x4280 y 0x42a0): suponer una sola fue un error.

Un número equivocado puede cerrar el juego. Por eso los programas comprueban las posiciones vecinas y no escriben si algo no cuadra. No quites esas comprobaciones.

## Qué ayudaría más

- `INTEGRACION-GENERA-nueva-SIN-PROBAR.elf`: ¿desaparece el rastro del minimapa? ¿Cuánta memoria queda libre?
- Un tiroteo o una persecución con mucho tráfico **mientras genera**. Es la medida que falta.
- Una pantalla fija de 60 Hz, sin VRR.
- El paso 1 o el 2 en otra PS5 Pro.

Abre una incidencia con `integra.txt`, `integra.csv` y lo que viste. **No subas el registro completo del sistema:** lleva identificadores de tu cuenta y de tu consola. Lo que sirve son las líneas que empiezan por `[payload.elf]` o `[FGNG]`.
