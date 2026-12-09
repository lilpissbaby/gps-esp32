# Carcasas del GPS — v2 (L76K)

Dos fundas para el GPS Heltec L76K, más robustas por dentro que las v0.

![Compacta y robusta](img/comparativa.png)

| Variante | Medidas (con el asa) | Idea |
| --- | --- | --- |
| Compacta | 45,6 × 123,6 × 31,6 mm | Lo justo alrededor de las piezas, paredes de 2,8 mm |
| Robusta | 49,6 × 126,2 × 35,6 mm | Paredes de 3,4 mm, esquinas de parachoques, marco elevado alrededor de la pantalla, guarda en los botones, estrías de agarre y raíles en la espalda |

Cada variante tiene tres archivos en `stl/`:
- `*_frente.stl`: el frontal, ya girado para imprimirlo boca abajo.
- `*_tapa.stl`: la tapa trasera, apoyada en su espalda.
- `*_botones.stl`: los 4 capuchones (+, −, OK, ←), de pie.

## Qué cambia respecto a la v0

- **Unión a media madera.** La pestaña de la v0 estaba 0,2 mm separada de la pared y sin nada debajo: la tapa salía en 6-8 trozos sueltos, y por eso se partía. Ahora la unión va dentro de la pared, sin pestaña. La mitad interior baja 2,5 mm desde el frente y la exterior sube desde la tapa, con 0,2 mm de holgura. Es continua en todo el contorno.

  ![Unión a media madera](img/union.png)

- **Tetones fundidos con las esquinas.** Cada tetón está unido a sus dos paredes, con 1,2 mm de plástico como mínimo alrededor del tornillo. Tienen 9 mm de rosca en el frente; en la tapa, un agujero de paso de Ø2,9 y un rebaje para la cabeza.
- **Todo sujeto sin pegamento.** Por dentro del frente, un marco aprieta el borde del cristal de la pantalla. Desde la tapa, tres postes empujan la placa por detrás: uno debajo del chip del ESP32 y dos en las esquinas de arriba de la placa.
- **El GPS L76K va de pie arriba,** con la antena mirando al techo de la carcasa. Su cable baja por un canal libre en el lado izquierdo.
- **El USB-C de carga sale por el lateral derecho.** Así no hay dos agujeros juntos abajo: abajo solo queda el del ESP32, para programarlo.

## Dónde va cada cosa

- **Capa de delante:** la placa perforada con la pantalla y los botones. Detrás de ella van el ESP32 (USB-C abajo) y la batería 803040. Todo esto sale de [`placa/plan.py`](../placa/plan.py).
- **Capa de la tapa** (pegada con cinta de doble cara):
  - TP4056, abajo a la derecha, con el USB-C en la pared derecha;
  - lector microSD, a la izquierda, con la ranura en la pared izquierda;
  - MT3608, debajo de la batería;
  - interruptor, en la pared derecha.

## Imprimir

- **Material:** PETG, capas de 0,2 mm, 4 perímetros y 25 % de relleno giroide.
- **Soportes:** la compacta no lleva. El frontal de la robusta sí (solo debajo de la cara): el marco de la pantalla y las esquinas sobresalen.
- **Tornillos:** 4 autorroscantes M2,5 × 16 desde la tapa. Si prefieres insertos de latón M2,5, cambia `PILOT_R` a 1,8 en `carcasa.py`.
- **Prueba primero el encaje de la unión:** imprime solo los 15 mm de abajo del frente y de la tapa. Si entra muy justa, sube `LAP_GAP` a 0,25.

## Medidas supuestas, pendientes de comprobar

- **L76K:** grosor de 9 mm, con el conector a la izquierda.
- **Cristal de la pantalla:** 34 mm de ancho.
- **Placa de la pantalla:** 63 mm de alto, estimada por foto.

Mídelos antes de imprimir la versión definitiva.

## Regenerar

```bash
pip install manifold3d trimesh pillow numpy
python3 -m unittest test_carcasa.py     # encaje, unión, tornillos y conectores
python3 carcasa.py stl                  # STL y comprobación de choques
python3 vistas.py img                   # imágenes
```

Las medidas están al principio de `carcasa.py`.
