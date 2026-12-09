# GPS portátil ESP32 — programa de prueba

Comprueba en la protoboard que funcionan la pantalla, la microSD, el GPS, los 4 botones y la medida de batería. Todo sale en la pantalla y también en el Monitor Serie (115200 baudios).

## 1. Prepara el IDE de Arduino (una sola vez)

1. **Placas ESP32:** Herramientas → Placa → Gestor de placas → busca **esp32** (de Espressif Systems) → Instalar.
2. **Librerías:** Herramientas → Gestionar librerías → instala **LovyanGFX** (de lovyan03) y **TinyGPSPlus** (de Mikal Hart).
3. **Driver USB:** tu ESP32 lleva el chip CH340C. Si Windows no lo reconoce al enchufarlo, instala el driver CH340.

## 2. Monta la protoboard

Alimenta solo por el USB del ordenador. La batería, el TP4056 y el MT3608 se quedan fuera en esta prueba.

| Pieza | Pin de la pieza | Pin del ESP32 |
| --- | --- | --- |
| Pantalla | VCC · GND | 3V3 · GND |
| Pantalla | SCL · SDA | D18 · D23 |
| Pantalla | RST · DC · CS | D4 · D2 · D15 |
| Lector SD | 3v3 · GND | 3V3 · GND |
| Lector SD | CLK · MOSI | D18 · D23 (los mismos que la pantalla) |
| Lector SD | MISO · CS | D19 · D5 |
| GPS (Heltec L76K, ver abajo) | VDD_3V3 · Ve_3V3 · GND | 3V3 · 3V3 · GND |
| GPS (Heltec L76K, ver abajo) | TX_GPS · RX_GPS | D16 · D17 (la velocidad se detecta sola) |
| Botón zoom + | una pata a GND | D25 |
| Botón zoom − | una pata a GND | D26 |
| Botón OK | una pata a GND | D27 |
| Botón atrás | una pata a GND | D33 |
| Resistencia de abajo (siempre) | entre D35 y GND | D35 |
| Resistencia de arriba (solo con batería) | entre D35 y el + de la batería | D35 |

Los pulsadores de 12 × 12 tienen 4 patas unidas de dos en dos. Usa dos patas en **diagonal** y acertarás seguro.

### GPS Heltec L76K

Su conector tiene 8 pines. Con el módulo como en la foto de la tienda (chip arriba, conector abajo), de izquierda a derecha:

| Pin | Nombre | Va a |
| --- | --- | --- |
| 1 | RST_GPS | sin conectar |
| 2 | PPS | sin conectar |
| 3 | WAKE_UP | sin conectar |
| 4 | RX_GPS | D17 |
| 5 | TX_GPS | D16 (por aquí **salen** los datos del GPS) |
| 6 | VDD_3V3 | 3V3 |
| 7 | Ve_3V3 | 3V3 |
| 8 | GND | GND |

- **Solo 3,3 V**: admite de 2,8 a 4,3 V. Nunca a VIN ni a 5V.
- Los nombres RX_GPS y TX_GPS son desde el punto de vista del GPS: el pin 5 (TX_GPS) es el que le manda los datos al ESP32 (comprobado en la protoboard). Si el informe dice que están cruzados, intercambia los cables de los pines 4 y 5: a 3,3 V no se rompe nada, pero no lo dejes así mucho rato.
- Para la primera posición necesita cielo abierto y unos minutos: sin pila de respaldo, cada vez que se apaga empieza de cero. En el Monitor Serie, «sat» son los satélites que usa para la posición, así que vale 0 hasta que la tiene.
- Si aun así no llega nada, conecta RST_GPS (pin 1) a 3V3, y después WAKE_UP (pin 3) a 3V3. El GPS se reinicia con RST a GND y se queda despierto con WAKE_UP a 3V3.
- Nunca conectes PPS (pin 2) a 3V3 ni a GND: es una salida.

Pon **siempre la resistencia de abajo** (D35 a GND), aunque no midas la batería: así el pin no queda al aire y da lecturas falsas. Como en esta prueba la batería va fuera, lo correcto es que salga «sin medir».

## 3. Prepara la microSD (opcional)

Formatéala en **FAT32** (32 GB o menos) y copia en la raíz el archivo `sd/prueba.jpg` que viene en esta carpeta. No uses otra foto: muchas son JPEG progresivos y el ESP32 no los dibuja.

## 4. Carga el programa

