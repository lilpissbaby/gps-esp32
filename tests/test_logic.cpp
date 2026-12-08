// Tests de la lógica pura del programa de prueba. Se compilan en el PC con g++ y Unity:
//   make -C tests
#include <unity.h>
#include "battery.h"
#include "debouncer.h"
#include "gpsdiag.h"
#include "wiring.h"
#include "baudscan.h"
#include <string.h>

void setUp() {}
void tearDown() {}

void test_bateria_voltios() { TEST_ASSERT_FLOAT_WITHIN(0.001, 4.0, batteryVolts(2000, 2.0)); }
void test_bateria_llena() { TEST_ASSERT_EQUAL(100, batteryPercent(4.20)); }
void test_bateria_por_encima() { TEST_ASSERT_EQUAL(100, batteryPercent(4.35)); }
void test_bateria_vacia() { TEST_ASSERT_EQUAL(0, batteryPercent(3.30)); }
void test_bateria_media() { TEST_ASSERT_EQUAL(40, batteryPercent(3.75)); }
void test_bateria_interpolada() { TEST_ASSERT_EQUAL(45, batteryPercent(3.775)); }
void test_bateria_sin_divisor() { TEST_ASSERT_EQUAL(-1, batteryPercent(1.0)); }
// Pin al aire que deriva hacia arriba: una LiPo nunca pasa de ~4,25 V.
void test_bateria_flotante_alta() { TEST_ASSERT_EQUAL(-1, batteryPercent(4.6)); }

void test_boton_pulsacion_estable() {      // pulsado 30 ms seguidos → 1 evento
  Debouncer d(30);
  TEST_ASSERT_FALSE(d.update(true, 0));
  TEST_ASSERT_TRUE(d.update(true, 30));
  TEST_ASSERT_TRUE(d.isPressed());
}

void test_boton_rebote_no_cuenta() {       // 0-1-0-1 en menos de 30 ms → ningún evento
  Debouncer d(30);
  TEST_ASSERT_FALSE(d.update(true, 0));
  TEST_ASSERT_FALSE(d.update(false, 5));
  TEST_ASSERT_FALSE(d.update(true, 10));
  TEST_ASSERT_FALSE(d.update(true, 25));
}

void test_boton_mantenido_un_evento() {    // mantenido 2 s → solo 1 evento; soltar y volver → otro
  Debouncer d(30);
  d.update(true, 0);
  TEST_ASSERT_TRUE(d.update(true, 30));
  TEST_ASSERT_FALSE(d.update(true, 2000));
  d.update(false, 2010);
  d.update(false, 2040);
  d.update(true, 2050);
  TEST_ASSERT_TRUE(d.update(true, 2080));
}

void test_gps_esperando() { TEST_ASSERT_EQUAL(GpsState::Waiting, gpsState(0, false, 2000)); }
void test_gps_sin_datos_tras_5s() { TEST_ASSERT_EQUAL(GpsState::NoData, gpsState(0, false, 5000)); }
void test_gps_sin_fix() { TEST_ASSERT_EQUAL(GpsState::NoFix, gpsState(1200, false, 60000)); }
void test_gps_fix() { TEST_ASSERT_EQUAL(GpsState::Fix, gpsState(1200, true, 60000)); }

// ---- Comprobación de cables ----
// classifyLine(lecturas a HIGH con pull-up, lecturas a HIGH con pull-down, lecturas de cada)
void test_linea_al_aire() { TEST_ASSERT_EQUAL(Line::Floating, classifyLine(1000, 0, 1000)); }
void test_linea_al_aire_con_algo_de_ruido() { TEST_ASSERT_EQUAL(Line::Floating, classifyLine(1000, 20, 1000)); }
void test_linea_a_3v3() { TEST_ASSERT_EQUAL(Line::High, classifyLine(1000, 1000, 1000)); }
void test_linea_a_0v() { TEST_ASSERT_EQUAL(Line::Low, classifyLine(0, 0, 1000)); }
void test_linea_con_datos() { TEST_ASSERT_EQUAL(Line::Active, classifyLine(850, 830, 1000)); }

