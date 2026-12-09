#pragma once
// Entorno Arduino-ESP32 de mentira para el simulador del firmware: reloj, pines, puertos
// serie y batería que controla el guion de la simulación.
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <deque>
#include <string>

#ifndef ARDUINO
#define ARDUINO 10800
#endif
#define INPUT 0x01
#define INPUT_PULLUP 0x05
#define LOW 0
#define HIGH 1
#define SERIAL_8N1 0x800001c
#define FILE_WRITE "w"
#define FILE_READ "r"
#define FILE_APPEND "a"
#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))
typedef uint8_t byte;

struct HardwareSerial {
  std::string out;       // lo que escribe el firmware
  std::deque<char> rx;   // lo que le llega
  bool eco = false;      // imprimir en la terminal
  unsigned long baud = 0;
  void begin(unsigned long b, uint32_t = 0, int8_t = -1, int8_t = -1) { baud = b; }
  int available() { return static_cast<int>(rx.size()); }
  int read() { char c = rx.front(); rx.pop_front(); return static_cast<unsigned char>(c); }
  size_t print(const char* t) { out += t; if (eco) fputs(t, stdout); return strlen(t); }
  size_t println(const char* t = "") { print(t); return print("\n"); }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    print(b);
    return n;
  }
};
extern HardwareSerial Serial, Serial2;

extern uint32_t g_millis;
inline unsigned long millis() { return g_millis; }
inline void delay(unsigned long ms) { g_millis += ms; }

extern bool g_pulsado[40];      // botón pulsado (el pin va a GND)
extern uint8_t g_modo[40];
inline void pinMode(uint8_t p, uint8_t m) { g_modo[p] = m; }
inline int digitalRead(uint8_t p) { return g_pulsado[p] ? LOW : HIGH; }

extern uint32_t g_adcMv;
inline uint32_t analogReadMilliVolts(uint8_t) { return g_adcMv; }

extern bool g_btApagado;
inline bool btStop() { g_btApagado = true; return true; }
