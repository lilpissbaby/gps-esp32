// Simulador del firmware: el programa de verdad (gps/app.cpp) con un GPS, botones, SD y pantalla de mentira.
// Da un paseo alrededor del lago del mapa inventado, pulsa botones como lo harías tú, saca
// una captura de cada pantalla y comprueba lo que el firmware deja en la tarjeta.
//
//   sim <carpeta_sd> <carpeta_capturas>
#include "../../gps/app.cpp"

#include <math.h>

#include <string>
#include <vector>

HardwareSerial Serial, Serial2;
uint32_t g_millis = 0;
bool g_pulsado[40];
uint8_t g_modo[40];
uint32_t g_adcMv = 1960;  // 3,92 V con el divisor a la mitad
bool g_btApagado = false;
WiFiClass WiFi;
SPIClass SPI;
std::string g_raizSd;
bool g_haySd = true;
SDFS SD;

namespace {
const double LAT0 = 40.4153, LON0 = -3.6845, M = 111195.0;  // como tests/sim/preparar.py
std::string capturas;
int fallos = 0;

void exige(bool ok, const char* que) {
  printf("  %s %s\n", ok ? "ok  " : "FALLO", que);
  if (!ok) fallos++;
}

void aGrados(double x, double y, double& lat, double& lon) {
  lat = LAT0 + y / M;
  lon = LON0 + x / (M * cos(LAT0 * M_PI / 180));
}

// ---------------------------------------------------------------- el paseo
struct Paseante {
  double t = -M_PI / 2;   // posición sobre la elipse del paseo (empieza en el sur)
  double vel = 1.25;      // m/s (4,5 km/h)
  bool fijo = false, andando = false, salto = false;
  int64_t utc = 1796830200;  // 2026-12-09 15:30:00 UTC = 16:30 en Madrid
  void punto(double& x, double& y) const { x = -80 + 200 * cos(t); y = 60 + 130 * sin(t); }
  double rumbo() const {
    double e = -200 * sin(t), n = 130 * cos(t);
    return fmod(atan2(e, n) * 180 / M_PI + 360, 360);
  }
  void segundo() {
    utc++;
    if (!andando) return;
    double e = -200 * sin(t), n = 130 * cos(t);
    t += vel / sqrt(e * e + n * n);
  }
} paseante;

std::string frase(const std::string& cuerpo) {
  char b[160];
  nmea::frase(cuerpo.c_str(), b, sizeof b);
  return b;
}

void coordNmea(double v, bool lat, char* out, size_t n) {
  double a = fabs(v);
  int g = static_cast<int>(a);
  double m = (a - g) * 60;
  if (lat) snprintf(out, n, "%02d%08.5f,%c", g, m, v >= 0 ? 'N' : 'S');
  else snprintf(out, n, "%03d%08.5f,%c", g, m, v >= 0 ? 'E' : 'W');
}

struct Sat { int prn, elev, azim, snr; };
const std::vector<Sat> GPS_SATS = {{2, 45, 120, 38}, {5, 12, 300, 22}, {13, 70, 45, 41}, {15, 5, 200, 0},
                                   {18, 33, 90, 30}, {20, 60, 250, 35}, {29, 10, 10, 15}, {24, 25, 160, 27}};
const std::vector<Sat> BD_SATS = {{6, 50, 180, 35}, {9, 20, 60, 28}, {14, 38, 320, 31}};
const std::vector<Sat> GL_SATS = {{68, 22, 140, 24}, {77, 55, 30, 33}};

void gsv(const char* talker, const std::vector<Sat>& s, std::string& out) {
  int total = (static_cast<int>(s.size()) + 3) / 4;
  for (int m = 0; m < total; m++) {
    char b[160];
    int k = snprintf(b, sizeof b, "%sGSV,%d,%d,%02d", talker, total, m + 1, static_cast<int>(s.size()));
    for (size_t i = m * 4; i < s.size() && i < static_cast<size_t>(m * 4 + 4); i++) {
      if (s[i].snr) k += snprintf(b + k, sizeof b - k, ",%02d,%02d,%03d,%02d", s[i].prn, s[i].elev, s[i].azim, s[i].snr);
      else k += snprintf(b + k, sizeof b - k, ",%02d,%02d,%03d,", s[i].prn, s[i].elev, s[i].azim);
    }
    out += frase(b);
  }
}

void emitir() {
  int y, mo, d, h, mi, s;
  hora::deEpoch(paseante.utc, y, mo, d, h, mi, s);
  char hms[16], fecha[8], b[200];
  snprintf(hms, sizeof hms, "%02d%02d%02d.00", h, mi, s);
  snprintf(fecha, sizeof fecha, "%02d%02d%02d", d, mo, y % 100);
  std::string out;
  if (paseante.fijo) {
    double x, yy, lat, lon;
    paseante.punto(x, yy);
    aGrados(x, yy, lat, lon);
    if (paseante.salto) lat += 0.45;  // 50 km más al norte de golpe
    char la[24], lo[24];
    coordNmea(lat, true, la, sizeof la);
    coordNmea(lon, false, lo, sizeof lo);
    double kmh = paseante.andando ? paseante.vel * 3.6 : 0.1;
    snprintf(b, sizeof b, "GNRMC,%s,A,%s,%s,%.2f,%.1f,%s,,,A", hms, la, lo, kmh / 1.852, paseante.rumbo(), fecha);
    out += frase(b);
    snprintf(b, sizeof b, "GNGGA,%s,%s,%s,1,09,0.9,%.1f,M,50.0,M,,", hms, la, lo, 655.0 + yy / 40);
    out += frase(b);
  } else {
    snprintf(b, sizeof b, "GNRMC,%s,V,,,,,,,%s,,,N", hms, fecha);
    out += frase(b);
    snprintf(b, sizeof b, "GNGGA,%s,,,,,0,00,99.9,,,,,,", hms);
    out += frase(b);
  }
  gsv("GP", GPS_SATS, out);
  gsv("BD", BD_SATS, out);
  gsv("GL", GL_SATS, out);
  for (char c : out) Serial2.rx.push_back(c);
}

uint32_t proxNmea = 0;
void correr(uint32_t ms) {
  uint32_t fin = g_millis + ms;
  while (g_millis < fin) {
    if (g_millis >= proxNmea) {
      emitir();
      paseante.segundo();
      proxNmea += 1000;
    }
    loop();
  }
}

void pulsar(int pin, bool largo = false) {
  g_pulsado[pin] = true;
  correr(largo ? 900 : 90);
  g_pulsado[pin] = false;
  correr(150);
}
const int MAS = PIN_BTN_ZOOM_IN, MENOS = PIN_BTN_ZOOM_OUT, OK = PIN_BTN_OK, ATRAS = PIN_BTN_BACK;
void bajar(int n) { for (int i = 0; i < n; i++) pulsar(MENOS); }

void foto(const char* nombre) {
  std::string f = capturas + "/" + nombre + ".ppm";
  lcd.captura(f.c_str());
  printf("  foto %s\n", nombre);
}

std::string leer(const std::string& ruta) {
  FILE* f = fopen((g_raizSd + ruta).c_str(), "rb");
  if (!f) return "";
  std::string s;
  char b[4096];
  for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n);
  fclose(f);
  return s;
}

