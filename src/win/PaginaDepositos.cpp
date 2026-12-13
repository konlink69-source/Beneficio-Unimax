// Pestaña "Depósitos": el productor deja su café en el beneficio (sin cobrarle nada) y lo
// vende después, cuando el precio le convenga. Al vender (todo o una parte) se hace una
// factura de compra normal (U- o P-) con el precio de ese día.
#include "core/Texto.h"
#include "win/App.h"
#include "win/Buscador.h"
#include "win/Dialogos.h"
#include "win/Impresion.h"
#include "win/Paginas.h"
#include "win/Sesion.h"
#include "win/Tema.h"
#include "win/resource.h"

namespace bu::win {

namespace {

// Peso en la unidad del café: pergamino en quintales, uva en libras.
std::string pesoTexto(int tipoCafe, double libras) {
    return textoPeso(tipoCafe, libras);
}

// ================================================================ Venta del café en depósito
class DlgLiquidar : public DialogoModal {
public:
    explicit DlgLiquidar(long depositoId) : depositoId_(depositoId) {}
    long facturaId() const { return facturaId_; }

protected:
    void alIniciar() override {
        for (int id : {IDC_LQ_FECHA, IDC_LQ_VENCE}) configurarFecha(h_, id);
        SendDlgItemMessageW(h_, IDC_LQ_OBS, EM_LIMITTEXT, 200, 0);  // la factura le agrega "Venta de café en depósito D-..."
        ponerFecha(h_, IDC_LQ_FECHA, Fecha::hoy());
        ponerFechaOpc(h_, IDC_LQ_VENCE, std::nullopt);
        comboAgregar(h_, IDC_LQ_UNIDAD, "Libras", static_cast<LPARAM>(Unidad::Libras));
        comboAgregar(h_, IDC_LQ_UNIDAD, "Quintales", static_cast<LPARAM>(Unidad::Quintales));
        ponerFuente(h_, IDC_LQ_TOTAL, fuenteNegrita());
        ponerFuente(h_, IDC_LQ_INFO, fuenteNegrita());
        colorTexto(IDC_LQ_TOTAL, COLOR_CAFE);
        colorTexto(IDC_LQ_PRECIO_INFO, COLOR_GRIS);
        if (!intentar(h_, [&] {
                const auto d = repo().depositoPorId(depositoId_);
                if (!d) throw ErrorNegocio("El depósito no existe.");
                d_ = *d;
            })) {
            EndDialog(h_, IDCANCEL);
            return;
        }
        std::string info = "Depósito " + d_.numeroTexto() + " del " + d_.fecha.texto() + " · " + d_.clienteNombre + "\n" +
                           nombreTipoCafe(d_.tipoCafe) + ": recibido " + pesoTexto(d_.tipoCafe, d_.libras);
        if (d_.librasVendidas > 0) info += ", ya vendido " + pesoTexto(d_.tipoCafe, d_.librasVendidas);
        info += "\nQueda en depósito: " + pesoTexto(d_.tipoCafe, d_.librasPendientes());
        ponerTexto(h_, IDC_LQ_INFO, info);
        // Pergamino en quintales (peso y precio), uva en libras.
        comboSeleccionar(h_, IDC_LQ_UNIDAD, static_cast<LPARAM>(unidadDe(d_.tipoCafe)));
        habilitar(h_, IDC_LQ_UNIDAD, false);
        unidadAnterior_ = unidadDe(d_.tipoCafe);
        ponerTexto(h_, IDC_LQ_LBL_PRECIO, std::string("Precio por ") + nombreUnidad(d_.tipoCafe) + " (L):");
        ponerTexto(h_, IDC_LQ_CANTIDAD, numeroPeso(d_.tipoCafe, d_.librasPendientes()));
        // Descuento del peso (solo pergamino), el de Configuración; se puede cambiar.
        if (llevaDescuento(d_.tipoCafe)) {
            ponerTexto(h_, IDC_LQ_DESCUENTO, formatoDecimal(repo().descuentoPredeterminado(d_.tipoCafe), 2));
        } else {
            habilitar(h_, IDC_LQ_DESCUENTO, false);
            ponerTexto(h_, IDC_LQ_DESC_INFO, "La uva no lleva descuento.");
        }
        colorTexto(IDC_LQ_DESC_INFO, COLOR_GRIS);
        ponerPrecioDelDia();
        actualizar();
        enfocar(h_, IDC_LQ_PRECIO);
    }

