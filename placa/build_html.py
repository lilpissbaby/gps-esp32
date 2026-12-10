"""Genera esquema.html (el esquema interactivo) a partir de plan.py.

    python3 placa/build_html.py
"""
import json
from pathlib import Path

import plan

HERE = Path(__file__).resolve().parent


def build():
    data = json.dumps(plan.to_json(), ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
    html = (HERE / "esquema.template.html").read_text().replace("__DATA__", data)
    (HERE / "esquema.html").write_text(html)
    guia = (HERE / "guia3d.template.html").read_text().replace("__DATA__", data)
    (HERE / "guia3d.html").write_text(guia)
    (HERE / "placa.json").write_text(json.dumps(plan.to_json(), ensure_ascii=False, indent=1))
    return len(html)


if __name__ == "__main__":
    print(f"esquema.html: {build() // 1024} KB")
