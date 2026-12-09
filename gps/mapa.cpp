#include "mapa.h"

#include <math.h>

int teselas(const Vista& v, Tesela* out, int max) {
  double izq = v.centro.x - v.w / 2.0, arr = v.centro.y - v.h / 2.0;
  int tx0 = static_cast<int>(floor(izq / 256)), tx1 = static_cast<int>(floor((izq + v.w - 1) / 256));
  int ty0 = static_cast<int>(floor(arr / 256)), ty1 = static_cast<int>(floor((arr + v.h - 1) / 256));
  int lim = 1 << v.zoom, n = 0;
  for (int ty = ty0; ty <= ty1; ty++)
    for (int tx = tx0; tx <= tx1; tx++) {
      if (tx < 0 || ty < 0 || tx >= lim || ty >= lim || n >= max) continue;
      out[n++] = Tesela{tx, ty, v.x0 + static_cast<int>(floor(tx * 256.0 - izq)),
                        v.y0 + static_cast<int>(floor(ty * 256.0 - arr))};
    }
  return n;
}

bool aPantalla(const Vista& v, double lat, double lon, int& sx, int& sy, int margen) {
  geo::Px p = geo::aPixel(lat, lon, v.zoom);
  double x = p.x - v.centro.x + v.x0 + v.w / 2.0, y = p.y - v.centro.y + v.y0 + v.h / 2.0;
  if (x < v.x0 - margen || x > v.x0 + v.w + margen || y < v.y0 - margen || y > v.y0 + v.h + margen)
    return false;
  sx = static_cast<int>(floor(x + 0.5));
  sy = static_cast<int>(floor(y + 0.5));
  return true;
}

int zoomSiguiente(const int* z, int n, int actual, int paso) {
  if (n <= 0) return actual;
  if (paso > 0) {
    for (int i = 0; i < n; i++) if (z[i] > actual) return z[i];
    return z[n - 1];
  }
  for (int i = n - 1; i >= 0; i--) if (z[i] < actual) return z[i];
  return z[0];
}
