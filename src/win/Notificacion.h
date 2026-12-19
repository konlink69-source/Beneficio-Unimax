#pragma once
// Notificación flotante: un recuadro pequeño en la esquina inferior derecha de la ventana
// principal que avisa que hay una versión nueva del programa, sin interrumpir el trabajo.
// "Actualizar" envía WM_APP_ACTUALIZAR_AHORA a la ventana principal; "Más tarde" la cierra.
#include "win/Util.h"

#include <string>

namespace bu::win {

void mostrarNotificacionActualizacion(HWND principal, int version, const std::string& novedades);
// La ventana principal se movió o cambió de tamaño: la notificación la sigue.
void ubicarNotificacion();
void cerrarNotificacion();

}  // namespace bu::win
