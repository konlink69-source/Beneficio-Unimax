#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include "core/ServidorWeb.h"
#include "core/Sincronizacion.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <random>
#include <vector>

namespace bu {

namespace {

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket SIN_SOCKET = INVALID_SOCKET;
void cerrarSocket(Socket s) { closesocket(s); }
#else
using Socket = int;
constexpr Socket SIN_SOCKET = -1;
void cerrarSocket(Socket s) { ::close(s); }
#endif

std::string minusculas(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string recortarEspacios(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

const char* textoEstado(int e) {
    switch (e) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 429: return "Too Many Requests";
        case 500: return "Internal Server Error";
        case 503: return "Service Unavailable";
        default: return "OK";
    }
}

void enviarTodo(Socket s, const std::string& datos) {
    size_t enviado = 0;
    while (enviado < datos.size()) {
        const int n = static_cast<int>(::send(s, datos.data() + enviado, static_cast<int>(datos.size() - enviado), 0));
        if (n <= 0) return;
        enviado += static_cast<size_t>(n);
    }
}

}  // namespace

std::string PeticionWeb::encabezado(const std::string& clave) const {
    const auto it = encabezados.find(minusculas(clave));
    return it == encabezados.end() ? std::string() : it->second;
}

ResultadoParseo parsearPeticion(const std::string& datos, PeticionWeb& p, size_t maxCuerpo) {
    const size_t finEncabezados = datos.find("\r\n\r\n");
    if (finEncabezados == std::string::npos) return datos.size() > 32768 ? ResultadoParseo::Grande : ResultadoParseo::Incompleta;
    const size_t finLinea = datos.find("\r\n");
    const std::string linea = datos.substr(0, finLinea);
    const size_t e1 = linea.find(' ');
    const size_t e2 = linea.find(' ', e1 == std::string::npos ? 0 : e1 + 1);
    if (e1 == std::string::npos || e2 == std::string::npos) return ResultadoParseo::Invalida;
    p.metodo = linea.substr(0, e1);
    std::string objetivo = linea.substr(e1 + 1, e2 - e1 - 1);
    if (objetivo.empty() || objetivo[0] != '/') return ResultadoParseo::Invalida;
    const size_t q = objetivo.find('?');
    p.ruta = decodificarUrl(objetivo.substr(0, q));
    p.consulta.clear();
    if (q != std::string::npos) {
        std::string resto = objetivo.substr(q + 1);
        size_t pos = 0;
        while (pos <= resto.size()) {
            size_t amp = resto.find('&', pos);
            if (amp == std::string::npos) amp = resto.size();
            const std::string par = resto.substr(pos, amp - pos);
            if (!par.empty()) {
                const size_t ig = par.find('=');
                p.consulta[decodificarUrl(par.substr(0, ig))] = ig == std::string::npos ? "" : decodificarUrl(par.substr(ig + 1));
            }
            pos = amp + 1;
        }
    }
    p.encabezados.clear();
    size_t pos = finLinea + 2;
    while (pos < finEncabezados) {
        size_t fin = datos.find("\r\n", pos);
        if (fin == std::string::npos || fin > finEncabezados) fin = finEncabezados;
        const std::string h = datos.substr(pos, fin - pos);
        const size_t dp = h.find(':');
        if (dp != std::string::npos) p.encabezados[minusculas(recortarEspacios(h.substr(0, dp)))] = recortarEspacios(h.substr(dp + 1));
        pos = fin + 2;
    }
    size_t largo = 0;
    const std::string cl = p.encabezado("content-length");
    if (!cl.empty()) {
        for (char c : cl)
            if (!std::isdigit(static_cast<unsigned char>(c))) return ResultadoParseo::Invalida;
        if (cl.size() > 9) return ResultadoParseo::Grande;
        largo = static_cast<size_t>(std::stoul(cl));
    }
    if (largo > maxCuerpo) return ResultadoParseo::Grande;
    const size_t inicio = finEncabezados + 4;
    if (datos.size() < inicio + largo) return ResultadoParseo::Incompleta;
    p.cuerpo = datos.substr(inicio, largo);
    return ResultadoParseo::Completa;
}

std::string serializarRespuesta(const RespuestaWeb& r) {
    std::string s = "HTTP/1.1 " + std::to_string(r.estado) + " " + textoEstado(r.estado) + "\r\n";
    s += "Content-Type: " + r.tipo + "\r\n";
    s += "Content-Length: " + std::to_string(r.cuerpo.size()) + "\r\n";
    if (r.sinCache) s += "Cache-Control: no-store\r\n";
    s += "X-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n";
    return s + r.cuerpo;
}

bool esIpLocal(const std::string& ip) {
    int a = -1, b = -1, c = -1, d = -1;
    char sobra = 0;
    if (std::sscanf(ip.c_str(), "%d.%d.%d.%d%c", &a, &b, &c, &d, &sobra) != 4) return false;
    for (int x : {a, b, c, d})
        if (x < 0 || x > 255) return false;
    return a == 10 || a == 127 || (a == 192 && b == 168) || (a == 172 && b >= 16 && b <= 31) || (a == 169 && b == 254);
}

std::vector<std::string> direccionesLocales() {
    std::vector<std::string> r;
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    char nombre[256] = {0};
    if (gethostname(nombre, sizeof nombre) == 0) {
        addrinfo pista{};
        pista.ai_family = AF_INET;
        addrinfo* lista = nullptr;
        if (getaddrinfo(nombre, nullptr, &pista, &lista) == 0) {
            for (addrinfo* a = lista; a; a = a->ai_next) {
                char t[INET_ADDRSTRLEN] = {0};
                inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr, t, sizeof t);
                r.push_back(t);
            }
            freeaddrinfo(lista);
        }
    }
#else
    ifaddrs* lista = nullptr;
    if (getifaddrs(&lista) == 0) {
        for (ifaddrs* a = lista; a; a = a->ifa_next) {
            if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
            char t[INET_ADDRSTRLEN] = {0};
            inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr, t, sizeof t);
            r.push_back(t);
        }
        freeifaddrs(lista);
    }
#endif
    // Solo las de la red local, sin la de la misma computadora (127...) ni las automáticas (169.254...).
    r.erase(std::remove_if(r.begin(), r.end(),
                           [](const std::string& ip) {
                               return !esIpLocal(ip) || ip.rfind("127.", 0) == 0 || ip.rfind("169.254.", 0) == 0;
                           }),
            r.end());
    // 192.168.x.x primero (la del Wi-Fi de siempre).
    std::stable_sort(r.begin(), r.end(), [](const std::string& x, const std::string& y) {
        return (x.rfind("192.168.", 0) == 0) > (y.rfind("192.168.", 0) == 0);
    });
    r.erase(std::unique(r.begin(), r.end()), r.end());
    return r;
}

