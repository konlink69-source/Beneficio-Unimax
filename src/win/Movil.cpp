#include "win/Movil.h"

#include <shellapi.h>

#include <memory>

#include "core/ServidorWeb.h"
#include "db/ApiMovil.h"
#include "win/App.h"
#include "win/Dialogos.h"
#include "win/Impresion.h"
#include "win/Nube.h"
#include "win/Notificacion.h"
#include "win/Sesion.h"
#include "win/Tema.h"
#include "win/resource.h"

namespace bu::win {

namespace {

const char* const MANIFIESTO = R"json({
  "name": "Beneficio Unimax",
  "short_name": "Unimax",
  "description": "Comprobantes y depósitos desde el teléfono",
  "start_url": "/",
  "display": "standalone",
  "orientation": "portrait",
  "background_color": "#F7F3EC",
  "theme_color": "#4A1E1B",
  "icons": [{"src": "/icono.svg", "sizes": "any", "type": "image/svg+xml", "purpose": "any"}]
})json";

const char* const ICONO = R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 96 96"><rect width="96" height="96" rx="22" fill="#4A1E1B"/><g transform="rotate(-35 48 48)" fill="none" stroke="#F1EADB" stroke-width="6" stroke-linecap="round"><ellipse cx="48" cy="48" rx="20" ry="30"/><path d="M48 19c-8 10-8 19 0 29s8 19 0 29"/></g></svg>)svg";

struct Pedido {
    const PeticionWeb* peticion = nullptr;
    RespuestaWeb respuesta;
    bool hecho = false;
};

struct EstadoMovil {
    HWND principal = nullptr;
    ServidorWeb servidor;
    std::unique_ptr<ApiMovil> api;
    std::string html;  // la página del teléfono (va dentro del programa)
    std::string error;
};
EstadoMovil m;

std::string paginaTelefono() {
    HMODULE modulo = GetModuleHandleW(nullptr);
    HRSRC r = FindResourceW(modulo, MAKEINTRESOURCEW(IDR_MOVIL_HTML), MAKEINTRESOURCEW(10));  // RT_RCDATA
    if (!r) return "<h1>Falta la página del teléfono en el programa.</h1>";
    HGLOBAL g = LoadResource(modulo, r);
    const char* datos = static_cast<const char*>(LockResource(g));
    return std::string(datos, SizeofResource(modulo, r));
}

RespuestaWeb manejar(const PeticionWeb& p) {
    RespuestaWeb r;
    if (p.metodo == "GET" && (p.ruta == "/" || p.ruta == "/index.html")) {
        r.tipo = "text/html; charset=utf-8";
        r.cuerpo = m.html;
        return r;
    }
    if (p.metodo == "GET" && p.ruta == "/manifest.json") {
        r.tipo = "application/manifest+json";
        r.cuerpo = MANIFIESTO;
        r.sinCache = false;
        return r;
    }
    if (p.metodo == "GET" && p.ruta == "/icono.svg") {
        r.tipo = "image/svg+xml";
        r.cuerpo = ICONO;
        r.sinCache = false;
        return r;
    }
    if (p.ruta.rfind("/api/", 0) == 0) {
        // La base de datos y la impresora se usan desde la ventana principal (un solo hilo).
        Pedido pedido;
        pedido.peticion = &p;
        HWND principal = m.principal;
        if (principal && IsWindow(principal)) SendMessageW(principal, WM_APP_MOVIL, 0, reinterpret_cast<LPARAM>(&pedido));
        if (pedido.hecho) return pedido.respuesta;
        r.estado = 503;
        r.cuerpo = "{\"error\":\"El programa de la computadora se está cerrando. Vuelva a intentar cuando esté abierto.\"}";
        return r;
    }
    r.estado = 404;
    r.tipo = "text/plain; charset=utf-8";
    r.cuerpo = "No existe.";
    return r;
}

bool arrancar(std::string& error) {
    m.servidor.detener();
    if (m.html.empty()) m.html = paginaTelefono();
    if (!m.api) m.api = std::make_unique<ApiMovil>(repo());
    return m.servidor.iniciar(puertoMovil(), manejar, error);
}

