#pragma once
#include <stddef.h>

// Cuentas sobre la Tierra: distancias, rumbos, la proyección de los mapas y los textos.
namespace geo {

// Distancia en metros entre dos puntos (haversine).
double distancia(double lat1, double lon1, double lat2, double lon2);
// Rumbo en grados (0 = norte, 90 = este) para ir del punto 1 al 2.
double rumbo(double lat1, double lon1, double lat2, double lon2);
// "N", "NE", "E", "SE", "S", "SO", "O" o "NO".
const char* cardinal(double grados);

// Proyección de los mapas web (Mercator, teselas de 256 px): píxel global a un zoom.
struct Px { double x, y; };
Px aPixel(double lat, double lon, int zoom);
void dePixel(Px p, int zoom, double& lat, double& lon);

// "850 m", "1,24 km", "12,3 km", "125 km".
void textoDistancia(double metros, char* out, size_t n);
// "40,41678° N" / "3,70379° O" (una coordenada).
void textoGrados(double v, bool esLat, char* out, size_t n);
// "40°25'00,4\" N".
void textoGMS(double v, bool esLat, char* out, size_t n);

}  // namespace geo