    bool alComando(int id, int codigo) override {
        switch (id) {
            case IDC_LQ_CANTIDAD:
            case IDC_LQ_PRECIO:
            case IDC_LQ_DESCUENTO:
                if (codigo == EN_CHANGE) actualizar();
                return true;
            case IDC_LQ_PAGADO:
                if (codigo == EN_CHANGE && !actualizando_) pagadoEditado_ = true;
                if (codigo == EN_CHANGE) actualizarCaja();
                return true;
            case IDC_LQ_UNIDAD:
                if (codigo == CBN_SELCHANGE) {
                    // Al cambiar la unidad se convierte el número escrito para que el peso siga igual.
                    const auto c = leerDecimal(h_, IDC_LQ_CANTIDAD);
                    const auto u = static_cast<Unidad>(comboDato(h_, IDC_LQ_UNIDAD, 0));
                    if (c && unidadAnterior_ != u) {
                        const double lb = aLibras(*c, unidadAnterior_);
                        ponerTexto(h_, IDC_LQ_CANTIDAD,
                                   formatoDecimal(u == Unidad::Quintales ? aQuintales(lb) : lb, u == Unidad::Quintales ? 4 : 2));
                    }
                    unidadAnterior_ = u;
                    actualizar();
                }
                return true;
            case IDC_LQ_TODO: {
                const auto u = static_cast<Unidad>(comboDato(h_, IDC_LQ_UNIDAD, 0));
                const double lb = d_.librasPendientes();
                (void)u;
                ponerTexto(h_, IDC_LQ_CANTIDAD, numeroPeso(d_.tipoCafe, lb));
                return true;
            }
            case IDC_LQ_FECHA:
                return false;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (nm->idFrom == IDC_LQ_FECHA && nm->code == DTN_DATETIMECHANGE) {
            ponerPrecioDelDia();
            actualizar();
            r = 0;
            return true;
        }
        return false;
    }

    bool alAceptar() override {
        const auto libras = librasActuales();
        const auto precio = precioLibraActual();
        if (!libras || *libras <= 0) {
            mostrarAviso(h_, "Escriba cuánto café del depósito vende.");
            enfocar(h_, IDC_LQ_CANTIDAD);
            return false;
        }
        if (*libras > d_.librasPendientes() + 0.001) {
            mostrarAviso(h_, "En el depósito solo quedan " + pesoTexto(d_.tipoCafe, d_.librasPendientes()) + ".");
            enfocar(h_, IDC_LQ_CANTIDAD);
            return false;
        }
        if (!precio || *precio <= 0) {
            mostrarAviso(h_, std::string("Escriba el precio por ") + nombreUnidad(d_.tipoCafe) + ".");
            enfocar(h_, IDC_LQ_PRECIO);
            return false;
        }
        const auto desc = descuentoActual();
        if (!desc) {
            mostrarAviso(h_, "El descuento debe ser un porcentaje de 0 a 99.99 (por ejemplo 52 o 45), o déjelo vacío.");
            enfocar(h_, IDC_LQ_DESCUENTO);
            return false;
        }
        const auto pagado = vacio(h_, IDC_LQ_PAGADO) ? std::optional<Centavos>(0) : leerMonto(h_, IDC_LQ_PAGADO);
        if (!pagado || *pagado < 0) {
            mostrarAviso(h_, "El monto que se le paga ahora no es válido.");
            enfocar(h_, IDC_LQ_PAGADO);
            return false;
        }
        const Centavos total = totalActual();
        if (*pagado > total) {
            mostrarAviso(h_, "Lo que se le paga ahora no puede ser mayor que el total (" + formatoLempiras(total) + ").");
            enfocar(h_, IDC_LQ_PAGADO);
            return false;
        }
        std::string pregunta = "¿Vender el café en depósito?\n\nProductor: " + d_.clienteNombre + "\n" +
                               nombreTipoCafe(d_.tipoCafe) + ": " + pesoTexto(d_.tipoCafe, *libras) +
                               (*desc > 0 ? " - " + formatoPorcentaje(*desc) + " = " + pesoTexto(d_.tipoCafe, librasPagadas()) : std::string()) +
                               " a " + textoPrecio(d_.tipoCafe, *precio) + "\nTotal: " + formatoLempiras(total) + "\nSe le paga ahora: " + formatoLempiras(*pagado);
        if (total - *pagado > 0) pregunta += "\nQueda debiéndole: " + formatoLempiras(total - *pagado);
        const double quedan = redondear(d_.librasPendientes() - *libras, 2);
        pregunta += quedan > 0 ? "\n\nSeguirán en depósito " + pesoTexto(d_.tipoCafe, quedan) + "."
                               : "\n\nCon esta venta el depósito queda vendido por completo.";
        if (!confirmar(h_, pregunta)) return false;
        return intentar(h_, [&] {
            facturaId_ = repo().liquidarDeposito(depositoId_, leerFecha(h_, IDC_LQ_FECHA), *libras, *precio,
                                                 *pagado, leerFechaOpc(h_, IDC_LQ_VENCE), texto(h_, IDC_LQ_OBS),
                                                 redondear(*desc, 2));
        });
    }

private:
    // Precio escrito (por quintal o por libra según el café), pasado a precio por libra.
    std::optional<double> precioLibraActual() const {
        const auto p = leerDecimal(h_, IDC_LQ_PRECIO);
        if (!p) return std::nullopt;
        return redondear(precioPorLibra(d_.tipoCafe, *p), 4);
    }

    std::optional<double> librasActuales() const {
        const auto c = leerDecimal(h_, IDC_LQ_CANTIDAD);
        if (!c) return std::nullopt;
        return redondear(aLibras(*c, static_cast<Unidad>(comboDato(h_, IDC_LQ_UNIDAD, 0))), 2);
    }

    // Descuento escrito (vacío = 0; la uva no lleva). nullopt si no es válido.
    std::optional<double> descuentoActual() const {
        if (!llevaDescuento(d_.tipoCafe) || vacio(h_, IDC_LQ_DESCUENTO)) return 0.0;
        const auto d = leerDecimal(h_, IDC_LQ_DESCUENTO);
        if (!d || *d < 0 || *d >= 100) return std::nullopt;
        return d;
    }

    // Libras que se pagan: las que vende menos el descuento.
    double librasPagadas() const {
        LineaFactura l;
        l.libras = librasActuales().value_or(0);
        l.descuento = redondear(descuentoActual().value_or(0), 2);
        return l.librasPagadas();
    }

    Centavos totalActual() const {
        const auto libras = librasActuales();
        const auto precio = precioLibraActual();
        if (!libras || !precio || !descuentoActual() || *libras <= 0 || *precio <= 0) return 0;
        return calcularSubtotal(librasPagadas(), *precio);
    }

    // Precio del día de la fecha elegida (o el último registrado) para el tipo de café del depósito.
    void ponerPrecioDelDia() {
        const Fecha f = leerFecha(h_, IDC_LQ_FECHA);
        PreciosDia p;
        intentar(h_, [&] {
            p = repo().preciosDelDia(f);
            if (!p.tiene(d_.tipoCafe)) p = repo().ultimosPrecios(f);
        });
        if (p.tiene(d_.tipoCafe)) {
            ponerTexto(h_, IDC_LQ_PRECIO, numeroPrecio(precioEnUnidad(d_.tipoCafe, p.precioLibra[d_.tipoCafe])));
            ponerTexto(h_, IDC_LQ_PRECIO_INFO, p.fecha == f ? "Precio del día " + f.texto() + " (puede cambiarlo)."
                                                            : "Último precio registrado: " + p.fecha.texto() + ".");
            colorTexto(IDC_LQ_PRECIO_INFO, p.fecha == f ? COLOR_GRIS : COLOR_NARANJA);
        } else {
            ponerTexto(h_, IDC_LQ_PRECIO_INFO, std::string("No hay precio registrado para ") + nombreTipoCafe(d_.tipoCafe) + ".");
            colorTexto(IDC_LQ_PRECIO_INFO, COLOR_ROJO);
        }
    }

    void actualizar() {
        const Centavos t = totalActual();
        const auto libras = librasActuales();
        std::string s;
        if (t > 0) {
            s = formatoLempiras(t);
            if (libras) s += "  por " + pesoTexto(d_.tipoCafe, librasPagadas());
        }
        ponerTexto(h_, IDC_LQ_TOTAL, s);
        if (llevaDescuento(d_.tipoCafe)) {
            const auto desc = descuentoActual();
            std::string di;
            if (!desc) di = "Escriba un % de 0 a 99.99.";
            else if (libras && *libras > 0)
                di = "Se descuentan " + pesoTexto(d_.tipoCafe, redondear(*libras - librasPagadas(), 2)) + "; se pagan " +
                     pesoTexto(d_.tipoCafe, librasPagadas()) + ".";
            ponerTexto(h_, IDC_LQ_DESC_INFO, di);
            colorTexto(IDC_LQ_DESC_INFO, desc ? COLOR_GRIS : COLOR_ROJO);
        }
        if (!pagadoEditado_) {
            actualizando_ = true;
            ponerTexto(h_, IDC_LQ_PAGADO, t > 0 ? formatoMonto(t) : std::string());
            actualizando_ = false;
        }
        actualizarCaja();
    }

    void actualizarCaja() {
        const auto pagado = leerMonto(h_, IDC_LQ_PAGADO);
        const Centavos t = totalActual();
        std::string s;
        if (pagado && *pagado > 0) {
            s = "Se pagará de la caja " + formatoLempiras(*pagado) + ". En caja hay " +
                formatoLempiras(App::instancia().saldoCaja()) + ".";
            colorTexto(IDC_LQ_CAJA, *pagado > App::instancia().saldoCaja() ? COLOR_ROJO : COLOR_GRIS);
        }
        if (pagado && t > *pagado) {
            if (!s.empty()) s += "\n";
            s += "Le quedan debiendo " + formatoLempiras(t - *pagado) + " (se anota en Deudas).";
        }
        ponerTexto(h_, IDC_LQ_CAJA, s);
    }

    long depositoId_;
    long facturaId_ = 0;
    Deposito d_;
    Unidad unidadAnterior_ = Unidad::Libras;
    bool pagadoEditado_ = false;
    bool actualizando_ = false;
};

// ================================================================ Pestaña
class PaginaDepositos : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Depósitos"; }