// gpsWiring(lo que ve D16 = RX del ESP32, lo que ve D17 = TX del ESP32)
void test_gps_cable_bien() { TEST_ASSERT_EQUAL(GpsWiring::Ok, gpsWiring(Line::Active, Line::High)); }
void test_gps_cruzado() { TEST_ASSERT_EQUAL(GpsWiring::Swapped, gpsWiring(Line::Floating, Line::Active)); }
// Cruzado y con el RX del GPS tirando a 3,3 V: sigue siendo cruzado.
void test_gps_cruzado_con_rx_alto() { TEST_ASSERT_EQUAL(GpsWiring::Swapped, gpsWiring(Line::High, Line::Active)); }
void test_gps_dormido() { TEST_ASSERT_EQUAL(GpsWiring::Silent, gpsWiring(Line::High, Line::High)); }
void test_gps_tx_suelto() { TEST_ASSERT_EQUAL(GpsWiring::NoTxSignal, gpsWiring(Line::Floating, Line::High)); }
void test_gps_sin_corriente() { TEST_ASSERT_EQUAL(GpsWiring::NoPower, gpsWiring(Line::Floating, Line::Floating)); }
void test_gps_sin_corriente_d17_a_0() { TEST_ASSERT_EQUAL(GpsWiring::NoPower, gpsWiring(Line::Floating, Line::Low)); }
void test_gps_d16_a_0() { TEST_ASSERT_EQUAL(GpsWiring::RxLow, gpsWiring(Line::Low, Line::Floating)); }

// batteryWiring(mínimo y máximo de muchas lecturas de D35, en mV)
void test_bateria_resistencia_puesta_sin_bateria() { TEST_ASSERT_EQUAL(BatteryWiring::NoBattery, batteryWiring(0, 20)); }
void test_bateria_conectada() { TEST_ASSERT_EQUAL(BatteryWiring::Battery, batteryWiring(1850, 1900)); }
void test_bateria_lecturas_que_bailan() { TEST_ASSERT_EQUAL(BatteryWiring::Floating, batteryWiring(300, 1900)); }
void test_bateria_valor_imposible() { TEST_ASSERT_EQUAL(BatteryWiring::Floating, batteryWiring(700, 760)); }
void test_bateria_demasiado_alta() { TEST_ASSERT_EQUAL(BatteryWiring::TooHigh, batteryWiring(3000, 3100)); }

// buttonStuck(lecturas a LOW con pull-up, lecturas)
void test_boton_siempre_pulsado() { TEST_ASSERT_TRUE(buttonStuck(200, 200)); }
void test_boton_casi_siempre_pulsado() { TEST_ASSERT_TRUE(buttonStuck(198, 200)); }
void test_boton_suelto() { TEST_ASSERT_FALSE(buttonStuck(0, 200)); }
void test_boton_pulsado_un_rato() { TEST_ASSERT_FALSE(buttonStuck(100, 200)); }

// El ADC del ESP32 no baja de ~0,15 V: con 0 V reales marca 140-190 mV. Eso es "sin batería".
void test_bateria_cero_con_el_desfase_del_adc() { TEST_ASSERT_EQUAL(BatteryWiring::NoBattery, batteryWiring(170, 190)); }

// BaudScanner: prueba velocidades hasta que llega una frase NMEA válida.
static const uint32_t kBauds[] = {9600, 38400, 19200};
void test_baud_empieza_por_la_primera() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(1000);
  TEST_ASSERT_EQUAL_UINT32(9600, b.baud());
  TEST_ASSERT_FALSE(b.locked());
}
void test_baud_cambia_si_no_llegan_frases() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(1000);
  TEST_ASSERT_FALSE(b.update(3400, 0));   // aún no han pasado 2,5 s
  TEST_ASSERT_TRUE(b.update(3500, 0));    // toca cambiar
  TEST_ASSERT_EQUAL_UINT32(38400, b.baud());
}
void test_baud_vuelve_a_empezar_tras_la_ultima() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(0);
  b.update(2500, 0);
  b.update(5000, 0);
  TEST_ASSERT_TRUE(b.update(7500, 0));
  TEST_ASSERT_EQUAL_UINT32(9600, b.baud());
}
void test_baud_se_queda_con_la_buena() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(0);
  b.update(2500, 0);                      // pasa a 38400
  TEST_ASSERT_FALSE(b.update(3000, 4));   // llegan frases válidas
  TEST_ASSERT_TRUE(b.locked());
  TEST_ASSERT_FALSE(b.update(60000, 4));  // y ya no se mueve
  TEST_ASSERT_EQUAL_UINT32(38400, b.baud());
}
// Las frases contadas antes de empezar (a otra velocidad) no cuentan como acierto.
void test_baud_no_cuenta_frases_de_antes() {
  BaudScanner c(kBauds, 3, 2500);
  c.start(0, 7);  // ya había 7 frases contadas antes de empezar
  TEST_ASSERT_FALSE(c.update(1000, 7));
  TEST_ASSERT_FALSE(c.locked());
}

