# Registros / Logs

*Lo que escribieron los programas en la consola, tal cual, y los registros de compilar y probar en un Mac.*
*What the programs wrote on the console, as it came, and the logs of building and testing on a Mac.*

**Qué se ha quitado / What was removed.** De los registros del sistema solo están las líneas de estos programas y las del arranque de la aplicación (archivos `…-extracto.log`). Faltan a propósito los registros completos, los de otros programas de la consola, los trozos leídos de la memoria del juego y los datos de cuenta y licencia. Las rutas del ordenador están acortadas. Ninguna cifra se ha cambiado.
*The system logs keep only the lines of these programs and the application's launch (`…-extracto.log`). Full system logs, other programs' logs, pieces of the game's memory, and account and licence data are left out on purpose. Computer paths are shortened. No figure was changed.*

Las tablas ya resumidas y explicadas están en [`data/`](../data/README.md); aquí está el dato en bruto. / *Summarised tables with their guide are in `data/`; this is the raw data.*

## En la consola / On the console (29-12-2026)

| Carpeta / Folder | Hora / Time | Qué fue / What it was | Resultado / Result |
|---|---|---|---|
| `consola-20261229-websrv-fallo.log` | 02:47 | Prototipo lanzado con websrv / Prototype started with websrv | No arranca en 14.2x / Does not start |
| `consola-20261229-app-bloque-desalineado.log` | 03:07 | Primera aplicación con icono / First application with an icon | Rechazada: bloque desalineado / Rejected: misaligned segment |
| `consola-20261229-primera-ejecucion/` | 03:13 | Prototipo 2 | Usa la GPU; se para con VRR / Uses the GPU; stops with VRR |
| **`consola-20261229-version3/`** | 03:20 | **Prototipo 3, 30 → 60** | **59,94 mostrados / shown** |
| `consola-20261229-sonda/`, `…-sonda.log` | 03:37 | Sonda, solo lectura / Probe, read-only | Dos posiciones mal supuestas / Two positions assumed wrong |
| `consola-20261229-sonda2/`, `…-sonda2.log` | 03:52 | Sonda corregida / Corrected probe | Todo confirmado / All confirmed |
| `consola-20261229-arranque1/` | 04:59 | Prueba de arranque / Launch test | No vio la reserva de vídeo / Missed the video memory request |
| `consola-20261229-arranque2/` | 05:08 | Prueba de arranque, segunda / Second launch test | Superada / Passed |
| `consola-20261229-lectura/` | 06:14 | Descriptores de imagen / Picture descriptors | 679 de 679 |
| `consola-20261229-medicion/` … `medicion4/` | 07:16–07:59 | Buscar la lista desde fuera / Looking for the list from outside | **No la encuentra / Not found** |
| `consola-20261229-lista/` | 08:08 | Lista mirada desde dentro / List seen from inside | 4.895 de 4.895 |
| `consola-20261229-seguimiento/` | 08:20 | 14 minutos, fotograma a fotograma / 14 minutes, frame by frame | 17.144 fotogramas / frames |
| `consola-20261229-entrada/` | 09:15 | Núcleo en el juego / Core in the game | Se retira antes de entrar / Gives up before going in |
| `consola-20261229-entrada2/` | 09:21 | Núcleo en el juego, segunda / Second attempt | Superada / Passed |
| `consola-20261229-carga/` | 09:58 | Tiempo de GPU libre / Free GPU time | ~1 ms en lo intenso / in heavy scenes. **La línea final del programa está mal: / The program's last line is wrong:** [por qué / why](../docs/fork/INFORME-INTERNO.md) |
| **`consola-20261229-version4/`** | 16:49 | **Prototipo 4, 28 → 56 VRR** | **58,11 mostrados / shown** |
| `consola-20261229-integra/` | 19:12 | Todo conectado, sin generar / All connected, not generating | Superada / Passed |
| **`consola-20261229-genera/`** | 19:35 | **Generando en GTA VI / Generating in GTA VI** | 59,93; imagen cortada por los lados / picture cut at the sides |
| **`consola-20261229-genera2/`** | 21:08 | **Generando, corregido / Generating, corrected** | **59,89 en 201 s**; rastro del minimapa / minimap trail |

Las columnas de `integra.csv` son las de [esta tabla](../data/README.md). En `horas.txt` está cuándo se envió y cuándo terminó. / *`integra.csv` has the columns explained in the data guide. `horas.txt` says when it was sent and when it ended.*

## En el Mac / On the Mac

| Archivos / Files | Qué son / What they are |
|---|---|
| `compilacion*.log`, `compila-*.log`, `base-*.log`, `sdk-build.log`, `shaders.log`, `empaqueta-*.log`, `loader-modo-seguro.log` | Compilar / Building |
| `pruebas-*.log`, `prototipo-*.log`, `motion_test.log`, `presupuesto-pruebas.log`, `compacto-pruebas.log`, `compacto-prototipo.log` | Baterías de pruebas; las que tienen fecha posterior sustituyen a las anteriores / Test runs; later ones replace earlier ones |
| `errores-*.log`, `*-errores-a-proposito.log` | Errores metidos a propósito y si las pruebas los ven. Algunas primeras tandas dicen `NO DETECTADO`: así se vio qué faltaba / Deliberate errors and whether the tests notice. Some first rounds say `NO DETECTADO`: that showed what was missing |
| `*-emulacion.log`, `*-hilos.log` | Las piezas de la consola en un emulador x86 / The console pieces in an x86 emulator |
| `paquete-original-cabeceras.log` | Cabeceras sin cifrar del ejecutable: tamaños y posiciones, sin contenido / Unencrypted header of the executable: sizes and positions, no contents |
| `parche-resumen.log` | Archivos cambiados frente al original / Files changed against upstream |
