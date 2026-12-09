"""Carcasas v2 del GPS portátil (ESP32 + GPS L76K): compacta y robusta.

Coordenadas en mm, origen en la esquina trasera-inferior-central de la cavidad interior:
  x = ancho (izquierda -, derecha +, mirando la pantalla de frente)
  y = alto (0 = fondo de la cavidad, abajo)
  z = grosor (0 = cara interior de la tapa trasera, crece hacia la pantalla)

La placa perforada, los botones, la pantalla y el hueco de la batería salen de placa/plan.py.

Respecto a la v0:
  - La unión frente/tapa es a media madera dentro de la pared: la mitad interior baja desde el
    frente y la exterior sube desde la tapa. Ya no hay pestaña dentro del hueco (la de la v0
    quedaba a 0,2 mm de la pared, sin nada debajo, y se imprimía suelta).
  - Los tetones de los tornillos van fundidos con las esquinas, con 1,2 mm de plástico como mínimo
    alrededor del agujero.
  - Un marco por dentro aprieta el cristal de la pantalla y tres postes de la tapa sujetan la placa
    por detrás, así que todo queda fijo sin pegamento.

Uso:  python carcasa.py <carpeta_salida>
Genera por variante: <variante>_frente.stl, <variante>_tapa.stl, <variante>_botones.stl
"""
import sys
from dataclasses import dataclass, field
from pathlib import Path

import manifold3d
import numpy as np
from manifold3d import CrossSection as C
from manifold3d import Manifold as M

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "placa"))
import plan  # noqa: E402

SEG = 48
ADD = manifold3d.OpType.Add

# ---------------------------------------------------------------- medidas de la cavidad
CAV_W = 40.0          # ancho interior
CAV_H = 112.0         # alto interior (el L76K va de pie arriba)
CAV_D = 26.0          # fondo interior
ZF = CAV_D            # cara interior del frontal

# capa A (pegada al frente): placa perforada, pantalla, botones; detrás, ESP32 y batería
PERF_Z0 = 16.0
PERF_Z1 = PERF_Z0 + 1.6
DISP_Z0 = PERF_Z1 + 2.5            # la tira de pines levanta la pantalla 2,5 mm
DISP_Z1 = DISP_Z0 + 1.6
GLASS_Z1 = DISP_Z1 + 3.0           # cara del cristal
SWITCH_Z0 = PERF_Z1 + plan.BUTTON_RAISE
SWITCH_TOP = SWITCH_Z0 + 4.9       # pulsadores de 12 x 12 x 4,9 mm
ESP_Z0 = PERF_Z0 - 7.3             # chip, USB-C y botones del ESP32 miran hacia la tapa
ESP_USB_ZC = ESP_Z0 + 1.65
BAT_Z0, BAT_Z1 = 7.6, 7.6 + 8.1

# unión frente / tapa
SPLIT_Z = 7.3         # cara exterior de la unión
LAP_H = 2.5           # alto de la media madera
LAP_GAP = 0.2         # holgura entre las dos mitades

WINDOW = dict(cx=0.0, cy=plan.WINDOW_CY, w=32.0, h=42.0)   # zona visible de la pantalla
BUTTONS = {n: plan.button_center(n) for n in plan.BUTTONS}

# tornillos M2,5 autorroscantes x 16 desde la tapa
BOSSES = [(-17.8, 3.2), (17.8, 3.2), (-17.4, 108.6), (17.4, 108.6)]
BOSS_R = {3.2: 2.8, 108.6: 3.0}
PILOT_R = 1.1         # Ø2,2: rosca en el frente
CLEAR_R = 1.45        # Ø2,9: paso en la tapa
HEAD_R, HEAD_D = 2.7, 1.8

# postes de la tapa que empujan la placa contra el marco de la pantalla: (x, y, radio, pieza)
POSTS = [(8.0, 44.0, 2.0, "ESP32"), (-12.5, 97.6, 1.8, "placa perforada"),
         (12.5, 97.6, 1.8, "placa perforada")]

