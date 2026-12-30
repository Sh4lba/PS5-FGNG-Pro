# General report

*[Español](INFORME.md) · [Full notebook, in Spanish](INFORME-INTERNO.md) · [How to replicate it](REPLICATE.md)*

**Question:** can FGNG take GTA VI from 30 to 60 FPS on an original retail copy (`PPSA01547` 01.003.000), on a PS5 Pro with firmware 14.23, without changing the game's files?

**Short answer:** it does generate, and it is not finished. It has worked inside the game twice, for minutes at a time, writing only to RAM. Defects remain, and heavy scenes have not been measured.

## Measured on the console

*Real* frames are drawn by the game. *Interpolated* frames are computed by FGNG between two real ones. *Shown* is the sum. Interpolated frames make motion smoother; the controls do not respond faster.

| Test | Real | Interpolated | Shown | FGNG on the GPU |
|---|---|---|---|---|
| Prototype with its own scene, 30 → 60 | 29.97 | 29.97 | **59.94** | 3.03 ms |
| Prototype under the load of a heavy game scene, stock FGNG | 27.71 | 27.71 | 55.43 | 3.43 ms |
| Same load, cheaper FGNG | 29.06 | 29.06 | **58.11** | 1.78 ms |
| **Inside GTA VI, first run** (42 s) | 29.97 | 29.95 | **59.93** | 1.33 ms |
| **Inside GTA VI, second run** (201 s) | 29.96 | 29.86 | **59.89** | 1.49 ms |

Both runs inside the game come from one console and from normal play. It is not known whether any scene was as heavy as the ones that limit the result.

## How it got there

1. **Stock FGNG cannot get in.** It reads and changes the game's code. In this copy that code cannot be read, and it has no room: 1,876 bytes free against the 4,208 needed.
2. **The data can be used.** The game keeps, in its data, pointers to the functions FGNG has to intercept. Changing them in RAM avoids touching the code.
3. **Each part was checked on its own,** from least to most: read, reserve memory, put the core in with generation held off, time the GPU, connect everything without generating and, last, generate.
4. **FGNG was made cheaper.** The motion field is half size and a shortcut skips work in the last pass. On the console it costs about half (1.78 ms instead of 3.43) at similar quality.

## What limits the result

- **GPU time.** In heavy scenes the game leaves 0.5 to 1.4 ms per frame. FGNG costs more than that even when cheaper, so **a fixed 60 is not possible** there. On a VRR screen, 57.6 to 59.1 shown is expected: that is a simulation, not measured in the game.
- **Memory.** In the second run the game reached 5,605 of 5,644 MiB. The new build gives 144 MiB back. Not tried on the console.
- **Latency.** At least one more refresh: 16.7 ms at 60 Hz. In the second run the wait until the screen rose from 52 to 70 ms in four minutes, and the reason is not known.

## What is wrong

| Defect | State |
|---|---|
| Picture cut at the sides in the first run | Corrected. In the second, the player said it looked right |
| Trail where the minimap would be when the game hides it | Corrected on a Mac GPU. **Not tried on the console** |
| Lamp posts and thin objects in fast turns | Not corrected. Stock FGNG does the same |
| The game crashed an hour after the second run (CE-108255-1) | Cause not shown. The test most likely had something to do with it |
| 5 out-of-order pictures in 11,230 | Cause unknown |
| Stretches where the game does not use its upscaler | FGNG repeats the real frame and recovers by itself. 60 are shown, but they are 30 |

## What did not work, to save you the trip

- **Looking for the command list from outside the game.** Four measurements and none found it. It can only be seen on the thread that calls the upscaler.
- **Assuming a fixed distance from 01.003.001.** There are at least four different distances, depending on the area.
- **Taking 256 or 448 MiB from the game with stock FGNG.** Not safely enough: it needs 592. With the half-size motion field the simulation says 448 is enough.
- **Trusting your own simulator.** It repeats what you assume. Three times everything passed on the Mac and the console said otherwise: the order in which the game registers its screens, VRR, and the threads.
- **Counting only a whole refresh as late.** With VRR the delays are 1 to 4 ms and slip through.
- **websrv on firmware 14.2x.** It cannot start this kind of program. An application with its own icon is needed.

## What is missing

1. Running the new build: minimap and memory.
2. Measuring a shoot-out or a chase while it generates.
3. Finding out why latency grows and why the game crashed.
4. Repeating it on another console.

The [guide](REPLICATE.md) says how to do all four. The figures come from [`data/`](../../data/README.md) and [`registros/`](../../registros).
