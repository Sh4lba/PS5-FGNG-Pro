# How to replicate it

*[Español](REPLICAR.md)*

Everything here was run on **one console**: a PS5 Pro with firmware 14.23 and the retail copy of GTA VI `PPSA01547` 01.003.000. Yours may behave differently. The programs are on the [releases page](https://github.com/Sh4lba/PS5-FGNG-Pro/releases), with their checksums in `SHA256SUMS.txt`. Their messages are in Spanish.

## Before you start

- **This is an experiment.** It can close the game, and a console hang or restart cannot be ruled out. In the tests made here the game crashed once, about an hour after a test (CE-108255-1).
- Save your game, and keep a copy of your saves somewhere else.
- **Close the game completely and open it again after every test**, even if all looks well. The programs withdraw, but the game keeps running with less memory until it is closed.
- One test at a time, with no other program that changes the game. With ViceTuner loaded the game does not run at its 30 FPS pace, and the loader refuses to go in.
- Only story mode was tried.
- The programs do not touch the game's files, licence, saves or the firmware. Those marked "Yes, in RAM" change pointers of the game in memory and make an area of its data executable, until the game closes.

## What you need

| For | You need |
|---|---|
| The stand-alone prototype (steps 1 and 2) | A PS5 Pro that already runs homebrew applications with an icon, and a 4K screen. For version 4, with 48 to 60 Hz VRR on |
| The tests inside the game (steps 3 to 8) | The same, plus an ELF loader on port 9021, an FTP server and **exactly** version 01.003.000. On any other, the programs say so and write nothing |
| Making the tables again without a console | A Mac or Linux. See [`data/README.md`](../../data/README.md) |

## The programs

| Program | What it does | Touches the game? | Generates? | On the console |
|---|---|---|---|---|
| `PPSA99360-prototipo-30a60.zip` | Its own scene, 30 → 60 | No | Yes, in its scene | Complete: 59.94 shown |
| `PPSA99361-prototipo-28a56-VRR.zip` | Its own scene, 28 → 56 with VRR, stock FGNG against the cheaper one | No | Yes, in its scene | Complete: 58.11 shown |
| `DIAGNOSTICO.elf` | Recognises the game's version and stops | Only reads | No | Not run |
| `SONDA-solo-lectura.elf` | Checks version, pointers and memory | Only reads | No | Twice, passed |
| `MEDICION-solo-lectura.elf` | Looks for the command list from outside | Only reads | No | Four times. **Does not find it: dead end** |
| `PRUEBA-ARRANQUE.elf` | Takes 256 MiB from the game and reserves FGNG's blocks | Yes, in RAM | No | Passed |
| `LECTURA-IMAGENES.elf` | Reads the colour, depth and motion descriptors | Yes, in RAM | No | Passed: 679 of 679 |
| `LECTURA-LISTA.elf` | Looks at the command list from inside | Yes, in RAM | No | Passed: 4,895 of 4,895 |
| `SEGUIMIENTO.elf` | Follows, frame by frame, what `LECTURA-LISTA` writes down | Only reads | No | 17,144 frames |
| `PRUEBA-ENTRADA.elf` | Puts FGNG's core in with generation held off | Yes, in RAM | No | Passed |
| `PRUEBA-TIEMPO-GPU.elf` | Measures the GPU time the game leaves free | Yes, in RAM | No | Measured with the previous build. This one counts delays better with VRR and has not been run |
| `INTEGRACION-SIN-GENERAR-ejecutada.elf` | Connects everything, measures 30 s and withdraws | Yes, in RAM | No | Passed |
| **`INTEGRACION-GENERA-ejecutada.elf`** | Connects everything and generates | Yes, in RAM | **Yes, in GTA VI** | **201 s: 59.89 shown.** Leaves a trail when the game hides the minimap |
| `INTEGRACION-SIN-GENERAR-nueva-SIN-PROBAR.elf` | As above, taking 448 MiB instead of 592 | Yes, in RAM | No | **Never run** |
| `INTEGRACION-GENERA-nueva-SIN-PROBAR.elf` | With the trail corrected and 144 MiB more for the game | Yes, in RAM | Yes, in GTA VI | **Never run on a console** |

## The steps

Each step gives a fact the next one needs. If one does not come out as here, stop: what you saw is already useful to the project.

**1. The 30 to 60 prototype, without the game.** Unzip `PPSA99360` into your homebrew applications folder (here, `/data/homebrew/PPSA99360`) and open it from its icon with GTA VI closed. It takes under a minute. Do not start it with websrv: on 14.2x it cannot ([issue 62](https://github.com/ps5-payload-dev/websrv/issues/62)). Here it gave:

```
real FPS 29.97 · interpolated 29.97 · shown 59.94
```

The whole log: [`consola-20261229-version3/log.txt`](../../registros/consola-20261229-version3/log.txt).

**2. The 28 to 56 prototype with VRR.** The same with `PPSA99361`. It takes two or three minutes and leaves four CSV files in `/data/fgng-prototipo-vrr`. Compare yours with [these](../../registros/consola-20261229-version4).

**3. Is it your version?** Send `SONDA-solo-lectura.elf` and load your game. It must say `version: 2 de 2 tablas como en la 01.003.000` and `escalador en uso: PSSR`. [Example](../../registros/consola-20261229-sonda2/sonda.txt).

**4. Memory.** With the game closed send `PRUEBA-ARRANQUE.elf`, open the game and play for ten minutes. [Example](../../registros/consola-20261229-arranque2/arranque.txt).

**5. Pictures and command list.** `LECTURA-LISTA.elf`, with the game closed; then open it and play for three minutes. The list must be valid in every call. [Example](../../registros/consola-20261229-lista/lista.txt).

**6. The core, without generating.** `PRUEBA-ENTRADA.elf`. It must end in `RESULTADO: el nucleo se ejecuta, la GPU cumple sus ordenes…`. [Example](../../registros/consola-20261229-entrada2/entrada.txt).

**7. Everything connected, without generating.** `INTEGRACION-SIN-GENERAR-ejecutada.elf`. It ends in `fotogramas interpolados: ninguno` and `RESULTADO: hasta el final, y retirado`. [Example](../../registros/consola-20261229-integra/integra.txt).

**8. Generating.** `INTEGRACION-GENERA-ejecutada.elf`:

1. Send it with the game closed. When the notice says "lista, va a GENERAR fotogramas", open GTA VI.
2. Load your game. It does not generate until you say so: it waits up to 15 minutes for a file called `jugando.txt` in `/data/fgng-prototipo`.
3. It generates for **15 seconds** and pauses. Look at the picture.
4. If it looks right, leave a file called `sigue.txt`: it makes five stretches of 50 seconds with 10-second pauses, to compare. If you leave nothing, it withdraws.
5. To stop at any time, leave `para.txt`.
6. It withdraws by itself if the GPU does not answer, if the game falls below 26 real FPS for eight seconds, if video memory runs out or if pictures come out of order.
7. Close the game.

It leaves `integra.txt` (the summary) and `integra.csv` (one row per second). [The ones from here](../../registros/consola-20261229-genera2).

## Sending, signalling and keeping the log

The minimum, with your console's address in `HOST`:

```bash
nc "$HOST" 9021 < INTEGRACION-GENERA-ejecutada.elf
```

```bash
echo ya | curl -T - "ftp://$HOST:2121/data/fgng-prototipo/jugando.txt"
```

[`herramientas/consola/consola.sh`](../../herramientas/consola/consola.sh) does the same with more care: it checks the checksum, refuses if the game is not open or closed as needed, sends only once and keeps the system log until the game closes. Copy `consola.env.ejemplo` to `consola.env` and fill it in. It is written for macOS. It passes its 23 tests against a pretend console (`bash herramientas/consola/pruebas/todas.sh`); **this version has not been used with a real console yet.**

The system log empties when it is read: keep the first reading.

## Building them yourself

### The versions used

| Part | Version |
|---|---|
| SDK | [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk/tree/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0), commit `dfcd88c` (18 December 2026), unchanged |
| Compiler and linker | clang and LLD **18.1.8** (`brew install llvm@18`) |
| To package the applications | [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate), commit `470695e`, and zlib 1.3.2 |
| Computer | A Mac with Apple Silicon |

With a newer LLVM one of the pieces does not fit in its place. The SDK has to know the console's firmware; this one goes up to 14.42, but only 14.23 was tried here.

### The commands

From this repository's folder. On a Mac type `bash` first, because some scripts do not find their folder from the default terminal shell (zsh).

```bash
source herramientas/entorno.sh
git clone https://github.com/ps5-payload-dev/sdk.git ../sdk-fuente
git -C ../sdk-fuente checkout dfcd88c
make -C ../sdk-fuente DESTDIR="$PWD/../sdk-ps5" install
export PS5_PAYLOAD_SDK="$PWD/../sdk-ps5"
make loader sonda arranque lectura cronologia seguimiento entrada carga integra
make prototipo-ps5 vrr-ps5
```

Applications with an icon are packaged with [`herramientas/empaqueta_app.sh`](../../herramientas/empaqueta_app.sh), which uses the tool from [ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate).

## Which code each program comes from

| Program | Commit | Command | SHA-256 |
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

All thirteen were rebuilt on 30 December 2026 from those commits, in separate folders on the same Mac, and came out byte for byte the same. So did the `eboot.bin` of both applications, with `herramientas/empaqueta_app.sh`: `58fc78dd…` for 30 → 60 and `25c42c08…` for 28 → 56. Two programs that ran are not in the downloads because there is a better one, and they also come out the same: the first GPU measurement (`0ca5175`, `5b090813…`) and the first run that generated, with the picture cut (`7669928`, `08267e29…`).

This was not tried on another computer: a different compiler version may change the checksum.

## Taking it to another version of the game

Every position in the game is in two files: [`sonda/posiciones.h`](../../sonda/posiciones.h) and [`games/gta6/01.003.000/game.c`](../../games/gta6/01.003.000/game.c). They are positions of data, not of code. This is how they were found:

1. The limits of each area come from the executable's unencrypted header ([`herramientas/leer_cabeceras.py`](../../herramientas/leer_cabeceras.py), which decrypts nothing).
2. Pointers to system functions are searched **by value** with the game open: they point to known functions and each appears once. [`sonda/`](../../sonda) does it.
3. The upscaler and the memory counter were placed by comparing with 01.003.001, which other FGNG branches already know. **The distance is not the same in every area** (0x4048, 0x4100, 0x4280 and 0x42a0): assuming a single one was a mistake.

A wrong number can close the game. That is why the programs check the neighbouring positions and do not write if anything does not match. Do not remove those checks.

## What would help most

- `INTEGRACION-GENERA-nueva-SIN-PROBAR.elf`: does the minimap trail go away? How much memory is left?
- A shoot-out or a chase in heavy traffic **while it generates**. That is the missing measurement.
- A fixed 60 Hz screen, without VRR.
- Step 1 or 2 on another PS5 Pro.

Open an issue with `integra.txt`, `integra.csv` and what you saw. **Do not post the full system log:** it carries identifiers of your account and console. The useful lines are the ones starting with `[payload.elf]` or `[FGNG]`.
