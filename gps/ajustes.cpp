#include "ajustes.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
// Valores que se van recorriendo con OK en el menú de ajustes.
const int ZONAS[] = {500, 1000, 2000, 0, 200};
const int VELS[] = {300, 500, 1000, 150};
const int INTERVALOS[] = {2, 5, 10, 1};

template <size_t N>
int siguiente(const int (&v)[N], int actual) {
  for (size_t i = 0; i < N; i++)
    if (v[i] == actual) return v[(i + 1) % N];
  return v[0];
}

void recortar(char* s) {
  char* e = s + strlen(s);
  while (e > s && isspace(static_cast<unsigned char>(e[-1]))) *--e = 0;
}
}  // namespace

void leerAjustes(const char* texto, Ajustes& a) {
  bool lat = false, lon = false, ulat = false, ulon = false;
  char linea[96];
  while (*texto) {
    size_t n = strcspn(texto, "\n");
    size_t c = n < sizeof(linea) - 1 ? n : sizeof(linea) - 1;
    memcpy(linea, texto, c);
    linea[c] = 0;
    texto += n + (texto[n] == '\n');
    char* eq = strchr(linea, '=');
    if (linea[0] == '#' || !eq) continue;
    *eq = 0;
    char* clave = linea;
    char* valor = eq + 1;
    while (isspace(static_cast<unsigned char>(*clave))) clave++;
    while (isspace(static_cast<unsigned char>(*valor))) valor++;
    recortar(clave);
    recortar(valor);
    bool vacio = !*valor;
    if (!strcmp(clave, "casa_lat")) { lat = !vacio; a.casaLat = atof(valor); }
    else if (!strcmp(clave, "casa_lon")) { lon = !vacio; a.casaLon = atof(valor); }
    else if (!strcmp(clave, "ultima_lat")) { ulat = !vacio; a.ultimaLat = atof(valor); }
    else if (!strcmp(clave, "ultima_lon")) { ulon = !vacio; a.ultimaLon = atof(valor); }
    else if (vacio) continue;
    else if (!strcmp(clave, "zona_privada_m")) a.zonaPrivadaM = atoi(valor);
    else if (!strcmp(clave, "velocidad_max_kmh")) a.velMaxKmh = atoi(valor);
    else if (!strcmp(clave, "intervalo_s")) a.intervaloS = atoi(valor) > 0 ? atoi(valor) : 1;
    else if (!strcmp(clave, "zoom")) a.zoom = atoi(valor);
    else if (!strcmp(clave, "girar_pantalla")) a.girar = atoi(valor) != 0;
    else if (!strcmp(clave, "huso")) a.huso = atoi(valor);
    else if (!strcmp(clave, "horario_verano")) a.verano = atoi(valor) != 0;
  }
  a.hayCasa = lat && lon;
  a.hayUltima = ulat && ulon;
}

void escribirAjustes(const Ajustes& a, char* out, size_t n) {
  char casa[64] = "casa_lat=\ncasa_lon=\n", ult[64] = "ultima_lat=\nultima_lon=\n";
  if (a.hayCasa) snprintf(casa, sizeof casa, "casa_lat=%.6f\ncasa_lon=%.6f\n", a.casaLat, a.casaLon);
  if (a.hayUltima) snprintf(ult, sizeof ult, "ultima_lat=%.6f\nultima_lon=%.6f\n", a.ultimaLat, a.ultimaLon);
  snprintf(out, n,
           "# Ajustes del GPS. Se pueden cambiar aquí o desde el menú.\n"
           "# Casa: no se graba nada a menos de zona_privada_m metros (0 = sin zona privada).\n"
           "%s"
           "zona_privada_m=%d\n"
           "# Saltos más rápidos que esto se consideran señal sospechosa y no se graban.\n"
           "velocidad_max_kmh=%d\n"
           "intervalo_s=%d\n"
           "zoom=%d\n"
           "girar_pantalla=%d\n"
           "# huso: 1 península y Baleares, 0 Canarias\n"
           "huso=%d\n"
           "horario_verano=%d\n"
           "%s",
           casa, a.zonaPrivadaM, a.velMaxKmh, a.intervaloS, a.zoom, a.girar ? 1 : 0, a.huso,
           a.verano ? 1 : 0, ult);
}

void cambiarAjuste(Ajustes& a, Ajuste cual) {
  switch (cual) {
    case Ajuste::ZonaPrivada: a.zonaPrivadaM = siguiente(ZONAS, a.zonaPrivadaM); break;
    case Ajuste::VelMax: a.velMaxKmh = siguiente(VELS, a.velMaxKmh); break;
    case Ajuste::Intervalo: a.intervaloS = siguiente(INTERVALOS, a.intervaloS); break;
    case Ajuste::Girar: a.girar = !a.girar; break;
    case Ajuste::Huso: a.huso = a.huso == 1 ? 0 : 1; break;
    default: break;
  }
}

void textoAjuste(const Ajustes& a, Ajuste cual, char* nombre, size_t nn, char* valor, size_t nv) {
  switch (cual) {
    case Ajuste::ZonaPrivada:
      snprintf(nombre, nn, "Zona privada");
      if (a.zonaPrivadaM) snprintf(valor, nv, "%d m", a.zonaPrivadaM);
      else snprintf(valor, nv, "No");
      break;
    case Ajuste::VelMax:
      snprintf(nombre, nn, "Aviso de salto");
      snprintf(valor, nv, "%d km/h", a.velMaxKmh);
      break;
    case Ajuste::Intervalo:
      snprintf(nombre, nn, "Grabar cada");
      snprintf(valor, nv, "%d s", a.intervaloS);
      break;
    case Ajuste::Girar:
      snprintf(nombre, nn, "Pantalla");
      snprintf(valor, nv, "%s", a.girar ? "Girada" : "Normal");
      break;
    case Ajuste::Huso:
      snprintf(nombre, nn, "Hora");
      snprintf(valor, nv, "%s", a.huso == 1 ? "Península" : "Canarias");
      break;
    default:
      snprintf(nombre, nn, "?");
      snprintf(valor, nv, "?");
  }
}
