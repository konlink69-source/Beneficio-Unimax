// Pestaña "Ventas": venta de café a exportadoras u otros compradores.
#include <algorithm>
#include <cstdio>

#include "core/Texto.h"
#include "win/App.h"
#include "win/Buscador.h"
#include "win/Dialogos.h"
#include "win/Impresion.h"
#include "win/Periodo.h"
#include "win/Paginas.h"
#include "win/Sesion.h"
#include "win/resource.h"

namespace bu::win {

namespace {

class PaginaVentas : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Ventas"; }

    void alIniciar() override {
        controlEstirable_ = IDC_V_LISTA;
        comprador_.configurar(
            h_, IDC_V_BUSCA, IDC_V_CLI_NOMBRE, IDC_V_CLI_DATOS, IDC_V_CLI_DEUDA, IDC_V_CLI_CAMBIAR,
            [this](int id, COLORREF c) { colorTexto(id, c); }, [this] { enfocar(h_, IDC_V_CANTIDAD); }, CLIENTE_COMPRADOR);
        for (int id : {IDC_V_FECHA, IDC_V_VENCE}) configurarFecha(h_, id);
        periodo_.configurar(h_, IDC_V_PERIODO, IDC_V_DESDE, IDC_V_LBL_A, IDC_V_HASTA, PERIODO_MES);
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) comboAgregar(h_, IDC_V_TIPO, nombreTipoCafe(t), t);
        comboAgregar(h_, IDC_V_UNIDAD, "Libras", static_cast<LPARAM>(Unidad::Libras));
        comboAgregar(h_, IDC_V_UNIDAD, "Quintales", static_cast<LPARAM>(Unidad::Quintales));
        lvConfigurar(h_, IDC_V_LISTA,
                     {{L"No.", 34},
                      {L"Fecha", 56},
                      {L"Comprador", 150},
                      {L"Tipo", 80},
                      {L"Peso", 112, true},
                      {L"Total", 80, true},
                      {L"Por cobrar", 76, true}});
        ponerFuente(h_, IDC_V_TOTAL, fuenteNegrita());
        ponerFuente(h_, IDC_V_NUMERO, fuenteNegrita());
        colorTexto(IDC_V_TOTAL, COLOR_CAFE);
        limpiar();
    }

    void alMostrar() override {
        comprador_.recargar();
        periodo_.actualizar();
        ponerTexto(h_, IDC_V_NUMERO, std::to_string(repo().siguienteNumeroVenta()));
        listar();
    }

