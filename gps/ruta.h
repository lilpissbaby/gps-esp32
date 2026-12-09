#pragma once
#include <stdint.h>

// Ruta que se sigue (de un GPX). Si es muy larga se queda con uno de cada dos puntos, y así
// sucesivamente, para no pasar de MAX puntos en memoria.
class Ruta {
 public:
  static constexpr int MAX = 1500;
  void limpiar();
  void anadir(double lat, double lon);
  void terminar();  // tras el último anadir(): asegura que el final de la ruta está
  int cuantos() const { return n_; }
  double lat(int i) const { return lat_[i]; }
  double lon(int i) const { return lon_[i]; }
  double longitud() const;  // metros

  struct Donde {
    int segmento;          // tramo más cercano
    double fuera;          // metros hasta la ruta
    double hecho;          // metros recorridos sobre la ruta
    double restante;       // metros que faltan
    double rumbo;          // rumbo del tramo
    bool llegado;
  };
  Donde donde(double lat, double lon) const;

 private:
  float lat_[MAX], lon_[MAX];
  int n_ = 0;
  int paso_ = 1, saltados_ = 0;
  bool hayPendiente_ = false;
  double pLat_ = 0, pLon_ = 0;
};
