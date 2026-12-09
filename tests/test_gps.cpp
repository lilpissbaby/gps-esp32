// Pruebas de la lógica del firmware (gps/), en el PC.
#include <math.h>
#include <string.h>
#include <string>
#include <vector>

#include "unity.h"
#include "ajustes.h"
#include "botones.h"
#include "geo.h"
#include "gpx.h"
#include "grabacion.h"
#include "hora.h"
#include "interfaz.h"
#include "mapa.h"
#include "nmea.h"
#include "ruta.h"

void setUp() {}
void tearDown() {}

static const double SOL_LAT = 40.416775, SOL_LON = -3.703790;
static const int64_t T0 = 1796832845;  // 2026-12-09 16:14:05 UTC

// Punto a dx metros al este y dy al norte de otro.
static void mover(double lat, double lon, double dx, double dy, double& olat, double& olon) {
  olat = lat + dy / 111195.0;
  olon = lon + dx / (111195.0 * cos(lat * M_PI / 180));
}

// ------------------------------------------------------------------ geo
void test_distancia_madrid_barcelona() {
  TEST_ASSERT_DOUBLE_WITHIN(50, 505443.6, geo::distancia(SOL_LAT, SOL_LON, 41.385064, 2.173403));
}
void test_rumbo_madrid_barcelona() {
  TEST_ASSERT_DOUBLE_WITHIN(0.05, 75.789, geo::rumbo(SOL_LAT, SOL_LON, 41.385064, 2.173403));
}
void test_cardinales() {
  TEST_ASSERT_EQUAL_STRING("N", geo::cardinal(0));
  TEST_ASSERT_EQUAL_STRING("NE", geo::cardinal(44));
  TEST_ASSERT_EQUAL_STRING("E", geo::cardinal(90));
  TEST_ASSERT_EQUAL_STRING("S", geo::cardinal(200));
  TEST_ASSERT_EQUAL_STRING("O", geo::cardinal(250));
  TEST_ASSERT_EQUAL_STRING("N", geo::cardinal(350));
}
void test_pixel_de_mapa_y_vuelta() {
  geo::Px p = geo::aPixel(SOL_LAT, SOL_LON, 15);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 4107999.44, p.x);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 3163035.65, p.y);
  double lat, lon;
  geo::dePixel(p, 15, lat, lon);
  TEST_ASSERT_DOUBLE_WITHIN(1e-7, SOL_LAT, lat);
  TEST_ASSERT_DOUBLE_WITHIN(1e-7, SOL_LON, lon);
}
void test_textos_de_distancia() {
  char b[16];
  geo::textoDistancia(850, b, sizeof b);    TEST_ASSERT_EQUAL_STRING("850 m", b);
  geo::textoDistancia(1240, b, sizeof b);   TEST_ASSERT_EQUAL_STRING("1,24 km", b);
  geo::textoDistancia(12340, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("12,3 km", b);
  geo::textoDistancia(125400, b, sizeof b); TEST_ASSERT_EQUAL_STRING("125 km", b);
  geo::textoDistancia(999.7, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("1,00 km", b);
}
void test_textos_de_coordenadas() {
  char b[24];
  geo::textoGrados(SOL_LAT, true, b, sizeof b);   TEST_ASSERT_EQUAL_STRING("40,41678° N", b);
  geo::textoGrados(SOL_LON, false, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("3,70379° O", b);
  geo::textoGMS(SOL_LAT, true, b, sizeof b);      TEST_ASSERT_EQUAL_STRING("40°25'00,4\" N", b);
}

// ------------------------------------------------------------------ hora
void test_epoch_ida_y_vuelta() {
  TEST_ASSERT_EQUAL_INT64(T0, hora::aEpoch(2026, 12, 9, 16, 14, 5));
  int y, mo, d, h, mi, s;
  hora::deEpoch(T0, y, mo, d, h, mi, s);
  TEST_ASSERT_EQUAL(2026, y); TEST_ASSERT_EQUAL(12, mo); TEST_ASSERT_EQUAL(9, d);
  TEST_ASSERT_EQUAL(16, h);   TEST_ASSERT_EQUAL(14, mi); TEST_ASSERT_EQUAL(5, s);
}
void test_horario_de_verano_2026() {
  TEST_ASSERT_FALSE(hora::esVeranoUE(1774746000 - 1));  // 29-3-2026 00:59:59 UTC
  TEST_ASSERT_TRUE(hora::esVeranoUE(1774746000));       // 29-3-2026 01:00 UTC
  TEST_ASSERT_TRUE(hora::esVeranoUE(1792890000 - 1));   // 25-10-2026 00:59:59 UTC
  TEST_ASSERT_FALSE(hora::esVeranoUE(1792890000));      // 25-10-2026 01:00 UTC
}
void test_hora_de_espana() {
  TEST_ASSERT_EQUAL_INT64(T0 + 3600, hora::local(T0, 1, true));           // invierno: +1
  TEST_ASSERT_EQUAL_INT64(1774746000 + 7200, hora::local(1774746000, 1, true));  // verano: +2
  TEST_ASSERT_EQUAL_INT64(T0, hora::local(T0, 0, true));                  // Canarias en invierno
}
void test_hora_iso_para_gpx() {
  char b[24];
  hora::isoUtc(T0, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("2026-12-09T16:14:05Z", b);
}

// ------------------------------------------------------------------ nmea
void test_comando_del_l76k() {
  TEST_ASSERT_EQUAL_HEX8(0x1E, nmea::checksum("PCAS04,7"));
  char b[32];
  nmea::frase("PCAS04,7", b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("$PCAS04,7*1E\r\n", b);
}
static void dar(nmea::Cielo& c, const char* s) { while (*s) c.feed(*s++); }
static const char* GSV1 = "$GPGSV,2,1,07,02,45,120,38,05,12,300,22,13,70,045,41,15,05,200,*71\r\n";
static const char* GSV2 = "$GPGSV,2,2,07,18,33,090,30,20,60,250,,29,10,010,15,1*5C\r\n";
static const char* BDGSV = "$BDGSV,1,1,02,06,50,180,35,09,20,060,28,1*7C\r\n";
void test_satelites_se_publican_al_completar_el_ciclo() {
  nmea::Cielo c;
  dar(c, GSV1);
  TEST_ASSERT_EQUAL(0, c.cuantos());
  dar(c, GSV2);
  TEST_ASSERT_EQUAL(7, c.cuantos());
  dar(c, BDGSV);
  TEST_ASSERT_EQUAL(9, c.cuantos());
  TEST_ASSERT_EQUAL(7, c.oidos());
  const nmea::Satelite& s = c.sat(0);
  TEST_ASSERT_EQUAL(nmea::Sistema::GPS, s.sis);
  TEST_ASSERT_EQUAL(2, s.prn); TEST_ASSERT_EQUAL(45, s.elev);
  TEST_ASSERT_EQUAL(120, s.azim); TEST_ASSERT_EQUAL(38, s.snr);
  TEST_ASSERT_EQUAL(-1, c.sat(3).snr);  // el 15 no se oye
  bool hayBeidou = false;
  for (int i = 0; i < c.cuantos(); i++) hayBeidou |= c.sat(i).sis == nmea::Sistema::BeiDou;
  TEST_ASSERT_TRUE(hayBeidou);
}
void test_un_ciclo_nuevo_sustituye_solo_a_su_sistema() {
  nmea::Cielo c;
  dar(c, GSV1); dar(c, GSV2); dar(c, BDGSV);
  dar(c, "$GPGSV,1,1,01,07,10,100,20*4D\r\n");
  TEST_ASSERT_EQUAL(3, c.cuantos());  // 1 GPS + 2 BeiDou
}
void test_frase_con_checksum_mal_no_cuenta() {
  nmea::Cielo c;
  dar(c, "$GPGSV,1,1,01,07,10,100,20*00\r\n");
  TEST_ASSERT_EQUAL(0, c.cuantos());
}

// ------------------------------------------------------------------ grabación
static Fijo fijo(double lat, double lon, int64_t t) { return Fijo{true, lat, lon, 650.0f, t}; }
void test_graba_solo_cuando_te_mueves() {
  Filtro f;
  TEST_ASSERT_EQUAL(Decision::Grabar, f.mirar(fijo(SOL_LAT, SOL_LON, T0)));
  TEST_ASSERT_EQUAL(Decision::Saltar, f.mirar(fijo(SOL_LAT, SOL_LON, T0 + 1)));   // antes del intervalo
  TEST_ASSERT_EQUAL(Decision::Saltar, f.mirar(fijo(SOL_LAT, SOL_LON, T0 + 5)));   // quieto
  double la, lo;
  mover(SOL_LAT, SOL_LON, 0, 10, la, lo);
  TEST_ASSERT_EQUAL(Decision::Grabar, f.mirar(fijo(la, lo, T0 + 7)));
  TEST_ASSERT_DOUBLE_WITHIN(0.2, 10, f.recorrido());
}
void test_el_temblor_parado_no_suma_distancia() {
  Filtro f;
  double la, lo;
  for (int i = 0; i < 20; i++) {
    mover(SOL_LAT, SOL_LON, (i % 2) * 1.5, 0, la, lo);
    f.mirar(fijo(la, lo, T0 + i * 3));
  }
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0, f.recorrido());
}
void test_un_salto_imposible_no_se_graba() {
  Filtro f;
  f.mirar(fijo(SOL_LAT, SOL_LON, T0));
  TEST_ASSERT_EQUAL(Decision::Sospechoso, f.mirar(fijo(SOL_LAT + 0.5, SOL_LON, T0 + 2)));  // 55 km en 2 s
  TEST_ASSERT_TRUE(f.sospechoso());
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0, f.recorrido());
  double la, lo;
  mover(SOL_LAT, SOL_LON, 0, 20, la, lo);
  TEST_ASSERT_EQUAL(Decision::Grabar, f.mirar(fijo(la, lo, T0 + 4)));
  TEST_ASSERT_FALSE(f.sospechoso());
}
void test_si_el_salto_se_mantiene_se_acepta_con_tramo_nuevo() {
  Filtro f;
  f.mirar(fijo(SOL_LAT, SOL_LON, T0));
  f.tomarNuevoTramo();
  Decision d = Decision::Saltar;
  for (int i = 1; i <= Filtro::SALTOS_PARA_ACEPTAR; i++) {
    double la, lo;
    mover(SOL_LAT + 0.5, SOL_LON, 0, i * 10.0, la, lo);
    d = f.mirar(fijo(la, lo, T0 + i * 2));
    if (i < Filtro::SALTOS_PARA_ACEPTAR) TEST_ASSERT_EQUAL(Decision::Sospechoso, d);
  }
  TEST_ASSERT_EQUAL(Decision::Grabar, d);
  TEST_ASSERT_TRUE(f.tomarNuevoTramo());
}
void test_zona_privada_y_tramo_nuevo_al_salir() {
  OpcionesGrabacion o;
  o.hayCasa = true; o.casaLat = SOL_LAT; o.casaLon = SOL_LON; o.radioPrivadoM = 500;
  Filtro f(o);
  double la, lo;
  mover(SOL_LAT, SOL_LON, 100, 0, la, lo);
  TEST_ASSERT_EQUAL(Decision::ZonaPrivada, f.mirar(fijo(la, lo, T0)));
  TEST_ASSERT_TRUE(f.enZonaPrivada());
  mover(SOL_LAT, SOL_LON, 300, 0, la, lo);
  TEST_ASSERT_EQUAL(Decision::ZonaPrivada, f.mirar(fijo(la, lo, T0 + 20)));
  mover(SOL_LAT, SOL_LON, 700, 0, la, lo);
  TEST_ASSERT_EQUAL(Decision::Grabar, f.mirar(fijo(la, lo, T0 + 40)));
  TEST_ASSERT_FALSE(f.enZonaPrivada());
  TEST_ASSERT_TRUE(f.tomarNuevoTramo());
  TEST_ASSERT_FALSE(f.tomarNuevoTramo());
}
void test_sin_fijo_no_hace_nada() {
  Filtro f;
  TEST_ASSERT_EQUAL(Decision::SinFijo, f.mirar(Fijo{false, 0, 0, 0, T0}));
}

// ------------------------------------------------------------------ gpx
void test_punto_de_track() {
  char b[160];
  gpx::puntoTrack(b, sizeof b, SOL_LAT, SOL_LON, 655.0f, T0);
  TEST_ASSERT_EQUAL_STRING("<trkpt lat=\"40.416775\" lon=\"-3.703790\"><ele>655.0</ele>"
                           "<time>2026-12-09T16:14:05Z</time></trkpt>\n", b);
}
void test_cabecera_y_pie_forman_un_gpx_valido() {
  char b[400];
  gpx::cabeceraTrack(b, sizeof b, "2026-12-09 17:14");
  std::string s = std::string(b) + gpx::PIE_TRACK;
  TEST_ASSERT_TRUE(s.find("<?xml") == 0);
  TEST_ASSERT_TRUE(s.find("<trk><name>2026-12-09 17:14</name>") != std::string::npos);
  TEST_ASSERT_TRUE(s.find("<trkseg>\n</trkseg>\n</trk>\n</gpx>\n") != std::string::npos);
}
void test_waypoint_escapa_el_nombre() {
  char b[200];
  gpx::waypoint(b, sizeof b, 40.5, -3.5, 700, T0, "Casa & <bar>");
  TEST_ASSERT_TRUE(strstr(b, "<name>Casa &amp; &lt;bar&gt;</name>") != nullptr);
  TEST_ASSERT_TRUE(strstr(b, "<wpt lat=\"40.500000\" lon=\"-3.500000\">") == b);
}
struct Leido { gpx::Tipo tipo; double lat, lon; std::string nombre; };
static void recoger(void* ctx, gpx::Tipo t, double lat, double lon, const char* nombre) {
  static_cast<std::vector<Leido>*>(ctx)->push_back({t, lat, lon, nombre});
}
void test_lector_de_gpx_de_wikiloc_y_komoot() {
  const char* g =
      "<?xml version=\"1.0\"?><gpx><!-- <trkpt lat=\"9\" lon=\"9\"> no cuenta -->"
      "<wpt lat=\"5\" lon=\"6\"><ele>1</ele><name>Fuente &amp; sombra</name></wpt>"
      "<wpt lat='7' lon='8'/>"
      "<rte><rtept lon=\"4\" lat=\"3\"/></rte>"
      "<trk><name>Pico</name><trkseg><trkpt\n   lat=\"1.5\" lon='-2.25'><ele>3</ele></trkpt>"
      "</trkseg></trk></gpx>";
  std::vector<Leido> v;
  gpx::Lector l(recoger, &v);
  for (const char* p = g; *p; p++) l.feed(*p);
  TEST_ASSERT_EQUAL(4, (int)v.size());
  TEST_ASSERT_EQUAL(gpx::Tipo::Waypoint, v[0].tipo);
  TEST_ASSERT_EQUAL_DOUBLE(5, v[0].lat);
  TEST_ASSERT_EQUAL_STRING("Fuente & sombra", v[0].nombre.c_str());
  TEST_ASSERT_EQUAL_STRING("", v[1].nombre.c_str());
  TEST_ASSERT_EQUAL(gpx::Tipo::Ruta, v[2].tipo);
  TEST_ASSERT_EQUAL_DOUBLE(3, v[2].lat);
  TEST_ASSERT_EQUAL_DOUBLE(4, v[2].lon);
  TEST_ASSERT_EQUAL(gpx::Tipo::Track, v[3].tipo);
  TEST_ASSERT_EQUAL_DOUBLE(-2.25, v[3].lon);
}

// ------------------------------------------------------------------ ruta
static Ruta ruta;  // estática: es grande
static void rutaRecta() {  // 10 puntos hacia el norte, cada 100 m
  ruta.limpiar();
  for (int i = 0; i < 10; i++) {
    double la, lo;
    mover(SOL_LAT, SOL_LON, 0, i * 100.0, la, lo);
    ruta.anadir(la, lo);
  }
  ruta.terminar();
}
void test_ruta_longitud_y_progreso() {
  rutaRecta();
  TEST_ASSERT_DOUBLE_WITHIN(1, 900, ruta.longitud());
  double la, lo;
  mover(SOL_LAT, SOL_LON, 50, 400, la, lo);
  Ruta::Donde d = ruta.donde(la, lo);
  TEST_ASSERT_DOUBLE_WITHIN(1, 50, d.fuera);
  TEST_ASSERT_DOUBLE_WITHIN(1, 400, d.hecho);
  TEST_ASSERT_DOUBLE_WITHIN(1, 500, d.restante);
  TEST_ASSERT_DOUBLE_WITHIN(1, 0, d.rumbo);
  TEST_ASSERT_FALSE(d.llegado);
  mover(SOL_LAT, SOL_LON, 5, 895, la, lo);
  TEST_ASSERT_TRUE(ruta.donde(la, lo).llegado);
}
void test_ruta_larga_se_aligera_y_conserva_principio_y_final() {
  ruta.limpiar();
  for (int i = 0; i < 4001; i++) ruta.anadir(40 + i * 1e-4, -3);
  ruta.terminar();
  TEST_ASSERT_TRUE(ruta.cuantos() <= Ruta::MAX);
  TEST_ASSERT_TRUE(ruta.cuantos() > Ruta::MAX / 4);
  TEST_ASSERT_DOUBLE_WITHIN(1e-5, 40, ruta.lat(0));
  TEST_ASSERT_DOUBLE_WITHIN(1e-5, 40.4, ruta.lat(ruta.cuantos() - 1));
}

// ------------------------------------------------------------------ ajustes
void test_leer_ajustes_tolerante() {
  Ajustes a;
  leerAjustes("# GPS\ncasa_lat=40.5\ncasa_lon=-3.5\nzona_privada_m=800\nbasura\nzoom = 14\r\n", a);
  TEST_ASSERT_TRUE(a.hayCasa);
  TEST_ASSERT_EQUAL_DOUBLE(40.5, a.casaLat);
  TEST_ASSERT_EQUAL_DOUBLE(-3.5, a.casaLon);
  TEST_ASSERT_EQUAL(800, a.zonaPrivadaM);
  TEST_ASSERT_EQUAL(14, a.zoom);
  TEST_ASSERT_EQUAL(300, a.velMaxKmh);  // no estaba: se queda el de siempre
}
void test_casa_vacia_es_sin_casa() {
  Ajustes a;
  leerAjustes("casa_lat=\ncasa_lon=\n", a);
  TEST_ASSERT_FALSE(a.hayCasa);
}
void test_escribir_y_leer_ajustes() {
  Ajustes a;
  a.hayCasa = true; a.casaLat = 40.123456; a.casaLon = -3.654321; a.zonaPrivadaM = 1000;
  a.girar = true; a.huso = 0; a.hayUltima = true; a.ultimaLat = 41.5; a.ultimaLon = 2.25;
  char b[600];
  escribirAjustes(a, b, sizeof b);
  Ajustes c;
  leerAjustes(b, c);
  TEST_ASSERT_TRUE(c.hayCasa);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 40.123456, c.casaLat);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, -3.654321, c.casaLon);
  TEST_ASSERT_EQUAL(1000, c.zonaPrivadaM);
  TEST_ASSERT_TRUE(c.girar);
  TEST_ASSERT_EQUAL(0, c.huso);
  TEST_ASSERT_TRUE(c.hayUltima);
  TEST_ASSERT_EQUAL_DOUBLE(2.25, c.ultimaLon);
}
void test_cambiar_ajustes_desde_el_menu() {
  Ajustes a;
  char n[24], v[24];
  cambiarAjuste(a, Ajuste::ZonaPrivada);
  TEST_ASSERT_EQUAL(1000, a.zonaPrivadaM);
  for (int i = 0; i < 10 && a.zonaPrivadaM != 0; i++) cambiarAjuste(a, Ajuste::ZonaPrivada);
  TEST_ASSERT_EQUAL(0, a.zonaPrivadaM);
  textoAjuste(a, Ajuste::ZonaPrivada, n, sizeof n, v, sizeof v);
  TEST_ASSERT_EQUAL_STRING("Zona privada", n);
  TEST_ASSERT_EQUAL_STRING("No", v);
  cambiarAjuste(a, Ajuste::Girar);
  TEST_ASSERT_TRUE(a.girar);
  cambiarAjuste(a, Ajuste::Huso);
  textoAjuste(a, Ajuste::Huso, n, sizeof n, v, sizeof v);
  TEST_ASSERT_EQUAL_STRING("Canarias", v);
}

// ------------------------------------------------------------------ botones
void test_pulsacion_corta_al_soltar() {
  Pulsador p;
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(true, 0));
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(true, 30));
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(false, 200));
  TEST_ASSERT_EQUAL(Pulsacion::Corta, p.update(false, 230));
}
void test_pulsacion_larga_y_repeticion() {
  Pulsador p;
  p.update(true, 0);
  p.update(true, 30);
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(true, 600));
  TEST_ASSERT_EQUAL(Pulsacion::Larga, p.update(true, 740));
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(true, 800));
  TEST_ASSERT_EQUAL(Pulsacion::Repetida, p.update(true, 1000));
  p.update(false, 1100);
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(false, 1130));  // soltar tras larga: nada
}
void test_rebotes_no_cuentan() {
  Pulsador p;
  for (int t = 0; t < 100; t += 5) TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(t % 10 == 0, t));
  TEST_ASSERT_EQUAL(Pulsacion::Ninguna, p.update(false, 200));
}

