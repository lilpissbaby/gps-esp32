// Programa del GPS (todo el firmware). gps.ino solo tiene la explicación: el IDE de Arduino
// compila este .cpp tal cual, sin añadirle declaraciones por su cuenta.
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <TinyGPS++.h>
#include <WiFi.h>

#include "lgfx_config.h"
#include "lienzo_lgfx.h"

#include "ajustes.h"
#include "battery.h"
#include "botones.h"
#include "geo.h"
#include "gpx.h"
#include "grabacion.h"
#include "hora.h"
#include "interfaz.h"
#include "mapa.h"
#include "nmea.h"
#include "pantallas.h"
#include "pins.h"
#include "ruta.h"

namespace {
const char* const DIR_GPS = "/GPS";
const char* const DIR_REC = "/GPS/RECORRIDOS";
const char* const DIR_RUTAS = "/GPS/RUTAS";
const char* const ARCH_AJUSTES = "/GPS/ajustes.txt";
const char* const ARCH_PUNTOS = "/GPS/puntos.gpx";
const uint32_t GPS_BAUDIOS = 9600;       // el L76K viene a 9600
const int MAX_PUNTOS = 100, MAX_RUTAS = 30, MAX_ZOOMS = 20;
const int PINES[4] = {PIN_BTN_ZOOM_IN, PIN_BTN_ZOOM_OUT, PIN_BTN_OK, PIN_BTN_BACK};

LGFX lcd;
LienzoLgfx lienzo(lcd);
TinyGPSPlus gps;
nmea::Cielo cielo;
Interfaz ui;
Ajustes ajustes;
Filtro filtro;
Modelo modelo;
Ruta ruta, trazo;
Pulsador botones[4];

PuntoGuardado puntos[MAX_PUNTOS];
int nPuntos = 0;
char rutas[MAX_RUTAS][24];       // nombre que se ve
char rutasArch[MAX_RUTAS][40];   // nombre del archivo
int nRutas = 0;
int zooms[MAX_ZOOMS];
int nZooms = 0;
bool sdOk = false;
double mapaLat = 40.416775, mapaLon = -3.703790;  // centro de los mapas (MAP/info.txt)

// Grabación
bool grabando = false;
char archivoRec[64] = "";
int64_t inicioRec = 0;
long puntosRec = 0;
char pendiente[1400];
size_t lenPend = 0;
uint32_t ultimoVolcado = 0;

// Avisos y dibujo
char aviso[48] = "";
bool avisoGrave = false;
uint32_t avisoHasta = 0;
bool redibujar = true;
uint32_t ultimoMapa = 0, ultimaBarra = 0, ultimaPantalla = 0, ultimaBateria = 0, ultimaUltima = 0;
geo::Px centroDibujado{0, 0};
int zoomDibujado = -1;
long trazoDibujado = 0;
int estadoDibujado = -1;
bool fijoAntes = false;
bool hayBuena = false;
double latBuena = 0, lonBuena = 0;  // última posición que no era un salto imposible
int64_t utcAhora = 0;

// ---------------------------------------------------------------- tarjeta SD
bool crearArchivo(const char* ruta, const char* cabecera, const char* pie) {
  File f = SD.open(ruta, FILE_WRITE);
  if (!f) return false;
  f.print(cabecera);
  f.print(pie);
  f.close();
  return true;
}

// Añade texto justo antes del pie, para que el archivo siempre quede cerrado y válido.
bool anadirAntesDelPie(const char* ruta, const char* pie, const char* texto) {
  File f = SD.open(ruta, "r+");
  if (!f) return false;
  size_t n = f.size(), lp = strlen(pie);
  if (n < lp) { f.close(); return false; }
  f.seek(n - lp);
  f.print(texto);
  f.print(pie);
  f.close();
  return true;
}

void guardarAjustes() {
  if (!sdOk) return;
  char b[700];
  escribirAjustes(ajustes, b, sizeof b);
  File f = SD.open(ARCH_AJUSTES, FILE_WRITE);
  if (!f) return;
  f.print(b);
  f.close();
}

void leerAjustesSD() {
  File f = SD.open(ARCH_AJUSTES);
  if (!f) { guardarAjustes(); return; }
  char b[900];
  size_t n = f.read(reinterpret_cast<uint8_t*>(b), sizeof b - 1);
  b[n] = 0;
  f.close();
  leerAjustes(b, ajustes);
}

OpcionesGrabacion opcionesGrabacion() {
  OpcionesGrabacion o;
  o.hayCasa = ajustes.hayCasa;
  o.casaLat = ajustes.casaLat;
  o.casaLon = ajustes.casaLon;
  o.radioPrivadoM = ajustes.zonaPrivadaM;
  o.velMaxKmh = ajustes.velMaxKmh;
  o.intervaloS = ajustes.intervaloS;
  return o;
}

bool esNumero(const char* s) {
  if (!*s) return false;
  for (; *s; s++) if (*s < '0' || *s > '9') return false;
  return true;
}

const char* baseName(const char* p) {
  const char* b = strrchr(p, '/');
  return b ? b + 1 : p;
}

void buscarZooms() {
  nZooms = 0;
  File d = SD.open("/MAP");
  if (!d || !d.isDirectory()) return;
  for (File e = d.openNextFile(); e; e = d.openNextFile()) {
    const char* n = baseName(e.name());
    if (e.isDirectory() && esNumero(n) && nZooms < MAX_ZOOMS) zooms[nZooms++] = atoi(n);
    e.close();
  }
  d.close();
  for (int i = 1; i < nZooms; i++)
    for (int j = i; j > 0 && zooms[j] < zooms[j - 1]; j--) { int t = zooms[j]; zooms[j] = zooms[j - 1]; zooms[j - 1] = t; }
  File f = SD.open("/MAP/info.txt");  // centro=lat,lon
  if (f) {
    char b[200];
    size_t n = f.read(reinterpret_cast<uint8_t*>(b), sizeof b - 1);
    b[n] = 0;
    f.close();
    const char* c = strstr(b, "centro=");
    if (c) sscanf(c + 7, "%lf,%lf", &mapaLat, &mapaLon);
  }
}

// Lee un archivo de la SD trozo a trozo y se lo pasa al lector de GPX.
void leerGpx(const char* ruta, gpx::Lector& l) {
  File f = SD.open(ruta);
  if (!f) return;
  uint8_t b[256];
  for (size_t n; (n = f.read(b, sizeof b)) > 0;)
    for (size_t i = 0; i < n; i++) l.feed(static_cast<char>(b[i]));
  f.close();
}

void alPunto(void*, gpx::Tipo t, double lat, double lon, const char* nombre) {
  if (t != gpx::Tipo::Waypoint || nPuntos >= MAX_PUNTOS) return;
  PuntoGuardado& p = puntos[nPuntos++];
  snprintf(p.nombre, sizeof p.nombre, "%s", *nombre ? nombre : "Punto");
  p.lat = static_cast<float>(lat);
  p.lon = static_cast<float>(lon);
}

void cargarPuntos() {
  nPuntos = 0;
  gpx::Lector l(alPunto, nullptr);
  leerGpx(ARCH_PUNTOS, l);
}

bool terminaEnGpx(const char* n) {
  size_t k = strlen(n);
  return k > 4 && (!strcmp(n + k - 4, ".gpx") || !strcmp(n + k - 4, ".GPX"));
}

void listarRutas() {
  nRutas = 0;
  File d = SD.open(DIR_RUTAS);
  if (!d || !d.isDirectory()) return;
  for (File e = d.openNextFile(); e && nRutas < MAX_RUTAS; e = d.openNextFile()) {
    const char* n = baseName(e.name());
    if (!e.isDirectory() && terminaEnGpx(n) && n[0] != '.') {
      snprintf(rutasArch[nRutas], sizeof rutasArch[0], "%s", n);
      snprintf(rutas[nRutas], sizeof rutas[0], "%.*s", static_cast<int>(strlen(n) - 4), n);
      nRutas++;
    }
    e.close();
  }
  d.close();
}

struct LecturaRuta { int trk, wpt; };
void alPuntoDeRuta(void* ctx, gpx::Tipo t, double lat, double lon, const char*) {
  LecturaRuta* r = static_cast<LecturaRuta*>(ctx);
  if (t == gpx::Tipo::Waypoint) { r->wpt++; return; }
  r->trk++;
  ruta.anadir(lat, lon);
}
void alWaypointDeRuta(void*, gpx::Tipo t, double lat, double lon, const char*) {
  if (t == gpx::Tipo::Waypoint) ruta.anadir(lat, lon);
}

// ---------------------------------------------------------------- avisos
void avisar(const char* t, bool grave = false) {
  snprintf(aviso, sizeof aviso, "%s", t);
  avisoGrave = grave;
  avisoHasta = millis() + 2500;
  dibujarAviso(lienzo, aviso, grave);
  Serial.printf("Aviso: %s\n", t);
}

// ---------------------------------------------------------------- acciones del menú
void volcar() {
  if (!lenPend) return;
  if (!anadirAntesDelPie(archivoRec, gpx::PIE_TRACK, pendiente)) avisar("No se pudo grabar en la SD", true);
  lenPend = 0;
  ultimoVolcado = millis();
}

void empezarGrabar() {
  if (!sdOk) { avisar("Sin tarjeta SD", true); return; }
  char nombre[24] = "Recorrido";
  if (utcAhora) {
    int y, mo, d, h, mi, s;
    hora::deEpoch(hora::local(utcAhora, ajustes.huso, ajustes.verano), y, mo, d, h, mi, s);
    snprintf(nombre, sizeof nombre, "%04d-%02d-%02d %02d:%02d", y, mo, d, h, mi);
    snprintf(archivoRec, sizeof archivoRec, "%s/%04d-%02d-%02d_%02d%02d.gpx", DIR_REC, y, mo, d, h, mi);
  } else {
    snprintf(archivoRec, sizeof archivoRec, "%s/sin_hora.gpx", DIR_REC);
  }
  char base[48];  // si ya existe (dos grabaciones en el mismo minuto): _2, _3...
  snprintf(base, sizeof base, "%.*s", static_cast<int>(strlen(archivoRec) - 4), archivoRec);
  for (int k = 2; SD.exists(archivoRec) && k < 100; k++) snprintf(archivoRec, sizeof archivoRec, "%s_%d.gpx", base, k);
  char cab[400];
  gpx::cabeceraTrack(cab, sizeof cab, nombre);
  if (!crearArchivo(archivoRec, cab, gpx::PIE_TRACK)) { avisar("No se pudo crear el archivo", true); return; }
  filtro.reiniciar();
  trazo.limpiar();
  grabando = true;
  inicioRec = utcAhora;
  puntosRec = 0;
  lenPend = 0;
  ultimoVolcado = millis();
  avisar("Grabando el recorrido");
}

void pararGrabar() {
  volcar();
  grabando = false;
  char d[16], t[40];
  geo::textoDistancia(filtro.recorrido(), d, sizeof d);
  snprintf(t, sizeof t, "Guardado: %s", d);
  avisar(t);
}

void anotar(const Fijo& f) {
  char b[160];
  if (filtro.tomarNuevoTramo() && puntosRec > 0 && lenPend + strlen(gpx::NUEVO_TRAMO) < sizeof pendiente) {
    strcpy(pendiente + lenPend, gpx::NUEVO_TRAMO);
    lenPend += strlen(gpx::NUEVO_TRAMO);
  }
  gpx::puntoTrack(b, sizeof b, f.lat, f.lon, f.ele, f.t);
  size_t n = strlen(b);
  if (lenPend + n >= sizeof pendiente) volcar();
  memcpy(pendiente + lenPend, b, n + 1);
  lenPend += n;
  puntosRec++;
  trazo.anadir(f.lat, f.lon);
}

void marcarPunto() {
  if (!modelo.fijo) { avisar("Aún sin posición", true); return; }
  if (!sdOk) { avisar("Sin tarjeta SD", true); return; }
  int siguiente = 1;
  for (int i = 0; i < nPuntos; i++)
    if (puntos[i].nombre[0] == 'P' && esNumero(puntos[i].nombre + 1) && atoi(puntos[i].nombre + 1) >= siguiente)
      siguiente = atoi(puntos[i].nombre + 1) + 1;
  char nombre[12], b[220];
  snprintf(nombre, sizeof nombre, "P%03d", siguiente);
  if (!SD.exists(ARCH_PUNTOS)) {
    gpx::cabeceraPuntos(b, sizeof b);
    crearArchivo(ARCH_PUNTOS, b, gpx::PIE_PUNTOS);
  }
  gpx::waypoint(b, sizeof b, modelo.lat, modelo.lon, modelo.ele, utcAhora, nombre);
  if (!anadirAntesDelPie(ARCH_PUNTOS, gpx::PIE_PUNTOS, b)) { avisar("No se pudo guardar", true); return; }
  if (nPuntos < MAX_PUNTOS) {
    snprintf(puntos[nPuntos].nombre, sizeof puntos[0].nombre, "%s", nombre);
    puntos[nPuntos].lat = static_cast<float>(modelo.lat);
    puntos[nPuntos].lon = static_cast<float>(modelo.lon);
    nPuntos++;
  }
  char t[32];
  snprintf(t, sizeof t, "Punto %s guardado", nombre);
  avisar(t);
}

void cargarRuta(int i) {
  if (i < 0 || i >= nRutas) return;
  char p[80];
  snprintf(p, sizeof p, "%s/%s", DIR_RUTAS, rutasArch[i]);
  ruta.limpiar();
  LecturaRuta r{0, 0};
  {
    gpx::Lector l(alPuntoDeRuta, &r);
    leerGpx(p, l);
  }
  if (r.trk == 0 && r.wpt > 1) {  // solo trae puntos sueltos: se siguen en orden
    gpx::Lector l(alWaypointDeRuta, nullptr);
    leerGpx(p, l);
  }
  ruta.terminar();
  if (ruta.cuantos() < 2) {
    modelo.rutaCargada = false;
    avisar("Esa ruta no tiene puntos", true);
    return;
  }
  modelo.rutaCargada = true;
  snprintf(modelo.nombreRuta, sizeof modelo.nombreRuta, "%s", rutas[i]);
  char d[16], t[40];
  geo::textoDistancia(ruta.longitud(), d, sizeof d);
  snprintf(t, sizeof t, "Ruta de %s", d);
  avisar(t);
}

void aplicarGiro() { lcd.setRotation(ajustes.girar ? (PANTALLA_ROTACION + 2) % 4 : PANTALLA_ROTACION); }

Contexto contexto() {
  Contexto c;
  c.grabando = grabando;
  c.irActivo = modelo.destino >= 0;
  c.rutaCargada = modelo.rutaCargada;
  c.hayCasa = ajustes.hayCasa;
  c.nPuntos = nPuntos;
  c.nRutas = nRutas;
  c.nAjustes = static_cast<int>(Ajuste::N);
  return c;
}

void ejecutar(const Resultado& r) {
  switch (r.orden) {
    case Orden::Nada: return;
    case Orden::Redibujar: break;
    case Orden::ZoomMas:
    case Orden::ZoomMenos: {
      int paso = r.orden == Orden::ZoomMas ? 1 : -1;
      int z = nZooms ? zoomSiguiente(zooms, nZooms, modelo.zoom, paso) : modelo.zoom + paso;
      if (z < 3) z = 3;
      if (z > 18) z = 18;
      if (z == modelo.zoom) return;
      modelo.zoom = ajustes.zoom = z;
      return;  // el mapa se redibuja solo al ver el zoom nuevo
    }
    case Orden::Grabar: empezarGrabar(); break;
    case Orden::Parar: pararGrabar(); break;
    case Orden::MarcarPunto: marcarPunto(); break;
    case Orden::IrA: modelo.destino = r.indice; break;
    case Orden::DejarDeIr: modelo.destino = -1; break;
    case Orden::CargarRuta: cargarRuta(r.indice); break;
    case Orden::QuitarRuta: modelo.rutaCargada = false; ruta.limpiar(); break;
    case Orden::MarcarCasa:
      if (!modelo.fijo) { avisar("Aún sin posición", true); break; }
      ajustes.hayCasa = true;
      ajustes.casaLat = modelo.lat;
      ajustes.casaLon = modelo.lon;
      if (!ajustes.zonaPrivadaM) ajustes.zonaPrivadaM = 500;
      guardarAjustes();
      filtro.opciones(opcionesGrabacion());
      avisar("Casa marcada");
      break;
    case Orden::BorrarCasa:
      ajustes.hayCasa = false;
      guardarAjustes();
      filtro.opciones(opcionesGrabacion());
      avisar("Casa borrada");
      break;
    case Orden::CambiarAjuste:
      cambiarAjuste(ajustes, static_cast<Ajuste>(r.indice));
      if (static_cast<Ajuste>(r.indice) == Ajuste::Girar) aplicarGiro();
      break;
    case Orden::GuardarAjustes:
      guardarAjustes();
      filtro.opciones(opcionesGrabacion());
      break;
  }
  redibujar = true;
}

// ---------------------------------------------------------------- GPS y batería
void leerGps() {
  while (Serial2.available()) {
    char c = static_cast<char>(Serial2.read());
    gps.encode(c);
    cielo.feed(c);
  }
  if (gps.date.isValid() && gps.time.isValid() && gps.date.year() > 2020)
    utcAhora = hora::aEpoch(gps.date.year(), gps.date.month(), gps.date.day(), gps.time.hour(),
                            gps.time.minute(), gps.time.second());
  modelo.fijo = gps.location.isValid() && gps.location.age() < 3000;
  modelo.satsUso = gps.satellites.isValid() ? static_cast<int>(gps.satellites.value()) : 0;
  if (!gps.location.isUpdated()) return;
  modelo.lat = gps.location.lat();
  modelo.lon = gps.location.lng();
  modelo.ele = static_cast<float>(gps.altitude.meters());
  modelo.velKmh = static_cast<float>(gps.speed.kmph());
  if (gps.course.isValid()) modelo.rumbo = static_cast<float>(gps.course.deg());
  modelo.hdop = gps.hdop.isValid() ? static_cast<float>(gps.hdop.hdop()) : 99;
  if (!utcAhora) return;
  Fijo f{true, modelo.lat, modelo.lon, modelo.ele, utcAhora};
  Decision d = filtro.mirar(f);
  if (d == Decision::Sospechoso && hayBuena) {  // no te mueve el mapa a un sitio imposible
    modelo.lat = latBuena;
    modelo.lon = lonBuena;
  } else {
    latBuena = modelo.lat;
    lonBuena = modelo.lon;
    hayBuena = true;
  }
  modelo.sospechoso = filtro.sospechoso();
  modelo.zonaPrivada = filtro.enZonaPrivada();
  if (grabando && d == Decision::Grabar) anotar(f);
}

void leerBateria() {
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_BATTERY);
  modelo.voltios = batteryVolts(mv / 16, BATTERY_DIVIDER_RATIO);
  modelo.bateria = batteryPercent(modelo.voltios);
}

