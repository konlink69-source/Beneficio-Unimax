// Pestaña "Resumen diario": cada día de compras es una carpeta en la lista, con lo comprado de
// café uva, pergamino húmedo y pergamino seco. Se pueden marcar varios días y se suman a la derecha.
// Si no hay ninguno marcado, se muestra el día seleccionado.
#include <algorithm>
#include <cstdio>

#include "core/Panel.h"
#include "win/App.h"
#include "win/Impresion.h"
#include "win/Paginas.h"
#include "win/Periodo.h"
#include "win/Sesion.h"
#include "win/Tema.h"
#include "win/resource.h"

#include <shellapi.h>

namespace bu::win {

namespace {

const char* const DIAS_SEMANA[7] = {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"};

std::string diaSemana(const Fecha& f) {
    const long n = f.numeroDia();  // 1970-01-01 fue jueves
    return DIAS_SEMANA[static_cast<size_t>(((n % 7) + 7 + 4) % 7)];
}

std::string qq(double libras) { return formatoDecimal(aQuintales(libras), 2) + " qq"; }

class PaginaResumen : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Resumen diario"; }

    void alIniciar() override {
        controlEstirable_ = IDC_RD_LISTA;
        periodo_.configurar(h_, IDC_RD_PERIODO, IDC_RD_DESDE, IDC_RD_A, IDC_RD_HASTA, PERIODO_COSECHA);
        lvConfigurar(h_, IDC_RD_LISTA,
                     {{L"Día", 120},
                      {L"Uva", 62, true},
                      {L"Perg. húmedo", 58, true},
                      {L"Perg. seco", 54, true},
                      {L"Total", 66, true}});
        HWND lv = GetDlgItem(h_, IDC_RD_LISTA);
        ListView_SetExtendedListViewStyleEx(lv, LVS_EX_CHECKBOXES, LVS_EX_CHECKBOXES);
        // Ícono de carpeta de Windows para cada día.
        SHFILEINFOW sfi{};
        iconos_ = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
            L"carpeta", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof sfi,
            SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON));
        if (iconos_) {
            ListView_SetImageList(lv, iconos_, LVSIL_SMALL);
            iconoCarpeta_ = sfi.iIcon;
        }
        for (int id : {IDC_RD_UVA, IDC_RD_HUM, IDC_RD_SECO, IDC_RD_PERG})
            ponerFuente(h_, id, fuente(tamanoLetra() * 1.15, true));
        ponerFuente(h_, IDC_RD_TOTAL, fuente(tamanoLetra() * 1.3, true));
        ponerFuente(h_, IDC_RD_TITULO, fuenteNegrita());
        colorTexto(IDC_RD_UVA, tema::VINO);
        colorTexto(IDC_RD_HUM, tema::CAFE_CLARO);
        colorTexto(IDC_RD_SECO, tema::CAFE);
        colorTexto(IDC_RD_PERG, tema::CAFE);
        colorTexto(IDC_RD_TOTAL, tema::VERDE);
        for (int id : {IDC_RD_UVA_L, IDC_RD_HUM_L, IDC_RD_SECO_L, IDC_RD_PERG_L, IDC_RD_COMPR})
            colorTexto(id, tema::TEXTO_SUAVE);
    }

    void alMostrar() override {
        periodo_.actualizar();
        listar();
    }

