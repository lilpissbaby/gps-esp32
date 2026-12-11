"""Plan de la placa perforada del GPS: dónde va cada pieza y cada cable, agujero a agujero.

Es la fuente única: de aquí salen el esquema interactivo (build_html.py) y la posición de
los botones, la pantalla y el ESP32 en la carcasa (carcasa/carcasa.py).

Agujeros: columna A-N (de izquierda a derecha mirando la placa POR DELANTE, por la cara de
la pantalla) y fila 1-39 (de abajo arriba). Coordenadas en mm, las de la carcasa: x = 0 en
el centro de la columna H, y = 0 en el fondo de la cavidad.
"""

COLS = "ABCDEFGHIJKLMN"
NROWS = 39
PITCH = 2.54
Y_ROW1 = 2.27                      # centro de la fila 1
BOARD = dict(x0=-19.52, x1=16.98, y0=1.0, y1=100.51)   # borde de la placa (14 x 39 agujeros)

# Esquinas que se recortan para dejar sitio a las torretas de los tornillos.
NOTCHES = {f"{c}{r}" for c in "AB" for r in (1, 2, 3)} | {f"N{r}" for r in (1, 2, 3)}


def xy(hole):
    c = COLS.index(hole[0])
    r = int(hole[1:])
    return ((c - 7) * PITCH, Y_ROW1 + (r - 1) * PITCH)


def valid_hole(hole):
    return (len(hole) >= 2 and hole[0] in COLS and hole[1:].isdigit()
            and 1 <= int(hole[1:]) <= NROWS)


def run(a, b):
    """Agujeros de una fila o columna recta entre a y b, ambos incluidos."""
    ca, ra, cb, rb = COLS.index(a[0]), int(a[1:]), COLS.index(b[0]), int(b[1:])
    if ra == rb:
        step = 1 if cb >= ca else -1
        return [f"{COLS[c]}{ra}" for c in range(ca, cb + step, step)]
    if ca == cb:
        step = 1 if rb >= ra else -1
        return [f"{a[0]}{r}" for r in range(ra, rb + step, step)]
    raise ValueError(f"{a}-{b} no es una línea recta")


# ---------------------------------------------------------------- ESP32 (va DETRÁS)
# Detrás de la placa, con el USB-C hacia abajo y el chip mirando hacia la tapa. Visto por
# delante (a través de la placa) se ve por debajo: la fila 3V3...D23 queda a la izquierda
# (columna C) y la fila VIN...EN a la derecha (columna M).
ESP32_FIRST_ROW = 4
ESP32_LEFT = ["3V3", "GND", "D15", "D2", "D4", "D16", "D17", "D5", "D18", "D19",
              "D21", "RX0", "TX0", "D22", "D23"]          # columna C, filas 4 -> 18
ESP32_RIGHT = ["VIN", "GND", "D13", "D12", "D14", "D27", "D26", "D25", "D33", "D32",
               "D35", "D34", "VN", "VP", "EN"]            # columna M, filas 4 -> 18
ESP32_LABEL = {"D16": "D16 (RX2)", "D17": "D17 (TX2)"}
ESP32_X = (-14.25, 14.25)                                  # placa de 28,5 mm, centrada
ESP32_Y = (xy("C4")[1] - 10.2, xy("C4")[1] - 10.2 + 53.5)  # 53,5 mm con el USB-C; pin de abajo a 10,2


def esp32_pins():
    pins = {}
    for i, name in enumerate(ESP32_LEFT):
        pins[f"C{ESP32_FIRST_ROW + i}"] = name
    for i, name in enumerate(ESP32_RIGHT):
        pins[f"M{ESP32_FIRST_ROW + i}"] = name
    return pins


# Hueco de la batería 803040 (39,9 x 29,2 x 8,1 mm) detrás de la placa, entre el ESP32 y las
# gotas de estaño de la pantalla. La carcasa lo lee de aquí.
BATTERY_ZONE = dict(x=(-14.6, 14.6), y=(53.8, 94.3))

# ---------------------------------------------------------------- pantalla (va DELANTE)
# Tira de 7 pines arriba. Por detrás pone CS DC RST SDA SCL VCC GND; por delante, al revés.
# Las patas se sueldan por detrás. Cada cable entra por el agujero de justo debajo (fila 38)
# y por detrás se une a su pata con una gota de estaño (BACK_BRIDGES).
DISPLAY_PINS = {"E39": "GND", "F39": "VCC", "G39": "SCL", "H39": "SDA",
                "I39": "RST", "J39": "DC", "K39": "CS"}
DISPLAY_PCB = dict(w=37.0, h=63.0)
DISPLAY_PCB_Y = (xy("E39")[1] + 2.75 - DISPLAY_PCB["h"], xy("E39")[1] + 2.75)
DISPLAY_GLASS_Y = (DISPLAY_PCB_Y[0] + 5.6, DISPLAY_PCB_Y[1] - 5.6)
WINDOW_CY = (DISPLAY_GLASS_Y[0] + DISPLAY_GLASS_Y[1]) / 2 + 1.5   # zona activa, algo más arriba