std::string fichaAleatoria(size_t bytes) {
    static const char* hex = "0123456789abcdef";
    std::random_device rd;
    std::string s;
    for (size_t i = 0; i < bytes; ++i) {
        const unsigned v = rd() & 0xFF;
        s += hex[v >> 4];
        s += hex[v & 15];
    }
    return s;
}

ServidorWeb::~ServidorWeb() { detener(); }

bool ServidorWeb::iniciar(int puerto, Manejador m, std::string& error) {
    detener();
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        error = "No se pudo usar la red de Windows.";
        return false;
    }
#endif
    Socket s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == SIN_SOCKET) {
        error = "No se pudo abrir la conexión de red.";
        return false;
    }
#ifdef _WIN32
    BOOL exclusivo = TRUE;
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusivo), sizeof exclusivo);
#else
    int si = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &si, sizeof si);
#endif
    sockaddr_in dir{};
    dir.sin_family = AF_INET;
    dir.sin_addr.s_addr = htonl(INADDR_ANY);
    dir.sin_port = htons(static_cast<unsigned short>(puerto));
    if (::bind(s, reinterpret_cast<sockaddr*>(&dir), sizeof dir) != 0 || ::listen(s, 16) != 0) {
        cerrarSocket(s);
        error = "El puerto " + std::to_string(puerto) +
                " está ocupado (¿hay otro programa usándolo, o el programa está abierto dos veces?).";
        return false;
    }
    manejador_ = std::make_shared<Manejador>(std::move(m));
    socket_ = static_cast<intptr_t>(s);
    puerto_ = puerto;
    activo_ = true;
    hilo_ = std::thread([this] { escuchar(); });
    return true;
}

void ServidorWeb::detener() {
    if (!activo_.exchange(false)) {
        if (hilo_.joinable()) hilo_.join();
        return;
    }
    const Socket s = static_cast<Socket>(socket_);
#ifdef _WIN32
    cerrarSocket(s);
#else
    ::shutdown(s, SHUT_RDWR);
    cerrarSocket(s);
#endif
    socket_ = -1;
    if (hilo_.joinable()) hilo_.join();
}

void ServidorWeb::escuchar() {
    const Socket s = static_cast<Socket>(socket_);
    while (activo_) {
        sockaddr_in cliente{};
#ifdef _WIN32
        int largo = sizeof cliente;
#else
        socklen_t largo = sizeof cliente;
#endif
        const Socket c = ::accept(s, reinterpret_cast<sockaddr*>(&cliente), &largo);
        if (c == SIN_SOCKET) {
            if (!activo_) break;
            continue;
        }
        char t[INET_ADDRSTRLEN] = {0};
        inet_ntop(AF_INET, &cliente.sin_addr, t, sizeof t);
        std::string ip = t;
        if (!esIpLocal(ip)) {
            cerrarSocket(c);
            continue;
        }
        std::thread([m = manejador_, c, ip] { atender(m, static_cast<intptr_t>(c), ip); }).detach();
    }
}

void ServidorWeb::atender(std::shared_ptr<Manejador> m, intptr_t conexion, std::string ip) {
    const Socket c = static_cast<Socket>(conexion);
#ifdef _WIN32
    DWORD espera = 15000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&espera), sizeof espera);
#else
    timeval espera{15, 0};
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &espera, sizeof espera);
#endif
    std::string datos;
    PeticionWeb p;
    ResultadoParseo r = ResultadoParseo::Incompleta;
    char bufer[8192];
    while (r == ResultadoParseo::Incompleta) {
        const int n = static_cast<int>(::recv(c, bufer, sizeof bufer, 0));
        if (n <= 0) break;
        datos.append(bufer, static_cast<size_t>(n));
        r = parsearPeticion(datos, p);
    }
    RespuestaWeb resp;
    if (r == ResultadoParseo::Completa && m) {
        p.ip = ip;
        try {
            resp = (*m)(p);
        } catch (...) {
            resp.estado = 500;
            resp.cuerpo = "{\"error\":\"Error en la computadora.\"}";
        }
    } else if (r == ResultadoParseo::Grande) {
        resp.estado = 413;
        resp.cuerpo = "{\"error\":\"Los datos son demasiado grandes.\"}";
    } else {
        resp.estado = 400;
        resp.cuerpo = "{\"error\":\"Petición inválida.\"}";
    }
    if (r != ResultadoParseo::Incompleta) enviarTodo(c, serializarRespuesta(resp));
#ifdef _WIN32
    shutdown(c, SD_SEND);
#else
    shutdown(c, SHUT_WR);
#endif
    cerrarSocket(c);
}

}  // namespace bu
