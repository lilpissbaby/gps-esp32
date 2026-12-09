// GPS portátil offline con ESP32: firmware v1.
//
// Mapa de la SD con tu posición, grabar el recorrido en GPX, seguir rutas GPX, guardar puntos
// e «Ir a» un punto, pantallas de datos y de satélites, y un menú con ajustes.
// WiFi y Bluetooth apagados, aviso de saltos imposibles y zona privada alrededor de casa.
//
// Botones: + y − zoom (o mover en listas), OK menú (largo: marcar punto), < cambia de pantalla
// (largo: volver al mapa).
//
// En la tarjeta microSD (FAT32):
//   MAP/<zoom>/<x>/<y>.jpg   teselas del mapa (tools/mapas.py las prepara)
//   GPS/RUTAS/*.gpx          rutas para seguir (de Wikiloc, Komoot...)
//   GPS/RECORRIDOS/          aquí se guardan tus recorridos
//   GPS/puntos.gpx           tus puntos
//   GPS/ajustes.txt          ajustes (se crea solo)

// Primera vez:
//   1. Instala las librerías LovyanGFX y TinyGPSPlus (Herramientas > Gestionar librerías).
//   2. Placa: ESP32 Dev Module. Abre esta carpeta y súbelo.
//   3. Prepara la tarjeta con tools/mapas.py (mira el README).
//
// El programa está en app.cpp; cada parte, en su archivo (pantallas, grabación, GPX, ruta...).