# ---------------------------------------------------------------- botones de 12 x 12 (DELANTE)
# Patas en una rejilla de 5,08 x 12,7 mm; las dos de cada lado (separadas 12,7 mm) van unidas
# por dentro, así que GND y señal van en lados distintos. Levantados 1,5 mm para no pisar las
# soldaduras del ESP32 que quedan debajo. Patas: [abajo-izq, abajo-dcha, arriba-izq, arriba-dcha].
BUTTONS = {"+": "D9", "-": "J9", "OK": "D3", "<": "J3"}   # pata de abajo-izquierda
# GND en la pata de abajo que da al pasillo central; señal en la de arriba del otro lado.
BUTTON_GND = {"OK": 1, "<": 0, "+": 1, "-": 0}            # índice de la pata que va a GND
BUTTON_SIG = {"OK": 2, "<": 3, "+": 2, "-": 3}            # índice de la pata de señal
BUTTON_RAISE = 1.5
BUTTON_BODY = 12.0


def button_legs(name):
    c0, r0 = COLS.index(BUTTONS[name][0]), int(BUTTONS[name][1:])
    return [f"{COLS[c0]}{r0}", f"{COLS[c0 + 2]}{r0}", f"{COLS[c0]}{r0 + 5}", f"{COLS[c0 + 2]}{r0 + 5}"]


def button_center(name):
    x0, y0 = xy(button_legs(name)[0])
    return (x0 + PITCH, y0 + 2.5 * PITCH)


def button_pins(name):
    legs = button_legs(name)
    pins = {h: "libre" for h in legs}
    pins[legs[BUTTON_GND[name]]] = "GND"
    pins[legs[BUTTON_SIG[name]]] = "señal"
    return pins


# ---------------------------------------------------------------- cables
# Por delante: puentes de hilo desnudo pegados a la placa (en línea recta) y cables finos con
# funda (de un agujero a otro, por donde quepan). Por detrás solo las gotas de la pantalla.
BRIDGES = [  # (desde, hasta, red, para qué)
    # izquierda: entradas de la SD, el GPS y la pantalla hasta las patas del ESP32
    ("A4", "C4", "3V3", "Entrada de 3,3 V (SD y GPS) al 3V3 del ESP32"),
    ("A5", "C5", "GND", "Entrada de GND (SD y GPS) al GND del ESP32"),
    ("B6", "C6", "D15", "CS de la pantalla a D15"),
    ("B7", "C7", "D2", "DC de la pantalla a D2"),
    ("B8", "C8", "D4", "RST de la pantalla a D4"),
    ("A9", "C9", "D16", "Datos del GPS a D16 (RX2)"),
    ("A10", "C10", "D17", "D17 (TX2) al GPS"),
    ("A11", "C11", "D5", "CS de la SD a D5"),
    ("A12", "C12", "D18", "Reloj SPI (SD y pantalla) a D18"),
    ("A13", "C13", "D19", "MISO de la SD a D19"),
    ("A18", "C18", "D23", "MOSI SPI (SD y pantalla) a D23"),
    # derecha: alimentación, batería y botones
    ("N4", "M4", "VIN", "5 V del MT3608 a VIN"),
    ("N5", "M5", "GND", "GND del MT3608 al GND del ESP32"),
    ("N9", "M9", "D27", "Botón OK a D27"),
    ("N10", "M10", "D26", "Botón − a D26"),
    ("N11", "M11", "D25", "Botón + a D25"),
    ("N12", "M12", "D33", "Botón ← a D33"),
    ("N14", "M14", "D35", "Medida de la batería a D35"),
    # debajo del botón OK (van planos; el botón queda 1,5 mm por encima)
    ("C5", "H5", "GND", "GND del ESP32 al pasillo central"),
    ("C2", "C4", "3V3", "3,3 V hacia abajo"),
    ("C2", "E2", "3V3", "3,3 V para la pantalla"),
    # GND de los botones: una «I» de hilo desnudo en el pasillo central
    ("H3", "H10", "GND", "GND por el pasillo entre los botones"),
    ("F3", "J3", "GND", "GND de los botones OK y ←"),
    ("F9", "J9", "GND", "GND de los botones + y −"),
    # patas de señal de los botones al agujero de al lado, donde entra su cable
    ("D8", "E8", "D27", "Señal del botón OK"),
    ("K8", "L8", "D33", "Señal del botón ←"),
    ("D14", "E14", "D25", "Señal del botón +"),
    ("K14", "L14", "D26", "Señal del botón −"),
]

BACK_BRIDGES = [  # gotas de estaño por detrás: cable (fila 38) con su pata de la pantalla (fila 39)
    (f"{c}38", f"{c}39", DISPLAY_PINS[f"{c}39"], f"{DISPLAY_PINS[f'{c}39']} de la pantalla")
    for c in "EFGHIJK"
]

