"""Comprobaciones del plan de la placa perforada.

Cada cable del plan tiene que unir exactamente lo que dice gps_prueba/pins.h, sin cortos
entre redes distintas y sin usar agujeros que no existen o que se recortan.

    python3 -m unittest placa/test_plan.py
"""
import re
import unittest
from pathlib import Path

import plan

PINS_H = Path(__file__).resolve().parent.parent / "gps_prueba" / "pins.h"


def pins_h():
    """Constantes PIN_* de pins.h -> número de GPIO."""
    text = PINS_H.read_text()
    return {name: int(val) for name, val in re.findall(r"(PIN_[A-Z_]+)\s*=\s*(\d+)", text)}


class TestAgujeros(unittest.TestCase):
    def test_todos_los_agujeros_usados_existen_y_no_se_recortan(self):
        for h in plan.used_holes():
            self.assertTrue(plan.valid_hole(h), f"{h} no existe en una placa de 14 x 39")
            self.assertNotIn(h, plan.NOTCHES, f"{h} cae en una esquina que se recorta")

    def test_ningun_agujero_tiene_dos_patas(self):
        seen = {}
        for part, pins in plan.part_pins().items():
            for h in pins:
                self.assertNotIn(h, seen, f"{h}: pata de {part} y de {seen.get(h)}")
                seen[h] = part

    def test_cada_agujero_recibe_una_sola_cosa(self):
        # En un agujero entra una pata o un cable, no dos cosas. Los dos cables de 3,3 V del GPS
        # (blanco y naranja) van trenzados y cuentan como uno.
        dueños = {}
        for part, pins in plan.part_pins().items():
            for h in pins:
                dueños.setdefault(h, set()).add(f"pata de {part}")
        for a, b, net, _ in plan.WIRES:
            dueños.setdefault(a, set()).add(f"cable {a}-{b}")
            dueños.setdefault(b, set()).add(f"cable {a}-{b}")
        for part, pin, h, _ in plan.OFFBOARD:
            dueños.setdefault(h, set()).add(f"cable de {part}")
        for h, quien in dueños.items():
            self.assertEqual(len(quien), 1, f"{h} recibe {sorted(quien)}")

    def test_ningun_cable_acaba_debajo_de_un_boton(self):
        # Los botones van levantados 1,5 mm: debajo solo caben puentes planos, no puntas de cable.
        for a, b, _, _ in plan.WIRES:
            for h in (a, b):
                x, y = plan.xy(h)
                for n in plan.BUTTONS:
                    cx, cy = plan.button_center(n)
                    self.assertFalse(abs(x - cx) < 6.0 and abs(y - cy) < 6.0,
                                     f"el cable {a}-{b} acaba en {h}, debajo del botón {n}")

    def test_los_cables_de_delante_no_entran_en_la_tira_de_la_pantalla(self):
        # Las patas de la pantalla se sueldan por detrás; cada cable entra por el agujero de
        # debajo y por detrás se une a su pata con una gota de estaño.
        tira = set(plan.DISPLAY_PINS)
        for a, b, _, _ in plan.WIRES:
            self.assertFalse({a, b} & tira, f"el cable {a}-{b} usa un agujero de la pantalla")
        for a, b, _, _ in plan.BACK_BRIDGES:
            self.assertTrue({a, b} & tira, f"el puente de detrás {a}-{b} no toca la pantalla")

    def test_las_entradas_de_atras_estan_fuera_del_esp32(self):
        # Los cables que vienen de detrás pasan por agujeros a los que no tapa el ESP32.
        x0, x1 = plan.ESP32_X
        for h in plan.offboard_holes():
            x, _ = plan.xy(h)
            self.assertTrue(x < x0 - 0.9 or x > x1 + 0.9, f"{h} queda debajo del ESP32")


