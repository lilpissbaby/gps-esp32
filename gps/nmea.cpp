#include "nmea.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace nmea {

uint8_t checksum(const char* cuerpo) {
  uint8_t c = 0;
  for (; *cuerpo && *cuerpo != '*'; cuerpo++) c ^= static_cast<uint8_t>(*cuerpo);
  return c;
}

void frase(const char* cuerpo, char* out, size_t n) {
  snprintf(out, n, "$%s*%02X\r\n", cuerpo, checksum(cuerpo));
}

int Cielo::oidos() const {
  int k = 0;
  for (int i = 0; i < n_; i++) k += sats_[i].snr > 0;
  return k;
}

void Cielo::feed(char c) {
  if (c == '$') { dentro_ = true; len_ = 0; return; }
  if (!dentro_) return;
  if (c == '\r' || c == '\n') { dentro_ = false; buf_[len_] = 0; linea(); return; }
  if (len_ < static_cast<int>(sizeof(buf_)) - 1) buf_[len_++] = c;
  else dentro_ = false;  // demasiado larga: no es una frase buena
}

static Sistema sistemaDe(const char* talker) {
  if (!strncmp(talker, "GP", 2)) return Sistema::GPS;
  if (!strncmp(talker, "GL", 2)) return Sistema::GLONASS;
  if (!strncmp(talker, "BD", 2) || !strncmp(talker, "GB", 2)) return Sistema::BeiDou;
  if (!strncmp(talker, "GA", 2)) return Sistema::Galileo;
  if (!strncmp(talker, "GQ", 2) || !strncmp(talker, "QZ", 2)) return Sistema::QZSS;
  return Sistema::Otro;
}

void Cielo::linea() {
  char* star = strchr(buf_, '*');
  if (!star || len_ < 6 || strncmp(buf_ + 2, "GSV", 3) != 0) return;
  *star = 0;
  if (checksum(buf_) != strtol(star + 1, nullptr, 16)) return;
  // Campos: talker+GSV, total, número, a la vista, y grupos de 4 (prn, elev, azim, snr)
  const char* f[24];
  int nf = 0;
  f[nf++] = buf_;
  for (char* p = buf_; *p && nf < 24; p++)
    if (*p == ',') { *p = 0; f[nf++] = p + 1; }
  if (nf < 4) return;
  Sistema sis = sistemaDe(buf_);
  int total = atoi(f[1]), num = atoi(f[2]);
  if (total < 1 || num < 1 || num > total) return;
  if (num == 1) { nn_ = 0; recogiendo_ = sis; }
  else if (recogiendo_ != sis) return;  // nos perdimos el principio del ciclo
  for (int i = 4; i + 3 < nf && nn_ < MAX; i += 4) {
    if (!*f[i]) continue;
    Satelite s;
    s.sis = sis;
    s.prn = static_cast<uint8_t>(atoi(f[i]));
    s.elev = *f[i + 1] ? static_cast<int8_t>(atoi(f[i + 1])) : -1;
    s.azim = *f[i + 2] ? static_cast<int16_t>(atoi(f[i + 2])) : -1;
    s.snr = *f[i + 3] ? static_cast<int8_t>(atoi(f[i + 3])) : -1;
    nuevos_[nn_++] = s;
  }
  if (num == total) publicar(sis);
}

void Cielo::publicar(Sistema s) {
  Satelite tmp[MAX];
  int k = 0;
  for (int i = 0; i < n_; i++)
    if (sats_[i].sis != s) tmp[k++] = sats_[i];
  for (int i = 0; i < nn_ && k < MAX; i++) tmp[k++] = nuevos_[i];
  memcpy(sats_, tmp, sizeof(Satelite) * k);
  n_ = k;
  nn_ = 0;
  recogiendo_ = Sistema::Otro;
}

}  // namespace nmea
