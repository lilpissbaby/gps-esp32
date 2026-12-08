#pragma once
#include <stddef.h>
#include <stdint.h>

// Prueba velocidades (baudios) del GPS hasta que llegan frases NMEA válidas y se queda con
// esa. Para darla por buena hacen falta al menos 3 frases válidas y más válidas que malas:
// con mucha basura, alguna «frase» cuadra la suma de control por pura casualidad.
class BaudScanner {
 public:
  BaudScanner(const uint32_t* bauds, size_t count, uint32_t dwellMs);
  // Empieza a escuchar en la primera velocidad. Frases válidas y malas ya contadas antes.
  void start(uint32_t nowMs, uint32_t validSentences = 0, uint32_t failedSentences = 0);
  // Llamar a menudo con el total de frases válidas y malas. Devuelve true si hay que cambiar
  // de velocidad (entonces baud() ya es la nueva).
  bool update(uint32_t nowMs, uint32_t validSentences, uint32_t failedSentences = 0);
  // Vueltas completas a la lista sin acertar ninguna velocidad.
  uint32_t fullCycles() const { return cycles_; }
  uint32_t baud() const { return bauds_[index_]; }
  bool locked() const { return locked_; }

 private:
  const uint32_t* bauds_;
  size_t count_;
  uint32_t dwellMs_;
  size_t index_ = 0;
  uint32_t sinceMs_ = 0;
  uint32_t sentencesAtSwitch_ = 0;
  uint32_t failedAtSwitch_ = 0;
  uint32_t cycles_ = 0;
  bool locked_ = false;
};
