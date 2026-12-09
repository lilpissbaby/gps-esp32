#pragma once
#include <stddef.h>
#include <stdint.h>

// Archivos GPX: se escriben siempre cerrados (con su pie) para que valgan aunque se apague
// de golpe, y se leen carácter a carácter sin cargarlos enteros en memoria.
namespace gpx {

extern const char* const PIE_TRACK;    // "</trkseg>\n</trk>\n</gpx>\n"
extern const char* const PIE_PUNTOS;   // "</gpx>\n"
extern const char* const NUEVO_TRAMO;  // "</trkseg>\n<trkseg>\n"

void cabeceraTrack(char* out, size_t n, const char* nombre);  // hasta <trkseg>, sin pie
void cabeceraPuntos(char* out, size_t n);                     // hasta <gpx ...>, sin pie
void puntoTrack(char* out, size_t n, double lat, double lon, float ele, int64_t t);
void waypoint(char* out, size_t n, double lat, double lon, float ele, int64_t t, const char* nombre);

enum class Tipo : uint8_t { Track, Ruta, Waypoint };

class Lector {
 public:
  using Fn = void (*)(void* ctx, Tipo tipo, double lat, double lon, const char* nombre);
  Lector(Fn fn, void* ctx) : fn_(fn), ctx_(ctx) {}
  void feed(char c);

 private:
  void etiqueta();
  Fn fn_;
  void* ctx_;
  char tag_[200];
  int tagLen_ = 0;
  bool enTag_ = false;
  bool enWpt_ = false, enNombre_ = false;
  double wLat_ = 0, wLon_ = 0;
  char nombre_[24];
  int nomLen_ = 0;
  char ent_[8];
  int entLen_ = -1;  // -1: no estamos dentro de una entidad &...;
};

}  // namespace gpx
