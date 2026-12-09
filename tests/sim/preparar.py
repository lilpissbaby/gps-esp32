"""Prepara la tarjeta SD del simulador y pasa sus capturas a PNG.

    python3 preparar.py sd <carpeta>          tarjeta con un mapa inventado, rutas y puntos
    python3 preparar.py png <carpeta>         capturas .ppm -> .png
    python3 preparar.py comprobar <carpeta>   los GPX que dejó el firmware son XML válidos

El mapa es inventado (un parque con un lago, calles y avenidas) y se convierte con el
tools/mapas.py de verdad, así que también prueba ese camino.
"""
import math
import shutil
import struct
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

RAIZ = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(RAIZ / "tools"))
import mapas  # noqa: E402

LAT0, LON0 = 40.4153, -3.6845   # centro del mapa inventado (coincide con sim.cpp)
ZOOMS = (14, 15, 16)
TIERRA = 111195.0


def a_grados(x, y):
    """Metros al este y al norte del centro -> lat, lon."""
    return LAT0 + y / TIERRA, LON0 + x / (TIERRA * math.cos(math.radians(LAT0)))


def a_pixel(lat, lon, z):
    n = 256 * 2 ** z
    s = math.sin(math.radians(lat))
    return (lon + 180) / 360 * n, (0.5 - math.log((1 + s) / (1 - s)) / (4 * math.pi)) * n


def lago(t):
    return -80 + 150 * math.cos(t), 60 + 90 * math.sin(t)


def camino(t):  # el paseo alrededor del lago (lo recorre el simulador)
    return -80 + 200 * math.cos(t), 60 + 130 * math.sin(t)


def dibujar_tesela(z, tx, ty):
    im = Image.new("RGB", (256, 256), (242, 239, 233))
    d = ImageDraw.Draw(im)
    mpp = 156543.03392 * math.cos(math.radians(LAT0)) / 2 ** z

    def p(x, y):
        gx, gy = a_pixel(*a_grados(x, y), z)
        return gx - tx * 256, gy - ty * 256

    def w(m):  # anchura en píxeles de algo de m metros
        return max(1, round(m / mpp))

    # Manzanas y calles en cuadrícula, fuera del parque
    for i in range(-14, 15):
        for j in range(-14, 15):
            x0, y0 = i * 120 + 10, j * 120 + 10
            if -460 < x0 < 360 and -330 < y0 < 400:
                continue
            d.rectangle([p(x0, y0 + 100), p(x0 + 100, y0)], fill=(222, 217, 210))
    d.polygon([p(-420, -270), p(330, -270), p(330, 380), p(-420, 380)], fill=(198, 226, 178))
    d.polygon([p(*lago(k / 40 * 2 * math.pi)) for k in range(40)], fill=(168, 205, 236), outline=(120, 170, 215))
    paseo = [p(*camino(k / 60 * 2 * math.pi)) for k in range(61)]
    d.line(paseo, fill=(233, 220, 190), width=w(6))
    d.line([p(-80, -270), p(-80, -70)], fill=(233, 220, 190), width=w(5))       # entrada del sur
    d.line([p(-80, 190), p(-80, 260)], fill=(233, 220, 190), width=w(5))        # al mirador
    d.ellipse([p(-95, 275), p(-65, 245)], fill=(214, 196, 160))                 # mirador
    for k in (-1, 1):  # avenidas
        d.line([p(-3000, -320), p(3000, -320)], fill=(200, 190, 170), width=w(16) + 2)
        d.line([p(420, -3000), p(420, 3000)], fill=(200, 190, 170), width=w(16) + 2)
    d.line([p(-3000, -320), p(3000, -320)], fill=(252, 214, 140), width=w(16))
    d.line([p(420, -3000), p(420, 3000)], fill=(252, 214, 140), width=w(16))
    if z >= 15:
        f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 11 if z == 15 else 13)
        for (x, y), t in (((-80, 60), "Lago"), ((-330, 330), "Parque del Lago"), ((700, -312), "Avenida Mayor")):
            px, py = p(x, y)
            d.text((px, py), t, fill=(70, 90, 110), font=f, anchor="mm")
    return im