# conectores de las paredes
TP_USB = dict(y=16.2, z=4.45)      # USB-C de carga, pared derecha
SD_SLOT = dict(y=41.0, z=6.1)      # microSD, pared izquierda
SWITCH_SLOT = dict(y=81.3, z=2.5)  # interruptor, pared derecha


def box(x0, x1, y0, y1, z0, z1):
    return M.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))


def components():
    """Piezas electrónicas como cajas (medidas con calibre)."""
    B, P = plan.BOARD, plan.PITCH
    nx0, nx1 = plan.xy("B3")[0] + P / 2, plan.xy("N3")[0] - P / 2
    ny = plan.xy("A3")[1] + P / 2
    notches = box(-40, nx0, -5, ny, -5, 40) + box(nx1, 40, -5, ny, -5, 40)
    dy0, dy1 = plan.DISPLAY_PCB_Y
    gy0, gy1 = plan.DISPLAY_GLASS_Y
    bz = plan.BATTERY_ZONE
    parts = {
        "placa perforada": box(B["x0"], B["x1"], B["y0"], B["y1"], PERF_Z0, PERF_Z1) - notches,
        "soldaduras y cables de delante": box(B["x0"], B["x1"], B["y0"], 97.0, PERF_Z1, PERF_Z1 + 1.2) - notches,
        "pantalla (placa)": box(-18.5, 18.5, dy0, dy1, DISP_Z0, DISP_Z1),
        "pantalla (cristal)": box(-17.0, 17.0, gy0, gy1, DISP_Z1, GLASS_Z1),
        "pantalla (tira)": box(-9.0, 9.0, 97.4, 100.2, PERF_Z1, DISP_Z0),
        "gotas de la pantalla": box(-9.0, 9.0, 95.0, 100.2, PERF_Z0 - 1.0, PERF_Z0),
        "ESP32": box(-14.25, 14.25, 0.4, plan.ESP32_Y[1], ESP_Z0, PERF_Z0),
        "ESP32 USB-C": box(-4.5, 4.5, plan.ESP32_Y[0], 7.0, ESP_Z0, ESP_Z0 + 3.3),
        "batería 803040": box(bz["x"][0], bz["x"][1], bz["y"][0], bz["y"][1], BAT_Z0, BAT_Z1),
        "GPS L76K": box(-9.0, 9.0, 102.5, 111.5, 6.2, 24.2),
        "cable del GPS": box(-14.9, -9.0, 101.0, 105.0, 8.0, 15.8) + box(-19.8, -14.9, 8.0, 105.0, 8.0, 15.8),
        "TP4056": box(-8.7, 19.9, 7.4, 25.0, 1.8, 6.1),
        "TP4056 USB-C": box(13.0, 20.3, TP_USB["y"] - 4.6, TP_USB["y"] + 4.6, 2.8, 6.1),
        "lector SD": box(-17.5, 0.5, 32.0, 50.0, 3.4, 7.0),
        "MT3608": box(-8.6, 8.6, 54.0, 90.8, 0.3, 6.5),
        "interruptor": box(15.6, 19.1, 77.0, 85.6, 0.8, 4.2),
    }
    for name, (bx, by) in BUTTONS.items():
        parts[f"pulsador {name}"] = box(bx - 6, bx + 6, by - 6, by + 6, SWITCH_Z0, SWITCH_TOP)
    return parts


# piezas que se tocan o se meten una en otra a propósito
TOUCHING = {"ESP32 USB-C": {"ESP32"}, "TP4056 USB-C": {"TP4056"}}


# ---------------------------------------------------------------- formas redondeadas
def rrect(x0, x1, y0, y1, radii):
    """Rectángulo 2D con un radio por esquina: (abajo-izq, abajo-der, arriba-der, arriba-izq)."""
    pts = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    sgn = [(1, 1), (-1, 1), (-1, -1), (1, -1)]
    circles = []
    for (px, py), (sx, sy), r in zip(pts, sgn, radii):
        r = max(r, 0.05)
        circles.append(C.circle(r, SEG).translate((px + sx * r, py + sy * r)))
    return C.batch_hull(circles)