// Imprime lo que llegó del teléfono, como si se hubiera presionado "Guardar e imprimir" en la computadora.
void imprimir(ResultadoMovil& r) {
    try {
        std::wstring impresora;
        if (r.facturaId) {
            if (!r.reimpresion && repo().config("GuardarPdfComprobante", "1") == "1") {
                try {
                    guardarPdfComprobante(r.facturaId);
                } catch (...) {
                    // El PDF es una copia: si falla, igual se imprime.
                }
            }
            impresora = imprimirComprobante(r.facturaId);
        } else {
            impresora = imprimirConstanciaDeposito(r.depositoId);
        }
        r.cuerpo["impreso"] = true;
        r.cuerpo["impresora"] = U(impresora);
    } catch (const std::exception& e) {
        r.cuerpo["impreso"] = false;
        r.cuerpo["errorImpresion"] = e.what();
    }
}

}  // namespace

int puertoMovil() {
    const std::string t = App::instancia().configEquipo("PuertoMovil", std::to_string(PUERTO_MOVIL_PREDETERMINADO));
    try {
        const int p = std::stoi(t);
        if (p >= 1024 && p <= 65535) return p;
    } catch (...) {
    }
    return PUERTO_MOVIL_PREDETERMINADO;
}

bool movilActivo() { return m.servidor.activo(); }
std::string ultimoErrorMovil() { return m.error; }
size_t telefonosConectados() { return m.api ? m.api->sesionesAbiertas() : 0; }

std::vector<std::string> direccionesMovil() {
    std::vector<std::string> r;
    for (const auto& ip : direccionesLocales()) r.push_back("http://" + ip + ":" + std::to_string(puertoMovil()));
    return r;
}

void iniciarMovil(HWND principal) {
    m.principal = principal;
    if (App::instancia().configEquipo("MovilActivo", "0") != "1") return;
    m.error.clear();
    if (!arrancar(m.error))
        App::instancia().repo().anotar("Teléfono", "No se pudieron atender los teléfonos", m.error);
}

void detenerMovil() {
    m.servidor.detener();
    if (m.api) m.api->cerrarSesiones();
}

LRESULT atenderPedidoMovil(HWND principal, LPARAM lp) {
    auto* pedido = reinterpret_cast<Pedido*>(lp);
    if (!pedido || !pedido->peticion) return 0;
    if (!m.api) m.api = std::make_unique<ApiMovil>(repo());
    m.api->usarRepositorio(repo());
    m.api->soloConsulta(Nube::instancia().soloConsulta(), "otra computadora tiene los datos abiertos");
    ResultadoMovil r;
    try {
        r = m.api->atender(*pedido->peticion);
        if (r.estado == 200 && (r.facturaId || r.depositoId)) imprimir(r);
    } catch (const std::exception& e) {
        r = ResultadoMovil();
        r.estado = 500;
        r.cuerpo["error"] = std::string("Error en la computadora: ") + e.what();
    }
    pedido->respuesta.estado = r.estado;
    pedido->respuesta.cuerpo = r.cuerpo.serializar();
    pedido->hecho = true;

    // Aviso en la pantalla de la computadora.
    if (r.estado == 200 && !r.aviso.empty()) {
        AvisoFlotante a;
        a.icono = "\xEE\xA2\xEA";  // U+E8EA teléfono
        const bool impreso = r.cuerpo["impreso"].booleano(true);
        a.color = impreso ? tema::VERDE : tema::AMBAR;
        a.titulo = r.facturaId ? (impreso ? "Comprobante del teléfono impreso" : "Comprobante del teléfono SIN imprimir")
                   : r.depositoId ? (impreso ? "Depósito del teléfono impreso" : "Depósito del teléfono SIN imprimir")
                                  : "Desde el teléfono";
        a.texto = r.aviso;
        if (!impreso) a.texto += ". No se pudo imprimir: " + r.cuerpo["errorImpresion"].texto();
        a.segundos = impreso ? 12 : 30;
        mostrarNotificacion(principal, a);
    } else if (r.reimpresion && r.estado == 200) {
        AvisoFlotante a;
        a.icono = "\xEE\x9D\x89";  // U+E749 impresora
        a.titulo = "Impresión pedida desde el teléfono";
        a.texto = r.cuerpo["impreso"].booleano() ? "Se imprimió otra vez en \"" + r.cuerpo["impresora"].texto() + "\"."
                                                  : "No se pudo imprimir: " + r.cuerpo["errorImpresion"].texto();
        a.segundos = 8;
        mostrarNotificacion(principal, a);
    }
    return (r.facturaId || r.depositoId) && !r.reimpresion ? 2 : 1;  // 2 = cambiaron los datos
}

