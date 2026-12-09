# Placa perforada

Plano de la placa perforada del GPS, agujero a agujero. Abre [`esquema.html`](esquema.html) en el navegador: toca un agujero y se ilumina todo lo que va unido a él, o sigue los 13 pasos de soldadura.

- `plan.py` es la fuente única: dónde va cada pieza, cada puente desnudo, cada cable y cada entrada desde detrás. La carcasa también lee de aquí la posición de los botones, la pantalla y la batería.
- `test_plan.py` comprueba:
  - que cada conexión coincide con `gps_prueba/pins.h` y que no hay cortos;
  - que en cada agujero entra una sola cosa;
  - que ningún cable pasa por debajo de un botón ni se sale de la placa;
  - que la batería cabe detrás;
  - que todo sale en algún paso.
- `build_html.py` genera `esquema.html` y `placa.json` desde el plan.

```bash
python3 -m unittest test_plan.py
python3 build_html.py
```
