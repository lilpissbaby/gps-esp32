#include "interfaz.h"

const char* textoOpcion(Opcion o) {
  switch (o) {
    case Opcion::Grabar: return "Grabar recorrido";
    case Opcion::Parar: return "Parar la grabación";
    case Opcion::MarcarPunto: return "Marcar un punto aquí";
    case Opcion::IrAPunto: return "Ir a un punto";
    case Opcion::DejarDeIr: return "Dejar de ir al punto";
    case Opcion::SeguirRuta: return "Seguir una ruta";
    case Opcion::QuitarRuta: return "Quitar la ruta";
    case Opcion::MarcarCasa: return "Marcar casa aquí";
    case Opcion::BorrarCasa: return "Borrar la casa";
    case Opcion::Ajustes: return "Ajustes";
  }
  return "";
}

int Interfaz::opciones(const Contexto& c, Opcion* o) const {
  int n = 0;
  o[n++] = c.grabando ? Opcion::Parar : Opcion::Grabar;
  o[n++] = Opcion::MarcarPunto;
  o[n++] = Opcion::IrAPunto;
  if (c.irActivo) o[n++] = Opcion::DejarDeIr;
  o[n++] = Opcion::SeguirRuta;
  if (c.rutaCargada) o[n++] = Opcion::QuitarRuta;
  o[n++] = c.hayCasa ? Opcion::BorrarCasa : Opcion::MarcarCasa;
  o[n++] = Opcion::Ajustes;
  return n;
}

Resultado Interfaz::volver(Orden o, int i) {
  pantalla_ = vuelta_;
  sel_ = 0;
  return Resultado{o, i};
}

static int mover(int sel, int n, Boton b) {
  if (n <= 0) return 0;
  return b == Boton::Mas ? (sel + n - 1) % n : (sel + 1) % n;  // + sube, − baja
}

Resultado Interfaz::boton(Boton b, Pulsacion p, const Contexto& c) {
  if (p == Pulsacion::Ninguna) return {Orden::Nada, 0};
  bool corta = p == Pulsacion::Corta;
  bool mueve = b == Boton::Mas || b == Boton::Menos;

  switch (pantalla_) {
    case Pantalla::Mapa:
    case Pantalla::Datos:
    case Pantalla::Satelites:
    case Pantalla::IrA:
      if (b == Boton::Atras) {
        if (!corta) { pantalla_ = Pantalla::Mapa; return {Orden::Redibujar, 0}; }
        if (p != Pulsacion::Corta) return {Orden::Nada, 0};
        switch (pantalla_) {
          case Pantalla::Mapa: pantalla_ = Pantalla::Datos; break;
          case Pantalla::Datos: pantalla_ = Pantalla::Satelites; break;
          case Pantalla::Satelites: pantalla_ = c.irActivo ? Pantalla::IrA : Pantalla::Mapa; break;
          default: pantalla_ = Pantalla::Mapa;
        }
        return {Orden::Redibujar, 0};
      }
      if (b == Boton::Ok) {
        if (p == Pulsacion::Larga) return {Orden::MarcarPunto, 0};
        if (!corta) return {Orden::Nada, 0};
        vuelta_ = pantalla_;
        pantalla_ = Pantalla::Menu;
        sel_ = 0;
        return {Orden::Redibujar, 0};
      }
      if (pantalla_ == Pantalla::Mapa && mueve)
        return {b == Boton::Mas ? Orden::ZoomMas : Orden::ZoomMenos, 0};
      return {Orden::Nada, 0};

    case Pantalla::Menu: {
      Opcion o[MAX_OPCIONES];
      int n = opciones(c, o);
      if (mueve) { sel_ = mover(sel_, n, b); return {Orden::Redibujar, 0}; }
      if (!corta) return {Orden::Nada, 0};
      if (b == Boton::Atras) return volver(Orden::Nada);
      if (sel_ >= n) sel_ = 0;
      switch (o[sel_]) {
        case Opcion::Grabar: return volver(Orden::Grabar);
        case Opcion::Parar: return volver(Orden::Parar);
        case Opcion::MarcarPunto: return volver(Orden::MarcarPunto);
        case Opcion::DejarDeIr: return volver(Orden::DejarDeIr);
        case Opcion::QuitarRuta: return volver(Orden::QuitarRuta);
        case Opcion::MarcarCasa: return volver(Orden::MarcarCasa);
        case Opcion::BorrarCasa: return volver(Orden::BorrarCasa);
        case Opcion::IrAPunto: lista_ = Lista::Puntos; pantalla_ = Pantalla::Lista; sel_ = 0; break;
        case Opcion::SeguirRuta: lista_ = Lista::Rutas; pantalla_ = Pantalla::Lista; sel_ = 0; break;
        case Opcion::Ajustes: pantalla_ = Pantalla::Ajustes; sel_ = 0; break;
      }
      return {Orden::Redibujar, 0};
    }

    case Pantalla::Lista: {
      int n = lista_ == Lista::Puntos ? c.nPuntos : c.nRutas;
      if (mueve) { sel_ = mover(sel_, n, b); return {Orden::Redibujar, 0}; }
      if (!corta) return {Orden::Nada, 0};
      if (b == Boton::Atras) { pantalla_ = Pantalla::Menu; sel_ = 0; return {Orden::Redibujar, 0}; }
      if (n == 0) return {Orden::Nada, 0};
      int i = sel_;
      sel_ = 0;
      if (lista_ == Lista::Puntos) { pantalla_ = Pantalla::IrA; return {Orden::IrA, i}; }
      pantalla_ = Pantalla::Mapa;
      return {Orden::CargarRuta, i};
    }

    case Pantalla::Ajustes:
      if (mueve) { sel_ = mover(sel_, c.nAjustes, b); return {Orden::Redibujar, 0}; }
      if (!corta) return {Orden::Nada, 0};
      if (b == Boton::Atras) { pantalla_ = Pantalla::Menu; sel_ = 0; return {Orden::GuardarAjustes, 0}; }
      return {Orden::CambiarAjuste, sel_};
  }
  return {Orden::Nada, 0};
}
