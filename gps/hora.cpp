#include "hora.h"

#include <stdio.h>

namespace hora {

// Días desde 1970 de una fecha del calendario gregoriano (algoritmo de Howard Hinnant).
static int64_t dias(int y, int m, int d) {
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400;
  int64_t yoe = y - era * 400;
  int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

int64_t aEpoch(int anio, int mes, int dia, int h, int m, int s) {
  return dias(anio, mes, dia) * 86400 + h * 3600 + m * 60 + s;
}

void deEpoch(int64_t t, int& anio, int& mes, int& dia, int& h, int& m, int& s) {
  int64_t z = (t >= 0 ? t : t - 86399) / 86400;
  int64_t r = t - z * 86400;
  h = r / 3600; m = r % 3600 / 60; s = r % 60;
  z += 719468;
  int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  int64_t doe = z - era * 146097;
  int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  int64_t mp = (5 * doy + 2) / 153;
  dia = doy - (153 * mp + 2) / 5 + 1;
  mes = mp < 10 ? mp + 3 : mp - 9;
  anio = yoe + era * 400 + (mes <= 2);
}

// Último domingo del mes, a la 1:00 UTC.
static int64_t ultimoDomingo(int anio, int mes) {
  int ultimo = mes == 3 ? 31 : 31;  // marzo y octubre tienen 31 días
  int64_t d = dias(anio, mes, ultimo);
  int semana = static_cast<int>((d + 4) % 7);  // 0 = domingo (el 1-1-1970 fue jueves)
  if (semana < 0) semana += 7;
  return (d - semana) * 86400 + 3600;
}

bool esVeranoUE(int64_t utc) {
  int y, mo, d, h, mi, s;
  deEpoch(utc, y, mo, d, h, mi, s);
  return utc >= ultimoDomingo(y, 3) && utc < ultimoDomingo(y, 10);
}

int64_t local(int64_t utc, int husoHoras, bool cambioVerano) {
  int64_t t = utc + husoHoras * 3600;
  if (cambioVerano && esVeranoUE(utc)) t += 3600;
  return t;
}

void isoUtc(int64_t utc, char* out, size_t n) {
  int y, mo, d, h, mi, s;
  deEpoch(utc, y, mo, d, h, mi, s);
  snprintf(out, n, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, mo, d, h, mi, s);
}

}  // namespace hora