def rounded_box(x0, x1, y0, y1, z0, z1, top_front, top_back, side_front, side_back, front_corner):
    """Caja redondeada como intersección de tres prismas:
    top_*   radio de las aristas verticales (vista desde arriba), delante/detrás
    side_*  radio de las aristas horizontales de arriba/abajo (vista lateral), delante/detrás
    front_corner  radio de las esquinas vistas de frente."""
    a = rrect(x0, x1, -z1, -z0, (top_front, top_front, top_back, top_back))
    a = a.extrude(y1 - y0).transform(np.array([[1, 0, 0, 0], [0, 0, 1, y0], [0, -1, 0, 0]], float))
    b = rrect(y0, y1, z0, z1, (side_back, side_back, side_front, side_front))
    b = b.extrude(x1 - x0).transform(np.array([[0, 0, 1, x0], [1, 0, 0, 0], [0, 1, 0, 0]], float))
    c = rrect(x0, x1, y0, y1, (front_corner,) * 4).extrude(z1 - z0).translate((0, 0, z0))
    return a ^ b ^ c


def cyl_z(cx, cy, z0, z1, r, seg=SEG):
    return M.cylinder(z1 - z0, r, r, seg).translate((cx, cy, z0))


def cyl_x(cy, cz, x0, x1, r, seg=SEG):
    return M.cylinder(x1 - x0, r, r, seg).transform(
        np.array([[0, 0, 1, x0], [1, 0, 0, cy], [0, 1, 0, cz]], float))


def cyl_y(cx, cz, y0, y1, r, seg=SEG):
    return M.cylinder(y1 - y0, r, r, seg).transform(
        np.array([[0, 1, 0, cx], [0, 0, 1, y0], [1, 0, 0, cz]], float))


def slot_x(cy, cz, x0, x1, length_y, height_z):
    """Ranura con extremos redondos atravesando una pared lateral (eje x)."""
    r = height_z / 2
    s = C.batch_hull([C.circle(r, SEG).translate((cy - length_y / 2 + r, cz)),
                      C.circle(r, SEG).translate((cy + length_y / 2 - r, cz))])
    return s.extrude(x1 - x0).transform(np.array([[0, 0, 1, x0], [1, 0, 0, 0], [0, 1, 0, 0]], float))


def slot_y(cx, cz, y0, y1, width_x, height_z):
    """Hueco con extremos redondos atravesando la pared de abajo (eje y)."""
    r = height_z / 2
    s = C.batch_hull([C.circle(r, SEG).translate((cx - width_x / 2 + r, -cz)),
                      C.circle(r, SEG).translate((cx + width_x / 2 - r, -cz))])
    return s.extrude(y1 - y0).transform(np.array([[1, 0, 0, 0], [0, 0, 1, y0], [0, -1, 0, 0]], float))


# ---------------------------------------------------------------- variantes
@dataclass
class Variant:
    name: str
    wall: float
    cav_radii: tuple            # (top_front, top_back, side_front, side_back, front_corner) de la cavidad
    cap_protrusion: float = 1.2
    extras: list = field(default_factory=list)


VARIANTS = [
    Variant("compacta", 2.8, (0.5, 2.2, 0.5, 1.2, 4.2)),
    Variant("robusta", 3.4, (0.6, 0.6, 0.6, 0.6, 2.4), cap_protrusion=1.8,
            extras=["bumpers", "bezel", "guard", "grip", "rails"]),
]


def grown(v, g):
    """La cavidad agrandada g mm hacia fuera (o encogida si g < 0)."""
    r = [x + g for x in v.cav_radii]
    return rounded_box(-CAV_W / 2 - g, CAV_W / 2 + g, -g, CAV_H + g, -g, CAV_D + g, *r)


def cavity(v):
    return grown(v, 0.0)


def outer(v, grow=0.0):
    return grown(v, v.wall + grow)