// ------------------------------------------------ Ventana "Teléfonos"
namespace {

class DlgMovil : public DialogoModal {
protected:
    void alIniciar() override {
        ponerTexto(h_, IDC_MV_PUERTO, std::to_string(puertoMovil()));
        CheckDlgButton(h_, IDC_MV_ACTIVO, movilActivo() ? BST_CHECKED : BST_UNCHECKED);
        ponerFuente(h_, IDC_MV_DIRECCION, fuente(tamanoLetra() * 1.6, true));
        colorTexto(IDC_MV_DIRECCION, tema::CAFE);
        ponerTexto(h_, IDC_MV_PASOS,
                   "1. Conecte el teléfono al mismo Wi-Fi del beneficio que usa esta computadora.\n"
                   "2. Abra Chrome en el teléfono y escriba la dirección de arriba.\n"
                   "3. Ingrese con su usuario y contraseña del programa.\n"
                   "4. En el menú de Chrome (los tres puntos) elija \"Agregar a la pantalla principal\" para "
                   "tener el ícono de Unimax.\n\n"
                   "Lo que se guarde en el teléfono se imprime aquí, en la impresora de comprobantes. Esta "
                   "computadora y el programa tienen que estar encendidos.");
        refrescar();
        SetTimer(h_, 1, 3000, nullptr);
    }

    bool alComando(int id, int codigo) override {
        switch (id) {
            case IDC_MV_ACTIVO:
                if (codigo == BN_CLICKED) cambiar(IsDlgButtonChecked(h_, IDC_MV_ACTIVO) == BST_CHECKED);
                return true;
            case IDC_MV_FIREWALL:
                firewall();
                return true;
            case IDC_MV_ABRIR:
                if (movilActivo()) abrirCarpeta(L"http://127.0.0.1:" + std::to_wstring(puertoMovil()) + L"/");
                else mostrarAviso(h_, "Primero active la opción de los teléfonos.");
                return true;
            default:
                return false;
        }
    }

    bool alAceptar() override {
        guardarPuerto();
        return true;
    }

private:
    bool guardarPuerto() {
        const auto p = leerDecimal(h_, IDC_MV_PUERTO);
        if (!p || *p < 1024 || *p > 65535 || *p != static_cast<double>(static_cast<int>(*p))) {
            mostrarAviso(h_, "El puerto debe ser un número entre 1024 y 65535 (normalmente 8090).");
            ponerTexto(h_, IDC_MV_PUERTO, std::to_string(puertoMovil()));
            return false;
        }
        const int nuevo = static_cast<int>(*p);
        if (nuevo == puertoMovil()) return true;
        App::instancia().setConfigEquipo("PuertoMovil", std::to_string(nuevo));
        if (movilActivo()) {
            m.error.clear();
            if (!arrancar(m.error)) mostrarError(h_, m.error);
        }
        refrescar();
        return true;
    }

