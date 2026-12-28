#pragma once
// Servidor web pequeño para la red local (los teléfonos del beneficio, por Wi-Fi).
// Atiende una petición por conexión (sin "keep-alive"), cada una en su propio hilo, y solo acepta
// equipos de la red local (192.168.x.x, 10.x.x.x, 172.16-31.x.x y la misma computadora).
// Funciona igual en Windows (Winsock) y en Linux (para las pruebas).
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace bu {

struct PeticionWeb {
    std::string metodo;                               // GET, POST...
    std::string ruta;                                 // "/api/estado" (sin la consulta)
    std::map<std::string, std::string> consulta;      // ?q=... (ya decodificada)
    std::map<std::string, std::string> encabezados;   // claves en minúsculas
    std::string cuerpo;
    std::string ip;                                   // de quién viene
    std::string encabezado(const std::string& clave) const;
};

struct RespuestaWeb {
    int estado = 200;
    std::string tipo = "application/json; charset=utf-8";
    std::string cuerpo;
    bool sinCache = true;
};

enum class ResultadoParseo { Completa, Incompleta, Invalida, Grande };
// Lee una petición HTTP/1.1 de "datos". El cuerpo se limita a "maxCuerpo" bytes.
ResultadoParseo parsearPeticion(const std::string& datos, PeticionWeb& p, size_t maxCuerpo = 1 << 20);
std::string serializarRespuesta(const RespuestaWeb& r);
// ¿Es una dirección IPv4 de la red local?
bool esIpLocal(const std::string& ip);
// Direcciones IPv4 de esta computadora en la red local (para escribir en el teléfono).
std::vector<std::string> direccionesLocales();
// Texto aleatorio (hexadecimal) para los accesos de los teléfonos.
std::string fichaAleatoria(size_t bytes = 24);

class ServidorWeb {
public:
    using Manejador = std::function<RespuestaWeb(const PeticionWeb&)>;
    ServidorWeb() = default;
    ~ServidorWeb();
    ServidorWeb(const ServidorWeb&) = delete;
    ServidorWeb& operator=(const ServidorWeb&) = delete;

    // Empieza a escuchar en el puerto. Devuelve false con el motivo si no se pudo (puerto ocupado...).
    bool iniciar(int puerto, Manejador m, std::string& error);
    void detener();
    bool activo() const { return activo_; }
    int puerto() const { return puerto_; }

private:
    void escuchar();
    static void atender(std::shared_ptr<Manejador> m, intptr_t conexion, std::string ip);

    std::shared_ptr<Manejador> manejador_;
    std::atomic<bool> activo_{false};
    intptr_t socket_ = -1;
    int puerto_ = 0;
    std::thread hilo_;
};

}  // namespace bu