// Con mucha basura, alguna «frase» cuadra la suma de control por casualidad (1 de cada 256):
// eso no basta para dar la velocidad por buena (pasó con el L76K: 7 buenas y 1120 malas).
void test_baud_no_se_engana_con_basura() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(0);
  TEST_ASSERT_FALSE(b.update(500, 1, 80));
  TEST_ASSERT_FALSE(b.update(1500, 7, 1120));
  TEST_ASSERT_FALSE(b.locked());
}
void test_baud_necesita_tres_frases() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(0);
  TEST_ASSERT_FALSE(b.update(500, 2, 0));
  TEST_ASSERT_FALSE(b.locked());
  b.update(900, 3, 1);
  TEST_ASSERT_TRUE(b.locked());
}
// Las frases malas de antes de cambiar de velocidad tampoco cuentan.
void test_baud_no_cuenta_malas_de_antes() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(0, 0, 900);
  b.update(500, 4, 900);
  TEST_ASSERT_TRUE(b.locked());
}
void test_baud_cuenta_vueltas_completas() {
  BaudScanner b(kBauds, 3, 2500);
  b.start(0);
  b.update(2500, 0);
  b.update(5000, 0);
  TEST_ASSERT_EQUAL_UINT32(0, b.fullCycles());
  b.update(7500, 0);
  TEST_ASSERT_EQUAL_UINT32(1, b.fullCycles());
}

// Bytes crudos para el Monitor Serie: en hexadecimal y como texto (no imprimibles = '.').
void test_bytes_en_hex_y_texto() {
  const uint8_t data[] = {0x24, 'G', 'N', 0x0D, 0xFF};
  char out[64];
  hexDump(data, sizeof(data), out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("24 47 4E 0D FF | $GN..", out);
}
void test_bytes_no_se_sale_del_buffer() {
  const uint8_t data[] = {1, 2, 3, 4, 5, 6, 7, 8};
  char out[10];
  hexDump(data, sizeof(data), out, sizeof(out));
  TEST_ASSERT_TRUE(strlen(out) < sizeof(out));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_bateria_voltios);
  RUN_TEST(test_bateria_llena);
  RUN_TEST(test_bateria_por_encima);
  RUN_TEST(test_bateria_vacia);
  RUN_TEST(test_bateria_media);
  RUN_TEST(test_bateria_interpolada);
  RUN_TEST(test_bateria_sin_divisor);
  RUN_TEST(test_bateria_flotante_alta);
  RUN_TEST(test_boton_pulsacion_estable);
  RUN_TEST(test_boton_rebote_no_cuenta);
  RUN_TEST(test_boton_mantenido_un_evento);
  RUN_TEST(test_gps_esperando);
  RUN_TEST(test_gps_sin_datos_tras_5s);
  RUN_TEST(test_gps_sin_fix);
  RUN_TEST(test_gps_fix);
  RUN_TEST(test_linea_al_aire);
  RUN_TEST(test_linea_al_aire_con_algo_de_ruido);
  RUN_TEST(test_linea_a_3v3);
  RUN_TEST(test_linea_a_0v);
  RUN_TEST(test_linea_con_datos);
  RUN_TEST(test_gps_cable_bien);
  RUN_TEST(test_gps_cruzado);
  RUN_TEST(test_gps_cruzado_con_rx_alto);
  RUN_TEST(test_gps_dormido);
  RUN_TEST(test_gps_tx_suelto);
  RUN_TEST(test_gps_sin_corriente);
  RUN_TEST(test_gps_sin_corriente_d17_a_0);
  RUN_TEST(test_gps_d16_a_0);
  RUN_TEST(test_bateria_resistencia_puesta_sin_bateria);
  RUN_TEST(test_bateria_conectada);
  RUN_TEST(test_bateria_lecturas_que_bailan);
  RUN_TEST(test_bateria_valor_imposible);
  RUN_TEST(test_bateria_demasiado_alta);
  RUN_TEST(test_boton_siempre_pulsado);
  RUN_TEST(test_boton_casi_siempre_pulsado);
  RUN_TEST(test_boton_suelto);
  RUN_TEST(test_boton_pulsado_un_rato);
  RUN_TEST(test_bateria_cero_con_el_desfase_del_adc);
  RUN_TEST(test_baud_empieza_por_la_primera);
  RUN_TEST(test_baud_cambia_si_no_llegan_frases);
  RUN_TEST(test_baud_vuelve_a_empezar_tras_la_ultima);
  RUN_TEST(test_baud_se_queda_con_la_buena);
  RUN_TEST(test_baud_no_cuenta_frases_de_antes);
  RUN_TEST(test_baud_no_se_engana_con_basura);
  RUN_TEST(test_baud_necesita_tres_frases);
  RUN_TEST(test_baud_no_cuenta_malas_de_antes);
  RUN_TEST(test_baud_cuenta_vueltas_completas);
  RUN_TEST(test_bytes_en_hex_y_texto);
  RUN_TEST(test_bytes_no_se_sale_del_buffer);
  return UNITY_END();
}
