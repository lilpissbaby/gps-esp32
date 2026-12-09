"""Prepara los mapas para la tarjeta del GPS.

Coge teselas de mapa que ya tienes en el PC y las deja como las lee el GPS:
MAP/<zoom>/<x>/<y>.jpg, en JPG normal (no progresivo) de 256 x 256, más MAP/info.txt con los
zooms y el centro.

    python3 tools/mapas.py ENTRADA SALIDA [--zooms 12-16] [--calidad 82] [--tms]

ENTRADA  carpeta de teselas zoom/x/y.png (o .jpg/.webp), o un archivo .mbtiles
SALIDA   raíz de la tarjeta microSD (o una carpeta que luego copias a la tarjeta)
--tms    si la carpeta numera las filas al revés (formato TMS)

Las teselas se dibujan en tu PC a partir de los datos de OpenStreetMap (Maperitive o QGIS),
no se descargan de sus servidores. Los pasos están en tools/MAPAS.md.
"""
import argparse
import math
import sqlite3
import sys
from io import BytesIO
from pathlib import Path

from PIL import Image

EXTENSIONES = (".png", ".jpg", ".jpeg", ".webp")


class MapaError(Exception):
    pass


def _a_jpg(datos, destino, calidad):
    try:
        im = Image.open(BytesIO(datos) if isinstance(datos, bytes) else datos)
        im.load()
    except Exception as e:  # noqa: BLE001
        raise MapaError(f"no es una imagen: {e}") from e
    if im.mode in ("RGBA", "LA", "P"):
        im = im.convert("RGBA")
        fondo = Image.new("RGB", im.size, (255, 255, 255))
        fondo.paste(im, mask=im.split()[-1])
        im = fondo
    else:
        im = im.convert("RGB")
    if im.size != (256, 256):
        im = im.resize((256, 256), Image.LANCZOS)
    destino.parent.mkdir(parents=True, exist_ok=True)
    # JPG normal (baseline): el decodificador del ESP32 no lee los progresivos.
    im.save(destino, "JPEG", quality=calidad, optimize=True, progressive=False, subsampling="4:2:0")


def _de_carpeta(entrada, tms):
    for zdir in sorted(entrada.iterdir()):
        if not (zdir.is_dir() and zdir.name.isdigit()):
            continue
        z = int(zdir.name)
        for xdir in zdir.iterdir():
            if not (xdir.is_dir() and xdir.name.isdigit()):
                continue
            for f in xdir.iterdir():
                if f.suffix.lower() in EXTENSIONES and f.stem.isdigit():
                    y = int(f.stem)
                    if tms:
                        y = (1 << z) - 1 - y
                    yield z, int(xdir.name), y, f


def _de_mbtiles(entrada):
    con = sqlite3.connect(entrada)
    try:
        for z, x, fila, datos in con.execute("SELECT zoom_level, tile_column, tile_row, tile_data FROM tiles"):
            if datos[:2] == b"\x1f\x8b" or datos[:1] == b"\x1a":
                raise MapaError("este .mbtiles es vectorial (pbf): hay que dibujarlo antes como imagen "
                                "(por ejemplo con QGIS > Generar teselas XYZ)")
            yield z, x, (1 << z) - 1 - fila, bytes(datos)
    finally:
        con.close()


def _lat(y, z):
    return math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * y / (1 << z)))))


def _lon(x, z):
    return x / (1 << z) * 360.0 - 180.0


def convertir(entrada, salida, zooms=None, calidad=82, tms=False, avance=None):
    """Convierte las teselas y devuelve cuántas ha escrito."""
    entrada, salida = Path(entrada), Path(salida)
    if not entrada.exists():
        raise MapaError(f"no existe {entrada}")
    origen = _de_mbtiles(entrada) if entrada.is_file() else _de_carpeta(entrada, tms)
    mapa = salida / "MAP"
    hechos, limites = 0, {}
    for z, x, y, datos in origen:
        if zooms and not (zooms[0] <= z <= zooms[1]):
            continue
        _a_jpg(datos, mapa / str(z) / str(x) / f"{y}.jpg", calidad)
        x0, x1, y0, y1 = limites.get(z, (x, x, y, y))
        limites[z] = (min(x0, x), max(x1, x), min(y0, y), max(y1, y))
        hechos += 1
        if avance and hechos % 200 == 0:
            avance(hechos)
    if hechos:
        zmax = max(limites)
        x0, x1, y0, y1 = limites[zmax]
        centro = (_lat((y0 + y1 + 1) / 2, zmax), _lon((x0 + x1 + 1) / 2, zmax))
        norte, sur = _lat(y0, zmax), _lat(y1 + 1, zmax)
        oeste, este = _lon(x0, zmax), _lon(x1 + 1, zmax)
        (mapa / "info.txt").write_text(
            "# Mapas del GPS (los escribe tools/mapas.py)\n"
            f"zooms={','.join(str(z) for z in sorted(limites))}\n"
            f"centro={centro[0]:.6f},{centro[1]:.6f}\n"
            f"limites={sur:.6f},{oeste:.6f},{norte:.6f},{este:.6f}\n")
    return hechos


def main(argv=None):
    p = argparse.ArgumentParser(description="Prepara las teselas de mapa para la tarjeta del GPS.")
    p.add_argument("entrada", help="carpeta zoom/x/y.png o archivo .mbtiles")
    p.add_argument("salida", help="raíz de la tarjeta microSD (se crea MAP dentro)")
    p.add_argument("--zooms", help="por ejemplo 12-16", default=None)
    p.add_argument("--calidad", type=int, default=82, help="calidad JPG (60-95)")
    p.add_argument("--tms", action="store_true", help="la carpeta numera las filas al revés")
    a = p.parse_args(argv)
    zooms = None
    if a.zooms:
        lo, _, hi = a.zooms.partition("-")
        zooms = (int(lo), int(hi or lo))
    try:
        n = convertir(a.entrada, a.salida, zooms, a.calidad, a.tms,
                      avance=lambda k: print(f"  {k} teselas...", flush=True))
    except MapaError as e:
        print(f"Error: {e}", file=sys.stderr)
        return 1
    if not n:
        print("No he encontrado teselas. ¿La carpeta tiene la forma zoom/x/y.png?", file=sys.stderr)
        return 1
    tam = sum(f.stat().st_size for f in (Path(a.salida) / "MAP").rglob("*.jpg")) / 1e6
    print(f"Listo: {n} teselas, {tam:.1f} MB en {Path(a.salida) / 'MAP'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
