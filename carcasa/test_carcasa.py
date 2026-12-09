"""Pruebas de las carcasas v2 (L76K): encaje de las piezas, unión y tornillos robustos.

    python3 -m unittest carcasa/test_carcasa.py
"""
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "placa"))

import carcasa as cz  # noqa: E402
import plan  # noqa: E402

BUILT = {}


def setUpModule():
    for v in cz.VARIANTS:
        BUILT[v.name] = (v, *cz.build(v))


def vol(m):
    return 0.0 if m.is_empty() else m.volume()


def ring(cx, cy, z0, z1, r0, r1):
    return cz.cyl_z(cx, cy, z0, z1, r1) - cz.cyl_z(cx, cy, z0 - 1, z1 + 1, r0)


class TestSaleDelPlan(unittest.TestCase):
    def test_botones_donde_dice_la_placa(self):
        for n in plan.BUTTONS:
            bx, by = cz.BUTTONS[n]
            px, py = plan.button_center(n)
            self.assertAlmostEqual(bx, px, places=3, msg=n)
            self.assertAlmostEqual(by, py, places=3, msg=n)

    def test_ventana_sobre_la_zona_activa_de_la_pantalla(self):
        self.assertAlmostEqual(cz.WINDOW["cy"], plan.WINDOW_CY, places=3)
        self.assertGreaterEqual(cz.WINDOW["w"], 30.6 + 0.8)     # ST7789 de 2": 30,6 x 40,8 mm activos
        self.assertGreaterEqual(cz.WINDOW["h"], 40.8 + 0.8)

    def test_bateria_y_placa_del_plan(self):
        c = cz.components()
        bb = c["batería 803040"].bounding_box()
        self.assertAlmostEqual(bb[0], plan.BATTERY_ZONE["x"][0], places=3)
        self.assertAlmostEqual(bb[4], plan.BATTERY_ZONE["y"][1], places=3)
        bb = c["placa perforada"].bounding_box()
        self.assertAlmostEqual(bb[0], plan.BOARD["x0"], places=3)
        self.assertAlmostEqual(bb[4], plan.BOARD["y1"], places=3)


class TestEncaje(unittest.TestCase):
    def test_ninguna_pieza_choca_con_la_carcasa(self):
        for name, (v, front, back, caps) in BUILT.items():
            with self.subTest(name):
                self.assertEqual(cz.check_fit(v, front, back), [])

    def test_las_piezas_no_chocan_entre_si(self):
        comps = list(cz.components().items())
        for i, (a, ma) in enumerate(comps):
            for b, mb in comps[i + 1:]:
                if {a, b} <= cz.TOUCHING.get(a, set()) | {a} or {a, b} <= cz.TOUCHING.get(b, set()) | {b}:
                    continue
                self.assertLess(vol(ma ^ mb), 0.05, f"{a} choca con {b}")

    def test_capuchones_sin_rozar_el_frontal(self):
        for name, (v, front, back, caps) in BUILT.items():
            for cap in caps:
                with self.subTest(name):
                    self.assertLess(vol(cap ^ front), 0.01)

    def test_conectores_y_ranuras_accesibles(self):
        for name, (v, front, back, caps) in BUILT.items():
            case = front + back
            for port, path in cz.port_paths(v).items():
                with self.subTest(f"{name}: {port}"):
                    self.assertLess(vol(path ^ case), 0.01, f"{port} tapado")

    def test_ventana_despejada(self):
        W = cz.WINDOW
        for name, (v, front, back, caps) in BUILT.items():
            active = cz.box(-15.3, 15.3, W["cy"] - 20.4, W["cy"] + 20.4, cz.ZF - 0.5, cz.ZF + 20)
            with self.subTest(name):
                self.assertLess(vol(active ^ front), 0.01)


class TestSujecion(unittest.TestCase):
    def test_el_marco_aprieta_el_cristal(self):
        for name, (v, front, back, caps) in BUILT.items():
            with self.subTest(name):
                bb = cz.display_frame().bounding_box()
                self.assertLess(abs(bb[2] - cz.GLASS_Z1), 0.25)       # toca el cristal por delante

    def test_los_postes_de_la_tapa_sujetan_la_placa_por_detras(self):
        comps = cz.components()
        for (x, y, r, part) in cz.POSTS:
            with self.subTest(part):
                top = cz.post(x, y, r, part).bounding_box()[5]
                self.assertLess(abs(top - comps[part].bounding_box()[2]), 0.25)
                hit = cz.cyl_z(x, y, top - 0.1, top + 0.4, r * 0.8) ^ comps[part]
                self.assertGreater(vol(hit), 0.05, f"el poste no queda debajo de {part}")
        self.assertGreaterEqual(len(cz.POSTS), 3)


