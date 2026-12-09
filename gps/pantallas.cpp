#include "pantallas.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "geo.h"
#include "mapa.h"

namespace {
const int TOP = BARRA, ZONA_H = ALTO - BARRA - PIE;

void coma(char* s) {
  for (; *s; s++) if (*s == '.') *s = ',';
}

void pie(Lienzo& l, const char* izq, const char* der = nullptr) {
  l.rect(0, ALTO - PIE, ANCHO, PIE, color::BARRA);
  l.texto(6, ALTO - PIE + 4, izq, Letra::Peq, color::TENUE);
  if (der) l.texto(ANCHO - 6, ALTO - PIE + 4, der, Letra::Peq, color::TENUE, Alinea::Der);
}

void fondo(Lienzo& l, const char* titulo) {
  l.rect(0, TOP, ANCHO, ZONA_H, color::FONDO);
  if (!titulo) return;
  l.texto(12, TOP + 10, titulo, Letra::Med, color::TEXTO);
  l.linea(12, TOP + 36, ANCHO - 12, TOP + 36, color::LINEA);
}

void banda(Lienzo& l, int y, const char* t, uint16_t fondoC, uint16_t tinta) {
  l.rect(0, y, ANCHO, 22, fondoC);
  l.texto(ANCHO / 2, y + 4, t, Letra::Peq, tinta, Alinea::Centro);
}

// Rota (x, y) alrededor del origen; ángulo en grados, sentido horario (como un rumbo).
void girar(double ang, double x, double y, int cx, int cy, int& ox, int& oy) {
  double a = ang * M_PI / 180, c = cos(a), s = sin(a);
  ox = cx + static_cast<int>(lround(x * c - y * s));
  oy = cy + static_cast<int>(lround(x * s + y * c));
}

void flecha(Lienzo& l, int cx, int cy, double ang, double tam, uint16_t c, uint16_t borde) {
  // Punta arriba (y negativa), dos alas y una muesca detrás.
  const double P[4][2] = {{0, -1.0}, {0.62, 0.62}, {0, 0.25}, {-0.62, 0.62}};
  int px[4], py[4], bx[4], by[4];
  for (int i = 0; i < 4; i++) {
    girar(ang, P[i][0] * tam, P[i][1] * tam, cx, cy, px[i], py[i]);
    girar(ang, P[i][0] * (tam + 3), P[i][1] * (tam + 3), cx, cy, bx[i], by[i]);
  }
  l.triangulo(bx[0], by[0], bx[1], by[1], bx[2], by[2], borde);
  l.triangulo(bx[0], by[0], bx[2], by[2], bx[3], by[3], borde);
  l.triangulo(px[0], py[0], px[1], py[1], px[2], py[2], c);
  l.triangulo(px[0], py[0], px[2], py[2], px[3], py[3], c);
}

void trazar(Lienzo& l, const Vista& v, const Ruta* r, int grosor, uint16_t c) {
  if (!r || r->cuantos() < 2) return;
  int x0 = 0, y0 = 0;
  bool hay = false;
  for (int i = 0; i < r->cuantos(); i++) {
    int x, y;
    if (!aPantalla(v, r->lat(i), r->lon(i), x, y, 600)) { hay = false; continue; }
    if (hay) {
      if (abs(x - x0) + abs(y - y0) < 2 && i + 1 < r->cuantos()) continue;
      l.lineaGruesa(x0, y0, x, y, grosor, c);
    }
    x0 = x; y0 = y; hay = true;
  }
}

void escala(const Modelo& m, int& ancho, char* txt, size_t n) {
  static const int PASOS[] = {10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000};
  double mpp = 156543.03392 * cos(m.cLat * M_PI / 180) / pow(2.0, m.zoom);
  int elegido = PASOS[0];
  for (int p : PASOS) if (p / mpp <= 70) elegido = p;
  ancho = static_cast<int>(elegido / mpp);
  geo::textoDistancia(elegido, txt, n);
}

double velMov(const Modelo& m) { return m.fijo ? m.velKmh : 0; }
bool enMarcha(const Modelo& m) { return m.fijo && m.velKmh >= 1.5f; }

void tiempo(long s, char* out, size_t n) {
  if (s >= 3600) snprintf(out, n, "%ld h %02ld min", s / 3600, s % 3600 / 60);
  else snprintf(out, n, "%ld min", s / 60);
}

// Una casilla de la pantalla de datos: etiqueta pequeña, valor grande y unidad.
void casilla(Lienzo& l, int x, int y, int w, const char* etiqueta, const char* valor, const char* unidad,
             Letra letra = Letra::Gra) {
  l.texto(x + 8, y + 5, etiqueta, Letra::Peq, color::TENUE);
  int vw = l.texto(x + 8, y + 22, valor, letra, color::TEXTO);
  if (unidad && *unidad) {
    int uy = y + 22 + (letra == Letra::Gra ? 17 : 4);
    if (x + 8 + vw + 4 + l.anchoTexto(unidad, Letra::Peq) <= x + w) l.texto(x + 12 + vw, uy, unidad, Letra::Peq, color::TENUE);
  }
}

uint16_t colorSistema(nmea::Sistema s) {
  switch (s) {
    case nmea::Sistema::GPS: return color::GPS;
    case nmea::Sistema::GLONASS: return color::GLONASS;
    case nmea::Sistema::BeiDou: return color::BEIDOU;
    case nmea::Sistema::Galileo: return color::GALILEO;
    case nmea::Sistema::QZSS: return color::QZSS;
    default: return color::TENUE;
  }
}

// ---------------------------------------------------------------- pantallas
void datos(Lienzo& l, const Modelo& m) {
  fondo(l, nullptr);
  char a[64], b[32];
  int y = TOP;
  snprintf(a, sizeof a, "%.1f", velMov(m)); coma(a);
  casilla(l, 0, y, 120, "Velocidad", m.fijo ? a : "--", "km/h");
  if (m.recorrido < 999.5) { snprintf(a, sizeof a, "%.0f", m.recorrido); snprintf(b, sizeof b, "m"); }
  else { snprintf(a, sizeof a, m.recorrido < 99950 ? "%.2f" : "%.0f", m.recorrido / 1000); coma(a); snprintf(b, sizeof b, "km"); }
  casilla(l, 120, y, 120, "Recorrido", a, b);
  l.linea(120, y + 8, 120, y + 120, color::LINEA);
  l.linea(8, y + 64, ANCHO - 8, y + 64, color::LINEA);
  y += 64;
  snprintf(a, sizeof a, "%.0f", m.ele);
  casilla(l, 0, y, 120, "Altitud", m.fijo ? a : "--", "m");
  snprintf(a, sizeof a, "%.0f\xC2\xB0", m.rumbo);
  casilla(l, 120, y, 120, "Rumbo", enMarcha(m) ? a : "--", enMarcha(m) ? geo::cardinal(m.rumbo) : "");
  l.linea(8, y + 64, ANCHO - 8, y + 64, color::LINEA);
  y += 64;
  casilla(l, 0, y, 120, "Hora", m.hora, nullptr, Letra::Med);
  l.texto(8, y + 44, m.fecha, Letra::Peq, color::TENUE);
  int vista = m.cielo ? m.cielo->cuantos() : 0;
  snprintf(a, sizeof a, "%d de %d", m.satsUso, vista);
  casilla(l, 120, y, 120, "Satélites", a, nullptr, Letra::Med);
  if (m.fijo) {
    snprintf(b, sizeof b, "precisión \xC2\xB1%.0f m", m.hdop * 3 < 2 ? 2 : m.hdop * 3);
    l.texto(128, y + 44, b, Letra::Peq, color::TENUE);
  }
  l.linea(120, y + 8, 120, y + 56, color::LINEA);
  l.linea(8, y + 62, ANCHO - 8, y + 62, color::LINEA);
  y += 62;
  l.texto(8, y + 5, "Coordenadas", Letra::Peq, color::TENUE);
  if (m.fijo) {
    geo::textoGrados(m.lat, true, a, sizeof a);
    geo::textoGrados(m.lon, false, b, sizeof b);
    l.texto(8, y + 22, a, Letra::Med, color::TEXTO);
    l.texto(124, y + 22, b, Letra::Med, color::TEXTO);
  } else {
    l.texto(8, y + 22, "Sin posición todavía", Letra::Med, color::AMBAR);
  }
  l.linea(8, y + 46, ANCHO - 8, y + 46, color::LINEA);
  y += 46;
  if (m.grabando) {
    char t[24];
    tiempo(m.segundosGrab, t, sizeof t);
    snprintf(a, sizeof a, "Grabando · %s · %ld puntos", t, m.puntos);
    l.circulo(14, y + 12, 4, color::ROJO);
    l.texto(24, y + 5, a, Letra::Peq, color::TEXTO);
  } else {
    l.texto(8, y + 5, "No se está grabando", Letra::Peq, color::TENUE);
  }
  if (m.rutaCargada && m.ruta && m.fijo) {
    Ruta::Donde d = m.ruta->donde(m.lat, m.lon);
    char r1[16], r2[16];
    geo::textoDistancia(d.restante, r1, sizeof r1);
    geo::textoDistancia(d.fuera, r2, sizeof r2);
    if (d.llegado) snprintf(a, sizeof a, "Ruta: has llegado");
    else snprintf(a, sizeof a, "Ruta: quedan %s (a %s)", r1, r2);
    l.texto(8, y + 24, a, Letra::Peq, color::RUTA);
  }
  pie(l, "OK menú", "< satélites");
}

void satelites(Lienzo& l, const Modelo& m) {
  fondo(l, nullptr);
  int vista = m.cielo ? m.cielo->cuantos() : 0, oidos = m.cielo ? m.cielo->oidos() : 0;
  char a[48];
  snprintf(a, sizeof a, "%d a la vista · %d se oyen", vista, oidos);
  l.texto(8, TOP + 6, a, Letra::Peq, color::TEXTO);
  const int cx = ANCHO / 2, cy = TOP + 112, R = 84;
  l.aro(cx, cy, R, color::LINEA);
  l.aro(cx, cy, R * 2 / 3, color::LINEA);
  l.aro(cx, cy, R / 3, color::LINEA);
  l.linea(cx - R, cy, cx + R, cy, color::LINEA);
  l.linea(cx, cy - R, cx, cy + R, color::LINEA);
  l.texto(cx, cy - R - 16, "N", Letra::Peq, color::TENUE, Alinea::Centro);
  l.texto(cx + R + 4, cy - 7, "E", Letra::Peq, color::TENUE);
  l.texto(cx - R - 4, cy - 7, "O", Letra::Peq, color::TENUE, Alinea::Der);
  for (int i = 0; i < vista; i++) {
    const nmea::Satelite& s = m.cielo->sat(i);
    if (s.elev < 0 || s.azim < 0) continue;
    double r = R * (90 - s.elev) / 90.0, az = s.azim * M_PI / 180;
    int x = cx + static_cast<int>(lround(r * sin(az))), y = cy - static_cast<int>(lround(r * cos(az)));
    uint16_t c = colorSistema(s.sis);
    if (s.snr > 0) l.circulo(x, y, 9, c);
    else { l.circulo(x, y, 9, color::FONDO); l.aro(x, y, 9, c); }
    snprintf(a, sizeof a, "%d", s.prn);
    l.texto(x, y - 7, a, Letra::Peq, s.snr > 0 ? color::BLANCO : c, Alinea::Centro);
  }
  // Leyenda
  int y = cy + R + 6, x = 10;
  const struct { const char* n; uint16_t c; } L[] = {{"GPS", color::GPS}, {"GLONASS", color::GLONASS}, {"BeiDou", color::BEIDOU}};
  for (auto& e : L) {
    l.circulo(x + 4, y + 8, 4, e.c);
    x += 12 + l.texto(x + 12, y + 1, e.n, Letra::Peq, color::TENUE) + 14;
  }
  // Barras de señal de los 10 que mejor se oyen
  int idx[nmea::Cielo::MAX], n = 0;
  for (int i = 0; i < vista; i++) if (m.cielo->sat(i).snr > 0) idx[n++] = i;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && m.cielo->sat(idx[j]).snr > m.cielo->sat(idx[j - 1]).snr; j--) {
      int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t;
    }
  if (n > 10) n = 10;
  const int base = ALTO - PIE - 18, alto = 42, paso = (ANCHO - 16) / 10;
  for (int i = 0; i < n; i++) {
    const nmea::Satelite& s = m.cielo->sat(idx[i]);
    int h = s.snr * alto / 50;
    if (h > alto) h = alto;
    int bx = 8 + i * paso;
    l.rect(bx + 2, base - h, paso - 5, h, colorSistema(s.sis));
    snprintf(a, sizeof a, "%d", s.prn);
    l.texto(bx + paso / 2, base + 2, a, Letra::Peq, color::TENUE, Alinea::Centro);
  }
  if (!n) l.texto(ANCHO / 2, base - 20, "Ningún satélite se oye todavía", Letra::Peq, color::TENUE, Alinea::Centro);
  pie(l, "OK menú", "< siguiente");
}

