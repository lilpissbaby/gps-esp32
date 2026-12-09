// Prueba el sketch completo en el PC, con imitaciones de Arduino, SD, LovyanGFX y TinyGPS++.
// Comprueba qué textos acaba dibujando en pantalla según el tiempo y lo que hay en la SD.
#include <Arduino.h>
#include <algorithm>
#include <unity.h>

#include "gps_prueba.ino"

// ---- Estado de las imitaciones ----
HardwareSerial Serial, Serial2;
SPIClass SPI;
SDFS SD;
const IFont fonts::Font2, fonts::Font4;
uint32_t g_millis = 0;
bool g_sdPresent = true;
bool g_sdHasJpg = true;
std::vector<std::string> g_drawn;
int g_pinWire[40];
uint8_t g_pinMode[40];
uint32_t g_dataToggle = 0;
bool g_adcFloating = false;
uint32_t g_adcMv = 0;
uint32_t g_gpsSentences = 0, g_gpsFailed = 0, g_gpsChars = 0;
bool fs::FS::exists(const char*) { return g_sdHasJpg; }
bool SDFS::begin(uint8_t, SPIClass&, uint32_t) { return g_sdPresent; }

static bool said(const char* text) { return Serial.out.find(text) != std::string::npos; }

// Protoboard "bien montada": botones sueltos, GPS mandando datos a D16, divisor sin batería.
static void wireGoodBoard() {
  for (int& w : g_pinWire) w = WIRE_FLOATING;
  g_pinWire[PIN_GPS_RX] = WIRE_DATA;
  g_pinWire[PIN_GPS_TX] = WIRE_HIGH;
  g_adcFloating = false;
  g_adcMv = 0;
  g_sdPresent = true;
  g_gpsSentences = 0;
  g_gpsFailed = 0;
  g_gpsChars = 0;
  Serial2.rx.clear();
}

static void bootAndReport() {
  Serial.out.clear();
  setup();
}

static bool drew(const char* text) {
  return std::find(g_drawn.begin(), g_drawn.end(), text) != g_drawn.end();
}

void setUp() {}
void tearDown() {}

// Con prueba.jpg en la SD el arranque tarda más de 5 s. Un GPS bien cableado aún no ha
// mandado nada en ese momento y no debe salir el aviso de cables cruzados.
void test_arranque_con_jpg_no_avisa_de_tx_rx() {
  wireGoodBoard();
  g_millis = 0;
  g_sdHasJpg = true;
  setup();
  g_drawn.clear();
  loop();
  TEST_ASSERT_FALSE(drew("Sin datos: revisa TX/RX"));
  TEST_ASSERT_TRUE(drew("Esperando datos..."));
}

// Si de verdad no llega nada, el aviso sí debe salir a los 5 s de empezar a escuchar al GPS.
void test_gps_mudo_avisa_a_los_5_s() {
  g_millis += 5500;
  g_drawn.clear();
  loop();
  TEST_ASSERT_TRUE(drew("Sin datos: revisa TX/RX"));
}

// ---- Informe de cables en el Monitor Serie ----

void test_informe_todo_bien() {
  wireGoodBoard();
  bootAndReport();
  TEST_ASSERT_TRUE(said("Comprobación de conexiones"));
  TEST_ASSERT_TRUE(said("[OK] Llega señal del GPS a D16"));
  TEST_ASSERT_TRUE(said("[OK] Responde"));                      // lector SD
  TEST_ASSERT_TRUE(said("[OK] Resistencia de abajo puesta"));    // batería
  TEST_ASSERT_TRUE(said("D25"));                                  // cada botón con su pin
  TEST_ASSERT_FALSE(said("[MAL]"));
}

void test_informe_gps_cruzado() {
  wireGoodBoard();
  g_pinWire[PIN_GPS_RX] = WIRE_FLOATING;
  g_pinWire[PIN_GPS_TX] = WIRE_DATA;
  bootAndReport();
  TEST_ASSERT_TRUE(said("cruzados"));
}