    bool alComando(int id, int codigo) override {
        if (comprador_.comando(id, codigo)) return true;
        if (periodo_.comando(id, codigo)) {
            listar();
            return true;
        }
        switch (id) {
            case IDC_V_CANTIDAD:
            case IDC_V_PRECIO:
                if (codigo == EN_CHANGE) actualizarTotal();
                return true;
            case IDC_V_UNIDAD:
                if (codigo == CBN_SELCHANGE) actualizarTotal();
                return true;
            case IDC_V_TIPO:
                if (codigo == CBN_SELCHANGE) {
                    ponerUnidad();
                    actualizarTotal();
                }
                return true;
            case IDC_V_RECIBIDO:
                if (codigo == EN_CHANGE && !actualizando_) recibidoEditado_ = true;
                return true;
            case IDC_V_GUARDAR:
                guardar();
                return true;
            case IDC_V_LIMPIAR:
                limpiar();
                return true;
            case IDC_V_ANULAR:
                anular();
                return true;
            case IDC_V_RECIBO:
                verRecibo();
                return true;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (periodo_.notificacion(nm)) {
            listar();
            r = 0;
            return true;
        }
        if (nm->idFrom == IDC_V_LISTA && nm->code == NM_DBLCLK) {
            verRecibo();
            return true;
        }
        if (nm->idFrom == IDC_V_LISTA) return colorearFilas(nm, colores_, r);
        return false;
    }

    void alAceptar() override {
        if (comprador_.tieneFoco()) {
            comprador_.alPresionarEnter();
            return;
        }
        guardar();
    }

private:
    int tipoActual() const { return static_cast<int>(comboDato(h_, IDC_V_TIPO, CAFE_SECO)); }

    // El peso se escribe siempre en libras; el precio por libra (uva) o por quintal (pergamino).
    void ponerUnidad() {
        const int t = tipoActual();
        comboSeleccionar(h_, IDC_V_UNIDAD, static_cast<LPARAM>(Unidad::Libras));
        habilitar(h_, IDC_V_UNIDAD, false);
        ponerTexto(h_, IDC_V_LBL_PRECIO, std::string("Precio/") + abrevUnidad(t) + " (L):");
    }

    // Precio escrito, pasado a precio por libra (así se guarda).
    std::optional<double> precioLibraActual() const {
        const auto p = leerDecimal(h_, IDC_V_PRECIO);
        if (!p) return std::nullopt;
        return redondear(precioPorLibra(tipoActual(), *p), 4);
    }

    Centavos totalActual() const {
        const auto cantidad = leerDecimal(h_, IDC_V_CANTIDAD);
        const auto precio = precioLibraActual();
        if (!cantidad || !precio || *cantidad <= 0 || *precio <= 0) return 0;
        const double libras = *cantidad;  // en libras
        return calcularSubtotal(redondear(libras, 2), *precio);
    }

    void actualizarTotal() {
        const Centavos t = totalActual();
        const auto cantidad = leerDecimal(h_, IDC_V_CANTIDAD);
        std::string total = t > 0 ? formatoLempiras(t) : std::string();
        if (t > 0 && cantidad && usaQuintales(tipoActual())) total += "  (" + textoPeso(tipoActual(), *cantidad) + ")";
        ponerTexto(h_, IDC_V_TOTAL, total);
        if (!recibidoEditado_) {
            actualizando_ = true;
            ponerTexto(h_, IDC_V_RECIBIDO, t > 0 ? formatoMonto(t) : std::string());
            actualizando_ = false;
        }
    }

    void limpiar() {
        comprador_.limpiar();
        ponerFecha(h_, IDC_V_FECHA, Fecha::hoy());
        ponerFechaOpc(h_, IDC_V_VENCE, std::nullopt);
        comboSeleccionar(h_, IDC_V_TIPO, CAFE_SECO);
        ponerUnidad();
        for (int id : {IDC_V_CANTIDAD, IDC_V_PRECIO, IDC_V_RECIBIDO, IDC_V_OBS}) ponerTexto(h_, id, "");
        recibidoEditado_ = false;
        actualizarTotal();
        enfocar(h_, IDC_V_BUSCA);
    }

    void listar() {
        ventas_ = repo().ventas(periodo_.desde(), periodo_.hasta());
        lvLimpiar(h_, IDC_V_LISTA);
        colores_.clear();
        double qq = 0, lb = 0;  // pergamino en quintales, uva en libras
        Centavos total = 0, recibido = 0;
        int n = 0;
        for (const auto& v : ventas_) {
            lvAgregar(h_, IDC_V_LISTA,
                      {std::to_string(v.numero), v.fecha.texto(), v.clienteNombre, nombreTipoCafe(v.tipoCafe),
                       textoLibrasYQuintales(v.tipoCafe, v.libras), formatoLempiras(v.total),
                       v.anulada ? "Anulada" : (v.saldo > 0 ? formatoLempiras(v.saldo) : "Cobrado")},
                      v.id);
            if (v.anulada) {
                colores_[v.id] = COLOR_GRIS;
                continue;
            }
            ++n;
            (usaQuintales(v.tipoCafe) ? qq : lb) += v.libras;
            total += v.total;
            recibido += v.recibido;
        }
        ponerTexto(h_, IDC_V_RESUMEN,
                   std::to_string(n) + " ventas" + (qq > 0 ? " · pergamino " + textoPeso(CAFE_SECO, qq) : std::string()) +
                       (lb > 0 ? " · uva " + textoPeso(CAFE_UVA, lb) : std::string()) + " · " + formatoLempiras(total) +
                       " · cobrado " + formatoLempiras(recibido));
    }

    void guardar() {
        const auto cantidad = leerDecimal(h_, IDC_V_CANTIDAD);
        const auto precio = precioLibraActual();
        if (!cantidad || *cantidad <= 0) {
            mostrarAviso(h_, "Escriba el peso vendido, en libras.");
            enfocar(h_, IDC_V_CANTIDAD);
            return;
        }
        if (!precio || *precio <= 0) {
            mostrarAviso(h_, std::string("Escriba el precio por ") + nombreUnidad(tipoActual()) + ".");
            enfocar(h_, IDC_V_PRECIO);
            return;
        }
        const auto recibido = vacio(h_, IDC_V_RECIBIDO) ? std::optional<Centavos>(0) : leerMonto(h_, IDC_V_RECIBIDO);
        if (!recibido) {
            mostrarAviso(h_, "El monto recibido no es válido.");
            enfocar(h_, IDC_V_RECIBIDO);
            return;
        }
        if (!comprador_.cliente()) {
            mostrarAviso(h_, "Busque y elija el comprador (escriba su nombre, DNI o RTN en el buscador).");
            enfocar(h_, IDC_V_BUSCA);
            return;
        }
        const Cliente c = *comprador_.cliente();
        Venta v;
        v.clienteId = c.id;
        v.fecha = leerFecha(h_, IDC_V_FECHA);
        v.tipoCafe = static_cast<int>(comboDato(h_, IDC_V_TIPO, CAFE_SECO));
        v.libras = redondear(*cantidad, 2);  // en libras
        v.precioLibra = *precio;
        v.recibido = *recibido;
        v.vencimientoSaldo = leerFechaOpc(h_, IDC_V_VENCE);
        v.observaciones = texto(h_, IDC_V_OBS);
        const Centavos total = calcularSubtotal(redondear(v.libras, 2), redondear(v.precioLibra, 4));
        std::string pregunta = "¿Registrar la venta?\n\nComprador: " + c.nombre + "\n" + nombreTipoCafe(v.tipoCafe) + ": " +
                               textoLibrasYQuintales(v.tipoCafe, v.libras) + " a " + textoPrecio(v.tipoCafe, v.precioLibra) +
                               "\nTotal: " + formatoLempiras(total) + "\nRecibido ahora: " + formatoLempiras(v.recibido);
        if (total - v.recibido > 0) pregunta += "\nQueda por cobrar: " + formatoLempiras(total - v.recibido);
        // Aviso si se vende más de lo que hay en bodega (puede ser café que no se registró como compra).
        try {
            const double hay = repo().inventario(v.fecha).existencia(v.tipoCafe);
            if (v.libras > hay + 0.005)
                pregunta += "\n\n¡Atención! En bodega solo hay " + textoPeso(v.tipoCafe, std::max(0.0, hay)) + " de " +
                            nombreTipoCafe(v.tipoCafe) +
                            " según las compras registradas.";
        } catch (...) {
        }
        if (!confirmar(h_, pregunta)) return;
        if (!intentar(h_, [&] { repo().registrarVenta(v); })) return;
        const bool verlo = confirmar(h_, "Venta No. " + std::to_string(v.numero) +
                                             " registrada.\n\n¿Ver el recibo para imprimirlo y dárselo al comprador?");
        limpiar();
        alMostrar();
        if (verlo) verReciboVenta(h_, v);
    }

    void verRecibo() {
        const long id = static_cast<long>(lvDatoSeleccionado(h_, IDC_V_LISTA, 0));
        for (const auto& v : ventas_)
            if (v.id == id) return verReciboVenta(h_, v);
        mostrarAviso(h_, "Seleccione una venta de la lista.");
    }

    void anular() {
        const long id = static_cast<long>(lvDatoSeleccionado(h_, IDC_V_LISTA, 0));
        if (!id) {
            mostrarAviso(h_, "Seleccione una venta de la lista.");
            return;
        }
        for (const auto& v : ventas_) {
            if (v.id != id) continue;
            if (v.anulada) {
                mostrarInfo(h_, "Esa venta ya está anulada.");
                return;
            }
            std::string aviso = "¿Anular la venta No. " + std::to_string(v.numero) + " a " + v.clienteNombre + "?";
            if (v.recibido > 0)
                aviso += "\n\nSe registrará en la caja de HOY una salida de " + formatoLempiras(v.recibido) +
                         " (devolución de lo cobrado).";
            if (!confirmar(h_, aviso)) return;
            if (!autorizar(h_, "anular una venta")) return;
            const auto motivo = pedirTexto(h_, "Anular venta", "Escriba el motivo de la anulación:");
            if (!motivo) return;
            if (intentar(h_, [&] { repo().anularVenta(id, *motivo, Fecha::hoy()); })) {
                listar();
                App::instancia().avisarCajaBaja(h_);
            }
            return;
        }
    }

    BuscadorCliente comprador_;
    SelectorPeriodo periodo_;
    std::vector<Venta> ventas_;
    std::map<LPARAM, COLORREF> colores_;
    bool recibidoEditado_ = false;
    bool actualizando_ = false;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaVentas() { return std::make_unique<PaginaVentas>(); }

}  // namespace bu::win