def window_cut(v, z_front):
    """Ventana de la pantalla con chaflán hacia fuera."""
    W = WINDOW
    inner = rrect(W["cx"] - W["w"] / 2, W["cx"] + W["w"] / 2, W["cy"] - W["h"] / 2, W["cy"] + W["h"] / 2, (1.0,) * 4)
    t = 1.2
    outer_r = rrect(W["cx"] - W["w"] / 2 - t, W["cx"] + W["w"] / 2 + t,
                    W["cy"] - W["h"] / 2 - t, W["cy"] + W["h"] / 2 + t, (1.0 + t,) * 4)
    a = inner.extrude(z_front - ZF + 5).translate((0, 0, ZF - 2))
    b = M.batch_hull([inner.extrude(0.01).translate((0, 0, z_front - t)),
                      outer_r.extrude(0.01).translate((0, 0, z_front + 0.01))])
    return a + b + outer_r.extrude(3).translate((0, 0, z_front))


def display_frame():
    """Marco por dentro del frente que aprieta el borde del cristal (fuera de la zona activa)."""
    gy0, gy1 = plan.DISPLAY_GLASS_Y
    W = WINDOW
    g = 0.4    # un poco más ancho que la ventana para no coincidir con su corte
    ring = rrect(-16.9, 16.9, gy0 + 0.2, gy1 - 0.2, (1.0,) * 4) - \
        rrect(-W["w"] / 2 - g, W["w"] / 2 + g, W["cy"] - W["h"] / 2 - g, W["cy"] + W["h"] / 2 + g, (1.0 + g,) * 4)
    return ring.extrude(ZF - GLASS_Z1 - 0.1 + 0.5).translate((0, 0, GLASS_Z1 + 0.1))


def post(x, y, r, part):
    """Poste de la tapa: del suelo hasta tocar la pieza por detrás, con la base ensanchada."""
    top = components()[part].bounding_box()[2]
    return cyl_z(x, y, -0.5, top, r) + M.batch_hull([cyl_z(x, y, -0.5, 0.01, r + 1.5), cyl_z(x, y, 1.5, 1.51, r)])


def boss(v, bx, by):
    """Tetón fundido con su esquina: el cilindro unido a la esquina de la cavidad."""
    r = BOSS_R[by]
    cx = CAV_W / 2 if bx > 0 else -CAV_W / 2
    cy = 0.0 if by < CAV_H / 2 else CAV_H
    corner = box(cx - 0.01, cx + 0.01, cy - 0.01, cy + 0.01, 0, CAV_D)
    return M.batch_hull([cyl_z(bx, by, 0, CAV_D, r), corner]) ^ outer(v)


def corner_zones():
    """Esquinas de los tetones: ahí la unión es plana (el tetón ya centra las dos piezas)."""
    zones = []
    for bx, by in BOSSES:
        r = BOSS_R[by] + 1.2
        x0, x1 = (-60, bx + r) if bx < 0 else (bx - r, 60)
        y0, y1 = (-60, by + r) if by < CAV_H / 2 else (by - r, 200)
        zones.append(box(x0, x1, y0, y1, -60, 60))
    return M.batch_boolean(zones, ADD)


def lanyard(v):
    """Asa para el cordón arriba, en la tapa."""
    top = CAV_H + v.wall
    w = 12 if "bumpers" in v.extras else 10
    lug = M.batch_hull([cyl_x(top + 2.8, 3.0, -w / 2, w / 2, 3.2),
                        box(-w / 2, w / 2, top - 4, top - 3.9, -v.wall + 0.6, SPLIT_Z - 0.5)])
    hole = cyl_x(top + 2.8, 3.0, -w, w, 1.7)
    return lug, hole


def port_paths(v):
    """Por dónde entran el enchufe, la tarjeta o el dedo: tiene que estar libre."""
    w = v.wall
    return {
        # carcasa de plástico de un cable USB-C normal: 11 x 6 mm con los lados redondos
        "USB-C del ESP32": slot_y(0.0, ESP_USB_ZC, -w - 15, plan.ESP32_Y[0], 11.0, 6.0),
        "USB-C de carga": slot_x(TP_USB["y"], TP_USB["z"], 20.3, CAV_W / 2 + w + 15, 11.0, 6.0),
        "microSD": box(-CAV_W / 2 - w - 10, -17.5, SD_SLOT["y"] - 5.6, SD_SLOT["y"] + 5.6,
                       SD_SLOT["z"] - 0.6, SD_SLOT["z"] + 0.6),
        "interruptor": box(19.1, CAV_W / 2 + w + 5, SWITCH_SLOT["y"] - 2.0, SWITCH_SLOT["y"] + 2.0,
                           SWITCH_SLOT["z"] - 0.6, SWITCH_SLOT["z"] + 0.6),
    }