1. Abre `gps_prueba/gps_prueba.ino`. Los demás archivos de la carpeta se abren solos en pestañas.
2. Placa: **ESP32 Dev Module**. Puerto: el COM que aparece al enchufar el ESP32.
3. Pulsa **Subir**. Si se queda en «Connecting…», mantén pulsado el botón **BOOT** de la placa hasta que empiece a cargar. Si falla con «Wrong boot mode (0x13)», desconecta el cable DC (D2) mientras subes y vuelve a ponerlo después. Que el LED azul de la placa parpadee es normal: comparte pin con DC.
4. Abre el Monitor Serie a 115200.

## 5. Comprobación de cables en el Monitor Serie

Abre el Monitor Serie a 115200 **antes** de que termine de arrancar (o pulsa el botón EN de la placa con el Monitor abierto). Mientras salen las barras de colores, el ESP32 prueba los cables que puede medir y escribe un informe: cada pin de cada pieza con su pin del ESP32 y un veredicto.

- **[OK]**: ese cable está bien. **[MAL]**: qué falla y qué hacer. **[?]**: no se puede medir desde el ESP32 (la pantalla: mírala). **[OK?]**: hay que confirmarlo a mano (los botones: al pulsar cada uno sale «Botón X (Dnn) pulsado: cable bien»).
- **GPS**: el ESP32 lee D16 y D17 con sus resistencias internas y distingue si cada pin está al aire, a 3,3 V, a 0 V o recibiendo datos. Así sabe si el GPS no tiene corriente, si TX y RX están cruzados, si el cable de TX no llega o si el GPS tiene corriente pero está dormido.
- **Batería**: mira si D35 baila (falta la resistencia de abajo).
- Escribe **c** y pulsa Enter en el Monitor Serie para repetir la comprobación sin reiniciar, por ejemplo después de mover un cable.
- Cada 2 s sale además una línea con el GPS: la velocidad (baudios) a la que se le escucha, caracteres por segundo (cientos si está bien conectado), frases válidas y frases con errores. Mientras no llegue ninguna frase válida, debajo salen los bytes que llegan tal cual («bytes: 24 47 4E… | $GN…»): si se lee «$GN» o «$GP», llegan frases; si son símbolos raros, es basura.
- **Velocidad del GPS**: si en 2,5 s no llega ninguna frase válida, el programa prueba otra velocidad (9600, 38400, 19200, 57600, 115200, 4800 y 230400) y lo dice. Cuando acierta, sale «Velocidad del GPS detectada».
- Un botón que ya está pulsado al arrancar no cuenta hasta que se suelte: así un botón mal puesto no parece que funciona.

## 6. Qué tienes que ver

| Paso | Bien | Si no |
| --- | --- | --- |
| Barras de color (3 s) | ROJO, VERDE, AZUL, BLANCO y NEGRO de arriba abajo, con «^ ARRIBA» arriba | En `lgfx_config.h`: si sale en negativo, cambia `PANTALLA_INVERTIR`; si rojo y azul van cambiados, cambia `PANTALLA_BGR`; si sale boca abajo, pon `PANTALLA_ROTACION` a 2 |
| Pantalla en blanco o con rayas | — | Revisa los cables de la pantalla. Si siguen bien, en `lgfx_config.h` baja `cfg.freq_write` de 40000000 a 20000000: en protoboard los cables largos a veces no aguantan tanta velocidad |
| SD | «OK» | «No detectada»: revisa los cables y que sea FAT32. El resto de pruebas sigue igual |
| JPG (si copiaste `prueba.jpg`) | Ves la imagen 3 s y luego «dibujado» | «no se pudo dibujar»: vuelve a copiar `sd/prueba.jpg` |
| GPS dentro de casa | Los caracteres («car.») suben, cientos por segundo, aunque no haya satélites | Si a los 5 s sale «Sin datos: revisa TX/RX»: intercambia los cables de RX_GPS y TX_GPS (pines 4 y 5 del L76K). Si sigue igual, mira la sección del GPS L76K. Si sale «Sin posicion todavia» pero los caracteres casi no suben (uno cada mucho), es ruido del cable, no el GPS |
| GPS junto a una ventana o fuera | Suben los satélites y sale «Posicion OK» con lat y lon | La primera vez puede tardar varios minutos a cielo abierto |
| Botones | Cada pulsación suma 1, aunque lo mantengas | Si no suma, prueba otras dos patas del pulsador |
| Batería | Sin batería (esta prueba): «sin medir». Con batería y las dos resistencias: voltios y % | Si sin batería marca voltios, falta la resistencia de abajo |

## 7. Pasar a la placa perforada y a la carcasa