    bool alComando(int id, int codigo) override {
        if (periodo_.comando(id, codigo)) {
            listar();
            return true;
        }
        switch (id) {
            case IDC_RD_TODOS:
                marcarTodos(true);
                return true;
            case IDC_RD_NINGUNO:
                marcarTodos(false);
                return true;
            case IDC_RD_INFORME:
                verInforme();
                return true;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& resultado) override {
        if (periodo_.notificacion(nm)) {
            listar();
            return true;
        }
        if (nm->idFrom != IDC_RD_LISTA) return false;
        if (nm->code == LVN_ITEMCHANGED) {
            if (!llenando_) mostrarSuma();
            return true;
        }
        if (nm->code == NM_DBLCLK) {
            verInforme();
            return true;
        }
        (void)resultado;
        return false;
    }

private:
    SelectorPeriodo periodo_;
    std::vector<ResumenDia> dias_;  // del más reciente al más antiguo
    HIMAGELIST iconos_ = nullptr;
    int iconoCarpeta_ = 0;
    bool llenando_ = false;

    void listar() {
        intentar(h_, [&] {
            const Fecha desde = periodo_.desde(), hasta = periodo_.hasta();
            dias_ = resumirPorDia(repo().detalleCompras(desde, hasta));
            // Cada día es un ingreso nuevo: hoy siempre aparece, aunque todavía no haya compras.
            const Fecha hoy = Fecha::hoy();
            if (hoy >= desde && hoy <= hasta &&
                std::none_of(dias_.begin(), dias_.end(), [&](const ResumenDia& d) { return d.fecha == hoy; })) {
                ResumenDia vacio;
                vacio.fecha = hoy;
                dias_.push_back(vacio);
            }
            std::sort(dias_.begin(), dias_.end(), [](const ResumenDia& a, const ResumenDia& b) { return a.fecha > b.fecha; });
        });
        llenando_ = true;
        HWND lv = GetDlgItem(h_, IDC_RD_LISTA);
        lvLimpiar(h_, IDC_RD_LISTA);
        const Fecha hoy = Fecha::hoy();
        for (size_t i = 0; i < dias_.size(); ++i) {
            const ResumenDia& d = dias_[i];
            std::string nombre = d.fecha.texto() + "  " + diaSemana(d.fecha);
            if (d.fecha == hoy) nombre += " (hoy)";
            const Centavos total = d.monto[CAFE_UVA] + d.monto[CAFE_HUMEDO] + d.monto[CAFE_SECO];
            const int fila = lvAgregar(h_, IDC_RD_LISTA,
                                       {nombre, formatoLibras(d.libras[CAFE_UVA]), qq(d.libras[CAFE_HUMEDO]),
                                        qq(d.libras[CAFE_SECO]), formatoLempiras(total)},
                                       static_cast<LPARAM>(i));
            if (iconos_) {
                LVITEMW it{};
                it.mask = LVIF_IMAGE;
                it.iItem = fila;
                it.iImage = iconoCarpeta_;
                ListView_SetItem(lv, &it);
            }
        }
        if (!dias_.empty()) lvSeleccionar(h_, IDC_RD_LISTA, 0);
        llenando_ = false;
        mostrarSuma();
    }

    void marcarTodos(bool si) {
        llenando_ = true;
        HWND lv = GetDlgItem(h_, IDC_RD_LISTA);
        for (int i = 0; i < ListView_GetItemCount(lv); ++i) ListView_SetCheckState(lv, i, si ? TRUE : FALSE);
        llenando_ = false;
        mostrarSuma();
    }

    // Días marcados; si no hay, el seleccionado.
    std::vector<ResumenDia> elegidos(bool& marcados) const {
        std::vector<ResumenDia> r;
        HWND lv = GetDlgItem(h_, IDC_RD_LISTA);
        for (int i = 0; i < ListView_GetItemCount(lv); ++i)
            if (ListView_GetCheckState(lv, i)) r.push_back(dias_[static_cast<size_t>(lvDato(h_, IDC_RD_LISTA, i))]);
        marcados = !r.empty();
        if (!marcados) {
            const int fila = lvSeleccion(h_, IDC_RD_LISTA);
            if (fila >= 0) r.push_back(dias_[static_cast<size_t>(lvDato(h_, IDC_RD_LISTA, fila))]);
        }
        return r;
    }

    void mostrarSuma() {
        bool marcados = false;
        const std::vector<ResumenDia> sel = elegidos(marcados);
        const ResumenDia s = sumarResumenes(sel);
        std::string titulo;
        if (sel.empty())
            titulo = "No hay días en este período.";
        else if (!marcados)
            titulo = "Día " + sel[0].fecha.texto() + " (" + diaSemana(sel[0].fecha) + ")";
        else if (sel.size() == 1)
            titulo = "1 día marcado: " + sel[0].fecha.texto();
        else
            titulo = std::to_string(sel.size()) + " días marcados: del " + sel.back().fecha.texto() + " al " +
                     sel.front().fecha.texto();
        ponerTexto(h_, IDC_RD_TITULO, titulo);
        ponerTexto(h_, IDC_RD_UVA, formatoLibras(s.libras[CAFE_UVA]) + "  (" + qq(s.libras[CAFE_UVA]) + ")");
        ponerTexto(h_, IDC_RD_UVA_L, formatoLempiras(s.monto[CAFE_UVA]));
        ponerTexto(h_, IDC_RD_HUM, qq(s.libras[CAFE_HUMEDO]));
        ponerTexto(h_, IDC_RD_HUM_L, formatoLempiras(s.monto[CAFE_HUMEDO]));
        ponerTexto(h_, IDC_RD_SECO, qq(s.libras[CAFE_SECO]));
        ponerTexto(h_, IDC_RD_SECO_L, formatoLempiras(s.monto[CAFE_SECO]));
        ponerTexto(h_, IDC_RD_PERG, qq(s.librasPergamino()));
        ponerTexto(h_, IDC_RD_PERG_L, formatoLempiras(s.monto[CAFE_HUMEDO] + s.monto[CAFE_SECO]));
        ponerTexto(h_, IDC_RD_TOTAL, formatoLempiras(s.monto[CAFE_UVA] + s.monto[CAFE_HUMEDO] + s.monto[CAFE_SECO]));
        ponerTexto(h_, IDC_RD_COMPR, "Comprobantes: " + std::to_string(s.comprobantesUva) + " de uva y " +
                                         std::to_string(s.comprobantesPergamino) + " de pergamino");
        EnableWindow(GetDlgItem(h_, IDC_RD_INFORME), lvSeleccion(h_, IDC_RD_LISTA) >= 0);
    }

    void verInforme() {
        const int fila = lvSeleccion(h_, IDC_RD_LISTA);
        if (fila < 0) {
            mostrarAviso(h_, "Seleccione un día de la lista.");
            return;
        }
        verInformeDia(h_, dias_[static_cast<size_t>(lvDato(h_, IDC_RD_LISTA, fila))].fecha);
    }
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaResumen() { return std::make_unique<PaginaResumen>(); }

}  // namespace bu::win