void irA(Lienzo& l, const Modelo& m) {
  fondo(l, nullptr);
  if (m.destino < 0 || m.destino >= m.nPuntosG) {
    l.texto(ANCHO / 2, 140, "Elige un punto en", Letra::Med, color::TENUE, Alinea::Centro);
    l.texto(ANCHO / 2, 164, "Menú > Ir a un punto", Letra::Med, color::TENUE, Alinea::Centro);
    pie(l, "OK menú", "< mapa");
    return;
  }
  const PuntoGuardado& p = m.puntosG[m.destino];
  l.texto(ANCHO / 2, TOP + 8, p.nombre, Letra::Med, color::TEXTO, Alinea::Centro);
  char a[64], b[24];
  const int cx = ANCHO / 2, cy = TOP + 150, R = 78;
  l.aro(cx, cy, R, color::LINEA);
  l.aro(cx, cy, R - 1, color::LINEA);
  if (!m.fijo) {
    l.texto(ANCHO / 2, TOP + 36, "--", Letra::Gra, color::TENUE, Alinea::Centro);
    l.texto(cx, cy - 8, "Sin posición todavía", Letra::Peq, color::AMBAR, Alinea::Centro);
    pie(l, "OK menú", "< mapa");
    return;
  }
  double d = geo::distancia(m.lat, m.lon, p.lat, p.lon), rb = geo::rumbo(m.lat, m.lon, p.lat, p.lon);
  geo::textoDistancia(d, a, sizeof a);
  l.texto(ANCHO / 2, TOP + 32, a, Letra::Gra, color::TEXTO, Alinea::Centro);
  bool mueve = enMarcha(m);
  double ang = mueve ? rb - m.rumbo : rb;
  if (!mueve) {  // la flecha va respecto al norte, que se marca en el círculo
    int nx, ny;
    girar(0, 0, -R, cx, cy, nx, ny);
    l.circulo(nx, ny, 10, color::ROJO);
    l.texto(nx, ny - 7, "N", Letra::Peq, color::BLANCO, Alinea::Centro);
  }
  if (d < 15) {
    l.circulo(cx, cy, 30, color::VERDE);
    l.texto(cx, cy - 10, "Aquí", Letra::Med, color::BLANCO, Alinea::Centro);
  } else {
    flecha(l, cx, cy, ang, 56, color::FLECHA, color::BLANCO);
  }
  snprintf(a, sizeof a, "Rumbo %.0f\xC2\xB0 %s", rb, geo::cardinal(rb));
  l.texto(ANCHO / 2, cy + R + 8, a, Letra::Med, color::TEXTO, Alinea::Centro);
  if (mueve) {
    long s = static_cast<long>(d / (m.velKmh / 3.6));
    tiempo(s, b, sizeof b);
    snprintf(a, sizeof a, "Sigue la flecha · llegas en %s", b);
  } else {
    snprintf(a, sizeof a, "Quieto: la flecha mira al norte");
  }
  l.texto(ANCHO / 2, cy + R + 30, a, Letra::Peq, color::TENUE, Alinea::Centro);
  pie(l, "OK menú", "< mapa");
}