def build(v):
    cav = cavity(v)
    out = outer(v)
    z_front = CAV_D + v.wall
    z_back = -v.wall
    by0, by1 = min(b[1] for b in BUTTONS.values()), max(b[1] for b in BUTTONS.values())

    solid = out
    # --- extras que añaden material por fuera
    if "bumpers" in v.extras:
        big = outer(v, grow=1.4)
        for sx in (-1, 1):
            for (y0, y1) in ((-10, 9), (CAV_H - 12, CAV_H + 10)):
                corner = box(12 if sx > 0 else -40, 40 if sx > 0 else -12, y0, y1, -20, 60)
                solid = solid + (big ^ corner)
    if "bezel" in v.extras:
        W = WINDOW
        ring = rrect(-W["w"] / 2 - 4, W["w"] / 2 + 4, W["cy"] - W["h"] / 2 - 4, W["cy"] + W["h"] / 2 + 4, (3,) * 4)
        solid = solid + ring.extrude(1.4 + 1).translate((0, 0, z_front - 1))
    if "guard" in v.extras:
        ring = rrect(-15.5, 15.5, by0 - 9.5, by1 + 9.5, (4,) * 4) - rrect(-14, 14, by0 - 8, by1 + 8, (3,) * 4)
        solid = solid + ring.extrude(1.2 + 1).translate((0, 0, z_front - 1))
    if "rails" in v.extras:
        for sx in (-1, 1):
            solid = solid + cyl_y(sx * 12, z_back + 0.2, 18, 94, 1.6)
    lug, lug_hole = lanyard(v)
    solid = solid + lug

    # --- vaciar; tetones fundidos con las esquinas y marco de la pantalla
    solid = solid - cav
    solid = M.batch_boolean([solid, display_frame()] + [boss(v, bx, by) for bx, by in BOSSES], ADD)

    # --- cortes
    cuts = [window_cut(v, z_front), lug_hole]
    for (bx, by) in BUTTONS.values():
        cuts.append(cyl_z(bx, by, ZF - 1, z_front + 5, 4.7))
    cuts.append(slot_y(0.0, ESP_USB_ZC, -v.wall - 5, 1, 12.0, 6.8))                       # USB-C del ESP32
    cuts.append(slot_x(TP_USB["y"], TP_USB["z"], CAV_W / 2 - 1, CAV_W / 2 + v.wall + 8, 12.0, 6.8))
    cuts.append(slot_x(SD_SLOT["y"], SD_SLOT["z"], -CAV_W / 2 - v.wall - 8, -CAV_W / 2 + 4, 13.0, 2.2))
    cuts.append(slot_x(SD_SLOT["y"], SD_SLOT["z"], -CAV_W / 2 - v.wall - 8, -CAV_W / 2 - v.wall + 1.0, 16.0, 6.0))
    cuts.append(slot_x(SWITCH_SLOT["y"], SWITCH_SLOT["z"], CAV_W / 2 - 1, CAV_W / 2 + v.wall + 8, 6.6, 2.8))
    if "grip" in v.extras:
        for i in range(4):
            y = 52 + i * 7.5
            g = box(-60, 60, y - 0.8, y + 0.8, z_back + 4, z_front - 4)
            cuts.append(g ^ (outer(v, grow=3) - outer(v, grow=-0.8)))
    for (bx, by) in BOSSES:
        cuts.append(cyl_z(bx, by, SPLIT_Z - 0.01, SPLIT_Z + 10, PILOT_R, 24))     # rosca en el frente
        cuts.append(cyl_z(bx, by, -40, SPLIT_Z + 0.01, CLEAR_R, 24))              # paso en la tapa
        cuts.append(cyl_z(bx, by, -40, z_back + HEAD_D, HEAD_R, 32))              # cabeza
    solid = solid - M.batch_boolean(cuts, ADD)

    # --- partir a media madera: la mitad interior de la pared baja LAP_H desde el frente
    band = box(-80, 80, -80, 200, SPLIT_Z - LAP_H, SPLIT_Z)
    tongue = (grown(v, v.wall / 2) - cav) ^ band
    tongue = tongue - corner_zones()
    clear = ((grown(v, v.wall / 2 + LAP_GAP) - cav) ^ box(-80, 80, -80, 200, SPLIT_Z - LAP_H - LAP_GAP, SPLIT_Z + 1))
    clear = clear - corner_zones()
    front = (solid ^ box(-80, 80, -80, 200, SPLIT_Z, 80)) + (solid ^ tongue)
    back = (solid ^ box(-80, 80, -80, 200, -80, SPLIT_Z)) - clear
    back = M.batch_boolean([back] + [post(*p) for p in POSTS], ADD)

    caps = build_caps(v, z_front)
    return front, back, caps


