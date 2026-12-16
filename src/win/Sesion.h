#pragma once
// Inicio de sesión, contraseñas y usuarios.
#include "win/App.h"
#include "win/Util.h"

#include <string>

namespace bu::win {

// Muestra la ventana de ingreso. Devuelve false si el usuario la cierra sin ingresar.
bool iniciarSesion(HWND padre);

// Pide la contraseña de un administrador antes de una acción delicada (anular, reabrir caja,
// editar clientes, cambiar la configuración...). Si quien está usando el programa es
// administrador, solo confirma su propia contraseña.
bool autorizar(HWND padre, const std::string& accion);

// Ejecuta "accion" como intentar(). Si una salida dejaría una caja en negativo, lo explica y, solo con la
// autorización de un administrador, la vuelve a hacer permitiendo el saldo negativo.
template <class F>
bool intentarConSaldo(HWND padre, F&& accion) {
    try {
        accion();
        return true;
    } catch (const SaldoInsuficiente& e) {
        if (!confirmar(padre, std::string(e.what()) +
                                  "\n\n¿Hacerlo de todas formas y dejar la caja en negativo? "
                                  "Necesita la autorización de un administrador."))
            return false;
        if (!autorizar(padre, "dejar una caja en negativo")) return false;
        return intentar(padre, [&] {
            Repositorio::PermitirNegativo permiso(repo());
            accion();
        });
    } catch (const std::exception& e) {
        mostrarExcepcion(padre, e);
    }
    return false;
}

void dialogoCambiarMiContrasena(HWND padre);
void dialogoUsuarios(HWND padre);

}  // namespace bu::win