    void alIniciar() override {
        controlEstirable_ = IDC_DP_LISTA;
        productor_.configurar(
            h_, IDC_DP_BUSCA, IDC_DP_CLI_NOMBRE, IDC_DP_CLI_DATOS, IDC_DP_CLI_DEUDA, IDC_DP_CLI_CAMBIAR,
            [this](int id, COLORREF c) { colorTexto(id, c); }, [this] { enfocar(h_, IDC_DP_CANTIDAD); }, CLIENTE_PRODUCTOR);
        configurarFecha(h_, IDC_DP_FECHA);
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) comboAgregar(h_, IDC_DP_TIPO, nombreTipoCafe(t), t);
        comboAgregar(h_, IDC_DP_UNIDAD, "Libras", static_cast<LPARAM>(Unidad::Libras));
        comboAgregar(h_, IDC_DP_UNIDAD, "Quintales", static_cast<LPARAM>(Unidad::Quintales));
        comboAgregar(h_, IDC_DP_FILTRO, "Con café en depósito", 1);
        comboAgregar(h_, IDC_DP_FILTRO, "Todos los depósitos", 0);
        comboSeleccionar(h_, IDC_DP_FILTRO, 1);
        lvConfigurar(h_, IDC_DP_LISTA,
                     {{L"No.", 52},
                      {L"Fecha", 56},
                      {L"Productor", 140},
                      {L"Tipo", 84},
                      {L"Recibido", 76, true},
                      {L"Vendido", 76, true},
                      {L"Queda", 76, true}});
        ponerFuente(h_, IDC_DP_NUMERO, fuenteNegrita());
        colorTexto(IDC_DP_PESO_INFO, tema::CAFE_CLARO);
        textoGuia(h_, IDC_DP_BUSCA, L"Buscar productor por nombre o DNI");
        textoGuia(h_, IDC_DP_SACOS, L"0");
        textoGuia(h_, IDC_DP_TARA, L"0");
        limpiar();
    }

