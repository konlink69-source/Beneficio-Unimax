// Pestaña "Bitácora": quién hizo qué y cuándo (compras, ventas, caja, impresiones, ingresos...).
// Se abre desde el enlace pequeño de abajo del menú. Cada día es un grupo; el detalle completo
// solo aparece al elegir una línea.
#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>
#include <set>

#include "core/Texto.h"
#include "win/App.h"
#include "win/Paginas.h"
#include "win/Periodo.h"
#include "win/Tema.h"
#include "win/resource.h"

namespace bu::win {

namespace {

// Tipos que se anotan, en el orden en que se ofrecen en el filtro.
const char* const TIPOS[] = {"Compra", "Depósito", "Venta", "Deuda", "Caja", "Precios", "Cliente",
                             "Impresión", "Documento", "Acceso", "Usuarios", "Ajustes", "Datos"};

const char* nombreDia(const Fecha& f) {
    static const char* const DIAS[] = {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"};
    const long n = f.numeroDia();  // el 1970-01-01 fue jueves
    return DIAS[((n % 7) + 7 + 4) % 7];
}

// "Hoy, sábado 12 de diciembre" / "Ayer, ..." / "Lunes 7 de diciembre de 2026" (otro año).
std::string tituloDia(const Fecha& f) {
    static const char* const MESES[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                                        "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
    const Fecha hoy = Fecha::hoy();
    std::string dia = nombreDia(f);
    std::string r = dia + " " + std::to_string(f.dia) + " de " + MESES[(f.mes - 1) % 12];
    if (f.anio != hoy.anio) r += " de " + std::to_string(f.anio);
    if (f == hoy) return "Hoy, " + r;
    if (f.numeroDia() == hoy.numeroDia() - 1) return "Ayer, " + r;
    r[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(r[0])));
    return r;
}

std::string horaCorta(const std::string& h) { return h.size() >= 5 ? h.substr(0, 5) : h; }

class PaginaBitacora : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Bitácora"; }

    void alIniciar() override {
        controlEstirable_ = IDC_B_LISTA;
        periodo_.configurar(h_, IDC_B_PERIODO, IDC_B_DESDE, IDC_B_A, IDC_B_HASTA, PERIODO_SEMANA);
        comboAgregar(h_, IDC_B_TIPO, "Todo lo que se hizo", 0);
        for (size_t i = 0; i < std::size(TIPOS); ++i) comboAgregar(h_, IDC_B_TIPO, TIPOS[i], static_cast<LPARAM>(i + 1));
        comboSeleccionar(h_, IDC_B_TIPO, 0);
        textoGuia(h_, IDC_B_FILTRO, L"Buscar (cliente, número, impresora...)");
        tema::campoBusqueda(GetDlgItem(h_, IDC_B_FILTRO));
        lvConfigurar(h_, IDC_B_LISTA, {{L"Hora", 40}, {L"Quién", 90}, {L"Qué", 64}, {L"Qué pasó", 340}});
        HWND lista = GetDlgItem(h_, IDC_B_LISTA);
        ListView_SetExtendedListViewStyleEx(lista, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
        ListView_EnableGroupView(lista, TRUE);
        colorTexto(IDC_B_RESUMEN, tema::TEXTO_SUAVE);
        colorTexto(IDC_B_DETALLE_LBL, tema::CAFE_CLARO);
        colorTexto(IDC_B_DETALLE, tema::TEXTO);
        ponerFuente(h_, IDC_B_DETALLE_LBL, fuenteNegrita());
        limpiarDetalle();
    }

    void alMostrar() override {
        periodo_.actualizar();
        cargarUsuarios();
        buscar();
    }

    bool alComando(int id, int codigo) override {
        if (periodo_.comando(id, codigo)) {
            buscar();
            return true;
        }
        if ((id == IDC_B_USUARIO || id == IDC_B_TIPO) && codigo == CBN_SELCHANGE) {
            buscar();
            return true;
        }
        if (id == IDC_B_FILTRO && codigo == EN_CHANGE) {
            mostrar();
            return true;
        }
        return false;
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (periodo_.notificacion(nm)) {
            buscar();
            return false;  // la pestaña también actualiza el formato de la fecha
        }
        if (nm->idFrom == IDC_B_LISTA && nm->code == LVN_ITEMCHANGED) {
            const auto* nv = reinterpret_cast<NMLISTVIEW*>(nm);
            if ((nv->uNewState & LVIS_SELECTED) && !(nv->uOldState & LVIS_SELECTED)) verDetalle(static_cast<size_t>(nv->lParam));
            r = 0;
            return true;
        }
        return false;
    }

private:
    void cargarUsuarios() {
        // Nombres completos para mostrar ("Ana Cruz" en vez de "cajero1").
        nombres_.clear();
        std::vector<std::string> registrados;
        intentar(h_, [&] {
            for (const auto& u : repo().usuarios()) {
                if (!u.nombre.empty()) nombres_[u.usuario] = u.nombre;
                registrados.push_back(u.usuario);
            }
            for (const auto& u : repo().usuariosEnBitacora())
                if (std::find(registrados.begin(), registrados.end(), u) == registrados.end()) registrados.push_back(u);
        });
        const std::string elegido = usuarioElegido();
        SendDlgItemMessageW(h_, IDC_B_USUARIO, CB_RESETCONTENT, 0, 0);
        usuarios_ = registrados;
        comboAgregar(h_, IDC_B_USUARIO, "Todas las personas", 0);
        for (size_t i = 0; i < usuarios_.size(); ++i)
            comboAgregar(h_, IDC_B_USUARIO, nombreDe(usuarios_[i]), static_cast<LPARAM>(i + 1));
        LPARAM sel = 0;
        for (size_t i = 0; i < usuarios_.size(); ++i)
            if (usuarios_[i] == elegido) sel = static_cast<LPARAM>(i + 1);
        comboSeleccionar(h_, IDC_B_USUARIO, sel);
    }

    std::string usuarioElegido() const {
        const LPARAM i = comboDato(h_, IDC_B_USUARIO, 0);
        return (i >= 1 && static_cast<size_t>(i) <= usuarios_.size()) ? usuarios_[static_cast<size_t>(i - 1)] : std::string();
    }

    std::string nombreDe(const std::string& usuario) const {
        if (usuario.empty()) return "El programa";
        const auto it = nombres_.find(usuario);
        return it == nombres_.end() ? usuario : it->second;
    }

    void buscar() {
        const LPARAM t = comboDato(h_, IDC_B_TIPO, 0);
        const std::string tipo = (t >= 1 && static_cast<size_t>(t) <= std::size(TIPOS)) ? TIPOS[t - 1] : "";
        entradas_.clear();
        intentar(h_, [&] { entradas_ = repo().bitacora(periodo_.desde(), periodo_.hasta(), usuarioElegido(), tipo); });
        mostrar();
    }

    void mostrar() {
        HWND lista = GetDlgItem(h_, IDC_B_LISTA);
        SendMessageW(lista, WM_SETREDRAW, FALSE, 0);
        lvLimpiar(h_, IDC_B_LISTA);
        ListView_RemoveAllGroups(lista);
        limpiarDetalle();
        const std::string filtro = normalizarBusqueda(recortar(texto(h_, IDC_B_FILTRO)));
        // Un grupo por día, del más reciente al más antiguo (la consulta ya viene en ese orden).
        std::map<long, int> grupos;  // día -> id de grupo
        std::map<int, int> cuenta;
        std::map<int, Fecha> fechas;
        std::set<std::string> personas;
        int mostradas = 0;
        for (size_t i = 0; i < entradas_.size(); ++i) {
            const auto& e = entradas_[i];
            const std::string quien = nombreDe(e.usuario);
            if (!filtro.empty() &&
                normalizarBusqueda(e.accion + " " + e.detalle + " " + quien + " " + e.tipo + " " + e.equipo).find(filtro) ==
                    std::string::npos)
                continue;
            const long dia = e.fecha.numeroDia();
            auto g = grupos.find(dia);
            if (g == grupos.end()) {
                g = grupos.emplace(dia, static_cast<int>(grupos.size()) + 1).first;
                fechas[g->second] = e.fecha;
                LVGROUP lg{};
                lg.cbSize = sizeof lg;
                lg.mask = LVGF_HEADER | LVGF_GROUPID | LVGF_STATE;
                std::wstring titulo = W(tituloDia(e.fecha));
                lg.pszHeader = &titulo[0];
                lg.iGroupId = g->second;
                lg.stateMask = LVGS_COLLAPSIBLE;
                lg.state = LVGS_COLLAPSIBLE;
                ListView_InsertGroup(lista, -1, &lg);
            }
            const int fila = lvAgregar(h_, IDC_B_LISTA, {horaCorta(e.hora), quien, e.tipo, e.accion}, static_cast<LPARAM>(i));
            LVITEMW it{};
            it.mask = LVIF_GROUPID;
            it.iItem = fila;
            it.iGroupId = g->second;
            SendMessageW(lista, LVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&it));
            ++cuenta[g->second];
            personas.insert(quien);
            ++mostradas;
        }
        // El número de anotaciones de cada día, junto al título del grupo.
        for (const auto& d : grupos) {
            const int n = cuenta[d.second];
            std::wstring titulo = W(tituloDia(fechas[d.second]) + "   (" + std::to_string(n) + ")");
            LVGROUP lg{};
            lg.cbSize = sizeof lg;
            lg.mask = LVGF_HEADER;
            lg.pszHeader = &titulo[0];
            ListView_SetGroupInfo(lista, d.second, &lg);
        }
        SendMessageW(lista, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(lista, nullptr, TRUE);

        std::string resumen;
        if (mostradas == 0)
            resumen = entradas_.empty() ? "No hay nada anotado en estas fechas." : "Nada coincide con la búsqueda.";
        else
            resumen = std::to_string(mostradas) + (mostradas == 1 ? " anotación" : " anotaciones") + " de " +
                      std::to_string(personas.size()) + (personas.size() == 1 ? " persona" : " personas") + " en " +
                      std::to_string(grupos.size()) + (grupos.size() == 1 ? " día." : " días.");
        ponerTexto(h_, IDC_B_RESUMEN, resumen);
    }

    void limpiarDetalle() {
        ponerTexto(h_, IDC_B_DETALLE_LBL, "Detalle");
        ponerTexto(h_, IDC_B_DETALLE, "Elija una línea de la lista para ver todos sus datos.");
        colorTexto(IDC_B_DETALLE, tema::TEXTO_SUAVE);
        InvalidateRect(GetDlgItem(h_, IDC_B_DETALLE), nullptr, TRUE);
    }

    void verDetalle(size_t i) {
        if (i >= entradas_.size()) return;
        const auto& e = entradas_[i];
        std::string quien = nombreDe(e.usuario);
        if (!e.usuario.empty() && quien != e.usuario) quien += " (" + e.usuario + ")";
        ponerTexto(h_, IDC_B_DETALLE_LBL, e.tipo + ", " + nombreDia(e.fecha) + " " + e.fecha.texto() + " a las " + horaCorta(e.hora));
        std::string t = e.accion + "\n";
        if (!e.detalle.empty()) t += e.detalle + "\n";
        t += "Lo hizo " + quien + (e.equipo.empty() ? "" : " en la computadora " + e.equipo) + ".";
        ponerTexto(h_, IDC_B_DETALLE, t);
        colorTexto(IDC_B_DETALLE, tema::TEXTO);
        InvalidateRect(GetDlgItem(h_, IDC_B_DETALLE), nullptr, TRUE);
    }

    SelectorPeriodo periodo_;
    std::vector<EntradaBitacora> entradas_;
    std::vector<std::string> usuarios_;
    std::map<std::string, std::string> nombres_;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaBitacora() { return std::make_unique<PaginaBitacora>(); }

}  // namespace bu::win