def hacer_sd(dest):
    dest = Path(dest)
    if dest.exists():
        shutil.rmtree(dest)
    with tempfile.TemporaryDirectory() as tmp:
        tiles = Path(tmp)
        for z in ZOOMS:
            gx0, gy0 = a_pixel(*a_grados(-1300, 1300), z)
            gx1, gy1 = a_pixel(*a_grados(1300, -1300), z)
            for tx in range(int(gx0 // 256), int(gx1 // 256) + 1):
                for ty in range(int(gy0 // 256), int(gy1 // 256) + 1):
                    f = tiles / str(z) / str(tx) / f"{ty}.png"
                    f.parent.mkdir(parents=True, exist_ok=True)
                    dibujar_tesela(z, tx, ty).save(f)
        n = mapas.convertir(tiles, dest)
    for jpg in (dest / "MAP").rglob("*.jpg"):   # píxeles en crudo para el LovyanGFX de mentira
        im = Image.open(jpg).convert("RGB")
        raw = bytearray(struct.pack("<HH", *im.size))
        for r, g, b in (im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata()):
            raw += struct.pack("<H", ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
        Path(str(jpg) + ".rgb565").write_bytes(raw)
    rutas = dest / "GPS" / "RUTAS"
    rutas.mkdir(parents=True)
    pts = "".join('<trkpt lat="%.6f" lon="%.6f"></trkpt>' % a_grados(*camino(k / 50 * 2 * math.pi - math.pi / 2))
                  for k in range(51))
    (rutas / "Vuelta al lago.gpx").write_text(
        f'<?xml version="1.0"?><gpx version="1.1"><trk><name>Vuelta al lago</name><trkseg>{pts}</trkseg></trk></gpx>')
    rte = "".join('<rtept lat="%.6f" lon="%.6f"/>' % a_grados(x, y) for x, y in ((-80, -270), (-80, -70), (120, 60), (-80, 190), (-80, 260)))
    (rutas / "Subida al mirador.gpx").write_text(f'<?xml version="1.0"?><gpx version="1.1"><rte>{rte}</rte></gpx>')
    fuente, mirador = a_grados(*camino(0.4)), a_grados(-80, 260)
    (dest / "GPS" / "puntos.gpx").write_text(
        '<?xml version="1.0" encoding="UTF-8"?>\n<gpx version="1.1" creator="GPS ESP32">\n'
        f'<wpt lat="{fuente[0]:.6f}" lon="{fuente[1]:.6f}"><name>Fuente</name></wpt>\n'
        f'<wpt lat="{mirador[0]:.6f}" lon="{mirador[1]:.6f}"><name>Mirador</name></wpt>\n</gpx>\n')
    print(f"Tarjeta del simulador: {n} teselas en {dest}")


def a_png(carpeta):
    for ppm in sorted(Path(carpeta).glob("*.ppm")):
        Image.open(ppm).save(ppm.with_suffix(".png"))
        ppm.unlink()


def comprobar(carpeta):
    malos = 0
    for gpx in sorted(Path(carpeta).rglob("*.gpx")):
        try:
            ET.parse(gpx)
        except ET.ParseError as e:
            print(f"GPX roto: {gpx}: {e}")
            malos += 1
    print("GPX válidos" if not malos else f"{malos} GPX rotos")
    return malos


if __name__ == "__main__":
    orden, carpeta = sys.argv[1], sys.argv[2]
    if orden == "sd":
        hacer_sd(carpeta)
    elif orden == "png":
        a_png(carpeta)
    elif orden == "comprobar":
        sys.exit(1 if comprobar(carpeta) else 0)
