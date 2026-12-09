#pragma once
#include <stdint.h>

enum class Boton : uint8_t { Mas, Menos, Ok, Atras };
enum class Pulsacion : uint8_t { Ninguna, Corta, Larga, Repetida };

// Un pulsador: «Corta» al soltarlo antes de largaMs, «Larga» al llegar a largaMs y, si
// se sigue manteniendo, «Repetida» cada repMs. Antirrebote de 25 ms.
class Pulsador {
 public:
  explicit Pulsador(uint32_t largaMs = 700, uint32_t repMs = 250) : largaMs_(largaMs), repMs_(repMs) {}
  Pulsacion update(bool raw, uint32_t ahoraMs);
  bool pulsado() const { return estable_; }

 private:
  uint32_t largaMs_, repMs_;
  bool raw_ = false, estable_ = false, larga_ = false;
  uint32_t cambio_ = 0, desde_ = 0, ultimaRep_ = 0;
};