int primeraFila(int n, int sel, int visibles) {
  int p = sel - visibles / 2;
  if (p > n - visibles) p = n - visibles;
  return p < 0 ? 0 : p;
}

void menu(Lienzo& l, const Interfaz& ui, const Contexto& c) {
  fondo(l, "Menú");
  Opcion o[Interfaz::MAX_OPCIONES];
  int n = ui.opciones(c, o);
  for (int i = 0; i < n; i++) {
    int y = TOP + 42 + i * 29;
    bool s = i == ui.seleccion();
    if (s) l.rect(6, y, ANCHO - 12, 27, color::SELEC);
    l.texto(16, y + 4, textoOpcion(o[i]), Letra::Med, s ? color::BLANCO : color::TEXTO);
  }
  pie(l, "+ - mover · OK elegir", "< volver");
}

void lista(Lienzo& l, const Interfaz& ui, const Modelo& m) {
  bool puntos = ui.lista() == Lista::Puntos;
  fondo(l, puntos ? "Ir a un punto" : "Seguir una ruta");
  int n = puntos ? m.nPuntosG : m.nRutas;
  if (n == 0) {
    l.texto(ANCHO / 2, 130, puntos ? "No hay puntos guardados." : "No hay rutas en la SD.", Letra::Med, color::TEXTO, Alinea::Centro);
    l.texto(ANCHO / 2, 158, puntos ? "Marca uno con OK largo" : "Cópialas a GPS/RUTAS", Letra::Peq, color::TENUE, Alinea::Centro);
    l.texto(ANCHO / 2, 176, puntos ? "o desde el menú." : "en la tarjeta.", Letra::Peq, color::TENUE, Alinea::Centro);
    pie(l, "", "< volver");
    return;
  }
  const int vis = 8;
  int primero = primeraFila(n, ui.seleccion(), vis);
  for (int k = 0; k < vis && primero + k < n; k++) {
    int i = primero + k, y = TOP + 42 + k * 29;
    bool s = i == ui.seleccion();
    if (s) l.rect(6, y, ANCHO - 12, 27, color::SELEC);
    uint16_t t = s ? color::BLANCO : color::TEXTO;
    if (puntos) {
      l.texto(16, y + 4, m.puntosG[i].nombre, Letra::Med, t);
      if (m.fijo) {
        char d[16];
        geo::textoDistancia(geo::distancia(m.lat, m.lon, m.puntosG[i].lat, m.puntosG[i].lon), d, sizeof d);
        l.texto(ANCHO - 16, y + 6, d, Letra::Peq, s ? color::BLANCO : color::TENUE, Alinea::Der);
      }
    } else {
      l.texto(16, y + 4, m.nombresRutas[i], Letra::Med, t);
    }
  }
  if (n > vis) {  // barra de desplazamiento
    int h = (ZONA_H - 52) * vis / n, y = TOP + 42 + (ZONA_H - 52 - h) * primero / (n - vis);
    l.rect(ANCHO - 4, y, 3, h, color::TENUE);
  }
  pie(l, "OK elegir", "< volver");
}