void actualizarModelo() {
  if (utcAhora) {
    int y, mo, d, h, mi, s;
    hora::deEpoch(hora::local(utcAhora, ajustes.huso, ajustes.verano), y, mo, d, h, mi, s);
    snprintf(modelo.hora, sizeof modelo.hora, "%02d:%02d:%02d", h, mi, s);
    snprintf(modelo.fecha, sizeof modelo.fecha, "%02d/%02d/%04d", d, mo, y);
  }
  if (modelo.fijo) { modelo.cLat = modelo.lat; modelo.cLon = modelo.lon; }
  modelo.grabando = grabando;
  modelo.recorrido = filtro.recorrido();
  modelo.puntos = puntosRec;
  modelo.segundosGrab = grabando && utcAhora && inicioRec ? static_cast<long>(utcAhora - inicioRec) : 0;
  modelo.nPuntosG = nPuntos;
  modelo.nRutas = nRutas;
  modelo.sd = sdOk;
  modelo.hayMapa = nZooms > 0;
  if (modelo.fijo && !fijoAntes) avisar("Posición encontrada");
  fijoAntes = modelo.fijo;
}

// Guarda la última posición de vez en cuando, para que el mapa salga ahí al encender.
void recordarPosicion(uint32_t ahora) {
  if (!modelo.fijo || ahora - ultimaUltima < 600000UL) return;
  if (ajustes.hayUltima && geo::distancia(ajustes.ultimaLat, ajustes.ultimaLon, modelo.lat, modelo.lon) < 200) return;
  ultimaUltima = ahora;
  ajustes.hayUltima = true;
  ajustes.ultimaLat = modelo.lat;
  ajustes.ultimaLon = modelo.lon;
  guardarAjustes();
}

