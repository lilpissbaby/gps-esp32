#pragma once
#include <stdint.h>

// Lo mínimo para dibujar. En el ESP32 lo hace LovyanGFX (lienzo_lgfx.h); en el PC, el
// simulador. Las pantallas solo usan esto, así que se pueden ver sin el aparato.
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

namespace color {
constexpr uint16_t FONDO = rgb(16, 22, 20), BARRA = rgb(30, 42, 36), PANEL = rgb(28, 38, 33);
constexpr uint16_t TEXTO = rgb(232, 238, 234), TENUE = rgb(150, 165, 157), LINEA = rgb(52, 66, 58);
constexpr uint16_t SELEC = rgb(30, 91, 55), BLANCO = 0xFFFF, NEGRO = 0x0000;
constexpr uint16_t FLECHA = rgb(255, 90, 31), RUTA = rgb(214, 37, 158), TRAZO = rgb(31, 95, 255);
constexpr uint16_t ROJO = rgb(229, 50, 45), AMBAR = rgb(245, 180, 0), VERDE = rgb(40, 190, 90);
constexpr uint16_t SIN_MAPA = rgb(233, 230, 220), REJILLA = rgb(210, 206, 194);
constexpr uint16_t GPS = rgb(59, 130, 246), GLONASS = rgb(239, 68, 68), BEIDOU = rgb(245, 158, 11);
constexpr uint16_t GALILEO = rgb(16, 185, 129), QZSS = rgb(139, 92, 246);
}  // namespace color

enum class Letra : uint8_t { Peq, Med, Gra };
enum class Alinea : uint8_t { Izq, Centro, Der };

class Lienzo {
 public:
  virtual ~Lienzo() {}
  virtual void rect(int x, int y, int w, int h, uint16_t c) = 0;   // relleno
  virtual void marco(int x, int y, int w, int h, uint16_t c) = 0;  // solo el borde
  virtual void linea(int x0, int y0, int x1, int y1, uint16_t c) = 0;
  virtual void lineaGruesa(int x0, int y0, int x1, int y1, int grosor, uint16_t c) = 0;
  virtual void triangulo(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) = 0;
  virtual void circulo(int x, int y, int r, uint16_t c) = 0;       // relleno
  virtual void aro(int x, int y, int r, uint16_t c) = 0;           // solo el borde
  // Texto con la parte de arriba en y. Devuelve el ancho.
  virtual int texto(int x, int y, const char* s, Letra l, uint16_t c, Alinea a = Alinea::Izq) = 0;
  virtual int anchoTexto(const char* s, Letra l) = 0;
  // Tesela JPG de la SD con su esquina en (sx, sy); false si no está.
  virtual bool tesela(int z, int tx, int ty, int sx, int sy) = 0;
  virtual void recorte(int x, int y, int w, int h) = 0;
  virtual void sinRecorte() = 0;
};

constexpr int ANCHO = 240, ALTO = 320, BARRA = 22, PIE = 22;
