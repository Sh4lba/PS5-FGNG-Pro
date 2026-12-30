"""foto_recorridos.py <salida.png> : el fotograma real, FGNG tal cual y FGNG optimizado, en un giro de 180 grados por segundo y a 122 km/h.
En la GPU del Mac, con la escena del prototipo. Antes: prototipo/mac/metal.sh. Necesita Pillow."""
import pathlib, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont

G = pathlib.Path(__file__).resolve().parent.parent / "build/metal"
FILAS = (("giros", 40, (1900, 860, 3500, 1760), "Giro de 180 grados por segundo"), ("deprisa", 100, (1100, 860, 2700, 1760), "Conduccion a 122 km/h"))
W, H, CAB = 1000, 562, 44

def letra(n):
    return ImageFont.truetype("/System/Library/Fonts/Helvetica.ttc", n)

hoja = Image.new("RGB", (3 * W + 20, len(FILAS) * (H + CAB) + 10), "white")
d = ImageDraw.Draw(hoja)
for f, (recorrido, n, recorte, titulo) in enumerate(FILAS):
    with tempfile.TemporaryDirectory() as t:
        for v in ("fgng", "campo2atajo16"):
            (pathlib.Path(t) / v).mkdir()
            subprocess.run([G / "metal", G, v, "fotograma", "3840", "2160", "2560", "1440", "28.06", recorrido, str(n), "1", f"{t}/{v}"], check=True)
        y = f * (H + CAB + 10)
        for c, (ruta, que) in enumerate((("fgng/real.ppm", "fotograma de verdad"), ("fgng/generado.ppm", "generado, FGNG tal cual"), ("campo2atajo16/generado.ppm", "generado, FGNG optimizado"))):
            hoja.paste(Image.open(f"{t}/{ruta}").crop(recorte).resize((W, H), Image.LANCZOS), (c * (W + 10), y + CAB))
            d.text((c * (W + 10) + 6, y + 8), f"{titulo}: {que}", fill="black", font=letra(26))
hoja.save(sys.argv[1])
