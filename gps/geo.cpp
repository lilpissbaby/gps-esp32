#include "geo.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace geo {
namespace {
const double R = 6371008.8;  // radio medio de la Tierra en metros
inline double rad(double g) { return g * M_PI / 180.0; }
inline double deg(double r) { return r * 180.0 / M_PI; }

// Cambia el punto decimal por coma.
void coma(char* s) {
  for (; *s; s++) if (*s == '.') *s = ',';
}
}  // namespace

double distancia(double lat1, double lon1, double lat2, double lon2) {
  double p1 = rad(lat1), p2 = rad(lat2);
  double dp = p2 - p1, dl = rad(lon2 - lon1);
  double h = sin(dp / 2) * sin(dp / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2);
  return 2 * R * asin(sqrt(h < 1 ? h : 1));
}

double rumbo(double lat1, double lon1, double lat2, double lon2) {
  double p1 = rad(lat1), p2 = rad(lat2), dl = rad(lon2 - lon1);
  double y = sin(dl) * cos(p2);
  double x = cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl);
  double b = fmod(deg(atan2(y, x)) + 360.0, 360.0);
  return b;
}

const char* cardinal(double g) {
  static const char* const N[] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
  g = fmod(fmod(g, 360.0) + 360.0, 360.0);
  return N[static_cast<int>((g + 22.5) / 45.0) % 8];
}

Px aPixel(double lat, double lon, int zoom) {
  double n = 256.0 * pow(2.0, zoom);
  double s = sin(rad(lat));
  return Px{(lon + 180.0) / 360.0 * n, (0.5 - log((1 + s) / (1 - s)) / (4 * M_PI)) * n};
}

void dePixel(Px p, int zoom, double& lat, double& lon) {
  double n = 256.0 * pow(2.0, zoom);
  lon = p.x / n * 360.0 - 180.0;
  double m = M_PI * (1 - 2 * p.y / n);
  lat = deg(atan(sinh(m)));
}

void textoDistancia(double m, char* out, size_t n) {
  if (m < 999.5) snprintf(out, n, "%.0f m", m);
  else if (m < 9995) snprintf(out, n, "%.2f km", m / 1000);
  else if (m < 99950) snprintf(out, n, "%.1f km", m / 1000);
  else snprintf(out, n, "%.0f km", m / 1000);
  coma(out);
}

void textoGrados(double v, bool esLat, char* out, size_t n) {
  const char* h = esLat ? (v >= 0 ? "N" : "S") : (v >= 0 ? "E" : "O");
  snprintf(out, n, "%.5f\xC2\xB0 %s", fabs(v), h);
  coma(out);
}

void textoGMS(double v, bool esLat, char* out, size_t n) {
  const char* h = esLat ? (v >= 0 ? "N" : "S") : (v >= 0 ? "E" : "O");
  double a = fabs(v);
  int g = static_cast<int>(a);
  double mf = (a - g) * 60;
  int m = static_cast<int>(mf);
  double s = (mf - m) * 60;
  if (s >= 59.95) { s = 0; m++; }
  if (m >= 60) { m = 0; g++; }
  snprintf(out, n, "%d\xC2\xB0%02d'%04.1f\" %s", g, m, s, h);
  coma(out);
}

}  // namespace geo
