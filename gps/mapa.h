#pragma once
#include "geo.h"

// Qué teselas tapan la zona del mapa en pantalla y dónde cae cada punto.
struct Vista {
  int zoom;
  geo::Px centro;      // píxel global que va en el centro de la zona
  int x0, y0, w, h;    // zona de la pantalla donde se dibuja el mapa
};

struct Tesela {
  int x, y;      // número de tesela
  int sx, sy;    // dónde cae su esquina de arriba a la izquierda en la pantalla
};

int teselas(const Vista& v, Tesela* out, int max);
// Punto de la pantalla para una coordenada; false si cae a más de 'margen' px de la zona.
bool aPantalla(const Vista& v, double lat, double lon, int& sx, int& sy, int margen = 2000);
// Siguiente zoom de los disponibles (ordenados de menor a mayor) en la dirección 'paso'.
int zoomSiguiente(const int* zooms, int n, int actual, int paso);
