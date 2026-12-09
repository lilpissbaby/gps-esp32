#pragma once
#include <stddef.h>

// Ajustes guardados en la SD (/GPS/ajustes.txt), en texto para poder cambiarlos en el PC.
struct Ajustes {
  bool hayCasa = false;
  double casaLat = 0, casaLon = 0;
  int zonaPrivadaM = 500;   // 0 = sin zona privada
  int velMaxKmh = 300;      // por encima, el salto es «sospechoso»
  int intervaloS = 2;       // segundos entre puntos grabados
  int zoom = 15;
  bool girar = false;       // pantalla boca abajo
  int huso = 1;             // 1 península, 0 Canarias
  bool verano = true;       // horario de verano
  bool hayUltima = false;   // última posición conocida (para el mapa al encender)
  double ultimaLat = 0, ultimaLon = 0;
};

void leerAjustes(const char* texto, Ajustes& a);  // lo que no entiende lo deja como estaba
void escribirAjustes(const Ajustes& a, char* out, size_t n);

// Ajustes que se cambian desde el menú, pulsando OK para pasar al siguiente valor.
enum class Ajuste : int { ZonaPrivada, VelMax, Intervalo, Girar, Huso, N };
void cambiarAjuste(Ajustes& a, Ajuste cual);
void textoAjuste(const Ajustes& a, Ajuste cual, char* nombre, size_t nn, char* valor, size_t nv);