// ---------------------------------------------------------------- dibujo
void dibujarTodo(uint32_t ahora) {
  dibujarBarra(lienzo, modelo);
  dibujarPantalla(lienzo, ui, contexto(), modelo, ajustes);
  if (ui.pantalla() == Pantalla::Mapa) {
    centroDibujado = geo::aPixel(modelo.cLat, modelo.cLon, modelo.zoom);
    zoomDibujado = modelo.zoom;
    trazoDibujado = puntosRec;
    ultimoMapa = ahora;
  }
  if (avisoHasta) dibujarAviso(lienzo, aviso, avisoGrave);
  ultimaBarra = ultimaPantalla = ahora;
  redibujar = false;
}

void refrescar(uint32_t ahora) {
  if (avisoHasta && static_cast<int32_t>(ahora - avisoHasta) >= 0) { avisoHasta = 0; redibujar = true; }
  if (redibujar) { dibujarTodo(ahora); return; }
  Pantalla p = ui.pantalla();
  int estado = modelo.fijo | modelo.sospechoso << 1 | modelo.zonaPrivada << 2 | grabando << 3;
  if (estado != estadoDibujado) {  // cambian los avisos del mapa o la barra
    estadoDibujado = estado;
    dibujarTodo(ahora);
    return;
  }
  if (p == Pantalla::Mapa) {
    geo::Px c = geo::aPixel(modelo.cLat, modelo.cLon, modelo.zoom);
    bool movido = fabs(c.x - centroDibujado.x) + fabs(c.y - centroDibujado.y) > 8;
    bool nuevo = puntosRec != trazoDibujado && ahora - ultimoMapa > 15000;  // el trazo, sin gastar batería
    if (modelo.zoom != zoomDibujado || ((movido || nuevo) && ahora - ultimoMapa > 1500)) {
      dibujarTodo(ahora);
      return;
    }
  } else if ((p == Pantalla::Datos || p == Pantalla::Satelites || p == Pantalla::IrA) && ahora - ultimaPantalla >= 1000) {
    dibujarTodo(ahora);
    return;
  }
  if (ahora - ultimaBarra >= 1000) {
    dibujarBarra(lienzo, modelo);
    ultimaBarra = ahora;
  }
}