- **Placa perforada:** abre [`placa/esquema.html`](placa/esquema.html) en el navegador. Es el plano agujero a agujero, por delante y por detrás, con los 13 pasos de soldadura. Sale de `placa/plan.py`.
- **Carcasa:** en [`carcasa/`](carcasa/) están las dos fundas v2 (compacta y robusta) para el L76K, con sus STL e imágenes.

## 8. El firmware del GPS

El programa definitivo está en `gps/`. Ábrelo con `gps/gps.ino`, con las mismas librerías y la misma placa que la prueba, y súbelo.

### La tarjeta

| Carpeta | Qué es |
| --- | --- |
| `MAP/` | Los mapas. Se hacen en el PC con [`tools/mapas.py`](tools/MAPAS.md). |
| `GPS/RUTAS/` | Copia aquí los `.gpx` que quieras seguir (Wikiloc, Komoot...). |
| `GPS/RECORRIDOS/` | Tus recorridos: `2026-12-09_1630.gpx`, con la hora de España. |
| `GPS/puntos.gpx` | Tus puntos. |
| `GPS/ajustes.txt` | Los ajustes; también se pueden cambiar en el PC. |

Las carpetas de `GPS/` se crean solas. Los GPX se escriben siempre cerrados, así que valen aunque se apague de golpe.

### Botones

| Botón | Corto | Largo |
| --- | --- | --- |
| **+** / **−** | Zoom en el mapa; subir y bajar en los menús | Repite |
| **OK** | Menú; elegir | Guardar un punto donde estás |
| **<** | Pasar de pantalla: mapa → datos → satélites (→ Ir a) | Volver al mapa |

![Pantallas del GPS](docs/capturas/pantallas.png)

*Capturas del simulador, con un mapa inventado para las pruebas.*

### Menú

- Grabar recorrido y parar la grabación.
- Marcar un punto aquí.
- Ir a un punto: una flecha y la distancia. No hay brújula, así que la flecha sabe hacia dónde vas cuando andas; parado, apunta respecto al norte.
- Seguir una ruta: la ruta sale en rosa en el mapa, con lo que falta y si te sales de ella.
- Marcar casa aquí.
- Ajustes: zona privada, aviso de salto, cada cuánto se graba, girar la pantalla y el huso horario (Península o Canarias).

### Protecciones

- **Radios:** WiFi y Bluetooth apagados desde que arranca.
- **Salto imposible:** si la posición salta más rápido de lo normal (300 km/h, ajustable), sale un aviso rojo, no se graba y el mapa no se mueve. Si el salto se repite 5 veces seguidas y cuadra, se acepta como bueno.
- **Zona privada:** con la casa marcada, no se graba nada a menos de 500 m (ajustable). En la barra pone «PRIV».

![Avisos](docs/capturas/avisos.png)

### Pendiente de probar en el aparato

- Aquí no se ha podido compilar para el ESP32. Se ha comprobado en el PC: la lógica con pruebas, y el programa entero en un simulador con TinyGPS++ de verdad y la pantalla y la SD imitadas. Si al compilar sale algún error, pásamelo.
- Las pantallas de datos y satélites se repintan cada segundo; puede notarse un parpadeo.
- El L76K tarda unos 30 s en encontrar posición cada vez que se enciende, al aire libre.

## Para desarrolladores

Tests en el PC (lógica, sketch completo con imitaciones de las librerías, e imagen de la SD):

```bash
git clone --depth 1 https://github.com/ThrowTheSwitch/Unity.git ../vendor/Unity   # una vez
git clone --depth 1 https://github.com/mikalhart/TinyGPSPlus.git ../vendor/TinyGPSPlus   # una vez
pip install "pillow>=10.1"                                                       # una vez
make -C tests
```

`make -C tests` también pasa:
- las pruebas de la lógica del firmware (`tests/test_gps.cpp`);
- las de las fuentes y los mapas;
- el simulador (`tests/sim/`), que da un paseo con el firmware de verdad y deja una captura de cada pantalla en `tests/build/capturas/`.

Las fuentes con acentos se regeneran con `python3 tools/fuentes.py`.

Para volver a generar la imagen de prueba: `python tools/make_test_jpg.py sd`.

Placa perforada y carcasa (Python):

```bash
pip install manifold3d trimesh pillow numpy                       # una vez
python3 -m unittest discover -s placa -p "test_*.py"              # conexiones de la placa contra pins.h
python3 -m unittest discover -s carcasa -p "test_*.py"            # encaje, unión y tornillos
python3 placa/build_html.py                                       # esquema interactivo
python3 carcasa/carcasa.py carcasa/stl && python3 carcasa/vistas.py carcasa/img
```
