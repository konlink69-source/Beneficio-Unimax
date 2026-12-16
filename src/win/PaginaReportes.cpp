// Pestaña "Reportes": documentos de Excel por período.
#include <algorithm>

#include "core/Documentos.h"
#include "win/App.h"
#include "win/Dialogos.h"
#include "win/Excel.h"
#include "win/Impresion.h"
#include "win/Paginas.h"
#include "win/Periodo.h"
#include "win/resource.h"

namespace bu::win {

namespace {

class PaginaReportes : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Reportes"; }

    void alIniciar() override {
        periodo_.configurar(h_, IDC_R_PERIODO, IDC_R_DESDE, IDC_R_LBL_A, IDC_R_HASTA, PERIODO_MES);
        comboAgregar(h_, IDC_R_CUENTA, "Uva y pergamino", 0);
        comboAgregar(h_, IDC_R_CUENTA, "Solo uva", CATEGORIA_UVA);
        comboAgregar(h_, IDC_R_CUENTA, "Solo pergamino", CATEGORIA_PERGAMINO);
        comboSeleccionar(h_, IDC_R_CUENTA, 0);
        comboAgregar(h_, IDC_R_CAJA_SEL, nombreCortoCaja(CAJA_CAFE), CAJA_CAFE);
        comboAgregar(h_, IDC_R_CAJA_SEL, nombreCortoCaja(CAJA_OPERACIONES), CAJA_OPERACIONES);
        comboAgregar(h_, IDC_R_CAJA_SEL, "Las dos", 0);
        comboSeleccionar(h_, IDC_R_CAJA_SEL, CAJA_CAFE);
        comboAgregar(h_, IDC_R_TIPO_MOV, "Todos", 0);
        comboAgregar(h_, IDC_R_TIPO_MOV, "Entradas", static_cast<LPARAM>(TipoMovimiento::Ingreso));
        comboAgregar(h_, IDC_R_TIPO_MOV, "Salidas", static_cast<LPARAM>(TipoMovimiento::Egreso));
        comboSeleccionar(h_, IDC_R_TIPO_MOV, 0);
        origenes_ = {"", "COMPRA", "ABONO", "PRESTAMO", "PAGO_TRABAJADOR", "ANTICIPO", "TRASPASO", "MANUAL", "ANULACION", "VENTA"};
        for (size_t i = 0; i < origenes_.size(); ++i)
            comboAgregar(h_, IDC_R_ORIGEN, i == 0 ? std::string("Todos") : nombreOrigenMovimiento(origenes_[i]),
                         static_cast<LPARAM>(i));
        comboSeleccionar(h_, IDC_R_ORIGEN, 0);
        ponerTexto(h_, IDC_R_INFO, "Los documentos se guardan en:\n" + U(App::instancia().rutas().documentos));
        colorTexto(IDC_R_INFO, COLOR_GRIS);
    }

    void alMostrar() override { periodo_.actualizar(); }

