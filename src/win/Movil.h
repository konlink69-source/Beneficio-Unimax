#pragma once
// Teléfonos por el Wi-Fi del beneficio: el programa sirve una página para Android con la que se
// llenan comprobantes de compra y depósitos; la computadora los guarda y los imprime enseguida.
#include "win/Util.h"

#include <string>
#include <vector>

namespace bu::win {

constexpr int PUERTO_MOVIL_PREDETERMINADO = 8090;

// Al abrir el programa: si está activado en esta computadora, empieza a atender a los teléfonos.
void iniciarMovil(HWND principal);
void detenerMovil();
bool movilActivo();
int puertoMovil();
// Lo que hay que escribir en el teléfono: http://192.168.1.10:8090
std::vector<std::string> direccionesMovil();
std::string ultimoErrorMovil();
size_t telefonosConectados();

// La ventana principal recibe WM_APP_MOVIL con lp = pedido (desde el hilo del servidor) y llama esto.
LRESULT atenderPedidoMovil(HWND principal, LPARAM lp);

// Ventana "Teléfonos" (activar, dirección, firewall).
void dialogoMovil(HWND padre);

}  // namespace bu::win
