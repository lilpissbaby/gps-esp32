#include "gpx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hora.h"

namespace gpx {

const char* const PIE_TRACK = "</trkseg>\n</trk>\n</gpx>\n";
const char* const PIE_PUNTOS = "</gpx>\n";
const char* const NUEVO_TRAMO = "</trkseg>\n<trkseg>\n";

static const char* CABECERA =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<gpx version=\"1.1\" creator=\"GPS ESP32\" xmlns=\"http://www.topografix.com/GPX/1/1\">\n";

// Copia el texto escapando & < > " para XML.
static void escapar(const char* s, char* out, size_t n) {
  size_t k = 0;
  for (; *s && k + 7 < n; s++) {
    const char* e = nullptr;
    switch (*s) {
      case '&': e = "&amp;"; break;
      case '<': e = "&lt;"; break;
      case '>': e = "&gt;"; break;
      case '"': e = "&quot;"; break;
    }
    if (e) { strcpy(out + k, e); k += strlen(e); }
    else out[k++] = *s;
  }
  out[k] = 0;
}

void cabeceraTrack(char* out, size_t n, const char* nombre) {
  char e[64];
  escapar(nombre, e, sizeof e);
  snprintf(out, n, "%s<trk><name>%s</name>\n<trkseg>\n", CABECERA, e);
}

void cabeceraPuntos(char* out, size_t n) { snprintf(out, n, "%s", CABECERA); }

void puntoTrack(char* out, size_t n, double lat, double lon, float ele, int64_t t) {
  char iso[24];
  hora::isoUtc(t, iso, sizeof iso);
  snprintf(out, n, "<trkpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele><time>%s</time></trkpt>\n",
           lat, lon, ele, iso);
}

void waypoint(char* out, size_t n, double lat, double lon, float ele, int64_t t, const char* nombre) {
  char iso[24], e[64];
  hora::isoUtc(t, iso, sizeof iso);
  escapar(nombre, e, sizeof e);
  snprintf(out, n, "<wpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele><time>%s</time><name>%s</name></wpt>\n",
           lat, lon, ele, iso, e);
}

// Busca el atributo nombre="valor" (o con comillas simples) dentro de la etiqueta.
static bool atributo(const char* tag, const char* nombre, double& v) {
  size_t ln = strlen(nombre);
  for (const char* p = tag; (p = strstr(p, nombre)) != nullptr; p += ln) {
    if (p > tag && p[-1] != ' ' && p[-1] != '\t' && p[-1] != '\n' && p[-1] != '\r') continue;
    const char* q = p + ln;
    while (*q == ' ') q++;
    if (*q != '=') continue;
    q++;
    while (*q == ' ') q++;
    if (*q != '"' && *q != '\'') continue;
    v = strtod(q + 1, nullptr);
    return true;
  }
  return false;
}

static bool empieza(const char* tag, const char* nombre) {
  size_t n = strlen(nombre);
  return !strncmp(tag, nombre, n) && (tag[n] == 0 || tag[n] == ' ' || tag[n] == '/' ||
                                      tag[n] == '\n' || tag[n] == '\r' || tag[n] == '\t');
}

void Lector::feed(char c) {
  if (enTag_) {
    if (c == '>') {
      enTag_ = false;
      tag_[tagLen_] = 0;
      etiqueta();
    } else if (tagLen_ < static_cast<int>(sizeof(tag_)) - 1) {
      tag_[tagLen_++] = c;
    }
    return;
  }
  if (c == '<') {
    enTag_ = true;
    tagLen_ = 0;
    return;
  }
  if (!enNombre_) return;
  // Texto del nombre de un waypoint, con las entidades &amp; &lt; &gt; &quot; &apos;
  if (entLen_ >= 0) {
    if (c == ';') {
      ent_[entLen_] = 0;
      char r = 0;
      if (!strcmp(ent_, "amp")) r = '&';
      else if (!strcmp(ent_, "lt")) r = '<';
      else if (!strcmp(ent_, "gt")) r = '>';
      else if (!strcmp(ent_, "quot")) r = '"';
      else if (!strcmp(ent_, "apos")) r = '\'';
      if (r && nomLen_ < static_cast<int>(sizeof(nombre_)) - 1) nombre_[nomLen_++] = r;
      entLen_ = -1;
    } else if (entLen_ < static_cast<int>(sizeof(ent_)) - 1) {
      ent_[entLen_++] = c;
    } else {
      entLen_ = -1;
    }
    return;
  }
  if (c == '&') { entLen_ = 0; return; }
  if (nomLen_ < static_cast<int>(sizeof(nombre_)) - 1) nombre_[nomLen_++] = c;
}

void Lector::etiqueta() {
  if (!strncmp(tag_, "!--", 3)) {
    // Comentario: si no acaba en "--", el '>' era parte del texto; seguimos dentro.
    if (tagLen_ < 5 || tag_[tagLen_ - 1] != '-' || tag_[tagLen_ - 2] != '-') {
      enTag_ = true;
      if (tagLen_ < static_cast<int>(sizeof(tag_)) - 1) tag_[tagLen_++] = '>';
    }
    return;
  }
  double lat, lon;
  if (empieza(tag_, "trkpt") || empieza(tag_, "rtept")) {
    if (atributo(tag_, "lat", lat) && atributo(tag_, "lon", lon))
      fn_(ctx_, tag_[0] == 't' ? Tipo::Track : Tipo::Ruta, lat, lon, "");
  } else if (empieza(tag_, "wpt")) {
    if (atributo(tag_, "lat", lat) && atributo(tag_, "lon", lon)) {
      wLat_ = lat;
      wLon_ = lon;
      nomLen_ = 0;
      if (tag_[tagLen_ - 1] == '/') {
        nombre_[0] = 0;
        fn_(ctx_, Tipo::Waypoint, lat, lon, nombre_);
      } else {
        enWpt_ = true;
      }
    }
  } else if (enWpt_ && empieza(tag_, "name")) {
    enNombre_ = true;
    nomLen_ = 0;
    entLen_ = -1;
  } else if (enWpt_ && empieza(tag_, "/name")) {
    enNombre_ = false;
  } else if (enWpt_ && empieza(tag_, "/wpt")) {
    enWpt_ = false;
    enNombre_ = false;
    nombre_[nomLen_] = 0;
    fn_(ctx_, Tipo::Waypoint, wLat_, wLon_, nombre_);
  }
}

}  // namespace gpx
