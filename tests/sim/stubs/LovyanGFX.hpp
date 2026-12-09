#pragma once
// LovyanGFX de mentira que sí dibuja: guarda los píxeles en memoria (RGB565, 240 x 320) para
// sacar capturas. Solo lo que usa el firmware. Las teselas JPG las lee de un archivo
// <tesela>.jpg.rgb565 que deja preparado tests/sim/preparar.py.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <type_traits>

#include "SD.h"

#define SPI3_HOST 2
#define SPI_DMA_CH_AUTO 3

enum class textdatum_t { top_left, top_center, top_right, middle_left, middle_center, middle_right };

namespace lgfx {
struct IFont {
  virtual ~IFont() {}
};
struct GFXglyph {
  uint32_t bitmapOffset;
  uint8_t width, height, xAdvance;
  int8_t xOffset, yOffset;
};
struct GFXfont : public IFont {
  uint8_t* bitmap;
  GFXglyph* glyph;
  uint16_t first, last;
  uint8_t yAdvance;
  constexpr GFXfont(uint8_t* b, GFXglyph* g, uint16_t f, uint16_t l, uint8_t y)
      : bitmap(b), glyph(g), first(f), last(l), yAdvance(y) {}
};

struct Bus_SPI {
  struct config_t { int spi_host; uint8_t spi_mode; uint32_t freq_write, freq_read; bool spi_3wire, use_lock; int dma_channel; int16_t pin_sclk, pin_mosi, pin_miso, pin_dc; };
  config_t config() const { return {}; }
  void config(const config_t&) {}
};
struct Panel_ST7789 {
  struct config_t { int16_t pin_cs, pin_rst, pin_busy; uint16_t panel_width, panel_height; int16_t offset_x, offset_y; uint8_t offset_rotation; bool readable, invert, rgb_order, dlen_16bit, bus_shared; };
  config_t config() const { return {}; }
  void config(const config_t&) {}
  void setBus(Bus_SPI*) {}
};

template <typename T>
void colorRgb565(T) {
  static_assert(!std::is_same<T, uint32_t>::value, "LovyanGFX lee los uint32_t como RGB888: usa uint16_t");
}

struct LGFX_Device {
  static constexpr int W = 240, H = 320;
  uint16_t fb[H][W] = {};
  int rot = 0;
  int cx0 = 0, cy0 = 0, cx1 = W - 1, cy1 = H - 1;
  const GFXfont* font = nullptr;
  uint16_t tinta = 0xFFFF;
  textdatum_t datum = textdatum_t::top_left;
  long jpgs = 0;  // cuántas teselas se han dibujado

  bool init() { return true; }
  void setPanel(Panel_ST7789*) {}
  void setRotation(int r) { rot = r & 3; }
  void setClipRect(int x, int y, int w, int h) { cx0 = x; cy0 = y; cx1 = x + w - 1; cy1 = y + h - 1; }
  void clearClipRect() { cx0 = 0; cy0 = 0; cx1 = W - 1; cy1 = H - 1; }

