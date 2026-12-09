#pragma once
#include <stdint.h>
#include "botones.h"

// Qué pantalla se ve y qué hace cada botón. No dibuja: devuelve órdenes para el firmware.
enum class Pantalla : uint8_t { Mapa, Datos, Satelites, IrA, Menu, Lista, Ajustes };
enum class Opcion : uint8_t { Grabar, Parar, MarcarPunto, IrAPunto, DejarDeIr, SeguirRuta,
                              QuitarRuta, MarcarCasa, BorrarCasa, Ajustes };
enum class Orden : uint8_t { Nada, Redibujar, ZoomMas, ZoomMenos, Grabar, Parar, MarcarPunto,
                             IrA, DejarDeIr, CargarRuta, QuitarRuta, MarcarCasa, BorrarCasa,
                             CambiarAjuste, GuardarAjustes };
enum class Lista : uint8_t { Puntos, Rutas };

struct Contexto {
  bool grabando = false, irActivo = false, rutaCargada = false, hayCasa = false;
  int nPuntos = 0, nRutas = 0, nAjustes = 0;
};

struct Resultado {
  Orden orden;
  int indice;  // punto, ruta o ajuste elegido
};

const char* textoOpcion(Opcion o);

class Interfaz {
 public:
  static constexpr int MAX_OPCIONES = 8;
  Pantalla pantalla() const { return pantalla_; }
  Pantalla vuelta() const { return vuelta_; }
  Lista lista() const { return lista_; }
  int seleccion() const { return sel_; }
  int opciones(const Contexto& c, Opcion* out) const;  // las del menú, en orden
  Resultado boton(Boton b, Pulsacion p, const Contexto& c);
  void irA(Pantalla p) { pantalla_ = p; sel_ = 0; }

 private:
  Resultado volver(Orden o, int i = 0);
  Pantalla pantalla_ = Pantalla::Mapa, vuelta_ = Pantalla::Mapa;
  Lista lista_ = Lista::Puntos;
  int sel_ = 0;
};
