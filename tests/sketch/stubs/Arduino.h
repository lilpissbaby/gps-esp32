#pragma once
// Imitación mínima del entorno Arduino-ESP32 para probar el sketch en el PC.
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <deque>
#include <string>
#include <vector>
#define INPUT 0x01
#define INPUT_PULLUP 0x05
#define INPUT_PULLDOWN 0x09
#define LOW 0
#define HIGH 1
#define SERIAL_8N1 0x800001c
#define FILE_WRITE "w"
#define FILE_READ "r"
struct String {
  std::string s;
  String(const char* c = "") : s(c) {}
  bool operator==(const char* o) const { return s == o; }
};
struct HardwareSerial {
  std::string out;         // todo lo que el sketch escribe (Monitor Serie)
  std::deque<char> rx;     // lo que "teclea" la persona en el Monitor Serie
  bool open = false;
  unsigned long baud = 0;  // última velocidad pedida
  void begin(unsigned long b, uint32_t = 0, int8_t = -1, int8_t = -1) { open = true; baud = b; }
  void updateBaudRate(unsigned long b) { baud = b; }
  void end() { open = false; }
  int available() { return (int)rx.size(); }
  int read() { char c = rx.front(); rx.pop_front(); return c; }
  size_t print(const char* t) { out += t; return strlen(t); }
  size_t println(const char* t = "") { out += t; out += "\n"; return strlen(t) + 1; }
  size_t printf(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    out += buf;
    return n;
  }
};
extern HardwareSerial Serial, Serial2;
extern uint32_t g_millis;  // reloj simulado: delay() lo avanza
inline unsigned long millis() { return g_millis; }
inline void delay(unsigned long ms) { g_millis += ms; }
inline void delayMicroseconds(uint32_t) {}

// Cableado imitado de cada pin: lo que hay al otro lado del cable.
enum PinWire { WIRE_FLOATING = -1, WIRE_LOW = 0, WIRE_HIGH = 1, WIRE_DATA = 2 };
extern int g_pinWire[40];   // por defecto (0) = a 0 V; los tests lo ponen como haga falta
extern uint8_t g_pinMode[40];
extern uint32_t g_dataToggle;
inline void pinMode(uint8_t pin, uint8_t mode) { g_pinMode[pin] = mode; }
inline int digitalRead(uint8_t pin) {
  switch (g_pinWire[pin]) {
    case WIRE_LOW: return LOW;
    case WIRE_HIGH: return HIGH;
    case WIRE_DATA: return (g_dataToggle++ % 3) ? HIGH : LOW;  // señal que cambia sola
    default: return g_pinMode[pin] == INPUT_PULLUP ? HIGH : LOW;  // al aire: sigue a la resistencia
  }
}
extern bool g_adcFloating;   // D35 al aire: lecturas que bailan
extern uint32_t g_adcMv;     // si no, lo que mide
inline uint32_t analogReadMilliVolts(uint8_t) {
  static uint32_t i = 0;
  return g_adcFloating ? ((i++ % 2) ? 1900 : 300) : g_adcMv;
}
