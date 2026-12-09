"""tools/mapas.py: de teselas del PC a la carpeta MAP de la tarjeta.

    python3 -m unittest tests/test_mapas.py
"""
import importlib.util
import sqlite3
import tempfile
import unittest
from io import BytesIO
from pathlib import Path

from PIL import Image

RAIZ = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("mapas", RAIZ / "tools" / "mapas.py")
mapas = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mapas)


def png(color, size=256):
    b = BytesIO()
    Image.new("RGB", (size, size), color).save(b, "PNG")
    return b.getvalue()


def carpeta_de_teselas(base, teselas):
    for (z, x, y), datos in teselas.items():
        p = base / str(z) / str(x) / f"{y}.png"
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(datos)


class TestMapas(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def jpg(self, z, x, y):
        return self.dir / "sd" / "MAP" / str(z) / str(x) / f"{y}.jpg"

    def test_carpeta_xyz_a_jpg_baseline(self):
        carpeta_de_teselas(self.dir / "in", {(15, 16046, 12355): png((200, 10, 10)),
                                             (15, 16047, 12355): png((10, 200, 10)),
                                             (14, 8023, 6177): png((10, 10, 200))})
        n = mapas.convertir(self.dir / "in", self.dir / "sd")
        self.assertEqual(n, 3)
        im = Image.open(self.jpg(15, 16046, 12355))
        self.assertEqual(im.format, "JPEG")
        self.assertEqual(im.size, (256, 256))
        self.assertEqual(im.mode, "RGB")
        self.assertNotIn("progressive", im.info)      # TJpgDec no lee JPG progresivos
        self.assertNotIn("progression", im.info)
        r, g, b = im.getpixel((128, 128))
        self.assertGreater(r, 150)

    def test_info_con_zooms_y_centro(self):
        carpeta_de_teselas(self.dir / "in", {(15, 16046, 12355): png("white"), (16, 32092, 24710): png("white")})
        mapas.convertir(self.dir / "in", self.dir / "sd")
        info = (self.dir / "sd" / "MAP" / "info.txt").read_text()
        self.assertIn("zooms=15,16", info)
        centro = [float(v) for v in info.split("centro=")[1].split()[0].split(",")]
        self.assertAlmostEqual(centro[0], 40.41, delta=0.02)
        self.assertAlmostEqual(centro[1], -3.70, delta=0.02)

    def test_teselas_retina_de_512_se_reducen(self):
        carpeta_de_teselas(self.dir / "in", {(15, 1, 2): png("white", 512)})
        mapas.convertir(self.dir / "in", self.dir / "sd")
        self.assertEqual(Image.open(self.jpg(15, 1, 2)).size, (256, 256))

    def test_mbtiles_le_da_la_vuelta_a_las_filas(self):
        db = self.dir / "mapa.mbtiles"
        con = sqlite3.connect(db)
        con.execute("CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB)")
        con.execute("INSERT INTO tiles VALUES (3, 4, 1, ?)", (png("white"),))   # TMS: fila 1 = y 6
        con.commit()
        con.close()
        self.assertEqual(mapas.convertir(db, self.dir / "sd"), 1)
        self.assertTrue(self.jpg(3, 4, 6).exists())

    def test_mbtiles_vectorial_avisa(self):
        db = self.dir / "vector.mbtiles"
        con = sqlite3.connect(db)
        con.execute("CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB)")
        con.execute("INSERT INTO tiles VALUES (3, 4, 1, ?)", (b"\x1f\x8b\x08\x00vector",))
        con.commit()
        con.close()
        with self.assertRaises(mapas.MapaError) as e:
            mapas.convertir(db, self.dir / "sd")
        self.assertIn("vectorial", str(e.exception))

    def test_filtro_de_zooms(self):
        carpeta_de_teselas(self.dir / "in", {(12, 1, 1): png("white"), (15, 1, 1): png("white"), (18, 1, 1): png("white")})
        self.assertEqual(mapas.convertir(self.dir / "in", self.dir / "sd", zooms=(13, 16)), 1)
        self.assertTrue(self.jpg(15, 1, 1).exists())


if __name__ == "__main__":
    unittest.main()