void ajustes(Lienzo& l, const Interfaz& ui, const Ajustes& a) {
  fondo(l, "Ajustes");
  char nom[24], val[24];
  for (int i = 0; i < static_cast<int>(Ajuste::N); i++) {
    int y = TOP + 42 + i * 29;
    bool s = i == ui.seleccion();
    if (s) l.rect(6, y, ANCHO - 12, 27, color::SELEC);
    textoAjuste(a, static_cast<Ajuste>(i), nom, sizeof nom, val, sizeof val);
    l.texto(16, y + 5, nom, Letra::Peq, s ? color::BLANCO : color::TENUE);
    l.texto(ANCHO - 16, y + 4, val, Letra::Med, s ? color::BLANCO : color::TEXTO, Alinea::Der);
  }
  int y = TOP + 42 + static_cast<int>(Ajuste::N) * 29 + 12;
  l.texto(16, y, a.hayCasa ? "Casa: marcada" : "Casa: sin marcar", Letra::Peq, color::TENUE);
  l.texto(16, y + 18, "También en GPS/ajustes.txt", Letra::Peq, color::TENUE);
  pie(l, "OK cambia", "< guarda y sale");
}
}  // namespace

// ---------------------------------------------------------------- públicas
void dibujarBarra(Lienzo& l, const Modelo& m) {
  l.rect(0, 0, ANCHO, BARRA, color::BARRA);
  char hm[6];
  snprintf(hm, sizeof hm, "%.5s", m.hora);
  l.texto(6, 2, hm, Letra::Med, color::TEXTO);
  int x = 62;
  if (m.grabando) {
    bool priv = m.zonaPrivada;
    l.circulo(x + 4, 11, 4, priv ? color::AMBAR : color::ROJO);
    l.texto(x + 12, 4, priv ? "PRIV" : "REC", Letra::Peq, priv ? color::AMBAR : color::ROJO);
  }
  char s[16];
  if (m.fijo) snprintf(s, sizeof s, "%d sat", m.satsUso);
  else snprintf(s, sizeof s, "sin fijo");
  l.texto(162, 4, s, Letra::Peq, m.fijo ? color::VERDE : color::AMBAR, Alinea::Der);
  // Batería: icono y porcentaje
  int bx = ANCHO - 30, by = 6;
  l.marco(bx, by, 22, 11, color::TENUE);
  l.rect(bx + 22, by + 3, 2, 5, color::TENUE);
  if (m.bateria >= 0) {
    uint16_t c = m.bateria > 30 ? color::VERDE : (m.bateria > 15 ? color::AMBAR : color::ROJO);
    l.rect(bx + 2, by + 2, 18 * m.bateria / 100 + 1, 7, c);
    snprintf(s, sizeof s, "%d%%", m.bateria);
  } else {
    snprintf(s, sizeof s, "USB");
  }
  l.texto(bx - 4, 4, s, Letra::Peq, color::TEXTO, Alinea::Der);
}

