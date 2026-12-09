"""Las fuentes de la pantalla traen los caracteres del español.

    python3 -m unittest tests/test_fuentes.py
"""
import re
import unittest
from pathlib import Path

HEADER = Path(__file__).resolve().parent.parent / "gps" / "fuentes.h"
NECESARIOS = "áéíóúÁÉÍÓÚñÑüÜ¿¡°ºª·×" + "0123456789AaZz"


def fuentes():
    text = HEADER.read_text(encoding="utf-8")
    out = {}
    for name, body in re.findall(r"const FUENTE_GLIFO (\w+)_glifos\[\] PROGMEM = \{(.*?)\};", text, re.S):
        out[name] = [tuple(int(v) for v in g.split(",")) for g in re.findall(r"\{([-\d, ]+)\}", body)]
    return text, out


class TestFuentes(unittest.TestCase):
    def test_tres_fuentes_de_0x20_a_0xff(self):
        text, f = fuentes()
        self.assertEqual(sorted(f), ["gra", "med", "peq"])
        for name, glifos in f.items():
            self.assertEqual(len(glifos), 0xFF - 0x20 + 1, name)
            self.assertIn(f"{name}_glifos, 0x20, 0xFF,", text.replace("(FUENTE_GLIFO*)", ""))

    def test_los_caracteres_del_espanol_tienen_dibujo(self):
        _, f = fuentes()
        for name, glifos in f.items():
            for ch in NECESARIOS:
                off, w, h, adv, dx, dy = glifos[ord(ch) - 0x20]
                with self.subTest(f"{name} {ch}"):
                    self.assertGreater(w * h, 0)
                    self.assertGreater(adv, 0)

    def test_los_bits_cuadran_con_los_glifos(self):
        text, f = fuentes()
        for name, glifos in f.items():
            bits = re.search(rf"const uint8_t {name}_bits\[\] PROGMEM = \{{(.*?)\}};", text, re.S).group(1)
            n = len(re.findall(r"0x[0-9A-F]{2}", bits))
            last = max(glifos, key=lambda g: g[0])
            self.assertEqual(n, last[0] + (last[1] * last[2] + 7) // 8, name)


if __name__ == "__main__":
    unittest.main()
