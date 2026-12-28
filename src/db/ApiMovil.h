#pragma once
// Lo que los teléfonos pueden hacer por el Wi-Fi del beneficio: ingresar con su usuario del programa,
// buscar o registrar productores, llenar comprobantes de compra y depósitos. La computadora guarda
// todo con las mismas reglas que en sus pantallas y luego lo imprime (eso lo hace quien llama).
// Debe usarse desde un solo hilo (el que tiene la base de datos).
#include <chrono>
#include <deque>
#include <map>
#include <string>

#include "core/Json.h"
#include "core/ServidorWeb.h"
#include "db/Repositorio.h"

namespace bu {

struct ResultadoMovil {
    int estado = 200;
    Json cuerpo = Json::objeto();
    // Lo que la computadora tiene que imprimir (0 = nada).
    long facturaId = 0;
    long depositoId = 0;
    bool reimpresion = false;
    std::string aviso;    // texto para avisar en la pantalla de la computadora
    std::string usuario;  // quién lo hizo desde el teléfono
};

class ApiMovil {
public:
    explicit ApiMovil(Repositorio& r) : r_(&r) {}
    // La base de datos puede cambiar (por ejemplo, al entrar al modo práctica).
    void usarRepositorio(Repositorio& r) { r_ = &r; }

    // Atiende /api/... Devuelve 404 para otras rutas.
    ResultadoMovil atender(const PeticionWeb& p);
    // La computadora no puede guardar (por ejemplo, está en SOLO CONSULTA): solo se puede mirar.
    void soloConsulta(bool si, const std::string& motivo = std::string()) {
        soloConsulta_ = si;
        motivoConsulta_ = motivo;
    }
    void cerrarSesiones() { sesiones_.clear(); }
    size_t sesionesAbiertas() const { return sesiones_.size(); }

    // Para las pruebas: hace que las sesiones venzan ya.
    void vencerSesiones();

private:
    struct Sesion {
        long usuarioId = 0;
        std::string usuario, nombre, ip;
        std::chrono::steady_clock::time_point ultimo;
    };
    struct Intentos {
        int fallos = 0;
        std::chrono::steady_clock::time_point bloqueadoHasta;
    };

    ResultadoMovil ingresar(const PeticionWeb& p, const Json& j);
    ResultadoMovil estado();
    ResultadoMovil buscarClientes(const std::string& q);
    ResultadoMovil nuevoCliente(const Json& j);
    ResultadoMovil calcular(const Json& j);
    ResultadoMovil comprobante(const Json& j, const Sesion& s);
    ResultadoMovil deposito(const Json& j, const Sesion& s);
    ResultadoMovil reimprimir(const Json& j);

    // Arma una línea de compra con los datos del teléfono (vacío = bien; si no, el motivo).
    std::string armarLinea(const Json& j, LineaFactura& l);
    PreciosDia precios();
    double pesoSaco();
    const Sesion* sesion(const PeticionWeb& p);
    static ResultadoMovil error(int estado, const std::string& mensaje);

    Repositorio* r_;
    std::map<std::string, Sesion> sesiones_;
    std::map<std::string, Intentos> intentos_;
    // Respuestas ya dadas por "clave" (si el teléfono reintenta, no se guarda dos veces).
    std::map<std::string, Json> hechos_;
    std::deque<std::string> ordenHechos_;
    bool soloConsulta_ = false;
    std::string motivoConsulta_;
};

}  // namespace bu
