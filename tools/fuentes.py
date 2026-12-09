"""Genera gps/fuentes.h: fuentes de 1 bit (formato GFX) con todos los caracteres de 0x20 a 0xFF,
para que la pantalla pueda escribir acentos, eñes, ¿ ¡ y °. Las de serie de LovyanGFX solo
llegan a 0x7E.

    python3 tools/fuentes.py

Sale de DejaVu Sans, que tiene licencia libre (https://dejavu-fonts.github.io/License.html).
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

DEJAVU = Path("/usr/share/fonts/truetype/dejavu")
OUT = Path(__file__).resolve().parent.parent / "gps" / "fuentes.h"
FIRST, LAST = 0x20, 0xFF
FONTS = [  # (nombre, archivo, tamaño en píxeles)
    ("peq", "DejaVuSans.ttf", 13),
    ("med", "DejaVuSans-Bold.ttf", 16),
    ("gra", "DejaVuSans-Bold.ttf", 30),
]


def glyph(font, ch):
    """(bits, ancho, alto, avance, dx, dy) de un carácter, con dy desde la línea base (negativo = arriba)."""
    adv = round(font.getlength(ch))
    if not ch.isprintable() or ch == " " or ch == " ":
        return [], 0, 0, adv, 0, 0
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    w, h = x1 - x0, y1 - y0
    if w <= 0 or h <= 0:
        return [], 0, 0, adv, 0, 0
    img = Image.new("L", (w, h), 0)
    ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
    px = img.load()
    bits = [1 if px[x, y] >= 110 else 0 for y in range(h) for x in range(w)]
    return bits, w, h, adv, x0, y0


def pack(bits):
    out = []
    for i in range(0, len(bits), 8):
        b = bits[i:i + 8] + [0] * (8 - len(bits[i:i + 8]))
        out.append(sum(v << (7 - k) for k, v in enumerate(b)))
    return out


def build():
    lines = [
        "#pragma once",
        "// Generado por tools/fuentes.py a partir de DejaVu Sans (licencia libre). No editar a mano.",
        "// Caracteres de 0x20 a 0xFF (Latin-1): acentos, eñes, ¿ ¡ y °. Formato GFX de 1 bit.",
        "// Antes de incluirlo hay que definir FUENTE_GLIFO y FUENTE: en el ESP32 son lgfx::GFXglyph",
        "// y lgfx::GFXfont; en el simulador, sus copias.",
        "#include <stdint.h>",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "",
        "namespace fuentes {",
    ]
    for name, file, size in FONTS:
        font = ImageFont.truetype(str(DEJAVU / file), size)
        ascent, descent = font.getmetrics()
        all_bytes, table, offset = [], [], 0
        for code in range(FIRST, LAST + 1):
            bits, w, h, adv, dx, dy = glyph(font, chr(code))
            data = pack(bits)
            table.append((offset, w, h, adv, dx, dy))
            all_bytes += data
            offset += len(data)
        hexes = [f"0x{b:02X}" for b in all_bytes]
        lines.append(f"// {name}: {file}, {size} px, {len(all_bytes)} bytes")
        lines.append(f"const uint8_t {name}_bits[] PROGMEM = {{")
        lines += ["  " + ", ".join(hexes[i:i + 16]) + "," for i in range(0, len(hexes), 16)]
        lines.append("};")
        lines.append(f"const FUENTE_GLIFO {name}_glifos[] PROGMEM = {{")
        for i in range(0, len(table), 4):
            lines.append("  " + " ".join("{%d, %d, %d, %d, %d, %d}," % g for g in table[i:i + 4]))
        lines.append("};")
        lines.append(f"const FUENTE {name} = {{(uint8_t*){name}_bits, (FUENTE_GLIFO*){name}_glifos, "
                     f"0x{FIRST:02X}, 0x{LAST:02X}, {ascent + descent}}};")
        lines.append("")
    lines.append("}  // namespace fuentes")
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return OUT


if __name__ == "__main__":
    print(build())