class TestRobustez(unittest.TestCase):
    def test_cada_pieza_sale_de_una_vez(self):
        # Una pestaña partida en trozos o un tetón suelto saldrían como islas separadas.
        for name, (v, front, back, caps) in BUILT.items():
            for part, m in (("frente", front), ("tapa", back)):
                with self.subTest(f"{name} {part}"):
                    self.assertEqual(len(m.decompose()), 1)

    def test_frente_y_tapa_no_se_solapan(self):
        for name, (v, front, back, caps) in BUILT.items():
            with self.subTest(name):
                self.assertLess(vol(front ^ back), 0.01)

    def test_union_a_media_madera_dentro_de_la_pared(self):
        # En la franja de la unión, la mitad interior de la pared es del frente y la exterior de
        # la tapa; por encima todo es frente y por debajo todo es tapa.
        S, L = cz.SPLIT_Z, cz.LAP_H
        for name, (v, front, back, caps) in BUILT.items():
            w = v.wall
            for y in (25.0, 85.0, 100.0):   # lejos de las ranuras y las estrías
                inner_x = -cz.CAV_W / 2 - w * 0.25
                outer_x = -cz.CAV_W / 2 - w * 0.8
                probe = lambda x, z: cz.box(x - 0.1, x + 0.1, y - 0.1, y + 0.1, z - 0.1, z + 0.1)
                with self.subTest(f"{name} y={y}"):
                    self.assertGreater(vol(probe(inner_x, S - L / 2) ^ front), 0.007)
                    self.assertGreater(vol(probe(outer_x, S - L / 2) ^ back), 0.007)
                    self.assertGreater(vol(probe(outer_x, S + 1.0) ^ front), 0.007)
                    self.assertGreater(vol(probe(inner_x, S - L - 1.0) ^ back), 0.007)

    def test_la_union_no_mete_pestañas_en_la_cavidad(self):
        # La pestaña vieja (1,2 mm hacia dentro) se rompía; ahora nada de la unión entra en el hueco.
        S, L = cz.SPLIT_Z, cz.LAP_H
        for name, (v, front, back, caps) in BUILT.items():
            strip = (cz.cavity(v) - cz.grown(v, -1.5)) ^ cz.box(-30, 30, 20, 95, S - L - 0.5, S + 0.5)
            with self.subTest(name):
                self.assertLess(vol(strip ^ (front + back)), 0.01)

    def test_mitades_de_la_union_con_grosor(self):
        for v in cz.VARIANTS:
            lengua = v.wall / 2
            borde = v.wall / 2 - cz.LAP_GAP
            with self.subTest(v.name):
                self.assertGreaterEqual(lengua, 1.4)
                self.assertGreaterEqual(borde, 1.2)

    def test_tetones_macizos_alrededor_del_tornillo(self):
        S = cz.SPLIT_Z
        for name, (v, front, back, caps) in BUILT.items():
            for bx, by in cz.BOSSES:
                with self.subTest(f"{name} ({bx}, {by})"):
                    # 1,2 mm de plástico alrededor del agujero piloto, 9 mm de rosca
                    r = ring(bx, by, S + 0.3, S + 9.0, cz.PILOT_R + 0.05, cz.PILOT_R + 1.2)
                    self.assertLess(vol(r - front), 0.01)
                    r = ring(bx, by, 0.3, S - 0.3, cz.CLEAR_R + 0.05, cz.CLEAR_R + 1.0)
                    self.assertLess(vol(r - back), 0.01)

    def test_el_tornillo_tiene_camino(self):
        S = cz.SPLIT_Z
        for name, (v, front, back, caps) in BUILT.items():
            for bx, by in cz.BOSSES:
                with self.subTest(f"{name} ({bx}, {by})"):
                    self.assertLess(vol(cz.cyl_z(bx, by, -v.wall - 1, S, cz.CLEAR_R - 0.05) ^ back), 0.01)
                    self.assertLess(vol(cz.cyl_z(bx, by, S, S + 9.0, cz.PILOT_R - 0.05) ^ front), 0.01)


if __name__ == "__main__":
    unittest.main()
