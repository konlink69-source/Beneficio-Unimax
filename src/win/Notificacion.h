#pragma once
// Notificación flotante: un recuadro pequeño en la esquina inferior derecha de la ventana
// principal que avisa que hay una versión nueva del programa, sin interrumpir el trabajo.
// "Actualizar" envía WM_APP_ACTUALIZAR_AHORA a la ventana principal; "Más tarde" la cierra.
#include "win/Util.h"

#include <string>

namespace bu::win {

struct AvisoFlotante {
    std::string titulo;
    std::string texto;                       // hasta dos o tres líneas
    std::string icono = "\xEE\xA2\x96";     // carácter de Segoe Fluent Icons / MDL2 (UTF-8)
    COLORREF color = RGB(74, 30, 27);        // franja e ícono
    std::string boton;                       // vacío = sin botones
    std::string botonSecundario;             // vacío = solo el principal
    UINT mensaje = 0;                        // se envía a la ventana principal al pulsar el botón principal
    WPARAM wp = 0;
    int segundos = 0;                        // > 0: se cierra solo
};

void mostrarNotificacion(HWND principal, const AvisoFlotante& a);
void mostrarNotificacionActualizacion(HWND principal, int version, const std::string& novedades);
// La ventana principal se movió o cambió de tamaño: la notificación la sigue.
void ubicarNotificacion();
void cerrarNotificacion();

}  // namespace bu::win
