#include "ruta.h"

#include <math.h>

#include "geo.h"

void Ruta::limpiar() {
  n_ = 0;
  paso_ = 1;
  saltados_ = 0;
  hayPendiente_ = false;
}

void Ruta::anadir(double lat, double lon) {
  if (n_ > 0 && saltados_ + 1 < paso_) {  // con la ruta aligerada, solo uno de cada 'paso_'
    saltados_++;
    hayPendiente_ = true;
    pLat_ = lat;
    pLon_ = lon;
    return;
  }
  saltados_ = 0;
  hayPendiente_ = false;
  if (n_ == MAX) {  // llena: se queda con uno de cada dos y a partir de ahora guarda la mitad
    int k = 0;
    for (int i = 0; i < n_; i += 2, k++) { lat_[k] = lat_[i]; lon_[k] = lon_[i]; }
    n_ = k;
    paso_ *= 2;
  }
  lat_[n_] = static_cast<float>(lat);
  lon_[n_] = static_cast<float>(lon);
  n_++;
}

void Ruta::terminar() {
  if (!hayPendiente_) return;
  if (n_ == MAX) n_--;  // el final manda sobre el penúltimo
  lat_[n_] = static_cast<float>(pLat_);
  lon_[n_] = static_cast<float>(pLon_);
  n_++;
  hayPendiente_ = false;
}

double Ruta::longitud() const {
  double d = 0;
  for (int i = 1; i < n_; i++) d += geo::distancia(lat_[i - 1], lon_[i - 1], lat_[i], lon_[i]);
  return d;
}

Ruta::Donde Ruta::donde(double lat, double lon) const {
  Donde r{0, 0, 0, 0, 0, false};
  if (n_ == 0) return r;
  if (n_ == 1) {
    r.fuera = geo::distancia(lat, lon, lat_[0], lon_[0]);
    r.llegado = r.fuera < 30;
    return r;
  }
  // Cada tramo en metros, en un plano local alrededor de donde estás.
  const double kLat = 111195.0, kLon = 111195.0 * cos(lat * M_PI / 180.0);
  double mejor = 1e18, acum = 0, hecho = 0, total = 0;
  for (int i = 0; i + 1 < n_; i++) {
    double ax = (lon_[i] - lon) * kLon, ay = (lat_[i] - lat) * kLat;
    double bx = (lon_[i + 1] - lon) * kLon, by = (lat_[i + 1] - lat) * kLat;
    double dx = bx - ax, dy = by - ay;
    double len = sqrt(dx * dx + dy * dy);
    double t = len > 0 ? -(ax * dx + ay * dy) / (len * len) : 0;
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    double px = ax + t * dx, py = ay + t * dy;
    double d = sqrt(px * px + py * py);
    if (d < mejor) {
      mejor = d;
      r.segmento = i;
      hecho = acum + t * len;
      r.rumbo = len > 0 ? fmod(atan2(dx, dy) * 180.0 / M_PI + 360.0, 360.0) : 0;
    }
    acum += len;
  }
  total = acum;
  r.fuera = mejor;
  r.hecho = hecho;
  r.restante = total - hecho;
  r.llegado = r.restante < 30 && r.fuera < 50;
  return r;
}