  void px(int x, int y, uint16_t c) {
    if (x < cx0 || x > cx1 || y < cy0 || y > cy1 || x < 0 || y < 0 || x >= W || y >= H) return;
    if (rot == 2) fb[H - 1 - y][W - 1 - x] = c;
    else fb[y][x] = c;
  }
  template <typename T> void fillScreen(T c) { colorRgb565(c); clearClipRect(); fillRect(0, 0, W, H, c); }
  template <typename T> void fillRect(int x, int y, int w, int h, T c) {
    colorRgb565(c);
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) px(i, j, c);
  }
  template <typename T> void drawRect(int x, int y, int w, int h, T c) {
    drawLine(x, y, x + w - 1, y, c); drawLine(x, y + h - 1, x + w - 1, y + h - 1, c);
    drawLine(x, y, x, y + h - 1, c); drawLine(x + w - 1, y, x + w - 1, y + h - 1, c);
  }
  template <typename T> void drawLine(int x0, int y0, int x1, int y1, T c) {
    colorRgb565(c);
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
      px(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  template <typename T> void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, T c) {
    colorRgb565(c);
    int minx = std::min({x0, x1, x2}), maxx = std::max({x0, x1, x2});
    int miny = std::min({y0, y1, y2}), maxy = std::max({y0, y1, y2});
    long area = static_cast<long>(x1 - x0) * (y2 - y0) - static_cast<long>(x2 - x0) * (y1 - y0);
    if (area == 0) { drawLine(x0, y0, x1, y1, c); drawLine(x1, y1, x2, y2, c); return; }
    for (int y = miny; y <= maxy; y++)
      for (int x = minx; x <= maxx; x++) {
        long a = static_cast<long>(x1 - x0) * (y - y0) - static_cast<long>(x - x0) * (y1 - y0);
        long b = static_cast<long>(x2 - x1) * (y - y1) - static_cast<long>(x - x1) * (y2 - y1);
        long d = static_cast<long>(x0 - x2) * (y - y2) - static_cast<long>(x - x2) * (y0 - y2);
        if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) px(x, y, c);
      }
  }
  template <typename T> void fillCircle(int x, int y, int r, T c) {
    colorRgb565(c);
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r) px(x + i, y + j, c);
  }
  template <typename T> void drawCircle(int x, int y, int r, T c) {
    colorRgb565(c);
    int f = 1 - r, dx = 1, dy = -2 * r, i = 0, j = r;
    px(x, y + r, c); px(x, y - r, c); px(x + r, y, c); px(x - r, y, c);
    while (i < j) {
      if (f >= 0) { j--; dy += 2; f += dy; }
      i++; dx += 2; f += dx;
      px(x + i, y + j, c); px(x - i, y + j, c); px(x + i, y - j, c); px(x - i, y - j, c);
      px(x + j, y + i, c); px(x - j, y + i, c); px(x + j, y - i, c); px(x - j, y - i, c);
    }
  }

  // ---- texto con fuentes GFX y UTF-8 (como LovyanGFX)
  void setFont(const IFont* f) { font = dynamic_cast<const GFXfont*>(f); }
  template <typename T> void setTextColor(T c) { colorRgb565(c); tinta = c; }
  void setTextDatum(textdatum_t d) { datum = d; }
  static uint16_t siguiente(const char*& s) {
    uint8_t c = static_cast<uint8_t>(*s++);
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0) { uint16_t u = (c & 0x1F) << 6; return u | (static_cast<uint8_t>(*s++) & 0x3F); }
    if ((c & 0xF0) == 0xE0) {
      uint16_t u = (c & 0x0F) << 12;
      u |= (static_cast<uint8_t>(*s++) & 0x3F) << 6;
      return u | (static_cast<uint8_t>(*s++) & 0x3F);
    }
    return '?';
  }
  const GFXglyph* glifo(uint16_t u) const {
    if (!font || u < font->first || u > font->last) return nullptr;
    return &font->glyph[u - font->first];
  }
  void metricas(int& asc, int& desc) const {
    asc = desc = 0;
    if (!font) return;
    for (int u = font->first; u <= font->last; u++) {
      const GFXglyph& g = font->glyph[u - font->first];
      if (!g.width) continue;
      asc = std::max(asc, -g.yOffset);
      desc = std::max(desc, g.height + g.yOffset);
    }
  }
  int textWidth(const char* s) {
    int w = 0;
    while (*s) { const GFXglyph* g = glifo(siguiente(s)); if (g) w += g->xAdvance; }
    return w;
  }
  size_t drawString(const char* s, int x, int y) {
    int w = textWidth(s), asc, desc;
    metricas(asc, desc);
    if (datum == textdatum_t::top_center || datum == textdatum_t::middle_center) x -= w / 2;
    if (datum == textdatum_t::top_right || datum == textdatum_t::middle_right) x -= w;
    int base = y + asc;
    if (datum == textdatum_t::middle_left || datum == textdatum_t::middle_center || datum == textdatum_t::middle_right)
      base = y - (asc + desc) / 2 + asc;
    while (*s) {
      const GFXglyph* g = glifo(siguiente(s));
      if (!g) continue;
      const uint8_t* bits = font->bitmap + g->bitmapOffset;
      int k = 0;
      for (int j = 0; j < g->height; j++)
        for (int i = 0; i < g->width; i++, k++)
          if (bits[k >> 3] & (0x80 >> (k & 7))) px(x + g->xOffset + i, base + g->yOffset + j, tinta);
      x += g->xAdvance;
    }
    return static_cast<size_t>(w);
  }

  bool drawJpgFile(fs::FS& fs, const char* ruta, int x, int y) {
    if (!fs.exists(ruta)) return false;
    FILE* f = fopen((g_raizSd + ruta + ".rgb565").c_str(), "rb");
    if (!f) return false;
    uint16_t wh[2];
    if (fread(wh, 2, 2, f) != 2) { fclose(f); return false; }
    std::string fila(wh[0] * 2, '\0');
    for (int j = 0; j < wh[1]; j++) {
      if (fread(&fila[0], 2, wh[0], f) != wh[0]) break;
      for (int i = 0; i < wh[0]; i++) {
        uint16_t c;
        memcpy(&c, &fila[i * 2], 2);
        px(x + i, y + j, c);
      }
    }
    fclose(f);
    jpgs++;
    return true;
  }

  bool captura(const char* archivo) const {  // PPM; preparar.py lo pasa a PNG
    FILE* f = fopen(archivo, "wb");
    if (!f) return false;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        uint16_t c = fb[y][x];
        uint8_t rgb[3] = {static_cast<uint8_t>((c >> 11) * 255 / 31), static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63),
                          static_cast<uint8_t>((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
      }
    fclose(f);
    return true;
  }
};
}  // namespace lgfx