int cuenta(const std::string& s, const char* que) {
  int n = 0;
  for (size_t p = 0; (p = s.find(que, p)) != std::string::npos; p++) n++;
  return n;
}

bool terminaEn(const std::string& s, const char* fin) {
  size_t n = strlen(fin);
  return s.size() >= n && s.compare(s.size() - n, n, fin) == 0;
}

bool pixel(int x, int y, uint16_t c) { return lcd.fb[y][x] == c; }
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "uso: sim <carpeta_sd> <carpeta_capturas>\n"); return 2; }
  g_raizSd = argv[1];
  capturas = argv[2];

  printf("Arranque\n");
  setup();
  exige(WiFi.modo == WIFI_OFF && g_btApagado, "WiFi y Bluetooth apagados");
  exige(Serial2.out.find("$PCAS04,7*1E\r\n") != std::string::npos, "L76K puesto en GPS + BeiDou + GLONASS");
  exige(nZooms == 3 && zooms[0] == 14 && zooms[2] == 16, "encuentra los zooms 14, 15 y 16 de la SD");
  exige(nPuntos == 2 && nRutas == 2, "lee 2 puntos y 2 rutas de la SD");
  exige(SD.exists("/GPS/ajustes.txt"), "crea GPS/ajustes.txt");
  correr(4000);
  foto("01_buscando");
  exige(pixel(4, BARRA + 2, color::AMBAR), "sin posición: aviso ámbar arriba del mapa");

  printf("Posición y paseo\n");
  paseante.fijo = paseante.andando = true;
  correr(20000);
  exige(modelo.fijo, "tiene posición");
  exige(lcd.jpgs > 0, "dibuja teselas de la SD");
  foto("02_mapa");

  printf("Grabar\n");
  pulsar(OK);
  exige(ui.pantalla() == Pantalla::Menu, "OK abre el menú");
  foto("03_menu");
  pulsar(OK);
  exige(grabando, "«Grabar recorrido» empieza a grabar");
  correr(240000);
  exige(puntosRec > 50, "graba puntos mientras andas");
  foto("04_mapa_grabando");
  pulsar(MAS);
  correr(2500);
  exige(modelo.zoom == 16, "+ acerca el mapa (zoom 16)");
  foto("05_zoom_16");
  pulsar(MENOS);

  printf("Marcar un punto\n");
  pulsar(OK, true);
  exige(nPuntos == 3 && !strcmp(puntos[2].nombre, "P001"), "OK largo guarda el punto P001");
  foto("06_punto_guardado");
  correr(3000);

  printf("Datos y satélites\n");
  pulsar(ATRAS);
  correr(1500);
  exige(ui.pantalla() == Pantalla::Datos, "< pasa a los datos");
  foto("07_datos");
  pulsar(ATRAS);
  correr(1500);
  foto("08_satelites");
  exige(cielo.cuantos() == 13, "13 satélites a la vista (GPS, BeiDou y GLONASS)");
  pulsar(ATRAS);

  printf("Ir a un punto\n");
  pulsar(OK);
  bajar(2);
  pulsar(OK);
  exige(ui.pantalla() == Pantalla::Lista, "abre la lista de puntos");
  bajar(1);
  foto("09_lista_puntos");
  pulsar(OK);
  exige(modelo.destino == 1 && ui.pantalla() == Pantalla::IrA, "elige «Mirador» y enseña la flecha");
  correr(5000);
  foto("10_ir_a");

  printf("Seguir una ruta\n");
  pulsar(ATRAS, true);
  exige(ui.pantalla() == Pantalla::Mapa, "< largo vuelve al mapa");
  pulsar(OK);
  bajar(4);
  pulsar(OK);
  exige(ui.pantalla() == Pantalla::Lista && ui.lista() == Lista::Rutas, "abre la lista de rutas");
  foto("11_lista_rutas");
  int vuelta = !strcmp(rutas[0], "Vuelta al lago") ? 0 : 1;
  for (int i = 0; i < vuelta; i++) pulsar(MENOS);
  pulsar(OK);
  exige(modelo.rutaCargada && ruta.cuantos() == 51, "carga «Vuelta al lago» (51 puntos)");
  correr(4000);
  foto("12_ruta");

  printf("Ajustes\n");
  pulsar(OK);
  pulsar(MAS);
  pulsar(OK);
  exige(ui.pantalla() == Pantalla::Ajustes, "abre los ajustes");
  pulsar(OK);
  foto("13_ajustes");
  pulsar(ATRAS);
  exige(leer("/GPS/ajustes.txt").find("zona_privada_m=1000") != std::string::npos, "guarda la zona privada de 1000 m");
  pulsar(ATRAS);

  printf("Salto imposible\n");
  long antes = puntosRec;
  paseante.salto = true;
  correr(3000);  // 3 segundos de señal falsa (hacen falta 5 seguidos para creérsela)
  exige(modelo.sospechoso, "detecta el salto de 50 km");
  foto("14_salto");
  exige(pixel(4, BARRA + 2, color::ROJO), "aviso rojo de señal sospechosa");
  exige(fabs(modelo.lat - LAT0) < 0.01, "el mapa se queda en la última posición buena");
  paseante.salto = false;
  correr(6000);
  exige(!modelo.sospechoso && puntosRec > antes, "vuelve a grabar con la señal buena");

  printf("Zona privada\n");
  pulsar(OK);
  bajar(6);
  pulsar(OK);
  exige(ajustes.hayCasa, "«Marcar casa aquí» guarda la casa");
  correr(3000);
  long enCasa = puntosRec;
  correr(30000);
  exige(puntosRec == enCasa && modelo.zonaPrivada, "en la zona privada no graba nada");
  foto("15_zona_privada");

  printf("Parar y comprobar los archivos\n");
  pulsar(OK);
  pulsar(OK);
  exige(!grabando, "«Parar la grabación»");
  std::string track = leer(archivoRec);
  printf("  %s: %zu bytes\n", archivoRec, track.size());
  exige(track.find("<?xml") == 0 && terminaEn(track, gpx::PIE_TRACK), "el GPX empieza y acaba bien");
  exige(cuenta(track, "<trkpt") == puntosRec, "tiene todos los puntos grabados");
  exige(track.find("lat=\"40.8") == std::string::npos, "el salto no está en el GPX");
  exige(strstr(archivoRec, "/GPS/RECORRIDOS/2026-12-09_1630") == archivoRec, "se llama con la fecha y la hora de España");
  std::string pts = leer("/GPS/puntos.gpx");
  exige(cuenta(pts, "<wpt") == 3 && pts.find("<name>P001</name>") != std::string::npos && terminaEn(pts, "</gpx>\n"),
        "puntos.gpx conserva los 2 de antes, añade P001 y sigue cerrado");
  pulsar(OK);
  pulsar(OK);  // otra grabación...
  std::string segunda = archivoRec;
  pulsar(OK);
  pulsar(OK);  // ...parar
  pulsar(OK);
  pulsar(OK);  // ...y otra más en el mismo minuto
  exige(grabando && segunda.substr(0, segunda.size() - 4) + "_2.gpx" == archivoRec,
        "otra grabación en el mismo minuto va a _2.gpx");
  pulsar(OK);
  pulsar(OK);
  correr(3000);
  foto("16_mapa_final");

  printf("%s\n", fallos ? "HAY FALLOS" : "Todo bien");
  return fallos ? 1 : 0;
}