// ------------------------------------------------------------------ interfaz
static Resultado pulsar(Interfaz& ui, Boton b, const Contexto& c, Pulsacion p = Pulsacion::Corta) {
  return ui.boton(b, p, c);
}
void test_atras_cambia_de_pantalla() {
  Interfaz ui;
  Contexto c;
  pulsar(ui, Boton::Atras, c); TEST_ASSERT_EQUAL(Pantalla::Datos, ui.pantalla());
  pulsar(ui, Boton::Atras, c); TEST_ASSERT_EQUAL(Pantalla::Satelites, ui.pantalla());
  pulsar(ui, Boton::Atras, c); TEST_ASSERT_EQUAL(Pantalla::Mapa, ui.pantalla());
  c.irActivo = true;
  pulsar(ui, Boton::Atras, c); pulsar(ui, Boton::Atras, c); pulsar(ui, Boton::Atras, c);
  TEST_ASSERT_EQUAL(Pantalla::IrA, ui.pantalla());
  pulsar(ui, Boton::Atras, c, Pulsacion::Larga);
  TEST_ASSERT_EQUAL(Pantalla::Mapa, ui.pantalla());
}
void test_zoom_solo_en_el_mapa() {
  Interfaz ui;
  Contexto c;
  TEST_ASSERT_EQUAL(Orden::ZoomMas, pulsar(ui, Boton::Mas, c).orden);
  TEST_ASSERT_EQUAL(Orden::ZoomMenos, pulsar(ui, Boton::Menos, c, Pulsacion::Repetida).orden);
  pulsar(ui, Boton::Atras, c);
  TEST_ASSERT_EQUAL(Orden::Nada, pulsar(ui, Boton::Mas, c).orden);
}
void test_opciones_del_menu_segun_lo_que_pasa() {
  Interfaz ui;
  Contexto c;
  Opcion o[Interfaz::MAX_OPCIONES];
  int n = ui.opciones(c, o);
  TEST_ASSERT_EQUAL(6, n);
  TEST_ASSERT_EQUAL(Opcion::Grabar, o[0]);
  TEST_ASSERT_EQUAL(Opcion::MarcarCasa, o[4]);
  c.grabando = c.irActivo = c.rutaCargada = c.hayCasa = true;
  n = ui.opciones(c, o);
  TEST_ASSERT_EQUAL(8, n);
  TEST_ASSERT_EQUAL(Opcion::Parar, o[0]);
  TEST_ASSERT_EQUAL(Opcion::DejarDeIr, o[3]);
  TEST_ASSERT_EQUAL(Opcion::QuitarRuta, o[5]);
  TEST_ASSERT_EQUAL(Opcion::BorrarCasa, o[6]);
  TEST_ASSERT_EQUAL(Opcion::Ajustes, o[7]);
}
void test_grabar_desde_el_menu() {
  Interfaz ui;
  Contexto c;
  pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Pantalla::Menu, ui.pantalla());
  Resultado r = pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Orden::Grabar, r.orden);
  TEST_ASSERT_EQUAL(Pantalla::Mapa, ui.pantalla());
}
void test_el_menu_da_la_vuelta() {
  Interfaz ui;
  Contexto c;
  pulsar(ui, Boton::Ok, c);
  pulsar(ui, Boton::Menos, c);
  TEST_ASSERT_EQUAL(1, ui.seleccion());
  pulsar(ui, Boton::Mas, c);
  pulsar(ui, Boton::Mas, c);
  TEST_ASSERT_EQUAL(5, ui.seleccion());
  TEST_ASSERT_EQUAL(Orden::Nada, pulsar(ui, Boton::Atras, c).orden);
  TEST_ASSERT_EQUAL(Pantalla::Mapa, ui.pantalla());
}
void test_ir_a_un_punto_de_la_lista() {
  Interfaz ui;
  Contexto c;
  c.nPuntos = 3;
  pulsar(ui, Boton::Ok, c);
  pulsar(ui, Boton::Menos, c); pulsar(ui, Boton::Menos, c);  // «Ir a un punto»
  pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Pantalla::Lista, ui.pantalla());
  TEST_ASSERT_EQUAL(Lista::Puntos, ui.lista());
  pulsar(ui, Boton::Menos, c);
  Resultado r = pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Orden::IrA, r.orden);
  TEST_ASSERT_EQUAL(1, r.indice);
  TEST_ASSERT_EQUAL(Pantalla::IrA, ui.pantalla());
}
void test_lista_vacia_no_elige_nada() {
  Interfaz ui;
  Contexto c;
  pulsar(ui, Boton::Ok, c);
  pulsar(ui, Boton::Menos, c); pulsar(ui, Boton::Menos, c); pulsar(ui, Boton::Menos, c);  // «Seguir una ruta»
  pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Lista::Rutas, ui.lista());
  TEST_ASSERT_EQUAL(Orden::Nada, pulsar(ui, Boton::Ok, c).orden);
  pulsar(ui, Boton::Atras, c);
  TEST_ASSERT_EQUAL(Pantalla::Menu, ui.pantalla());
}
void test_cargar_ruta_vuelve_al_mapa() {
  Interfaz ui;
  Contexto c;
  c.nRutas = 2;
  pulsar(ui, Boton::Ok, c);
  pulsar(ui, Boton::Menos, c); pulsar(ui, Boton::Menos, c); pulsar(ui, Boton::Menos, c);
  pulsar(ui, Boton::Ok, c);
  Resultado r = pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Orden::CargarRuta, r.orden);
  TEST_ASSERT_EQUAL(0, r.indice);
  TEST_ASSERT_EQUAL(Pantalla::Mapa, ui.pantalla());
}
void test_ajustes_se_cambian_y_se_guardan_al_salir() {
  Interfaz ui;
  Contexto c;
  c.nAjustes = 5;
  pulsar(ui, Boton::Ok, c);
  pulsar(ui, Boton::Mas, c);  // la última: «Ajustes»
  pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Pantalla::Ajustes, ui.pantalla());
  pulsar(ui, Boton::Menos, c);
  Resultado r = pulsar(ui, Boton::Ok, c);
  TEST_ASSERT_EQUAL(Orden::CambiarAjuste, r.orden);
  TEST_ASSERT_EQUAL(1, r.indice);
  TEST_ASSERT_EQUAL(Orden::GuardarAjustes, pulsar(ui, Boton::Atras, c).orden);
  TEST_ASSERT_EQUAL(Pantalla::Menu, ui.pantalla());
}
void test_ok_largo_marca_un_punto_al_momento() {
  Interfaz ui;
  Contexto c;
  pulsar(ui, Boton::Atras, c);
  TEST_ASSERT_EQUAL(Orden::MarcarPunto, pulsar(ui, Boton::Ok, c, Pulsacion::Larga).orden);
  TEST_ASSERT_EQUAL(Pantalla::Datos, ui.pantalla());
}