void test_informe_gps_dormido() {
  wireGoodBoard();
  g_pinWire[PIN_GPS_RX] = WIRE_HIGH;
  bootAndReport();
  TEST_ASSERT_TRUE(said("WAKE_UP"));
}

void test_informe_gps_sin_corriente() {
  wireGoodBoard();
  g_pinWire[PIN_GPS_RX] = WIRE_FLOATING;
  g_pinWire[PIN_GPS_TX] = WIRE_FLOATING;
  bootAndReport();
  TEST_ASSERT_TRUE(said("el GPS no tiene corriente"));
}

void test_informe_boton_siempre_pulsado() {
  wireGoodBoard();
  g_pinWire[PIN_BTN_OK] = WIRE_LOW;
  bootAndReport();
  TEST_ASSERT_TRUE(said("Siempre pulsado"));
}

void test_informe_d35_al_aire() {
  wireGoodBoard();
  g_adcFloating = true;
  bootAndReport();
  TEST_ASSERT_TRUE(said("falta la resistencia de abajo"));
}

void test_informe_sd_no_responde() {
  wireGoodBoard();
  g_sdPresent = false;
  bootAndReport();
  TEST_ASSERT_TRUE(said("[MAL] No responde"));
}

// Escribiendo «c» en el Monitor Serie se repite la comprobación sin reiniciar.
void test_repetir_comprobacion_con_c() {
  wireGoodBoard();
  bootAndReport();
  g_pinWire[PIN_GPS_RX] = WIRE_FLOATING;
  g_pinWire[PIN_GPS_TX] = WIRE_DATA;
  Serial.out.clear();
  Serial.rx.push_back('c');
  Serial.rx.push_back('\n');
  g_millis += 100;
  loop();
  TEST_ASSERT_TRUE(said("Comprobación de conexiones"));
  TEST_ASSERT_TRUE(said("cruzados"));
  TEST_ASSERT_TRUE(Serial2.open);  // y el GPS vuelve a escucharse
}

// Al pulsar un botón, el Monitor Serie confirma ese cable con su pin.
void test_pulsar_boton_confirma_su_cable() {
  wireGoodBoard();
  bootAndReport();
  Serial.out.clear();
  g_pinWire[PIN_BTN_ZOOM_IN] = WIRE_LOW;
  for (int i = 0; i < 4; i++) { g_millis += 20; loop(); }
  g_pinWire[PIN_BTN_ZOOM_IN] = WIRE_FLOATING;
  TEST_ASSERT_TRUE(said("(D25) pulsado: cable bien"));
}

// Un botón que ya está pulsado al arrancar (patas mal puestas) no se da por bueno.
void test_boton_pulsado_desde_el_arranque_no_cuenta() {
  wireGoodBoard();
  g_pinWire[PIN_BTN_OK] = WIRE_LOW;
  bootAndReport();
  Serial.out.clear();
  for (int i = 0; i < 4; i++) { g_millis += 20; loop(); }
  TEST_ASSERT_FALSE(said("(D27) pulsado: cable bien"));
  TEST_ASSERT_TRUE(said("(D27) sigue pulsado"));
  // Si se suelta y se vuelve a pulsar, entonces sí.
  g_pinWire[PIN_BTN_OK] = WIRE_FLOATING;
  for (int i = 0; i < 4; i++) { g_millis += 20; loop(); }
  g_pinWire[PIN_BTN_OK] = WIRE_LOW;
  for (int i = 0; i < 4; i++) { g_millis += 20; loop(); }
  TEST_ASSERT_TRUE(said("(D27) pulsado: cable bien"));
}

// Sin frases válidas en 2,5 s, prueba la siguiente velocidad y lo dice.
void test_prueba_otra_velocidad_si_no_hay_frases() {
  wireGoodBoard();
  bootAndReport();
  TEST_ASSERT_EQUAL(9600UL, Serial2.baud);
  Serial.out.clear();
  g_millis += 2600;
  loop();
  TEST_ASSERT_EQUAL(38400UL, Serial2.baud);
  TEST_ASSERT_TRUE(said("pruebo 38400"));
}