void dibujarMapa(Lienzo& l, const Modelo& m) {
  Vista v{m.zoom, geo::aPixel(m.cLat, m.cLon, m.zoom), 0, TOP, ANCHO, ZONA_H};
  l.recorte(0, TOP, ANCHO, ZONA_H);
  Tesela t[9];
  int n = teselas(v, t, 9);
  bool falta = false;
  for (int i = 0; i < n; i++) {
    if (m.sd && m.hayMapa && l.tesela(m.zoom, t[i].x, t[i].y, t[i].sx, t[i].sy)) continue;
    falta = true;
    l.rect(t[i].sx, t[i].sy, 256, 256, color::SIN_MAPA);
    for (int k = 0; k < 256; k += 64) {
      l.linea(t[i].sx + k, t[i].sy, t[i].sx + k, t[i].sy + 255, color::REJILLA);
      l.linea(t[i].sx, t[i].sy + k, t[i].sx + 255, t[i].sy + k, color::REJILLA);
    }
  }
  if (m.rutaCargada) trazar(l, v, m.ruta, 5, color::RUTA);
  trazar(l, v, m.trazo, 3, color::TRAZO);
  // Puntos guardados; el nombre solo si no pisa a otro (el del destino va primero).
  int rx[12], ry[12], rw[12], nr = 0;
  for (int k = -1; k < m.nPuntosG; k++) {
    int i = k < 0 ? m.destino : k;
    if (i < 0 || i >= m.nPuntosG || (k >= 0 && i == m.destino)) continue;
    int x, y;
    if (!aPantalla(v, m.puntosG[i].lat, m.puntosG[i].lon, x, y, 40)) continue;
    bool dest = i == m.destino;
    l.circulo(x, y, 5, dest ? color::FLECHA : color::BLANCO);
    l.circulo(x, y, 3, dest ? color::BLANCO : color::NEGRO);
    int w = l.anchoTexto(m.puntosG[i].nombre, Letra::Peq) + 6;
    bool pisa = false;
    for (int j = 0; j < nr; j++)
      pisa |= x + 7 < rx[j] + rw[j] && rx[j] < x + 7 + w && y - 9 < ry[j] + 17 && ry[j] < y + 8;
    if (pisa || nr == 12) continue;
    rx[nr] = x + 7; ry[nr] = y - 9; rw[nr++] = w;
    l.rect(x + 7, y - 9, w, 17, color::BARRA);
    l.texto(x + 10, y - 7, m.puntosG[i].nombre, Letra::Peq, color::BLANCO);
  }
  int px = ANCHO / 2, py = TOP + ZONA_H / 2;
  if (m.fijo) aPantalla(v, m.lat, m.lon, px, py);
  if (m.fijo && m.destino >= 0 && m.destino < m.nPuntosG) {
    const PuntoGuardado& d = m.puntosG[m.destino];
    double rb = geo::rumbo(m.lat, m.lon, d.lat, d.lon), dist = geo::distancia(m.lat, m.lon, d.lat, d.lon);
    double mpp = 156543.03392 * cos(m.lat * M_PI / 180) / pow(2.0, m.zoom), largo = dist / mpp;
    if (largo > 400) largo = 400;
    int ex, ey;
    girar(rb, 0, -largo, px, py, ex, ey);
    l.lineaGruesa(px, py, ex, ey, 2, color::FLECHA);
  }
  if (!m.fijo) {
    l.circulo(px, py, 9, color::TENUE);
    l.texto(px, py - 7, "?", Letra::Peq, color::BLANCO, Alinea::Centro);
  } else if (enMarcha(m)) {
    flecha(l, px, py, m.rumbo, 13, color::FLECHA, color::BLANCO);
  } else {
    l.circulo(px, py, 9, color::BLANCO);
    l.circulo(px, py, 6, color::FLECHA);
  }
  l.sinRecorte();

  // Avisos arriba del mapa
  char a[48];
  if (!m.fijo) {
    snprintf(a, sizeof a, "Buscando satélites · %d se oyen", m.cielo ? m.cielo->oidos() : 0);
    banda(l, TOP, a, color::AMBAR, color::NEGRO);
  } else if (m.sospechoso) {
    banda(l, TOP, "Señal GPS sospechosa: no se graba", color::ROJO, color::BLANCO);
  } else if (m.rutaCargada && m.ruta) {
    Ruta::Donde d = m.ruta->donde(m.lat, m.lon);
    char r[16];
    if (d.llegado) banda(l, TOP, "Ruta: has llegado al final", color::VERDE, color::NEGRO);
    else if (d.fuera > 60) {
      geo::textoDistancia(d.fuera, r, sizeof r);
      snprintf(a, sizeof a, "Fuera de ruta: a %s", r);
      banda(l, TOP, a, color::AMBAR, color::NEGRO);
    }
  }
  if (!m.sd) banda(l, TOP + ZONA_H - 22, "Sin tarjeta SD: no hay mapa ni grabación", color::ROJO, color::BLANCO);
  else if (falta) banda(l, TOP + ZONA_H - 22, m.hayMapa ? "Aquí no hay mapa en la SD" : "No hay mapas en la SD (carpeta MAP)", color::BARRA, color::TENUE);

  // Pie: escala y zoom
  l.rect(0, ALTO - PIE, ANCHO, PIE, color::BARRA);
  int w;
  char e[16];
  escala(m, w, e, sizeof e);
  int y = ALTO - 7;
  l.linea(8, y, 8 + w, y, color::TEXTO);
  l.linea(8, y - 4, 8, y, color::TEXTO);
  l.linea(8 + w, y - 4, 8 + w, y, color::TEXTO);
  l.texto(14 + w, ALTO - PIE + 4, e, Letra::Peq, color::TEXTO);
  if (m.fijo) snprintf(a, sizeof a, "%.0f km/h · zoom %d", velMov(m), m.zoom);
  else snprintf(a, sizeof a, "zoom %d", m.zoom);
  l.texto(ANCHO - 6, ALTO - PIE + 4, a, Letra::Peq, color::TENUE, Alinea::Der);
}

void dibujarPantalla(Lienzo& l, const Interfaz& ui, const Contexto& c, const Modelo& m, const Ajustes& a) {
  switch (ui.pantalla()) {
    case Pantalla::Mapa: dibujarMapa(l, m); break;
    case Pantalla::Datos: datos(l, m); break;
    case Pantalla::Satelites: satelites(l, m); break;
    case Pantalla::IrA: irA(l, m); break;
    case Pantalla::Menu: menu(l, ui, c); break;
    case Pantalla::Lista: lista(l, ui, m); break;
    case Pantalla::Ajustes: ajustes(l, ui, a); break;
  }
}

void dibujarAviso(Lienzo& l, const char* texto, bool grave) {
  int w = l.anchoTexto(texto, Letra::Med) + 28;
  if (w > ANCHO - 12) w = ANCHO - 12;
  int x = (ANCHO - w) / 2, y = ALTO - PIE - 58;
  l.rect(x, y, w, 40, grave ? color::ROJO : color::SELEC);
  l.marco(x, y, w, 40, color::BLANCO);
  l.texto(ANCHO / 2, y + 10, texto, Letra::Med, color::BLANCO, Alinea::Centro);
}