WIRES = [  # (desde, hasta, red, para qué)
    ("E8", "N9", "D27", "Botón OK a D27"),
    ("K8", "N12", "D33", "Botón ← a D33"),
    ("E14", "N11", "D25", "Botón + a D25"),
    ("K14", "N10", "D26", "Botón − a D26"),
    ("E38", "H10", "GND", "GND de la pantalla"),
    ("F38", "E2", "3V3", "VCC de la pantalla"),
    ("G38", "B12", "D18", "SCL de la pantalla a D18"),
    ("H38", "B18", "D23", "SDA de la pantalla a D23"),
    ("I38", "B8", "D4", "RST de la pantalla a D4"),
    ("J38", "B7", "D2", "DC de la pantalla a D2"),
    ("K38", "B6", "D15", "CS de la pantalla a D15"),
]

# Por dónde va cada cable: (x de bajada, y del tramo horizontal) en mm. Los de la pantalla bajan
# por la izquierda (por fuera, entre A y B, o entre B y C) o por el pasillo central; los de los
# botones pasan entre las dos filas de botones o por encima, y bajan por la derecha.
_LEFT = {  # cable de la pantalla -> (carril x, y del tramo de arriba)
    "K38": (-19.2, 91.6), "J38": (-18.9, 92.2), "I38": (-16.7, 92.8),
    "G38": (-16.3, 94.0), "H38": (-14.1, 93.4),
}


def route(a, b):
    """Recorrido de un cable con tramos horizontales y verticales, en mm."""
    pa, pb = xy(a), xy(b)
    if a in _LEFT:
        lane, yh = _LEFT[a]
        return [pa, (pa[0], yh), (lane, yh), (lane, pb[1]), pb]
    special = {
        ("E38", "H10"): [(pa[0], 94.6), (-0.8, 94.6), (-0.8, pb[1])],
        ("F38", "E2"): [(pa[0], 95.2), (0.9, 95.2), (0.9, 3.4), (pb[0], 3.4)],
        ("E8", "N9"): [(pa[0], 21.6), (pb[0], 21.6)],
        ("K8", "N12"): [(pa[0], 21.0), (16.2, 21.0), (16.2, pb[1])],
        ("K14", "N10"): [(pa[0], 36.3), (14.1, 36.3), (14.1, pb[1])],
        ("E14", "N11"): [(pa[0], 36.9), (14.5, 36.9), (14.5, pb[1])],
    }
    return [pa, *special[(a, b)], pb]


# Por detrás: cables de las piezas que no van en la placa. Entran por estos agujeros (fuera
# del ESP32) y se sueldan por delante, junto a su puente.
OFFBOARD = [  # (pieza, pata, agujero, color del cable o nota)
    ("sd", "3V3", "A4", ""), ("sd", "GND", "A5", ""), ("sd", "CS", "A11", ""),
    ("sd", "CLK", "A12", ""), ("sd", "MISO", "A13", ""), ("sd", "MOSI", "A18", ""),
    ("gps", "VDD_3V3", "B4", "blanco"), ("gps", "Ve_3V3", "B4", "naranja"),
    ("gps", "GND", "B5", "marrón"), ("gps", "TX_GPS", "A9", "azul"),
    ("gps", "RX_GPS", "A10", "verde"),
    ("mt3608", "OUT+", "N4", ""), ("mt3608", "OUT-", "N5", ""),
    ("divisor", "medio", "N14", "punto medio de las dos resistencias"),
]


# La alimentación, fuera de la placa: batería → cargador TP4056 → interruptor → MT3608 (5 V).
# El interruptor de 3 patas: la del centro es la común y se une con una de los lados según
# dónde esté la palanca; se usa el centro y un lado, y el otro lado se queda libre (apagado).
# El divisor son dos resistencias de 100 kΩ: R1 desde la entrada del MT3608 (después del
# interruptor) y R2 desde su GND. Sus otras dos patas se unen: el punto medio va a N14.
BATERIA_MAH = 1000      # la 803040 de mupsim
CARGA_TP4056_MA = 1000  # lo que trae de fábrica (resistencia R_PROG de 1,2 kΩ): 1C para esta batería, vale
# Para qué sirve cada módulo de fuera (sale en el repaso de la guía 3D).
PAPEL = {
    "bateria": "1000 mAh",
    "tp4056": "carga por USB-C y protege",
    "interruptor": "corta el +",
    "mt3608": "sube a 5 V",
    "divisor": "mide la batería",
}
POWER = [  # (desde, hasta, color del cable, para qué)
    ("bateria:+", "tp4056:B+", "rojo", "Batería al cargador"),
    ("bateria:-", "tp4056:B-", "negro", "Batería al cargador"),
    ("tp4056:OUT+", "interruptor:centro", "rojo", "Salida del cargador al interruptor"),
    ("interruptor:lado", "mt3608:VIN+", "rojo", "Del interruptor al elevador"),
    ("tp4056:OUT-", "mt3608:VIN-", "negro", "GND del cargador al elevador"),
    ("mt3608:VIN+", "divisor:R1", "", "R1 (100 kΩ) desde la batería ya pasada por el interruptor"),
    ("mt3608:VIN-", "divisor:R2", "", "R2 (100 kΩ) a GND"),
]


