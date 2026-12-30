#!/bin/bash
# medir_prototipo.sh : mide FGNG 30->60 con la escena del prototipo en el Mac y guarda numeros, imagenes y video.
# Antes:  make build/host/prototipo_test.ok
set -euo pipefail
PROYECTO=$(cd "$(dirname "$0")/.." && pwd)
export MEDIR=$PROYECTO/build/host/prototipo/medir
export SALIDA=$PROYECTO/build/resultados/prototipo-mac
mkdir -p "$SALIDA/trozos" "$SALIDA/imagenes"

# 24 pares repartidos en 8 segundos de escena, a 1080p desde 720p; uno a 4K desde 1440p
printf '%s\n' 5 15 25 35 | xargs -P 4 -I{} sh -c '"$MEDIR" medir 1920 1080 1280 720 {} 6 40 > "$SALIDA/trozos/m{}.csv"'
"$MEDIR" medir 3840 2160 2560 1440 20 1 > "$SALIDA/trozos/k4.csv"
{
  echo "salida,render,par,psnr_fgng,psnr_mezcla,psnr_repetir,ssim_fgng,ssim_mezcla,ssim_repetir,hud_distintos"
  sort -t, -k3n "$SALIDA/trozos/m5.csv" "$SALIDA/trozos/m15.csv" "$SALIDA/trozos/m25.csv" "$SALIDA/trozos/m35.csv"
  cat "$SALIDA/trozos/k4.csv"
} > "$SALIDA/medidas.csv"

"$MEDIR" foto 1920 1080 1280 720 20 "$SALIDA/imagenes"
for n in 1-anterior 2-generado-fgng 3-real 4-siguiente 5-mezcla 6-error-fgng-x4 7-error-mezcla-x4; do
  ffmpeg -v error -y -i "$SALIDA/imagenes/$n.ppm" "$SALIDA/imagenes/$n.png"
done

# 8 segundos a 60 por segundo: izquierda 30 FPS (cada imagen dos veces), derecha 30->60 con FGNG
printf '%s\n' 1 61 121 181 | xargs -P 4 -I{} sh -c '"$MEDIR" video 960 540 640 360 {} 60 /dev/stdout |
  ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1920x540 -r 60 -i - -c:v libx264 -crf 14 -preset veryfast -pix_fmt yuv420p "$SALIDA/trozos/v{}.mp4"'
printf "file '%s'\n" v1.mp4 v61.mp4 v121.mp4 v181.mp4 > "$SALIDA/trozos/lista.txt"
ffmpeg -v error -y -f concat -safe 0 -i "$SALIDA/trozos/lista.txt" -c copy "$SALIDA/izquierda-30_derecha-30a60-FGNG.mp4"