    void cambiar(bool activar) {
        if (activar) {
            if (!autorizar(h_, "permitir que los teléfonos guarden comprobantes y depósitos")) {
                CheckDlgButton(h_, IDC_MV_ACTIVO, BST_UNCHECKED);
                return;
            }
            if (!guardarPuerto()) {
                CheckDlgButton(h_, IDC_MV_ACTIVO, BST_UNCHECKED);
                return;
            }
            m.error.clear();
            if (!arrancar(m.error)) {
                CheckDlgButton(h_, IDC_MV_ACTIVO, BST_UNCHECKED);
                mostrarError(h_, "No se pudo empezar a atender a los teléfonos:\n" + m.error);
                refrescar();
                return;
            }
            App::instancia().setConfigEquipo("MovilActivo", "1");
            repo().anotar("Teléfono", "Permitió que los teléfonos llenen comprobantes y depósitos",
                          "Puerto " + std::to_string(puertoMovil()));
        } else {
            detenerMovil();
            App::instancia().setConfigEquipo("MovilActivo", "0");
            repo().anotar("Teléfono", "Desactivó los teléfonos");
        }
        refrescar();
    }

    void refrescar() {
        const bool activo = movilActivo();
        const auto dirs = direccionesMovil();
        std::string dir = activo ? (dirs.empty() ? "Sin red" : dirs.front()) : "Desactivado";
        ponerTexto(h_, IDC_MV_DIRECCION, dir);
        std::string estado;
        if (activo) {
            if (dirs.empty())
                estado = "Esta computadora no está conectada a ninguna red. Conéctela al Wi-Fi o al cable del beneficio.";
            else {
                const size_t n = telefonosConectados();
                estado = "Funcionando. " + (n == 0 ? std::string("Ningún teléfono ha ingresado todavía.")
                                                   : std::to_string(n) + (n == 1 ? " teléfono conectado." : " teléfonos conectados."));
                if (dirs.size() > 1) {
                    estado += " Si no abre, pruebe:";
                    for (size_t i = 1; i < dirs.size() && i < 3; ++i) estado += " " + dirs[i];
                }
            }
        } else {
            estado = m.error.empty() ? "Active la opción para que los teléfonos puedan entrar." : "Error: " + m.error;
        }
        ponerTexto(h_, IDC_MV_ESTADO, estado);
        colorTexto(IDC_MV_ESTADO, activo ? tema::VERDE : tema::TEXTO_SUAVE);
        InvalidateRect(GetDlgItem(h_, IDC_MV_ESTADO), nullptr, TRUE);
        InvalidateRect(GetDlgItem(h_, IDC_MV_DIRECCION), nullptr, TRUE);
    }

    void firewall() {
        // Regla de entrada para el puerto (pide permiso de administrador de Windows).
        const std::wstring puerto = std::to_wstring(puertoMovil());
        const std::wstring nombre = L"Beneficio Unimax - telefonos";
        const std::wstring args = L"/c netsh advfirewall firewall delete rule name=\"" + nombre +
                                  L"\" >nul & netsh advfirewall firewall add rule name=\"" + nombre +
                                  L"\" dir=in action=allow protocol=TCP localport=" + puerto + L" profile=any";
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof sei;
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        sei.hwnd = h_;
        sei.lpVerb = L"runas";
        sei.lpFile = L"cmd.exe";
        sei.lpParameters = args.c_str();
        sei.nShow = SW_HIDE;
        if (!ShellExecuteExW(&sei)) {
            mostrarAviso(h_, "No se cambió el firewall (se canceló el permiso de Windows).");
            return;
        }
        if (sei.hProcess) {
            WaitForSingleObject(sei.hProcess, 20000);
            DWORD codigo = 1;
            GetExitCodeProcess(sei.hProcess, &codigo);
            CloseHandle(sei.hProcess);
            if (codigo == 0) {
                repo().anotar("Teléfono", "Abrió el puerto de los teléfonos en el firewall de Windows", "Puerto " + U(puerto));
                mostrarInfo(h_, "Listo: el firewall de Windows ya deja entrar a los teléfonos por el puerto " + U(puerto) + ".");
            } else {
                mostrarAviso(h_, "Windows no pudo cambiar el firewall (código " + std::to_string(codigo) + ").");
            }
        }
    }

protected:
    void alTemporizador(UINT_PTR id) override {
        if (id == 1) refrescar();
    }
};

}  // namespace

void dialogoMovil(HWND padre) {
    DlgMovil d;
    d.mostrar(padre, IDD_MOVIL);
}

}  // namespace bu::win
