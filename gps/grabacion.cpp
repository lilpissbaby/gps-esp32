#include "grabacion.h"

#include "geo.h"

void Filtro::reiniciar() {
  hayGrab_ = hayOdo_ = hayCand_ = false;
  candN_ = 0;
  nuevoTramo_ = sospechoso_ = false;
  recorrido_ = 0;
}

bool Filtro::tomarNuevoTramo() {
  bool r = nuevoTramo_;
  nuevoTramo_ = false;
  return r;
}

Decision Filtro::mirar(const Fijo& f) {
  if (!f.valido) return Decision::SinFijo;

  // 1. ¿Salto imposible respecto al último fijo bueno?
  if (hayRef_) {
    int64_t dt = f.t - ref_.t;
    if (dt <= 0) return Decision::Saltar;
    double d = geo::distancia(ref_.lat, ref_.lon, f.lat, f.lon);
    if (d / dt * 3.6 > o_.velMaxKmh) {
      // ¿Es coherente con el salto anterior? Si se repite varias veces, el bueno es el nuevo.
      bool sigue = hayCand_ && f.t > cand_.t &&
                   geo::distancia(cand_.lat, cand_.lon, f.lat, f.lon) / (f.t - cand_.t) * 3.6 <= o_.velMaxKmh;
      candN_ = sigue ? candN_ + 1 : 1;
      cand_ = f;
      hayCand_ = true;
      if (candN_ < SALTOS_PARA_ACEPTAR) {
        sospechoso_ = true;
        return Decision::Sospechoso;
      }
      // Aceptado: se empieza de cero en el sitio nuevo, sin contar el salto.
      hayOdo_ = false;
      nuevoTramo_ = true;
    }
  }
  sospechoso_ = false;
  hayCand_ = false;
  candN_ = 0;
  ref_ = f;
  hayRef_ = true;

  // 2. Distancia recorrida: solo cuenta al alejarse 5 m del último punto contado.
  if (!hayOdo_) { odo_ = f; hayOdo_ = true; }
  else {
    double d = geo::distancia(odo_.lat, odo_.lon, f.lat, f.lon);
    if (d >= 5.0) { recorrido_ += d; odo_ = f; }
  }

  // 3. Zona privada.
  if (o_.hayCasa && o_.radioPrivadoM > 0 &&
      geo::distancia(o_.casaLat, o_.casaLon, f.lat, f.lon) < o_.radioPrivadoM) {
    enZona_ = true;
    nuevoTramo_ = true;
    return Decision::ZonaPrivada;
  }
  enZona_ = false;

  // 4. Ni muy seguido ni repetido si estás quieto.
  if (hayGrab_ && (f.t - grab_.t < o_.intervaloS ||
                   geo::distancia(grab_.lat, grab_.lon, f.lat, f.lon) < o_.separacionM))
    return Decision::Saltar;
  grab_ = f;
  hayGrab_ = true;
  return Decision::Grabar;
}
