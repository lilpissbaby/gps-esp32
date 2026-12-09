#pragma once
#include <stdint.h>

// Qué puntos del GPS se graban: fuera de la zona privada, sin saltos imposibles y sin
// repetir puntos cuando estás quieto.
struct Fijo {
  bool valido;
  double lat, lon;
  float ele;
  int64_t t;  // segundos UTC
};

enum class Decision : uint8_t { Grabar, Saltar, ZonaPrivada, Sospechoso, SinFijo };

struct OpcionesGrabacion {
  bool hayCasa = false;
  double casaLat = 0, casaLon = 0;
  float radioPrivadoM = 500;
  float velMaxKmh = 300;
  int intervaloS = 2;
  float separacionM = 3;
};

class Filtro {
 public:
  static constexpr int SALTOS_PARA_ACEPTAR = 5;  // fijos seguidos y coherentes tras un salto
  explicit Filtro(const OpcionesGrabacion& o = OpcionesGrabacion()) : o_(o) {}
  void opciones(const OpcionesGrabacion& o) { o_ = o; }
  void reiniciar();               // al empezar una grabación nueva
  Decision mirar(const Fijo& f);  // decide qué hacer con este fijo
  bool tomarNuevoTramo();         // true si el punto que se va a grabar abre un tramo nuevo
  double recorrido() const { return recorrido_; }  // metros, sin contar saltos ni temblores
  bool sospechoso() const { return sospechoso_; }
  bool enZonaPrivada() const { return enZona_; }

 private:
  OpcionesGrabacion o_;
  bool hayRef_ = false, hayGrab_ = false, hayOdo_ = false, hayCand_ = false;
  Fijo ref_{}, grab_{}, odo_{}, cand_{};
  int candN_ = 0;
  bool nuevoTramo_ = false, sospechoso_ = false, enZona_ = false;
  double recorrido_ = 0;
};
