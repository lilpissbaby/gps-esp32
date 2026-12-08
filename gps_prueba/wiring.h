#pragma once
#include <stddef.h>
#include <stdint.h>

// Comprobación de cables desde el ESP32. Un pin se lee muchas veces, primero con su
// resistencia interna hacia 3,3 V (pull-up) y luego hacia GND (pull-down). Un cable suelto
// sigue a la resistencia; uno conectado a algo con corriente, no.
enum class Line {
  Floating,  // al aire: no hay nada conectado, o lo conectado no tiene corriente
  High,      // algo lo mantiene a 3,3 V
  Low,       // algo lo mantiene a 0 V
  Active,    // cambia solo: llegan datos
};

// highsPullUp / highsPullDown: cuántas de `samples` lecturas dieron HIGH con cada resistencia.
Line classifyLine(uint32_t highsPullUp, uint32_t highsPullDown, uint32_t samples);
const char* lineName(Line line);

// Veredicto del GPS a partir de lo que ven D16 (RX del ESP32) y D17 (TX del ESP32).
enum class GpsWiring {
  Ok,          // llegan datos a D16
  Swapped,     // los datos llegan a D17: TX y RX cruzados al revés
  Silent,      // D16 a 3,3 V pero sin datos: GPS con corriente pero dormido o en reinicio
  NoTxSignal,  // D16 al aire y D17 con tensión: el cable del TX del GPS no llega
  NoPower,     // D16 y D17 al aire: el GPS no tiene corriente o los cables están sueltos
  RxLow,       // D16 a 0 V: GPS sin corriente o cable a GND
};
GpsWiring gpsWiring(Line rxPin, Line txPin);
const char* gpsWiringAdvice(GpsWiring verdict);

// Divisor de la batería en D35 (sin resistencias internas: se mira cuánto bailan las lecturas).
enum class BatteryWiring { NoBattery, Battery, Floating, TooHigh };
BatteryWiring batteryWiring(uint32_t minMv, uint32_t maxMv);
const char* batteryWiringAdvice(BatteryWiring verdict);

// Escribe en out los bytes en hexadecimal y como texto («24 47 4E | $GN»; lo no imprimible,
// '.'), cortando si no cabe. Sirve para ver en el Monitor Serie qué llega del GPS.
void hexDump(const uint8_t* data, size_t n, char* out, size_t cap);

// Botón con pull-up que lee LOW casi siempre durante la comprobación: está siempre pulsado.
bool buttonStuck(uint32_t lowSamples, uint32_t samples);
