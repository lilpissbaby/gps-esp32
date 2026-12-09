#pragma once
// El Lienzo de las pantallas, dibujado con LovyanGFX en la pantalla de verdad.
#include <SD.h>
#include <math.h>
#include <stdio.h>

#include <LovyanGFX.hpp>

#define FUENTE_GLIFO lgfx::GFXglyph
#define FUENTE lgfx::GFXfont
#include "fuentes.h"
#include "lienzo.h"

class LienzoLgfx : public Lienzo {
 public:
  explicit LienzoLgfx(lgfx::LGFX_Device& d) : d_(d) {}
  void rect(int x, int y, int w, int h, uint16_t c) override { d_.fillRect(x, y, w, h, c); }
  void marco(int x, int y, int w, int h, uint16_t c) override { d_.drawRect(x, y, w, h, c); }
  void linea(int x0, int y0, int x1, int y1, uint16_t c) override { d_.drawLine(x0, y0, x1, y1, c); }
  void lineaGruesa(int x0, int y0, int x1, int y1, int g, uint16_t c) override {
    // Un rectángulo girado (dos triángulos) con las puntas redondas.
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    float r = g / 2.0f;
    if (len >= 1) {
      float k = r - 0.25f;  // mismo grosor en horizontal que en diagonal
      int ox = static_cast<int>(lroundf(-dy / len * k)), oy = static_cast<int>(lroundf(dx / len * k));
      d_.fillTriangle(x0 + ox, y0 + oy, x1 + ox, y1 + oy, x1 - ox, y1 - oy, c);
      d_.fillTriangle(x0 + ox, y0 + oy, x1 - ox, y1 - oy, x0 - ox, y0 - oy, c);
    }
    if (g > 2) {
      d_.fillCircle(x0, y0, static_cast<int>(r), c);
      d_.fillCircle(x1, y1, static_cast<int>(r), c);
    }
  }
  void triangulo(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) override {
    d_.fillTriangle(x0, y0, x1, y1, x2, y2, c);
  }
  void circulo(int x, int y, int r, uint16_t c) override { d_.fillCircle(x, y, r, c); }
  void aro(int x, int y, int r, uint16_t c) override { d_.drawCircle(x, y, r, c); }
  int texto(int x, int y, const char* s, Letra l, uint16_t c, Alinea a) override {
    d_.setFont(fuente(l));
    d_.setTextColor(c);
    d_.setTextDatum(a == Alinea::Izq ? textdatum_t::top_left
                    : a == Alinea::Centro ? textdatum_t::top_center : textdatum_t::top_right);
    return static_cast<int>(d_.drawString(s, x, y));
  }
  int anchoTexto(const char* s, Letra l) override {
    d_.setFont(fuente(l));
    return static_cast<int>(d_.textWidth(s));
  }
  bool tesela(int z, int tx, int ty, int sx, int sy) override {
    char p[48];
    snprintf(p, sizeof p, "/MAP/%d/%d/%d.jpg", z, tx, ty);
    return d_.drawJpgFile(SD, p, sx, sy);
  }
  void recorte(int x, int y, int w, int h) override { d_.setClipRect(x, y, w, h); }
  void sinRecorte() override { d_.clearClipRect(); }

 private:
  static const lgfx::IFont* fuente(Letra l) {
    return l == Letra::Gra ? &fuentes::gra : l == Letra::Med ? &fuentes::med : &fuentes::peq;
  }
  lgfx::LGFX_Device& d_;
};