def part_pins():
    parts = {"esp32": esp32_pins(), "pantalla": dict(DISPLAY_PINS)}
    for name in BUTTONS:
        parts[f"boton{name}"] = button_pins(name)
    return parts


def offboard_holes():
    return sorted({h for _, _, h, _ in OFFBOARD})


def used_holes():
    holes = set()
    for pins in part_pins().values():
        holes |= set(pins)
    for a, b, _, _ in BRIDGES + BACK_BRIDGES:
        holes |= set(run(a, b))
    for a, b, _, _ in WIRES:
        holes |= {a, b}
    holes |= set(offboard_holes())
    return holes


def connectivity():
    """Devuelve una función que da la red de un agujero o de «pieza:pata»."""
    parent = {}

    def find(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def union(a, b):
        parent[find(a)] = find(b)

    for part, pins in part_pins().items():
        for hole, pin in pins.items():
            if pin != "libre":
                union(f"{part}:{pin}", hole)
    esp = esp32_pins()
    union(*[h for h, n in esp.items() if n == "GND"])      # los dos GND del ESP32 van unidos
    for name in BUTTONS:                                    # cada botón une sus patas por lados
        legs = button_legs(name)
        union(legs[0], legs[2])
        union(legs[1], legs[3])
    for a, b, _, _ in BRIDGES + BACK_BRIDGES:
        holes = run(a, b)
        for h in holes[1:]:
            union(holes[0], h)
    for a, b, _, _ in WIRES:
        union(a, b)
    for part, pin, hole, _ in OFFBOARD:
        union(f"{part}:{pin}", hole)
    for a, b, _, _ in POWER:
        if not b.startswith("divisor:"):  # las resistencias no unen sus dos patas
            union(a, b)
    union("mt3608:VIN-", "mt3608:OUT-")  # el MT3608 tiene un solo GND
    return find


# ---------------------------------------------------------------- orden de soldadura
def _b(*keys):
    return [list(k) for k in keys]


STEPS = [
    dict(title="Prepara la placa", side="delante",
         text="Corta la placa a 14 × 39 agujeros (A-N, 1-39). Recorta las esquinas de abajo: "
              "A1-B3 a la izquierda y N1-N3 a la derecha; ahí van los tornillos. Pruébala en la "
              "carcasa antes de soldar nada.", holes=sorted(NOTCHES)),
    dict(title="ESP32 por detrás", side="detrás",
         text="Mete el ESP32 por detrás, con el USB-C hacia abajo y el chip mirando hacia ti "
              "(hacia la tapa). Sus patas entran por las columnas C y M, filas 4 a 18. Suelda las "
              "30 patas por delante y córtalas a ras: los botones van encima.",
         holes=sorted(esp32_pins())),
    dict(title="Puentes de la izquierda", side="delante",
         text="Hilo desnudo (vale una pata de resistencia sobrante), bien pegado a la placa y "
              "soldado en cada agujero por el que pasa. Son las entradas de la SD, el GPS y la "
              "pantalla hasta las patas del ESP32.",
         bridges=_b(("A4", "C4"), ("A5", "C5"), ("B6", "C6"), ("B7", "C7"), ("B8", "C8"),
                    ("A9", "C9"), ("A10", "C10"), ("A11", "C11"), ("A12", "C12"),
                    ("A13", "C13"), ("A18", "C18"))),
    dict(title="Puentes de la derecha", side="delante",
         text="Igual, en la columna N: la alimentación (N4 y N5), la medida de la batería (N14) "
              "y los cuatro botones (N9-N12).",
         bridges=_b(("N4", "M4"), ("N5", "M5"), ("N9", "M9"), ("N10", "M10"), ("N11", "M11"),
                    ("N12", "M12"), ("N14", "M14"))),
    dict(title="GND y 3,3 V de abajo", side="delante",
         text="Antes de los botones, porque C5-H5 queda debajo del botón OK: muy plano. La «I» "
              "de GND sube por el pasillo central (H3-H10). El 3,3 V baja por C2-C4 y llega a E2, "
              "donde se conectará la pantalla.",
         bridges=_b(("C5", "H5"), ("C2", "C4"), ("C2", "E2"), ("H3", "H10"))),
    dict(title="Botones", side="delante",
         text="Pon debajo una tira de cartón de 1,5 mm para que queden levantados, encájalos (las "
              "patas separadas 12,7 mm van en vertical) y suelda las 16 patas. Después, los "
              "puentes cortos: GND en las patas que dan al pasillo y cada pata de señal con el "
              "agujero de al lado.",
         bridges=_b(("F3", "J3"), ("F9", "J9"), ("D8", "E8"), ("K8", "L8"), ("D14", "E14"),
                    ("K14", "L14")),
         holes=sorted(h for n in BUTTONS for h in button_legs(n))),
    dict(title="Cables de los botones", side="delante",
         text="Cable fino con funda. Pasan entre las dos filas de botones o por encima de los de "
              "arriba, y bajan por la derecha; ninguno por debajo de un botón.",
         wires=_b(("E8", "N9"), ("K8", "N12"), ("E14", "N11"), ("K14", "N10"))),
    dict(title="Cables de la pantalla", side="delante",
         text="Antes de poner la pantalla. Cada cable sale de la fila 38 (justo debajo de la tira "
              "de la pantalla): cinco bajan por la izquierda y GND y VCC por el pasillo central. "
              "Suelda el extremo de abajo y deja que el de la fila 38 asome por detrás.",
         wires=_b(("E38", "H10"), ("F38", "E2"), ("G38", "B12"), ("H38", "B18"), ("I38", "B8"),
                  ("J38", "B7"), ("K38", "B6"))),
    dict(title="Colas para la SD y el GPS", side="detrás",
         text="Antes de la pantalla, porque A18 queda debajo de ella. Mete los cables por detrás, "
              "suéldalos por delante junto a su puente y deja 5-6 cm de cola. Los dos de 3,3 V del "
              "GPS (blanco y naranja) van trenzados en B4.",
         offboard=_b(("sd", "3V3"), ("sd", "GND"), ("sd", "CS"), ("sd", "CLK"), ("sd", "MISO"),
                     ("sd", "MOSI"), ("gps", "VDD_3V3"), ("gps", "Ve_3V3"), ("gps", "GND"),
                     ("gps", "TX_GPS"), ("gps", "RX_GPS"))),
    dict(title="Pantalla", side="detrás",
         text="Mete la tira de la pantalla en E39-K39 desde delante. Por detrás, une cada pata con "
              "el cable que asoma justo debajo con una gota de estaño, y corta todo a ras: ahí "
              "detrás va la batería.",
         bridges=[[a, b] for a, b, _, _ in BACK_BRIDGES], holes=sorted(DISPLAY_PINS)),
    dict(title="Comprueba con el polímetro", side="delante",
         text="Sin nada enchufado, en modo continuidad: 3V3 (C4) con GND (C5) no debe pitar, ni "
              "VIN (M4) con GND. Cada botón: pita entre su cable y GND solo al pulsarlo.",
         holes=["C4", "C5", "M4", "M5"]),
    dict(title="Batería, interruptor y MT3608", side="detrás",
         text="Batería (1000 mAh) → TP4056 (B+ y B−) → OUT+ a la pata del centro del interruptor → "
              "una pata de un lado a VIN+ del MT3608; OUT− del TP4056 directo a VIN−. Ajusta el MT3608 "
              "a 5,0 V antes de unirlo a la placa; luego OUT+ a N4 y OUT− a N5. El divisor: 100 kΩ de "
              "VIN+ al punto medio y 100 kΩ del punto medio a VIN−; el punto medio, con funda, a N14.",
         offboard=_b(("mt3608", "OUT+"), ("mt3608", "OUT-"), ("divisor", "medio"))),
    dict(title="Primera prueba", side="delante",
         text="Primero solo por USB, con la batería desconectada. Abre el Monitor Serie con "
              "gps_prueba: el informe de conexiones tiene que salir todo bien.", holes=[]),
]


def nets():
    """Nombre de la red de cada agujero usado («3V3», «GND», «D18»...)."""
    find = connectivity()
    names = {}
    for hole, pin in esp32_pins().items():
        names.setdefault(find(hole), "5V (VIN)" if pin == "VIN" else pin)
    return {h: names.get(find(h), "") for h in used_holes()}


def to_json():
    def seg(items, n=4):
        return [dict(zip(("a", "b", "net", "why"), it[:n])) for it in items]

    parts = []
    for part, pins in part_pins().items():
        for hole, pin in pins.items():
            label = ESP32_LABEL.get(pin, pin) if part == "esp32" else pin
            parts.append(dict(part=part, pin=label, hole=hole))
    return dict(
        cols=COLS, rows=NROWS, pitch=PITCH, y_row1=Y_ROW1, board=BOARD, notches=sorted(NOTCHES),
        esp32=dict(x=ESP32_X, y=ESP32_Y), battery=BATTERY_ZONE,
        display=dict(y=DISPLAY_PCB_Y, w=DISPLAY_PCB["w"], glass_y=DISPLAY_GLASS_Y),
        buttons=[dict(name=n, center=button_center(n), size=BUTTON_BODY, legs=button_legs(n),
                      gnd=button_legs(n)[BUTTON_GND[n]], sig=button_legs(n)[BUTTON_SIG[n]])
                 for n in BUTTONS],
        parts=parts, bridges=seg(BRIDGES), back_bridges=seg(BACK_BRIDGES),
        wires=[dict(a=a, b=b, net=n, why=w, route=route(a, b)) for a, b, n, w in WIRES],
        offboard=[dict(part=p, pin=n, hole=h, note=c) for p, n, h, c in OFFBOARD],
        nets=nets(), steps=STEPS, micro=micro_pasos(), nombre_red=NOMBRE_RED,
        power=[dict(a=a, b=b, color=c, why=w) for a, b, c, w in POWER], papel=PAPEL,
    )


if __name__ == "__main__":
    import json
    from pathlib import Path
    out = Path(__file__).with_name("placa.json")
    out.write_text(json.dumps(to_json(), ensure_ascii=False, indent=1))
    print(f"{out.name}: {len(used_holes())} agujeros, {len(BRIDGES)} puentes, {len(WIRES)} cables")


# ---------------------------------------------------------------- pasos pequeños (guía 3D)
NOMBRE_RED = {
    "3V3": "3,3 V", "GND": "GND (tierra)", "5V (VIN)": "5 V", "D35": "medida de la batería",
    "D16": "datos del GPS", "D17": "órdenes al GPS", "D18": "reloj SPI", "D23": "datos SPI (MOSI)",
    "D19": "datos de la SD (MISO)", "D5": "CS de la SD", "D15": "CS de la pantalla",
    "D2": "DC de la pantalla", "D4": "RST de la pantalla", "D27": "botón OK", "D26": "botón −",
    "D25": "botón +", "D33": "botón ←",
}

CAMINO = {  # por dónde va cada cable, en palabras
    ("E8", "N9"): "pasa entre las dos filas de botones y llega a la columna N",
    ("K8", "N12"): "pasa entre las dos filas de botones, sale por el borde derecho y sube hasta N12",
    ("E14", "N11"): "pasa por encima de los botones de arriba y baja por la derecha hasta N11",
    ("K14", "N10"): "pasa por encima de los botones de arriba y baja por la derecha hasta N10",
    ("E38", "H10"): "baja por el pasillo del centro, entre los botones",
    ("F38", "E2"): "baja por el pasillo del centro hasta abajo del todo y gira a la izquierda",
}
PIEZA = {"sd": "lector microSD", "gps": "GPS L76K", "mt3608": "elevador MT3608", "divisor": "divisor de la batería"}

TRUCOS = {
    "patas": "Apoya la punta del soldador a la vez en la pata y en el borde del agujero, cuenta dos "
             "segundos y acerca el estaño: tiene que correr y quedar un cono brillante. Retira primero "
             "el estaño y luego el soldador.",
    "puente": "Mete una punta del hilo en el primer agujero para que no se escape (o sujétalo con cinta "
              "de carrocero). Suelda primero los dos extremos y luego los del medio.",
    "cable": "Antes de meterlo, dobla el cable con la forma del camino. Mejor que sobre un poco a que "
             "falte: lo que sobra se queda recogido debajo de la pantalla.",
    "fuera": "Estos cables entran por detrás (la cara del ESP32) y se sueldan por delante, encima del "
             "puente que ya hay en ese agujero.",
    "gotas": "Calienta los dos agujeros a la vez y añade estaño hasta que la gota los una. Si no se "
             "juntan, suelda encima un trocito de pata de resistencia.",
    "botones": "Pon la tira de cartón debajo antes de soldar: los botones tienen que quedar levantados "
               "1,5 mm para no tocar las soldaduras del ESP32.",
    "energia": "Pon antes una gotita de estaño en la punta del cable y otra en la pata del módulo: luego "
               "basta con juntarlas y tocarlas un segundo con el soldador.",
    "repaso": "Para cargar, enchufa el USB-C del TP4056, no el del ESP32 (ese no carga la batería). "
              "Luz roja: cargando; azul o verde: cargada (hora y media, más o menos, desde vacía). Mientras carga "
              "se calienta un poco: es normal.",
}


def _lista(holes):
    if len(holes) <= 4:
        return ", ".join(holes[:-1]) + " y " + holes[-1] if len(holes) > 1 else holes[0]
    return f"de {holes[0]} a {holes[-1]} ({len(holes)} agujeros)"


def _orden(holes):
    """Por columna y luego por fila (C4, C5... C18, M4...), no por orden alfabético."""
    return sorted(holes, key=lambda h: (COLS.index(h[0]), int(h[1:])))


def _redondear(mm):
    return int(-(-mm // 5) * 5)


def _largo_ruta(a, b):
    r = route(a, b)
    return sum(abs(p[0] - q[0]) + abs(p[1] - q[1]) for p, q in zip(r, r[1:]))


def micro_pasos():
    """La soldadura dividida en pasos de una sola cosa, en el orden de STEPS."""
    esp = esp32_pins()
    out = []

    def paso(grupo, tipo, titulo, texto, cara, agujeros=(), soldar=(), **extra):
        d = dict(grupo=grupo, tipo=tipo, titulo=titulo, texto=texto, cara=cara,
                 agujeros=list(agujeros), soldar=list(soldar), **extra)
        if tipo in TRUCOS and not any(x["tipo"] == tipo for x in out):
            d["truco"] = TRUCOS[tipo]
        out.append(d)

    def puente(g, a, b, net, why):
        hs = run(a, b)
        (xa, ya), (xb, yb) = xy(a), xy(b)
        corta = _redondear(abs(xa - xb) + abs(ya - yb) + 6)
        pata = [h for h in hs if h in esp]
        texto = f"Corta {corta} mm de hilo desnudo, túmbalo sobre {_lista(hs)} y suelda en cada agujero. {why}."
        if pata:
            texto += f" En {_lista(pata)} ya asoma una pata del ESP32: el hilo se suelda a ella."
        paso(g, "puente", f"Puente {a}–{b}", texto, "delante", hs, hs, a_b=[a, b], red=net, corta_mm=corta)

    def cable(g, a, b, net, why):
        corta = _redondear((_largo_ruta(a, b) + 8) * 1.15)
        pantalla = a.endswith("38")
        camino = CAMINO.get((a, b), "baja por el borde izquierdo de la placa")
        if pantalla:
            texto = (f"Corta {corta} mm de cable fino y pela 3 mm de cada punta. Mete una punta en {a}, "
                     f"justo debajo de la tira de la pantalla, y déjala asomar por detrás: esa se suelda "
                     f"luego. El cable {camino} y la otra punta va en {b}: suéldala por delante. {why}.")
            soldar = [b]
        else:
            texto = (f"Corta {corta} mm de cable fino y pela 3 mm de cada punta. Una punta va en {a} y la "
                     f"otra en {b}; el cable {camino}. Suelda las dos por delante. {why}.")
            soldar = [a, b]
        paso(g, "cable", f"Cable {a} → {b}", texto, "delante", [a, b], soldar, a_b=[a, b], red=net,
             corta_mm=corta, ruta=[list(p) for p in route(a, b)])

    def fuera(g, piezas, titulo):
        items = [o for o in OFFBOARD if o[0] in piezas]
        holes = _orden({h for _, _, h, _ in items})
        partes = []
        for p, n, h, c in items:
            partes.append(f"{n}{' (' + c + ')' if c else ''} → {h}")
        texto = (f"Suelda a cada pata del {PIEZA[items[0][0]]} un cable de unos 6 cm. Mete cada cable por "
                 f"detrás en su agujero y suéldalo por delante: " + "; ".join(partes) + ".")
        paso(g, "fuera", titulo, texto, "detrás", holes, holes, fuera=[[p, n] for p, n, _, _ in items])

    for g, s in enumerate(STEPS):
        t = s["title"]
        if t == "Prepara la placa":
            paso(g, "placa", "Corta la placa", s["text"], "delante", sorted(NOTCHES))
        elif t == "ESP32 por detrás":
            paso(g, "esp32", "Coloca el ESP32 por detrás",
                 "Mete el ESP32 por la cara de atrás, con el USB-C hacia abajo y el chip mirando hacia ti. "
                 "Sus patas entran por las columnas C y M, de la fila 4 a la 18. Aún no sueldes.",
                 "detrás", _orden(esp))
            paso(g, "patas", "Suelda las 30 patas del ESP32",
                 "Dale la vuelta a la placa. Suelda las 30 patas por delante y córtalas a ras con el alicate: "
                 "los botones van justo encima.", "delante", _orden(esp), _orden(esp))
        elif t == "Botones":
            legs = _orden(h for n in BUTTONS for h in button_legs(n))
            paso(g, "botones", "Coloca los 4 botones",
                 "Pon la tira de cartón de 1,5 mm sobre la placa y encaja los 4 botones encima, con las patas "
                 "separadas 12,7 mm en vertical. Suelda sus 16 patas por delante y quita el cartón.",
                 "delante", legs, legs)
            for a, b in s.get("bridges", []):
                net, why = next((n, w) for x, y, n, w in BRIDGES if (x, y) == (a, b))
                puente(g, a, b, net, why)
        elif t == "Colas para la SD y el GPS":
            fuera(g, ("sd",), "Cables del lector SD")
            fuera(g, ("gps",), "Cables del GPS")
        elif t == "Pantalla":
            paso(g, "pantalla", "Coloca la pantalla",
                 "Mete la tira de 7 pines de la pantalla en E39–K39 desde delante, con la pantalla mirando "
                 "hacia ti. Que quede recta y apoyada en el plástico negro de la tira.",
                 "delante", sorted(DISPLAY_PINS))
            gotas = [[a, b] for a, b, _, _ in BACK_BRIDGES]
            holes = [h for a, b in gotas for h in (a, b)]
            paso(g, "gotas", "Une cada pata con su cable",
                 "Por detrás, cada cable de la fila 38 asoma justo debajo de su pata de la pantalla (fila 39). "
                 "Únelos de dos en dos con una gota de estaño y corta todo a ras: ahí detrás va la batería.",
                 "detrás", holes, holes, gotas=gotas)
        elif t == "Comprueba con el polímetro":
            for sonda, titulo, texto in (
                (["C4", "C5"], "Polímetro: 3,3 V con GND",
                 "Polímetro en modo continuidad (el del pitido). Una punta en C4 y la otra en C5: NO debe pitar. "
                 "Si pita, hay un corto: busca una gota que una dos agujeros."),
                (["M4", "M5"], "Polímetro: 5 V con GND",
                 "Una punta en M4 y la otra en M5: tampoco debe pitar."),
                (["N9", "H5"], "Polímetro: los botones",
                 "Una punta en N9 y la otra en H5. Pulsa OK: pita solo mientras lo pulsas. Repite con N10 (−), "
                 "N11 (+) y N12 (←)."),
            ):
                paso(g, "comprobar", titulo, texto, "delante", sonda, sondas=sonda)
        elif t == "Batería, interruptor y MT3608":
            def ener(*pares):
                return [[a, b] for a, b in pares]
            paso(g, "energia", "Batería al cargador TP4056",
                 "Suelda el cable rojo de la batería a B+ del TP4056 y el negro a B− (en algunos pone BAT+ y "
                 "BAT−). Hazlo de uno en uno y no dejes que los dos cables de la batería se toquen nunca. "
                 f"Tu batería es de {BATERIA_MAH} mAh y el TP4056 la carga a {CARGA_TP4056_MA // 1000} A: "
                 "le va bien, no hay que cambiarle nada.",
                 "detrás", energia=ener(("bateria:+", "tp4056:B+"), ("bateria:-", "tp4056:B-")))
            paso(g, "energia", "Interruptor de 3 patas",
                 "La pata del centro es la común: un cable rojo de OUT+ del TP4056 a esa pata. Otro cable rojo "
                 "de una de las patas de los lados a VIN+ del MT3608. La tercera pata se queda libre: con la "
                 "palanca hacia ese lado, la corriente no pasa y el GPS está apagado.",
                 "detrás", energia=ener(("tp4056:OUT+", "interruptor:centro"), ("interruptor:lado", "mt3608:VIN+")))
            paso(g, "energia", "GND del cargador al MT3608",
                 "Un cable negro de OUT− del TP4056 a VIN− del MT3608. El GND no pasa por el interruptor: "
                 "basta con cortar el positivo.",
                 "detrás", energia=ener(("tp4056:OUT-", "mt3608:VIN-")))
            paso(g, "ajuste", "Ajusta el MT3608 a 5,0 V",
                 "Antes de unirlo a la placa: de fábrica puede sacar mucho más de 5 V y quemaría el ESP32. "
                 "Enciende con el interruptor y pon el polímetro en voltios de continua: punta roja en OUT+ y "
                 "negra en OUT− del MT3608. Gira el tornillito del cuadradito azul poco a poco hasta que marque "
                 "5,0 V (a veces hay que darle muchas vueltas antes de que cambie). Apaga.", "detrás")
            fuera(g, ("mt3608",), "Cables del elevador MT3608")
            paso(g, "energia", "Divisor: dos resistencias",
                 "Sirve para que el GPS sepa cuánta batería queda. El ESP32 no aguanta los 4,2 V de la batería "
                 "(su límite es 3,3 V), así que dos resistencias iguales le dan la mitad. Suelda una pata de una "
                 "resistencia de 100 kΩ (R1) a VIN+ del MT3608 y una pata de la otra (R2) a VIN−. Retuerce juntas "
                 "las dos patas que quedan libres y suéldalas: es el punto medio. Da igual el sentido de las "
                 "resistencias.",
                 "detrás", energia=ener(("mt3608:VIN+", "divisor:R1"), ("mt3608:VIN-", "divisor:R2")))
            paso(g, "fuera", "Cable del divisor a N14",
                 "Del punto medio sale un cable, con funda termorretráctil tapando las resistencias, que entra "
                 "por detrás en N14 y se suelda por delante. N14 llega al pin D35 del ESP32.",
                 "detrás", ["N14"], ["N14"], fuera=[["divisor", "medio"]])
            paso(g, "repaso", "Así queda la alimentación",
                 "La chispa amarilla sigue a la corriente. La batería de 1000 mAh va al TP4056, que la carga "
                 "por su USB-C y la protege si se vacía del todo o hay un corto. De ahí al interruptor, que "
                 "solo corta el cable rojo. El MT3608 sube los 3,7 V de la batería a los 5 V que pide el pin "
                 "VIN del ESP32. Y el divisor le deja medir cuánta batería queda. No sobra nada: un módulo "
                 "2 en 1 de powerbank puede apagarse solo con lo poco que gasta el GPS.", "detrás")
        elif t == "Primera prueba":
            paso(g, "prueba", "Primera prueba", s["text"], "delante")
        else:  # pasos de puentes o de cables: uno a uno
            for a, b in s.get("bridges", []):
                net, why = next((n, w) for x, y, n, w in BRIDGES if (x, y) == (a, b))
                puente(g, a, b, net, why)
            for a, b in s.get("wires", []):
                net, why = next((n, w) for x, y, n, w in WIRES if (x, y) == (a, b))
                cable(g, a, b, net, why)
    return out