// ------------------------------------------------------------------ mapa
void test_teselas_que_tapan_la_pantalla() {
  Vista v{15, geo::aPixel(SOL_LAT, SOL_LON, 15), 0, 20, 240, 280};
  Tesela t[9];
  int n = teselas(v, t, 9);
  TEST_ASSERT_EQUAL(4, n);
  TEST_ASSERT_EQUAL(16046, t[0].x); TEST_ASSERT_EQUAL(12355, t[0].y);
  TEST_ASSERT_EQUAL(-104, t[0].sx); TEST_ASSERT_EQUAL(4, t[0].sy);
  int sx, sy;
  TEST_ASSERT_TRUE(aPantalla(v, SOL_LAT, SOL_LON, sx, sy));
  TEST_ASSERT_EQUAL(120, sx); TEST_ASSERT_EQUAL(160, sy);
  TEST_ASSERT_FALSE(aPantalla(v, 41.385064, 2.173403, sx, sy));  // Barcelona, muy fuera
}
void test_zoom_entre_los_que_hay_en_la_sd() {
  const int z[] = {12, 14, 15, 16};
  TEST_ASSERT_EQUAL(16, zoomSiguiente(z, 4, 15, +1));
  TEST_ASSERT_EQUAL(16, zoomSiguiente(z, 4, 16, +1));
  TEST_ASSERT_EQUAL(14, zoomSiguiente(z, 4, 15, -1));
  TEST_ASSERT_EQUAL(14, zoomSiguiente(z, 4, 13, +1));
  TEST_ASSERT_EQUAL(12, zoomSiguiente(z, 4, 13, -1));
  TEST_ASSERT_EQUAL(15, zoomSiguiente(z, 0, 15, +1));  // sin mapas: se queda
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_distancia_madrid_barcelona);
  RUN_TEST(test_rumbo_madrid_barcelona);
  RUN_TEST(test_cardinales);
  RUN_TEST(test_pixel_de_mapa_y_vuelta);
  RUN_TEST(test_textos_de_distancia);
  RUN_TEST(test_textos_de_coordenadas);
  RUN_TEST(test_epoch_ida_y_vuelta);
  RUN_TEST(test_horario_de_verano_2026);
  RUN_TEST(test_hora_de_espana);
  RUN_TEST(test_hora_iso_para_gpx);
  RUN_TEST(test_comando_del_l76k);
  RUN_TEST(test_satelites_se_publican_al_completar_el_ciclo);
  RUN_TEST(test_un_ciclo_nuevo_sustituye_solo_a_su_sistema);
  RUN_TEST(test_frase_con_checksum_mal_no_cuenta);
  RUN_TEST(test_graba_solo_cuando_te_mueves);
  RUN_TEST(test_el_temblor_parado_no_suma_distancia);
  RUN_TEST(test_un_salto_imposible_no_se_graba);
  RUN_TEST(test_si_el_salto_se_mantiene_se_acepta_con_tramo_nuevo);
  RUN_TEST(test_zona_privada_y_tramo_nuevo_al_salir);
  RUN_TEST(test_sin_fijo_no_hace_nada);
  RUN_TEST(test_punto_de_track);
  RUN_TEST(test_cabecera_y_pie_forman_un_gpx_valido);
  RUN_TEST(test_waypoint_escapa_el_nombre);
  RUN_TEST(test_lector_de_gpx_de_wikiloc_y_komoot);
  RUN_TEST(test_ruta_longitud_y_progreso);
  RUN_TEST(test_ruta_larga_se_aligera_y_conserva_principio_y_final);
  RUN_TEST(test_leer_ajustes_tolerante);
  RUN_TEST(test_casa_vacia_es_sin_casa);
  RUN_TEST(test_escribir_y_leer_ajustes);
  RUN_TEST(test_cambiar_ajustes_desde_el_menu);
  RUN_TEST(test_pulsacion_corta_al_soltar);
  RUN_TEST(test_pulsacion_larga_y_repeticion);
  RUN_TEST(test_rebotes_no_cuentan);
  RUN_TEST(test_atras_cambia_de_pantalla);
  RUN_TEST(test_zoom_solo_en_el_mapa);
  RUN_TEST(test_opciones_del_menu_segun_lo_que_pasa);
  RUN_TEST(test_grabar_desde_el_menu);
  RUN_TEST(test_el_menu_da_la_vuelta);
  RUN_TEST(test_ir_a_un_punto_de_la_lista);
  RUN_TEST(test_lista_vacia_no_elige_nada);
  RUN_TEST(test_cargar_ruta_vuelve_al_mapa);
  RUN_TEST(test_ajustes_se_cambian_y_se_guardan_al_salir);
  RUN_TEST(test_ok_largo_marca_un_punto_al_momento);
  RUN_TEST(test_teselas_que_tapan_la_pantalla);
  RUN_TEST(test_zoom_entre_los_que_hay_en_la_sd);
  return UNITY_END();
}
