#pragma once
#include <stddef.h>
#include <stdint.h>

// Frases NMEA del GPS: comandos para el L76K y satélites a la vista (frases GSV).
namespace nmea {

// XOR de los caracteres entre '$' y '*'.
uint8_t checksum(const char* cuerpo);
// "$<cuerpo>*<checksum>\r\n", lista para mandar al GPS.
void frase(const char* cuerpo, char* out, size_t n);

enum class Sistema : uint8_t { GPS, GLONASS, BeiDou, Galileo, QZSS, Otro };

struct Satelite {
  Sistema sis;
  uint8_t prn;
  int8_t elev;     // grados sobre el horizonte, -1 si no se sabe
  int16_t azim;    // grados desde el norte, -1 si no se sabe
  int8_t snr;      // dB-Hz, -1 si no se oye
};

// Recoge los satélites de las frases GSV de cada sistema. Se le da todo el flujo del GPS.
class Cielo {
 public:
  static constexpr int MAX = 48;
  void feed(char c);
  int cuantos() const { return n_; }
  const Satelite& sat(int i) const { return sats_[i]; }
  int oidos() const;  // los que tienen señal (snr > 0)

 private:
  void linea();
  void publicar(Sistema s);
  char buf_[100];
  int len_ = 0;
  bool dentro_ = false;
  Satelite sats_[MAX];
  int n_ = 0;
  Satelite nuevos_[MAX];
  int nn_ = 0;
  Sistema recogiendo_ = Sistema::Otro;
};

}  // namespace nmea