    void alMostrar() override {
        productor_.recargar();
        actualizarNumero();
        listar();
    }

    bool alComando(int id, int codigo) override {
        if (productor_.comando(id, codigo)) return true;
        switch (id) {
            case IDC_DP_CANTIDAD:
            case IDC_DP_TARA:
                if (codigo == EN_CHANGE) {
                    if (id == IDC_DP_TARA && !poniendoTara_) taraEditada_ = true;
                    actualizarPeso();
                }
                return true;
            case IDC_DP_SACOS:
                if (codigo == EN_CHANGE) {
                    ponerTaraAutomatica();
                    actualizarPeso();
                }
                return true;
            case IDC_DP_UNIDAD:
                if (codigo == CBN_SELCHANGE) actualizarPeso();
                return true;
            case IDC_DP_TIPO:
                if (codigo == CBN_SELCHANGE) {
                    ponerUnidad();
                    actualizarPeso();
                }
                return true;
            case IDC_DP_FILTRO:
                if (codigo == CBN_SELCHANGE) listar();
                return true;
            case IDC_DP_GUARDAR:
                guardar();
                return true;
            case IDC_DP_LIMPIAR:
                limpiar();
                return true;
            case IDC_DP_VENDER:
                vender();
                return true;
            case IDC_DP_VER:
                if (const long dep = seleccionado()) verConstanciaDeposito(h_, dep);
                return true;
            case IDC_DP_ANULAR:
                anular();
                return true;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (nm->idFrom == IDC_DP_LISTA) {
            if (nm->code == NM_DBLCLK) {
                if (const long dep = static_cast<long>(lvDatoSeleccionado(h_, IDC_DP_LISTA, 0)))
                    verConstanciaDeposito(h_, dep);
                r = 0;
                return true;
            }
            return colorearFilas(nm, colores_, r);
        }
        return false;
    }

    void alAceptar() override {
        if (productor_.tieneFoco()) {
            productor_.alPresionarEnter();
            return;
        }
        guardar();
    }

private:
    void actualizarNumero() {
        intentar(h_, [&] {
            Deposito d;
            d.numero = repo().siguienteNumeroDeposito();
            ponerTexto(h_, IDC_DP_NUMERO, d.numeroTexto());
        });
    }

    double pesoSaco() const {
        const auto p = parsearDecimal(repo().config("PesoSaco", "1"));
        return p && *p >= 0 ? *p : 1.0;
    }

    int tipoActual() const { return static_cast<int>(comboDato(h_, IDC_DP_TIPO, CAFE_SECO)); }

    // Pergamino en quintales, uva en libras (peso y tara).
    void ponerUnidad() {
        const int t = tipoActual();
        comboSeleccionar(h_, IDC_DP_UNIDAD, static_cast<LPARAM>(unidadDe(t)));
        habilitar(h_, IDC_DP_UNIDAD, false);
        ponerTexto(h_, IDC_DP_LBL_TARA, std::string("Tara (") + abrevUnidad(t) + "):");
        ponerTaraAutomatica();
    }

    void ponerTaraAutomatica() {
        if (taraEditada_) return;
        const auto sacos = leerDecimal(h_, IDC_DP_SACOS);
        poniendoTara_ = true;
        ponerTexto(h_, IDC_DP_TARA,
                   sacos && *sacos > 0 ? numeroPeso(tipoActual(), redondear(*sacos * pesoSaco(), 2)) : std::string());
        poniendoTara_ = false;
    }

    // Tara en libras (se escribe en la unidad del café).
    std::optional<double> taraActual() const {
        if (vacio(h_, IDC_DP_TARA)) return 0.0;
        const auto t = leerDecimal(h_, IDC_DP_TARA);
        if (!t) return std::nullopt;
        return redondear(aLibras(*t, unidadDe(tipoActual())), 2);
    }

    void actualizarPeso() {
        const auto cantidad = leerDecimal(h_, IDC_DP_CANTIDAD);
        const auto tara = taraActual();
        std::string info;
        if (cantidad && *cantidad > 0) {
            const double bruto = aLibras(*cantidad, static_cast<Unidad>(comboDato(h_, IDC_DP_UNIDAD, 0)));
            const double neto = bruto - (tara ? *tara : 0);
            const int t = tipoActual();
            info = "Bruto " + pesoTexto(t, bruto) + "  -  tara " + pesoTexto(t, tara ? *tara : 0) +
                   "  =  NETO EN DEPÓSITO " + pesoTexto(t, neto);
            colorTexto(IDC_DP_PESO_INFO, neto > 0 ? tema::CAFE_CLARO : COLOR_ROJO);
        }
        ponerTexto(h_, IDC_DP_PESO_INFO, info);
    }

    void limpiar() {
        productor_.limpiar();
        ponerFecha(h_, IDC_DP_FECHA, Fecha::hoy());
        comboSeleccionar(h_, IDC_DP_TIPO, CAFE_SECO);
        for (int id : {IDC_DP_CANTIDAD, IDC_DP_SACOS, IDC_DP_TARA, IDC_DP_OBS}) ponerTexto(h_, id, "");
        taraEditada_ = false;
        ponerUnidad();
        actualizarPeso();
        enfocar(h_, IDC_DP_BUSCA);
    }

    void listar() {
        const bool soloPendientes = comboDato(h_, IDC_DP_FILTRO, 1) != 0;
        depositos_.clear();
        intentar(h_, [&] { depositos_ = repo().depositos(soloPendientes); });
        lvLimpiar(h_, IDC_DP_LISTA);
        colores_.clear();
        double queda[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
        int n = 0;
        for (const auto& d : depositos_) {
            lvAgregar(h_, IDC_DP_LISTA,
                      {d.numeroTexto(), d.fecha.texto(), d.clienteNombre, nombreTipoCafe(d.tipoCafe),
                       pesoTexto(d.tipoCafe, d.libras), pesoTexto(d.tipoCafe, d.librasVendidas),
                       d.anulado ? "Anulado" : (d.pendiente() ? pesoTexto(d.tipoCafe, d.librasPendientes()) : "Vendido")},
                      d.id);
            if (d.anulado || !d.pendiente()) {
                colores_[d.id] = COLOR_GRIS;
                continue;
            }
            ++n;
            queda[d.tipoCafe] += d.librasPendientes();
        }
        std::string resumen = std::to_string(n) + (n == 1 ? " depósito con café" : " depósitos con café");
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t)
            if (queda[t] > 0) resumen += std::string(" · ") + nombreTipoCafe(t) + " " + pesoTexto(t, queda[t]);
        ponerTexto(h_, IDC_DP_RESUMEN, resumen);
    }

    long seleccionado() {
        const long id = static_cast<long>(lvDatoSeleccionado(h_, IDC_DP_LISTA, 0));
        if (!id) mostrarAviso(h_, "Seleccione un depósito de la lista.");
        return id;
    }

    const Deposito* buscar(long id) const {
        for (const auto& d : depositos_)
            if (d.id == id) return &d;
        return nullptr;
    }

    void guardar() {
        const auto cantidad = leerDecimal(h_, IDC_DP_CANTIDAD);
        if (!productor_.cliente()) {
            mostrarAviso(h_, "Busque y elija el productor (escriba su nombre o DNI en el buscador).");
            enfocar(h_, IDC_DP_BUSCA);
            return;
        }
        if (!cantidad || *cantidad <= 0) {
            mostrarAviso(h_, "Escriba el peso del café que deja en depósito.");
            enfocar(h_, IDC_DP_CANTIDAD);
            return;
        }
        const auto sacos = vacio(h_, IDC_DP_SACOS) ? std::optional<double>(0.0) : leerDecimal(h_, IDC_DP_SACOS);
        if (!sacos || *sacos < 0 || *sacos != static_cast<double>(static_cast<long>(*sacos))) {
            mostrarAviso(h_, "Los sacos deben ser un número entero (o déjelos vacíos).");
            enfocar(h_, IDC_DP_SACOS);
            return;
        }
        const auto tara = taraActual();
        if (!tara || *tara < 0) {
            mostrarAviso(h_, std::string("La tara debe ser un número de ") + (usaQuintales(tipoActual()) ? "quintales" : "libras") +
                                 " (o déjela vacía).");
            enfocar(h_, IDC_DP_TARA);
            return;
        }
        const double bruto = redondear(aLibras(*cantidad, static_cast<Unidad>(comboDato(h_, IDC_DP_UNIDAD, 0))), 2);
        if (*tara >= bruto) {
            mostrarAviso(h_, "La tara (" + pesoTexto(tipoActual(), *tara) + ") no puede ser igual o mayor que el peso bruto (" +
                                 pesoTexto(tipoActual(), bruto) + ").");
            enfocar(h_, IDC_DP_TARA);
            return;
        }
        const Cliente c = *productor_.cliente();
        Deposito d;
        d.clienteId = c.id;
        d.fecha = leerFecha(h_, IDC_DP_FECHA);
        d.tipoCafe = static_cast<int>(comboDato(h_, IDC_DP_TIPO, CAFE_SECO));
        d.sacos = static_cast<int>(*sacos);
        d.tara = redondear(*tara, 2);
        d.libras = redondear(bruto - d.tara, 2);
        d.observaciones = texto(h_, IDC_DP_OBS);
        const std::string pregunta = "¿Registrar el depósito?\n\nProductor: " + c.nombre + "\n" + nombreTipoCafe(d.tipoCafe) +
                                     ": " + pesoTexto(d.tipoCafe, d.libras) +
                                     " neto\n\nNo se le paga nada ahora: el café queda guardado a su nombre hasta que "
                                     "decida venderlo.";
        if (!confirmar(h_, pregunta)) return;
        if (!intentar(h_, [&] { repo().registrarDeposito(d); })) return;
        limpiar();
        alMostrar();
        if (confirmar(h_, "Depósito " + d.numeroTexto() + " registrado.\n\n¿Imprimir la constancia para el productor?")) {
            intentar(h_, [&] {
                const std::wstring impresora = imprimirConstanciaDeposito(d.id);
                mostrarInfo(h_, "La constancia se envió a la impresora \"" + U(impresora) + "\".");
            });
        }
    }

    void vender() {
        const long id = seleccionado();
        if (!id) return;
        const Deposito* d = buscar(id);
        if (d && d->anulado) {
            mostrarAviso(h_, "Ese depósito está anulado.");
            return;
        }
        if (d && !d->pendiente()) {
            mostrarAviso(h_, "Todo el café de ese depósito ya se vendió.");
            return;
        }
        DlgLiquidar dlg(id);
        if (dlg.mostrar(h_, IDD_LIQUIDAR) != IDOK || !dlg.facturaId()) return;
        listar();
        App::instancia().avisarCajaBaja(h_);
        verComprobante(h_, dlg.facturaId());
    }

    void anular() {
        const long id = seleccionado();
        if (!id) return;
        const Deposito* d = buscar(id);
        if (!d) return;
        if (d->anulado) {
            mostrarInfo(h_, "Ese depósito ya está anulado.");
            return;
        }
        if (d->librasVendidas > 0) {
            mostrarAviso(h_, "Del depósito " + d->numeroTexto() +
                                 " ya se vendió café. Para anularlo, primero anule sus facturas de venta "
                                 "(en la pestaña Facturas).");
            return;
        }
        if (!confirmar(h_, "¿Anular el depósito " + d->numeroTexto() + " de " + d->clienteNombre + " (" +
                               pesoTexto(d->tipoCafe, d->libras) + ")?\n\nÚselo solo si se registró por error o si el productor "
                               "se llevó su café."))
            return;
        if (!autorizar(h_, "anular un depósito")) return;
        const auto motivo = pedirTexto(h_, "Anular depósito", "Escriba el motivo de la anulación:");
        if (!motivo) return;
        if (intentar(h_, [&] { repo().anularDeposito(id, *motivo, Fecha::hoy()); })) listar();
    }

    BuscadorCliente productor_;
    std::vector<Deposito> depositos_;
    std::map<LPARAM, COLORREF> colores_;
    bool taraEditada_ = false;
    bool poniendoTara_ = false;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaDepositos() { return std::make_unique<PaginaDepositos>(); }

}  // namespace bu::win
