#pragma once
#include <stddef.h>
#include <stdint.h>

// Fechas y horas: el GPS da la hora UTC y aquí se pasa a la de España.
namespace hora {

// Segundos desde el 1-1-1970 en UTC.
int64_t aEpoch(int anio, int mes, int dia, int h, int m, int s);
void deEpoch(int64_t t, int& anio, int& mes, int& dia, int& h, int& m, int& s);
// Horario de verano europeo: del último domingo de marzo al de octubre, a la 1:00 UTC.
bool esVeranoUE(int64_t utc);
// Hora local: huso en horas (península 1, Canarias 0) y, si toca, una más en verano.
int64_t local(int64_t utc, int husoHoras, bool cambioVerano);
// "2026-12-09T16:14:05Z" (para los GPX).
void isoUtc(int64_t utc, char* out, size_t n);

}  // namespace hora