void portada(const char* texto) {
  lcd.fillScreen(color::FONDO);
  lienzo.texto(ANCHO / 2, 120, "GPS ESP32", Letra::Gra, color::TEXTO, Alinea::Centro);
  lienzo.texto(ANCHO / 2, 165, texto, Letra::Peq, color::TENUE, Alinea::Centro);
}
}  // namespace

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_OFF);  // radios apagadas: nadie puede conectarse y gasta menos
  btStop();
  for (int p : PINES) pinMode(p, INPUT_PULLUP);
  lcd.init();
  aplicarGiro();
  portada("Leyendo la tarjeta...");

  sdOk = SD.begin(PIN_SD_CS, SPI, 16000000) || SD.begin(PIN_SD_CS, SPI, 4000000);
  if (sdOk) {
    if (!SD.exists(DIR_GPS)) SD.mkdir(DIR_GPS);
    if (!SD.exists(DIR_REC)) SD.mkdir(DIR_REC);
    if (!SD.exists(DIR_RUTAS)) SD.mkdir(DIR_RUTAS);
    leerAjustesSD();
    aplicarGiro();
    buscarZooms();
    cargarPuntos();
    listarRutas();
  }
  filtro.opciones(opcionesGrabacion());
  modelo.zoom = nZooms ? zoomSiguiente(zooms, nZooms, ajustes.zoom - 1, 1) : ajustes.zoom;
  modelo.cLat = ajustes.hayUltima ? ajustes.ultimaLat : mapaLat;
  modelo.cLon = ajustes.hayUltima ? ajustes.ultimaLon : mapaLon;
  modelo.cielo = &cielo;
  modelo.trazo = &trazo;
  modelo.ruta = &ruta;
  modelo.puntosG = puntos;
  modelo.nombresRutas = rutas;

  Serial2.begin(GPS_BAUDIOS, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
  char cmd[32];
  nmea::frase("PCAS04,7", cmd, sizeof cmd);  // L76K: GPS + BeiDou + GLONASS
  Serial2.print(cmd);
  leerBateria();
  Serial.printf("GPS v1: SD %s, %d zooms de mapa, %d puntos, %d rutas\n", sdOk ? "OK" : "NO", nZooms, nPuntos, nRutas);
  if (!sdOk) avisar("Sin tarjeta SD", true);
  redibujar = true;
}

void loop() {
  uint32_t ahora = millis();
  leerGps();
  for (int i = 0; i < 4; i++) {
    Pulsacion p = botones[i].update(digitalRead(PINES[i]) == LOW, ahora);
    if (p != Pulsacion::Ninguna) ejecutar(ui.boton(static_cast<Boton>(i), p, contexto()));
  }
  if (ahora - ultimaBateria >= 5000) { leerBateria(); ultimaBateria = ahora; }
  if (grabando && lenPend && (ahora - ultimoVolcado >= 10000)) volcar();
  recordarPosicion(ahora);
  actualizarModelo();
  refrescar(ahora);
  delay(5);
}