    bool alComando(int id, int codigo) override {
        if (periodo_.comando(id, codigo)) return true;
        const Fecha desde = periodo_.desde();
        const Fecha hasta = periodo_.hasta();
        const int cuenta = static_cast<int>(comboDato(h_, IDC_R_CUENTA, 0));
        const bool necesitaPeriodo = id == IDC_R_COMPRAS || id == IDC_R_VENTAS || id == IDC_R_CAJA || id == IDC_R_MOVS;
        const int cajaSel = static_cast<int>(comboDato(h_, IDC_R_CAJA_SEL, CAJA_CAFE));
        // Los reportes de una sola caja (por día y cierre) usan la de café si se eligió "Las dos".
        const int caja = cajaSel == CAJA_OPERACIONES ? CAJA_OPERACIONES : CAJA_CAFE;
        if ((id == IDC_R_CAJA || id == IDC_R_CIERRE) && cajaSel == 0) {
            mostrarAviso(h_, "Este reporte es de una sola caja. Elija la caja arriba (Compra de café u Operaciones).");
            return true;
        }
        if (necesitaPeriodo && hasta < desde) {
            mostrarAviso(h_, "La fecha \"Hasta\" no puede ser anterior a \"Desde\".");
            return true;
        }
        Documento doc;
        bool generar = false;
        switch (id) {
            case IDC_R_COMPRAS:
                generar = intentar(h_, [&] {
                    doc = docReporteCompras(repo().empresa(), desde, hasta, repo().facturas(desde, hasta),
                                            repo().detalleCompras(desde, hasta), cuenta);
                });
                break;
            case IDC_R_VENTAS:
                generar = intentar(h_, [&] { doc = docReporteVentas(repo().empresa(), desde, hasta, repo().ventas(desde, hasta)); });
                break;
            case IDC_R_CAJA:
                generar = intentar(h_, [&] {
                    doc = docReporteCaja(repo().empresa(), desde, hasta, repo().cierres(desde, hasta, caja), caja);
                });
                break;
            case IDC_R_CIERRE:
                generar = intentar(h_, [&] {
                    doc = docCierreCaja(repo().empresa(), repo().resumenCaja(hasta, caja), repo().movimientos(hasta, caja));
                });
                break;
            case IDC_R_MOVS:
                generar = intentar(h_, [&] { doc = reporteMovimientos(desde, hasta, cajaSel, cuenta); });
                break;
            case IDC_R_DEUDAS:
                generar = intentar(h_, [&] {
                    FiltroDeudas fd;
                    fd.categoria = cuenta;
                    doc = docDeudasPendientes(repo().empresa(), repo().deudas(fd), Fecha::hoy(), cuenta);
                });
                break;
            case IDC_R_ESTADO:
                if (const auto c = seleccionarCliente(h_)) generarEstadoCuenta(h_, c->id);
                return true;
            case IDC_R_INFORME:
                verInformeDia(h_, hasta);
                return true;
            case IDC_R_INVENTARIO:
                verInventario(h_, hasta);
                return true;
            case IDC_R_GENERAL:
                generarReporteGeneral(h_, hasta);
                return true;
            case IDC_R_CARPETA:
                abrirCarpeta(App::instancia().rutas().documentos);
                return true;
            default:
                return false;
        }
        if (generar) generarYMostrar(h_, doc);
        return true;
    }

private:
    // Movimientos de una o de las dos cajas, filtrados por tipo, origen y cuenta.
    Documento reporteMovimientos(const Fecha& desde, const Fecha& hasta, int caja, int cuenta) {
        const long tipo = static_cast<long>(comboDato(h_, IDC_R_TIPO_MOV, 0));
        const size_t o = static_cast<size_t>(comboDato(h_, IDC_R_ORIGEN, 0));
        const std::string origen = o < origenes_.size() ? origenes_[o] : std::string();
        std::vector<MovimientoCaja> lista;
        for (int k : {CAJA_CAFE, CAJA_OPERACIONES}) {
            if (caja && k != caja) continue;
            for (auto& m : repo().movimientosEntre(desde, hasta, k)) {
                if (tipo && static_cast<long>(m.tipo) != tipo) continue;
                if (!origen.empty() && m.origen != origen) continue;
                if (cuenta && m.categoria != cuenta) continue;
                lista.push_back(std::move(m));
            }
        }
        std::stable_sort(lista.begin(), lista.end(), [](const MovimientoCaja& a, const MovimientoCaja& b) {
            if (a.fecha != b.fecha) return a.fecha < b.fecha;
            return a.hora < b.hora;
        });
        std::string filtro = tipo == static_cast<long>(TipoMovimiento::Ingreso)  ? "Solo entradas"
                             : tipo == static_cast<long>(TipoMovimiento::Egreso) ? "Solo salidas"
                                                                                  : "Entradas y salidas";
        if (!origen.empty()) filtro += " · origen: " + nombreOrigenMovimiento(origen);
        if (cuenta) filtro += std::string(" · cuenta: ") + nombreCuenta(cuenta);
        return docReporteMovimientos(repo().empresa(), desde, hasta, caja, filtro, lista);
    }

    SelectorPeriodo periodo_;
    std::vector<std::string> origenes_;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaReportes() { return std::make_unique<PaginaReportes>(); }

}  // namespace bu::win
