# Cómo hacer los mapas para el GPS

El GPS dibuja el mapa con teselas JPG de la tarjeta (`MAP/<zoom>/<x>/<y>.jpg`). Se hacen en tu PC a partir de los datos de OpenStreetMap, que son libres. **No se descargan de los servidores de OpenStreetMap**: sus normas prohíben bajar teselas en masa.

## 1. Baja los datos de tu zona

En [Geofabrik](https://download.geofabrik.de/europe/spain.html) está cada comunidad en un archivo `.osm.pbf`. Para una zona más pequeña (tu sierra, tu ciudad), [BBBike Extract](https://extract.bbbike.org/) recorta el rectángulo que dibujes. Cuanto más pequeño, más rápido va todo.

## 2. Dibuja las teselas

Elige uno de los dos programas.

### Con QGIS (Windows, Mac y Linux, gratis)

1. Arrastra el `.osm.pbf` a QGIS: salen capas de puntos, líneas y polígonos. Dales colores o usa un estilo de OpenStreetMap ya hecho.
2. Abre la Caja de herramientas de Procesos y busca **Generar teselas XYZ (Directorio)** (en inglés, *Generate XYZ tiles (Directory)*).
3. Rellena:
   - **Extensión:** tu zona.
   - **Zoom mínimo:** 12. **Zoom máximo:** 16.
   - **Formato:** PNG.
   - **Ancho y alto:** 256.
   - **Convención TMS:** desmarcada.
   - **Carpeta de salida:** por ejemplo `C:\mapas\teselas`.
4. No uses la capa «OpenStreetMap» de internet que trae QGIS: esa descarga de sus servidores.

### Con Maperitive (Windows; en Mac y Linux, con Mono)

1. Abre Maperitive y quita el mapa web de fondo de la lista de fuentes, para que no descargue nada de internet.
2. Escribe en su línea de comandos, cambiando la ruta y los límites (oeste, sur, este, norte):

   ```
   load-source C:\mapas\mi-zona.osm.pbf
   bounds-set -3.80,40.35,-3.60,40.50
   generate-tiles minzoom=12 maxzoom=16
   ```

3. Las teselas salen en la carpeta `Tiles` de Maperitive.

## 3. Pásalas a la tarjeta

Con Python 3 y Pillow (`pip install pillow`), y la tarjeta en `E:`:

```bash
python3 tools/mapas.py C:\mapas\teselas E:\
```

El script:
- convierte cada tesela a JPG normal (no progresivo), que es el que sabe leer el ESP32;
- las deja en `E:\MAP\zoom\x\y.jpg`;
- escribe `E:\MAP\info.txt` con los zooms y el centro, que es donde aparece el mapa al encender por primera vez.

También acepta un archivo `.mbtiles` en lugar de la carpeta, si es de imágenes. Si es vectorial te avisa: antes hay que dibujarlo.

## Cuánto ocupa

Una tesela de zoom 16 cubre unos 470 m de lado. Un cuadrado de 10 × 10 km con los zooms 12 a 16 son unas 600 teselas, entre 6 y 12 MB. Una provincia entera a zoom 16 son decenas de miles de teselas y tarda horas en dibujarse.

Lo práctico:
- zooms 12 a 14 para toda la provincia;
- 15 y 16 solo para las zonas por las que sueles ir.

Puedes pasar varias tandas a la misma tarjeta: el script añade sin borrar lo que ya hay.

## Atribución

Los datos son © colaboradores de OpenStreetMap, con licencia ODbL.