def symbol(name, cx, cy, z):
    t = 0.5
    if name == "+":
        return box(cx - 2.5, cx + 2.5, cy - 0.6, cy + 0.6, z, z + t) + box(cx - 0.6, cx + 0.6, cy - 2.5, cy + 2.5, z, z + t)
    if name == "-":
        return box(cx - 2.5, cx + 2.5, cy - 0.6, cy + 0.6, z, z + t)
    if name == "OK":
        return cyl_z(cx, cy, z, z + t, 2.4) - cyl_z(cx, cy, z - 1, z + t + 1, 1.4)
    tri = C.batch_hull([C.circle(0.3, 12).translate((cx - 2.2, cy)),
                        C.circle(0.3, 12).translate((cx + 1.8, cy + 2.2)),
                        C.circle(0.3, 12).translate((cx + 1.8, cy - 2.2))])
    return tri.extrude(t).translate((0, 0, z))


def build_caps(v, z_front):
    caps = []
    top = z_front + v.cap_protrusion
    for name, (bx, by) in BUTTONS.items():
        flange = cyl_z(bx, by, SWITCH_TOP, ZF - 0.5, 6.0)
        stem = cyl_z(bx, by, ZF - 0.5, top, 4.3)
        caps.append(flange + stem + symbol(name, bx, by, top))
    return caps


# ---------------------------------------------------------------- comprobaciones
def check_fit(v, front, back):
    case = front + back
    out = outer(v)
    problems = []
    for name, part in components().items():
        hit = (part ^ case).volume()
        if hit > 0.05:
            problems.append(f"{name}: choca {hit:.2f} mm³")
        outside = (part - out).volume()
        if outside > 0.05:
            problems.append(f"{name}: se sale {outside:.2f} mm³")
    return problems


def to_mesh(m):
    mesh = m.to_mesh()
    return np.asarray(mesh.vert_properties)[:, :3].astype(float), np.asarray(mesh.tri_verts).astype(np.int64)


def export_stl(m, path):
    import trimesh
    v, f = to_mesh(m)
    trimesh.Trimesh(v, f, process=False).export(path)


def main(out_dir):
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    ok = True
    for v in VARIANTS:
        front, back, caps = build(v)
        problems = check_fit(v, front, back)
        bb = (front + back).bounding_box()
        size = (bb[3] - bb[0], bb[4] - bb[1], bb[5] - bb[2])
        print(f"{v.name}: {size[0]:.1f} x {size[1]:.1f} x {size[2]:.1f} mm "
              f"(frente {front.volume() / 1000:.1f} cm³, tapa {back.volume() / 1000:.1f} cm³)")
        for p in problems:
            print("   CHOQUE:", p)
            ok = False
        export_stl(front.rotate((180, 0, 0)), out_dir / f"{v.name}_frente.stl")   # frontal boca abajo
        export_stl(back, out_dir / f"{v.name}_tapa.stl")                          # tapa apoyada en su espalda
        export_stl(M.batch_boolean(caps, ADD), out_dir / f"{v.name}_botones.stl")
    return ok


if __name__ == "__main__":
    sys.exit(0 if main(sys.argv[1] if len(sys.argv) > 1 else "stl") else 1)
