#pragma once
#include <stdint.h>

#include "ajustes.h"
#include "interfaz.h"
#include "lienzo.h"
#include "nmea.h"
#include "ruta.h"

struct PuntoGuardado {
  char nombre[20];
  float lat, lon;
};

// Todo lo que se enseña en pantalla. Lo rellena el firmware.
struct Modelo {
  // GPS
  bool fijo = false;
  double lat = 0, lon = 0;
  float ele = 0, velKmh = 0, rumbo = 0, hdop = 99;
  int satsUso = 0;
  char hora[9] = "--:--:--";   // hora local
  char fecha[11] = "";         // dd/mm/aaaa
  const nmea::Cielo* cielo = nullptr;
  // batería
  int bateria = -1;
  float voltios = 0;
  // grabación
  bool grabando = false, sospechoso = false, zonaPrivada = false;
  double recorrido = 0;
  long puntos = 0, segundosGrab = 0;
  // mapa
  int zoom = 15;
  double cLat = 40.416775, cLon = -3.703790;  // centro: tu posición o la última conocida
  bool hayMapa = false;
  const Ruta* trazo = nullptr;    // lo grabado en esta sesión
  const Ruta* ruta = nullptr;     // la ruta que sigues
  bool rutaCargada = false;
  char nombreRuta[24] = "";
  // puntos y rutas de la SD
  const PuntoGuardado* puntosG = nullptr;
  int nPuntosG = 0, destino = -1;
  const char (*nombresRutas)[24] = nullptr;
  int nRutas = 0;
  bool sd = true;
};

void dibujarBarra(Lienzo& l, const Modelo& m);
void dibujarMapa(Lienzo& l, const Modelo& m);  // zona del mapa y pie
void dibujarPantalla(Lienzo& l, const Interfaz& ui, const Contexto& c, const Modelo& m, const Ajustes& a);
void dibujarAviso(Lienzo& l, const char* texto, bool grave);