// En cuanto llegan frases válidas se queda con esa velocidad y lo anuncia.
void test_anuncia_la_velocidad_detectada() {
  g_gpsSentences = 5;
  g_millis += 100;
  loop();
  g_millis += 5000;
  loop();
  TEST_ASSERT_EQUAL(38400UL, Serial2.baud);
  TEST_ASSERT_TRUE(said("Velocidad del GPS detectada: 38400"));
}

// Mientras no haya frases válidas, el Monitor Serie enseña los bytes que llegan tal cual.
void test_muestra_los_bytes_que_llegan() {
  wireGoodBoard();
  bootAndReport();
  Serial.out.clear();
  const char* junk = "$GN\x0D\xFF";
  for (const char* c = junk; *c; c++) Serial2.rx.push_back(*c);
  loop();
  g_millis += 2100;
  loop();
  TEST_ASSERT_TRUE(said("24 47 4E 0D FF | $GN.."));
}

// Basura con alguna frase «válida» por casualidad: no debe dar la velocidad por buena.
void test_no_se_engana_con_basura() {
  wireGoodBoard();
  bootAndReport();
  Serial.out.clear();
  g_gpsSentences = 1;
  g_gpsFailed = 500;
  g_millis += 100;
  loop();
  TEST_ASSERT_FALSE(said("detectada"));
}

// Tras probar todas las velocidades sin éxito, dice que el problema no es la velocidad.
void test_avisa_si_ninguna_velocidad_funciona() {
  wireGoodBoard();
  bootAndReport();
  Serial.out.clear();
  for (int i = 0; i < 7; i++) {
    g_gpsChars += 2000;  // llega basura
    g_millis += 2600;
    loop();
  }
  TEST_ASSERT_TRUE(said("ninguna velocidad funciona"));
}

// Si en una vuelta entera no llega ni un carácter, no es ruido: no llega nada a D16.
void test_avisa_si_no_llega_nada() {
  wireGoodBoard();
  bootAndReport();
  Serial.out.clear();
  for (int i = 0; i < 7; i++) { g_millis += 2600; loop(); }
  TEST_ASSERT_TRUE(said("no ha llegado nada a D16"));
  TEST_ASSERT_FALSE(said("ruido"));
}

// Tras la comprobación, los pines del GPS quedan con pull-up, como un puerto serie en reposo
// (con pull-down, un cable con mal contacto daría ceros falsos).
void test_pines_del_gps_quedan_con_pull_up() {
  wireGoodBoard();
  bootAndReport();
  TEST_ASSERT_EQUAL(INPUT_PULLUP, g_pinMode[PIN_GPS_RX]);
  TEST_ASSERT_EQUAL(INPUT_PULLUP, g_pinMode[PIN_GPS_TX]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_arranque_con_jpg_no_avisa_de_tx_rx);
  RUN_TEST(test_gps_mudo_avisa_a_los_5_s);
  RUN_TEST(test_informe_todo_bien);
  RUN_TEST(test_informe_gps_cruzado);
  RUN_TEST(test_informe_gps_dormido);
  RUN_TEST(test_informe_gps_sin_corriente);
  RUN_TEST(test_informe_boton_siempre_pulsado);
  RUN_TEST(test_informe_d35_al_aire);
  RUN_TEST(test_informe_sd_no_responde);
  RUN_TEST(test_repetir_comprobacion_con_c);
  RUN_TEST(test_pulsar_boton_confirma_su_cable);
  RUN_TEST(test_boton_pulsado_desde_el_arranque_no_cuenta);
  RUN_TEST(test_prueba_otra_velocidad_si_no_hay_frases);
  RUN_TEST(test_anuncia_la_velocidad_detectada);
  RUN_TEST(test_muestra_los_bytes_que_llegan);
  RUN_TEST(test_no_se_engana_con_basura);
  RUN_TEST(test_avisa_si_ninguna_velocidad_funciona);
  RUN_TEST(test_avisa_si_no_llega_nada);
  RUN_TEST(test_pines_del_gps_quedan_con_pull_up);
  return UNITY_END();
}