class TestConexiones(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.p = pins_h()
        cls.net = staticmethod(plan.connectivity())

    def same(self, a, b):
        self.assertEqual(self.net(a), self.net(b), f"{a} y {b} deberían estar unidos")

    def gpio(self, const):
        return f"esp32:D{self.p[const]}"

    def test_pantalla(self):
        self.same("pantalla:SCL", self.gpio("PIN_SPI_SCK"))
        self.same("pantalla:SDA", self.gpio("PIN_SPI_MOSI"))
        self.same("pantalla:CS", self.gpio("PIN_TFT_CS"))
        self.same("pantalla:DC", self.gpio("PIN_TFT_DC"))
        self.same("pantalla:RST", self.gpio("PIN_TFT_RST"))
        self.same("pantalla:VCC", "esp32:3V3")
        self.same("pantalla:GND", "esp32:GND")

    def test_lector_sd(self):
        self.same("sd:CLK", self.gpio("PIN_SPI_SCK"))
        self.same("sd:MOSI", self.gpio("PIN_SPI_MOSI"))
        self.same("sd:MISO", self.gpio("PIN_SPI_MISO"))
        self.same("sd:CS", self.gpio("PIN_SD_CS"))
        self.same("sd:3V3", "esp32:3V3")
        self.same("sd:GND", "esp32:GND")

    def test_gps(self):
        # Comprobado en la protoboard: los datos del L76K salen por TX_GPS (pin 5).
        self.same("gps:TX_GPS", self.gpio("PIN_GPS_RX"))
        self.same("gps:RX_GPS", self.gpio("PIN_GPS_TX"))
        self.same("gps:VDD_3V3", "esp32:3V3")
        self.same("gps:Ve_3V3", "esp32:3V3")
        self.same("gps:GND", "esp32:GND")

    def test_botones(self):
        for name, const in (("+", "PIN_BTN_ZOOM_IN"), ("-", "PIN_BTN_ZOOM_OUT"),
                            ("OK", "PIN_BTN_OK"), ("<", "PIN_BTN_BACK")):
            self.same(f"boton{name}:señal", self.gpio(const))
            self.same(f"boton{name}:GND", "esp32:GND")

    def test_alimentacion_y_bateria(self):
        self.same("mt3608:OUT+", "esp32:VIN")
        self.same("mt3608:OUT-", "esp32:GND")
        self.same("divisor:medio", self.gpio("PIN_BATTERY"))

    def test_no_hay_cortos(self):
        p = self.p
        distintas = ["esp32:3V3", "esp32:GND", "esp32:VIN"] + [
            f"esp32:D{p[c]}" for c in ("PIN_SPI_SCK", "PIN_SPI_MOSI", "PIN_SPI_MISO", "PIN_TFT_CS",
                                       "PIN_TFT_DC", "PIN_TFT_RST", "PIN_SD_CS", "PIN_GPS_RX",
                                       "PIN_GPS_TX", "PIN_BTN_ZOOM_IN", "PIN_BTN_ZOOM_OUT",
                                       "PIN_BTN_OK", "PIN_BTN_BACK", "PIN_BATTERY")]
        redes = [self.net(n) for n in distintas]
        for i, a in enumerate(distintas):
            for j in range(i + 1, len(distintas)):
                self.assertNotEqual(redes[i], redes[j], f"corto entre {a} y {distintas[j]}")


class TestGeometria(unittest.TestCase):
    def test_botones_no_se_pisan_entre_si(self):
        cs = [plan.button_center(n) for n in plan.BUTTONS]
        for i in range(len(cs)):
            for j in range(i + 1, len(cs)):
                dx, dy = abs(cs[i][0] - cs[j][0]), abs(cs[i][1] - cs[j][1])
                self.assertTrue(dx >= 12.5 or dy >= 12.5, "dos botones se tocan")

    def test_botones_por_debajo_de_la_pantalla(self):
        for n in plan.BUTTONS:
            _, cy = plan.button_center(n)
            self.assertLess(cy + 6.0, plan.DISPLAY_PCB_Y[0], f"el botón {n} queda debajo de la pantalla")

    def test_la_bateria_cabe_detras_sin_tocar_el_esp32_ni_las_gotas(self):
        # Detrás de la placa, la batería va encima del ESP32 (más arriba en y) y por debajo de
        # las gotas de estaño de la pantalla (filas 38-39).
        bx, by = plan.BATTERY_ZONE["x"], plan.BATTERY_ZONE["y"]
        self.assertGreater(by[0], plan.ESP32_Y[1] + 0.3)
        gotas = min(plan.xy(a)[1] for a, _, _, _ in plan.BACK_BRIDGES) - 0.9
        self.assertLess(by[1] + 0.4, gotas)
        self.assertGreaterEqual(by[1] - by[0], 39.9 + 0.4)      # 803040 medida: 39,9 x 29,2 x 8,1
        self.assertGreaterEqual(bx[1] - bx[0], 29.2)
        for h in plan.offboard_holes():                          # las colas entran por fuera de ella
            x, y = plan.xy(h)
            self.assertFalse(bx[0] - 0.9 < x < bx[1] + 0.9 and by[0] - 0.9 < y < by[1] + 0.9, h)

    def test_usb_del_esp32_llega_al_borde(self):
        # Con los pines en las filas 4-18, el USB-C queda a ras del borde de abajo de la cavidad.
        self.assertLess(plan.ESP32_Y[0], 0.5)


def _on_board(x, y):
    b = plan.BOARD
    if not (b["x0"] + 0.2 < x < b["x1"] - 0.2 and b["y0"] + 0.2 < y < b["y1"] - 0.2):
        return False
    corte_y = plan.xy("A3")[1] + plan.PITCH / 2
    if y < corte_y and (x < plan.xy("B3")[0] + plan.PITCH / 2 or x > plan.xy("N3")[0] - plan.PITCH / 2):
        return False
    return True


def _puntos(ruta, paso=0.1):
    for (x0, y0), (x1, y1) in zip(ruta, ruta[1:]):
        n = max(1, int(max(abs(x1 - x0), abs(y1 - y0)) / paso))
        for i in range(n + 1):
            yield x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n


class TestRutas(unittest.TestCase):
    def test_cada_cable_tiene_ruta_de_punta_a_punta(self):
        for a, b, _, _ in plan.WIRES:
            ruta = plan.route(a, b)
            self.assertEqual(ruta[0], plan.xy(a))
            self.assertEqual(ruta[-1], plan.xy(b))
            for (x0, y0), (x1, y1) in zip(ruta, ruta[1:]):
                self.assertTrue(x0 == x1 or y0 == y1, f"{a}-{b}: tramo en diagonal")

    def test_ningun_cable_pasa_por_debajo_de_un_boton(self):
        mitad = plan.BUTTON_BODY / 2 - 0.25
        for a, b, _, _ in plan.WIRES:
            for x, y in _puntos(plan.route(a, b)):
                for n in plan.BUTTONS:
                    cx, cy = plan.button_center(n)
                    self.assertFalse(abs(x - cx) < mitad and abs(y - cy) < mitad,
                                     f"el cable {a}-{b} pasa por debajo del botón {n} en ({x:.1f}, {y:.1f})")

    def test_los_cables_no_se_salen_de_la_placa(self):
        for a, b, _, _ in plan.WIRES:
            for x, y in _puntos(plan.route(a, b)):
                self.assertTrue(_on_board(x, y), f"el cable {a}-{b} se sale en ({x:.1f}, {y:.1f})")

    def test_los_puentes_no_se_salen_de_la_placa(self):
        for a, b, _, _ in plan.BRIDGES:
            for h in plan.run(a, b):
                self.assertTrue(_on_board(*plan.xy(h)), f"el puente {a}-{b} pasa por {h}, que se recorta")


class TestPasos(unittest.TestCase):
    def test_cada_puente_cable_y_entrada_sale_en_algun_paso(self):
        en_pasos = set()
        for paso in plan.STEPS:
            en_pasos |= {tuple(x) for x in paso.get("bridges", [])}
            en_pasos |= {tuple(x) for x in paso.get("wires", [])}
            en_pasos |= {tuple(x) for x in paso.get("offboard", [])}
        for a, b, _, _ in plan.BRIDGES + plan.BACK_BRIDGES:
            self.assertIn((a, b), en_pasos, f"el puente {a}-{b} no sale en ningún paso")
        for a, b, _, _ in plan.WIRES:
            self.assertIn((a, b), en_pasos, f"el cable {a}-{b} no sale en ningún paso")
        for part, pin, _, _ in plan.OFFBOARD:
            self.assertIn((part, pin), en_pasos, f"{part}:{pin} no sale en ningún paso")

    def test_los_pasos_solo_nombran_cosas_del_plan(self):
        puentes = {(a, b) for a, b, _, _ in plan.BRIDGES + plan.BACK_BRIDGES}
        cables = {(a, b) for a, b, _, _ in plan.WIRES}
        fuera = {(p, n) for p, n, _, _ in plan.OFFBOARD}
        for paso in plan.STEPS:
            for x in paso.get("bridges", []):
                self.assertIn(tuple(x), puentes, f"{paso['title']}: puente {x} no existe")
            for x in paso.get("wires", []):
                self.assertIn(tuple(x), cables, f"{paso['title']}: cable {x} no existe")
            for x in paso.get("offboard", []):
                self.assertIn(tuple(x), fuera, f"{paso['title']}: {x} no existe")

    def test_gnd_y_señal_de_cada_boton_en_lados_distintos(self):
        # Las patas 0-2 (izquierda) van unidas por dentro, y las 1-3 (derecha) también.
        for n in plan.BUTTONS:
            self.assertNotEqual(plan.BUTTON_GND[n] % 2, plan.BUTTON_SIG[n] % 2, n)


class TestPasosPequenos(unittest.TestCase):
    """La guía 3D va de una en una: cada puente, cada cable, cada módulo."""

    @classmethod
    def setUpClass(cls):
        cls.m = plan.micro_pasos()

    def test_cada_puente_y_cable_tiene_su_paso(self):
        puentes = [tuple(x["a_b"]) for x in self.m if x["tipo"] == "puente"]
        cables = [tuple(x["a_b"]) for x in self.m if x["tipo"] == "cable"]
        self.assertEqual(sorted(puentes), sorted((a, b) for a, b, _, _ in plan.BRIDGES))
        self.assertEqual(sorted(cables), sorted((a, b) for a, b, _, _ in plan.WIRES))

    def test_cada_cable_de_fuera_sale_una_vez(self):
        vistos = [tuple(c) for x in self.m for c in x.get("fuera", [])]
        self.assertEqual(sorted(vistos), sorted((p, n) for p, n, _, _ in plan.OFFBOARD))

    def test_las_gotas_de_la_pantalla_salen(self):
        gotas = [tuple(g) for x in self.m for g in x.get("gotas", [])]
        self.assertEqual(sorted(gotas), sorted((a, b) for a, b, _, _ in plan.BACK_BRIDGES))

    def test_siguen_el_orden_de_los_pasos_grandes(self):
        grupos = [x["grupo"] for x in self.m]
        self.assertEqual(grupos, sorted(grupos))
        self.assertEqual(set(grupos), set(range(len(plan.STEPS))))

    def test_todos_tienen_titulo_texto_cara_y_agujeros_buenos(self):
        for x in self.m:
            with self.subTest(x["titulo"]):
                self.assertTrue(x["titulo"] and x["texto"])
                self.assertIn(x["cara"], ("delante", "detrás"))
                for h in x["agujeros"]:
                    self.assertTrue(plan.valid_hole(h), h)
                for h in x["soldar"]:
                    self.assertIn(h, x["agujeros"])

    def test_largos_para_cortar(self):
        for x in self.m:
            if x["tipo"] == "cable":
                ruta = plan.route(*x["a_b"])
                largo = sum(abs(p[0] - q[0]) + abs(p[1] - q[1]) for p, q in zip(ruta, ruta[1:]))
                self.assertGreaterEqual(x["corta_mm"], largo + 8, x["titulo"])
                self.assertEqual(x["corta_mm"] % 5, 0)
            if x["tipo"] == "puente":
                a, b = x["a_b"]
                (xa, ya), (xb, yb) = plan.xy(a), plan.xy(b)
                self.assertGreaterEqual(x["corta_mm"], abs(xa - xb) + abs(ya - yb) + 4)

    def test_cada_tecnica_se_explica_la_primera_vez(self):
        primeros = {}
        for x in self.m:
            primeros.setdefault(x["tipo"], x)
        for tipo in ("puente", "cable", "fuera", "gotas"):
            self.assertTrue(primeros[tipo].get("truco"), tipo)

    def test_una_cosa_por_paso(self):
        self.assertGreaterEqual(len(self.m), 45)


class TestAlimentacion(unittest.TestCase):
    """La batería, el cargador, el interruptor y el divisor no van en la placa, pero se montan igual."""

    @classmethod
    def setUpClass(cls):
        cls.m = plan.micro_pasos()
        cls.t = [x["titulo"] for x in cls.m]

    def i(self, texto):
        return next(k for k, t in enumerate(self.t) if texto in t)

    def test_cada_cable_de_la_alimentacion_sale_en_un_paso(self):
        vistos = [tuple(c) for x in self.m for c in x.get("energia", [])]
        self.assertEqual(sorted(vistos), sorted((a, b) for a, b, _, _ in plan.POWER))

    def test_orden_bateria_interruptor_ajuste_y_placa(self):
        self.assertLess(self.i("Batería"), self.i("Interruptor"))
        self.assertLess(self.i("Interruptor"), self.i("Ajusta el MT3608"))
        self.assertLess(self.i("Ajusta el MT3608"), self.i("Cables del elevador"))
        self.assertLess(self.i("Cables del elevador"), self.i("Divisor"))

    def test_interruptor_centro_y_un_lado_el_otro_libre(self):
        patas = {p for a, b, _, _ in plan.POWER for p in (a, b) if p.startswith("interruptor:")}
        self.assertEqual(patas, {"interruptor:centro", "interruptor:lado"})

    def test_el_divisor_va_despues_del_interruptor(self):
        # Si colgara antes del interruptor, gastaría batería con el GPS apagado.
        net = plan.connectivity()
        r1 = next(a for a, b, _, _ in plan.POWER if b == "divisor:R1")
        self.assertEqual(net(r1), net("interruptor:lado"))
        self.assertNotEqual(net(r1), net("interruptor:centro"))

    def test_la_alimentacion_va_unida_como_toca(self):
        net = plan.connectivity()
        self.assertEqual(net("bateria:+"), net("tp4056:B+"))
        self.assertEqual(net("tp4056:OUT+"), net("interruptor:centro"))
        self.assertNotEqual(net("interruptor:centro"), net("interruptor:lado"))  # el interruptor corta
        self.assertEqual(net("interruptor:lado"), net("mt3608:VIN+"))
        self.assertEqual(net("tp4056:OUT-"), net("esp32:GND"))
        self.assertEqual(net("divisor:medio"), net("esp32:D35"))


class TestVeredictosAlimentacion(unittest.TestCase):
    """Lo decidido: el TP4056 se queda y con 1000 mAh su carga de 1 A vale tal cual."""

    @classmethod
    def setUpClass(cls):
        cls.m = plan.micro_pasos()

    def paso(self, texto):
        return next(x for x in self.m if texto in x["titulo"])

    def test_la_carga_del_tp4056_no_pasa_de_1C(self):
        self.assertEqual(plan.BATERIA_MAH, 1000)
        self.assertLessEqual(plan.CARGA_TP4056_MA, plan.BATERIA_MAH)

    def test_el_paso_de_la_bateria_dice_que_no_hay_que_cambiar_nada(self):
        t = self.paso("Batería al cargador")["texto"]
        self.assertIn("1000 mAh", t)
        self.assertIn("1 A", t)

    def test_repaso_al_final_de_la_alimentacion(self):
        titulos = [x["titulo"] for x in self.m]
        k = titulos.index("Así queda la alimentación")
        self.assertEqual(self.m[k]["tipo"], "repaso")
        self.assertEqual(titulos[k - 1], "Cable del divisor a N14")
        self.assertEqual(self.m[k]["grupo"], self.paso("Batería al cargador")["grupo"])
        self.assertIn("truco", self.m[k])  # cómo se carga: por el USB-C del TP4056

    def test_cada_modulo_de_la_alimentacion_tiene_su_papel(self):
        self.assertEqual(set(plan.PAPEL), {"bateria", "tp4056", "interruptor", "mt3608", "divisor"})
        self.assertEqual(plan.to_json()["papel"], plan.PAPEL)


if __name__ == "__main__":
    unittest.main()
