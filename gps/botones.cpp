#include "botones.h"

Pulsacion Pulsador::update(bool raw, uint32_t ahora) {
  if (raw != raw_) {
    raw_ = raw;
    cambio_ = ahora;
  }
  if (raw_ != estable_ && ahora - cambio_ >= 25) {
    estable_ = raw_;
    if (estable_) {
      desde_ = ahora;
      larga_ = false;
    } else if (!larga_) {
      return Pulsacion::Corta;
    }
    return Pulsacion::Ninguna;
  }
  if (estable_) {
    if (!larga_ && ahora - desde_ >= largaMs_) {
      larga_ = true;
      ultimaRep_ = ahora;
      return Pulsacion::Larga;
    }
    if (larga_ && ahora - ultimaRep_ >= repMs_) {
      ultimaRep_ = ahora;
      return Pulsacion::Repetida;
    }
  }
  return Pulsacion::Ninguna;
}
