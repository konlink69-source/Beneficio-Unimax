// Pestaña "Comprobante de compra": registra la compra de café a un productor.
#include <cstdio>

#include "core/Documentos.h"
#include "win/App.h"
#include "win/Buscador.h"
#include "win/Dialogos.h"
#include "win/Excel.h"
#include "win/Impresion.h"
#include "win/Paginas.h"
#include "win/Sesion.h"
#include "win/Tema.h"
#include "win/resource.h"

namespace bu::win {

namespace {


class PaginaFactura : public Pagina {
public:
    bool trabajoSinGuardar() const override { return !lineas_.empty(); }
    const wchar_t* titulo() const override { return L"Comprobante de compra"; }

    void alIniciar() override {
        cliente_.configurar(
            h_, IDC_F_BUSCA, IDC_F_CLI_NOMBRE, IDC_F_CLI_DATOS, IDC_F_CLI_DEUDA, IDC_F_CLI_QUITAR,
            [this](int id, COLORREF c) { colorTexto(id, c); }, [this] { enfocar(h_, IDC_F_CANTIDAD); });
        configurarFecha(h_, IDC_F_FECHA);
        configurarFecha(h_, IDC_F_VENCE);
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) comboAgregar(h_, IDC_F_TIPO, nombreTipoCafe(t), t);
        comboSeleccionar(h_, IDC_F_TIPO, CAFE_SECO);
        comboAgregar(h_, IDC_F_UNIDAD, "Libras", static_cast<LPARAM>(Unidad::Libras));
        comboAgregar(h_, IDC_F_UNIDAD, "Quintales", static_cast<LPARAM>(Unidad::Quintales));
        comboSeleccionar(h_, IDC_F_UNIDAD, static_cast<LPARAM>(Unidad::Libras));
        lvConfigurar(h_, IDC_F_LINEAS,
                     {{L"Tipo de café", 92},
                      {L"Sacos", 34, true},
                      {L"Peso bruto", 66, true},
                      {L"Tara", 54, true},
                      {L"Peso neto", 66, true},
                      {L"Desc.", 38, true},
                      {L"A pagar", 66, true},
                      {L"Precio", 78, true},
                      {L"Subtotal", 72, true}});
        textoGuia(h_, IDC_F_SACOS, L"0");
        textoGuia(h_, IDC_F_TARA, L"0.00");
        textoGuia(h_, IDC_F_DESCUENTO, L"0");
        ponerFuente(h_, IDC_F_TOTAL, fuenteGrande());
        ponerFuente(h_, IDC_F_NUMERO, fuenteNegrita());
        ponerFuente(h_, IDC_F_SUBTOTAL, fuenteNegrita());
        ponerFuente(h_, IDC_F_SALDO, fuenteNegrita());
        colorTexto(IDC_F_TOTAL, COLOR_CAFE);
        colorTexto(IDC_F_NUMERO, COLOR_ROJO);
        colorTexto(IDC_F_PESO_INFO, COLOR_GRIS);
        limpiar();
    }

    void alMostrar() override {
        cliente_.recargar();
        actualizarNumero();
        cargarPrecios(false);
    }

    bool alComando(int id, int codigo) override {
        if (cliente_.comando(id, codigo)) return true;
        switch (id) {
            case IDC_F_TIPO:
                if (codigo == CBN_SELCHANGE) {
                    ponerUnidad();
                    ponerPrecioSugerido();
                    ponerDescuentoSugerido();
                    actualizarSubtotal();
                    actualizarNumero();
                }
                return true;
            case IDC_F_UNIDAD:
                if (codigo == CBN_SELCHANGE) actualizarSubtotal();
                return true;
            case IDC_F_CANTIDAD:
            case IDC_F_PRECIO:
                if (codigo == EN_CHANGE) actualizarSubtotal();
                return true;
            case IDC_F_SACOS:
                // La tara se calcula sola (sacos x peso del saco) mientras no se haya escrito a mano.
                if (codigo == EN_CHANGE) {
                    if (!taraEditada_) ponerTaraAutomatica();
                    actualizarSubtotal();
                }
                return true;
            case IDC_F_TARA:
                if (codigo == EN_CHANGE) {
                    if (!poniendoTara_) taraEditada_ = !vacio(h_, IDC_F_TARA);
                    actualizarSubtotal();
                }
                return true;
            case IDC_F_DESCUENTO:
                if (codigo == EN_CHANGE) actualizarSubtotal();
                return true;
            case IDC_F_PAGADO:
                if (codigo == EN_CHANGE && !actualizando_) {
                    pagadoEditado_ = true;
                    actualizarTotales();
                }
                return true;
            case IDC_F_AGREGAR:
                agregarLinea(true);
                return true;
            case IDC_F_QUITAR:
                quitarLinea();
                return true;
            case IDC_F_GUARDAR_IMP:
                guardar(true);
                return true;
            case IDC_F_GUARDAR:
                guardar(false);
                return true;
            case IDC_F_ANTERIOR:
                if (codigo == BN_CLICKED) cambiarAnterior();
                return true;
            case IDC_F_LIMPIAR:
                if (lineas_.empty() || confirmar(h_, "¿Borrar los datos del comprobante sin guardarlo?")) limpiar();
                return true;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (nm->idFrom == IDC_F_FECHA && nm->code == DTN_DATETIMECHANGE) {
            cargarPrecios(true);
            r = 0;
            return true;
        }
        return false;
    }

    void alAceptar() override {
        HWND foco = GetFocus();
        if (cliente_.tieneFoco()) {
            cliente_.alPresionarEnter();
        } else if (foco == GetDlgItem(h_, IDC_F_CANTIDAD) ||
                   foco == GetDlgItem(h_, IDC_F_PRECIO) || foco == GetDlgItem(h_, IDC_F_SACOS) ||
                   foco == GetDlgItem(h_, IDC_F_TARA) || foco == GetDlgItem(h_, IDC_F_DESCUENTO)) {
            agregarLinea(true);
        }
    }

private:
    bool esAnterior() const { return IsDlgButtonChecked(h_, IDC_F_ANTERIOR) == BST_CHECKED; }

    // "Factura anterior": para pasar al programa facturas de papel que ya se pagaron. Pide la
    // contraseña de un administrador porque el pago no se anota en la caja.
    void cambiarAnterior() {
        if (esAnterior()) {
            if (!autorizar(h_, "pasar facturas anteriores sin mover la caja")) {
                CheckDlgButton(h_, IDC_F_ANTERIOR, BST_UNCHECKED);
                return;
            }
            colorTexto(IDC_F_ANTERIOR, COLOR_NARANJA);
            mostrarInfo(h_, "Modo FACTURA ANTERIOR activado.\n\n"
                            "- Escriba la FECHA que tiene la factura de papel.\n"
                            "- Recibe el siguiente número del programa; si quiere, anote el número de papel en "
                            "Observaciones.\n"
                            "- Lo pagado NO se resta de la caja.\n"
                            "- Si quedó saldo sin pagar, se anota en Deudas.\n\n"
                            "Se queda activado para pasar varias seguidas. Quite la marca al terminar.");
            enfocar(h_, IDC_F_FECHA);
        } else {
            colorTexto(IDC_F_ANTERIOR, tema::TEXTO);
            // Al volver a compras normales, la fecha vuelve a hoy: si no, la siguiente compra quedaría con
            // la fecha de la última factura de papel y su pago saldría de la caja de ese día.
            ponerFecha(h_, IDC_F_FECHA, Fecha::hoy());
            cargarPrecios(true);
        }
    }

    void limpiar() {
        cliente_.limpiar();
        lineas_.clear();
        // Pasando facturas anteriores se conserva la fecha (suelen ser varias del mismo día).
        if (!esAnterior()) ponerFecha(h_, IDC_F_FECHA, Fecha::hoy());
        ponerFechaOpc(h_, IDC_F_VENCE, std::nullopt);
        ponerTexto(h_, IDC_F_OBS, "");
        pagadoEditado_ = false;
        ponerTexto(h_, IDC_F_CANTIDAD, "");
        ponerTexto(h_, IDC_F_SACOS, "");
        taraEditada_ = false;
        ponerUnidad();
        ponerDescuentoSugerido();
        refrescarLineas();
        alMostrar();
        enfocar(h_, IDC_F_BUSCA);
    }

    void cargarPrecios(bool cambiarPrecio) {
        const Fecha f = leerFecha(h_, IDC_F_FECHA);
        precios_ = repo().preciosDelDia(f);
        std::string t;
        if (precios_.vacio()) {
            precios_ = repo().ultimosPrecios(f);
            if (precios_.vacio())
                t = "¡Atención! No hay precios registrados. Ingréselos en la pestaña \"Precio del día\".";
            else
                t = "¡Atención! Sin precio del " + f.texto() + "; se sugieren los del " + precios_.fecha.texto() + ".";
            colorTexto(IDC_F_PRECIOS, COLOR_ROJO);
        } else {
            t = "Precio del día:";
            colorTexto(IDC_F_PRECIOS, COLOR_VERDE);
        }
        if (!precios_.vacio())
            for (int tipo = 1; tipo <= NUM_TIPOS_CAFE; ++tipo)
                if (precios_.tiene(tipo))
                    t += std::string("  ") + nombreTipoCafe(tipo) + " " + textoPrecio(tipo, precios_.precioLibra[tipo]) + ";";
        ponerTexto(h_, IDC_F_PRECIOS, t);
        if (cambiarPrecio || vacio(h_, IDC_F_PRECIO)) ponerPrecioSugerido();
    }

    int tipoActual() const { return static_cast<int>(comboDato(h_, IDC_F_TIPO, CAFE_SECO)); }
    Unidad unidadActual() const { return static_cast<Unidad>(comboDato(h_, IDC_F_UNIDAD, 0)); }

    void ponerPrecioSugerido() {
        const int t = tipoActual();
        ponerTexto(h_, IDC_F_PRECIO, precios_.tiene(t) ? numeroPrecio(precioEnUnidad(t, precios_.precioLibra[t])) : std::string());
    }

    // La uva se escribe en libras y el pergamino en quintales (peso, tara y precio).
    void ponerUnidad() {
        const int t = tipoActual();
        comboSeleccionar(h_, IDC_F_UNIDAD, static_cast<LPARAM>(unidadDe(t)));
        habilitar(h_, IDC_F_UNIDAD, false);
        ponerTexto(h_, IDC_F_LBL_TARA, std::string("Tara (") + abrevUnidad(t) + ")");
        ponerTexto(h_, IDC_F_LBL_PRECIO, std::string("Precio por ") + nombreUnidad(t));
        textoGuia(h_, IDC_F_TARA, usaQuintales(t) ? L"0.0000" : L"0.00");
        if (!taraEditada_) ponerTaraAutomatica();
    }

    // Precio escrito, pasado a precio por libra (así se guarda).
    std::optional<double> precioLibraActual() const {
        const auto p = leerDecimal(h_, IDC_F_PRECIO);
        if (!p) return std::nullopt;
        return redondear(precioPorLibra(tipoActual(), *p), 4);
    }

    // Descuento del peso según el tipo (Configuración). La uva no lleva: el campo se apaga.
    void ponerDescuentoSugerido() {
        const int t = tipoActual();
        ponerTexto(h_, IDC_F_DESCUENTO, llevaDescuento(t) ? formatoDecimal(repo().descuentoPredeterminado(t), 2) : std::string());
        habilitar(h_, IDC_F_DESCUENTO, llevaDescuento(t));
    }

    // Descuento escrito (vacío = 0). nullopt si no es válido.
    std::optional<double> descuentoActual() const {
        if (!llevaDescuento(tipoActual()) || vacio(h_, IDC_F_DESCUENTO)) return 0.0;
        const auto d = leerDecimal(h_, IDC_F_DESCUENTO);
        if (!d || *d < 0 || *d >= 100) return std::nullopt;
        return d;
    }

    double pesoSaco() const {
        const auto p = parsearDecimal(repo().config("PesoSaco", "1"));
        return (p && *p >= 0) ? *p : PESO_SACO_PREDETERMINADO;
    }

    void ponerTaraAutomatica() {
        const auto sacos = leerDecimal(h_, IDC_F_SACOS);
        poniendoTara_ = true;
        ponerTexto(h_, IDC_F_TARA, sacos && *sacos > 0 ? numeroPeso(tipoActual(), redondear(*sacos * pesoSaco(), 2)) : std::string());
        poniendoTara_ = false;
    }

    // Tara escrita (o la calculada con los sacos).
    std::optional<double> taraActual() const {
        if (vacio(h_, IDC_F_TARA)) return 0.0;
        const auto t = leerDecimal(h_, IDC_F_TARA);  // en la unidad del café
        if (!t) return std::nullopt;
        return redondear(aLibras(*t, unidadActual()), 2);
    }

    void actualizarSubtotal() {
        const auto cantidad = leerDecimal(h_, IDC_F_CANTIDAD);
        const auto precio = precioLibraActual();
        const auto tara = taraActual();
        const auto desc = descuentoActual();
        const int tipo = tipoActual();
        std::string sub, info;
        if (cantidad && *cantidad > 0) {
            LineaFactura l;
            l.tara = tara ? *tara : 0;
            l.libras = redondear(aLibras(*cantidad, unidadActual()) - l.tara, 2);
            l.descuento = desc ? *desc : 0;
            info = "Bruto " + textoPeso(tipo, l.bruto()) + " - tara " + textoPeso(tipo, l.tara) + " = neto " +
                   textoPeso(tipo, l.libras);
            if (l.descuento > 0)
                info += " - " + formatoPorcentaje(l.descuento) + " = A PAGAR " + textoPeso(tipo, l.librasPagadas());
            if (!desc) info = "El descuento debe ser un % de 0 a 99.99";
            if (precio && *precio > 0 && l.libras > 0 && desc) sub = formatoLempiras(calcularSubtotal(l.librasPagadas(), *precio));
            colorTexto(IDC_F_PESO_INFO, l.libras > 0 && desc ? tema::CAFE_CLARO : COLOR_ROJO);
        }
        if (precio && *precio > 0 && (!cantidad || *cantidad <= 0) && usaQuintales(tipo))
            info = "Equivale a L " + numeroPrecio(*precio) + " por libra";
        ponerTexto(h_, IDC_F_SUBTOTAL, sub);
        ponerTexto(h_, IDC_F_PESO_INFO, info);
    }

    // Agrega la línea escrita. "avisar" = mostrar errores (si es false, ignora una línea vacía).
    bool agregarLinea(bool avisar) {
        const bool hayPeso = !vacio(h_, IDC_F_CANTIDAD);
        if (!hayPeso && !avisar) return true;
        const auto cantidad = leerDecimal(h_, IDC_F_CANTIDAD);
        const auto precio = precioLibraActual();
        if (!cantidad || *cantidad <= 0) {
            mostrarAviso(h_, std::string("Escriba el peso del café (en ") + (usaQuintales(tipoActual()) ? "quintales" : "libras") + ").");
            enfocar(h_, IDC_F_CANTIDAD);
            return false;
        }
        if (!precio || *precio <= 0) {
            mostrarAviso(h_, std::string("Escriba el precio por ") + nombreUnidad(tipoActual()) + ".");
            enfocar(h_, IDC_F_PRECIO);
            return false;
        }
        if (static_cast<int>(lineas_.size()) >= MAX_LINEAS_FACTURA) {
            mostrarAviso(h_, "Un comprobante admite como máximo " + std::to_string(MAX_LINEAS_FACTURA) +
                                 " líneas. Guarde este y haga otro.");
            return false;
        }
        if (!lineas_.empty() && categoriaDe(tipoActual()) != categoriaDe(lineas_.front().tipoCafe)) {
            mostrarAviso(h_, std::string("Esta factura es de ") +
                                 (categoriaDe(lineas_.front().tipoCafe) == CATEGORIA_UVA ? "UVA" : "PERGAMINO") +
                                 ". Las facturas de uva y de pergamino van aparte: guarde esta y haga otra para " +
                                 (categoriaDe(tipoActual()) == CATEGORIA_UVA ? "la uva." : "el pergamino."));
            return false;
        }
        const auto sacos = vacio(h_, IDC_F_SACOS) ? std::optional<double>(0.0) : leerDecimal(h_, IDC_F_SACOS);
        const auto tara = taraActual();
        if (!sacos || *sacos < 0 || *sacos != static_cast<double>(static_cast<long>(*sacos))) {
            mostrarAviso(h_, "Los sacos deben ser un número entero (o déjelos vacíos).");
            enfocar(h_, IDC_F_SACOS);
            return false;
        }
        if (!tara || *tara < 0) {
            mostrarAviso(h_, std::string("La tara debe ser un número de ") + (usaQuintales(tipoActual()) ? "quintales" : "libras") +
                                 " (o déjela vacía).");
            enfocar(h_, IDC_F_TARA);
            return false;
        }
        const double bruto = redondear(aLibras(*cantidad, unidadActual()), 2);
        if (*tara >= bruto) {
            mostrarAviso(h_, "La tara (" + textoPeso(tipoActual(), *tara) + ") no puede ser igual o mayor que el peso bruto (" +
                                 textoPeso(tipoActual(), bruto) + ").");
            enfocar(h_, IDC_F_TARA);
            return false;
        }
        const auto desc = descuentoActual();
        if (!desc) {
            mostrarAviso(h_, "El descuento debe ser un porcentaje de 0 a 99.99 (por ejemplo 52 o 45), o déjelo vacío.");
            enfocar(h_, IDC_F_DESCUENTO);
            return false;
        }
        LineaFactura l;
        l.tipoCafe = tipoActual();
        l.sacos = static_cast<int>(*sacos);
        l.tara = redondear(*tara, 2);
        l.libras = redondear(bruto - l.tara, 2);  // peso neto
        l.descuento = redondear(*desc, 2);        // se paga el neto menos este %
        l.precioLibra = *precio;  // ya viene por libra
        l.subtotal = calcularSubtotal(l.librasPagadas(), l.precioLibra);
        lineas_.push_back(l);
        ponerTexto(h_, IDC_F_CANTIDAD, "");
        ponerTexto(h_, IDC_F_SACOS, "");
        taraEditada_ = false;
        ponerTaraAutomatica();
        refrescarLineas();
        enfocar(h_, IDC_F_CANTIDAD);
        return true;
    }

    void quitarLinea() {
        const int fila = lvSeleccion(h_, IDC_F_LINEAS);
        if (fila < 0 || fila >= static_cast<int>(lineas_.size())) {
            mostrarAviso(h_, "Seleccione en la tabla la línea que desea quitar.");
            return;
        }
        lineas_.erase(lineas_.begin() + fila);
        refrescarLineas();
    }

    void refrescarLineas() {
        actualizarNumero();
        lvLimpiar(h_, IDC_F_LINEAS);
        for (size_t i = 0; i < lineas_.size(); ++i) {
            const auto& l = lineas_[i];
            lvAgregar(h_, IDC_F_LINEAS,
                      {nombreTipoCafe(l.tipoCafe), l.sacos > 0 ? std::to_string(l.sacos) : std::string(),
                       textoPeso(l.tipoCafe, l.bruto()), textoPeso(l.tipoCafe, l.tara), textoPeso(l.tipoCafe, l.libras),
                       l.descuento > 0 ? formatoPorcentaje(l.descuento) : std::string("-"),
                       textoPeso(l.tipoCafe, l.librasPagadas()), textoPrecio(l.tipoCafe, l.precioLibra),
                       formatoLempiras(l.subtotal)},
                      static_cast<LPARAM>(i));
        }
        if (!pagadoEditado_) {
            actualizando_ = true;
            ponerTexto(h_, IDC_F_PAGADO, lineas_.empty() ? std::string() : formatoMonto(total()));
            actualizando_ = false;
        }
        actualizarTotales();
    }

    Centavos total() const {
        Centavos t = 0;
        for (const auto& l : lineas_) t += l.subtotal;
        return t;
    }

    void actualizarTotales() {
        const Centavos t = total();
        double libras = 0;
        for (const auto& l : lineas_) libras += l.librasPagadas();
        ponerTexto(h_, IDC_F_TOTAL, lineas_.empty() ? formatoLempiras(t)
                                                    : formatoLempiras(t) + "   (" +
                                                          textoPeso(lineas_.front().tipoCafe, libras) + " a pagar)");
        const auto pagado = vacio(h_, IDC_F_PAGADO) ? std::optional<Centavos>(0) : leerMonto(h_, IDC_F_PAGADO);
        if (!pagado) {
            ponerTexto(h_, IDC_F_SALDO, "monto inválido");
            colorTexto(IDC_F_SALDO, COLOR_ROJO);
            return;
        }
        const Centavos saldo = t - *pagado;
        ponerTexto(h_, IDC_F_SALDO, formatoLempiras(saldo));
        colorTexto(IDC_F_SALDO, saldo > 0 ? COLOR_ROJO : (saldo < 0 ? COLOR_ROJO : COLOR_VERDE));
        habilitar(h_, IDC_F_VENCE, saldo > 0);
    }

    void guardar(bool imprimir) {
        if (!agregarLinea(false)) return;  // agrega la línea escrita si quedó sin agregar
        if (lineas_.empty()) {
            mostrarAviso(h_, "Agregue al menos una línea de café pesado (tipo, peso y precio) con el botón "
                             "\"Agregar línea\" o con Enter.");
            enfocar(h_, IDC_F_CANTIDAD);
            return;
        }
        const auto pagado = vacio(h_, IDC_F_PAGADO) ? std::optional<Centavos>(0) : leerMonto(h_, IDC_F_PAGADO);
        if (!pagado) {
            mostrarAviso(h_, "El monto pagado no es válido.");
            enfocar(h_, IDC_F_PAGADO);
            return;
        }
        Factura f;
        if (!cliente_.cliente()) {
            mostrarAviso(h_, "Busque y elija el cliente (escriba su nombre o DNI en el buscador de arriba).");
            enfocar(h_, IDC_F_BUSCA);
            return;
        }
        const Cliente c = *cliente_.cliente();
        f.clienteId = c.id;
        f.fecha = leerFecha(h_, IDC_F_FECHA);
        f.lineas = lineas_;
        f.pagado = *pagado;
        f.vencimientoSaldo = leerFechaOpc(h_, IDC_F_VENCE);
        f.observaciones = texto(h_, IDC_F_OBS);
        f.sinCaja = esAnterior();
        recalcularFactura(f);
        std::string pregunta = "¿Guardar el comprobante de compra?\n\nProductor: " + c.nombre + " (" + c.dni +
                               ")\nTotal: " + formatoLempiras(f.total) + "\nPagado ahora: " + formatoLempiras(f.pagado);
        if (f.saldo > 0)
            pregunta += "\nSaldo que queda debiendo el beneficio: " + formatoLempiras(f.saldo) +
                        (f.vencimientoSaldo ? " (pagar el " + f.vencimientoSaldo->texto() + ")" : std::string(" (sin fecha)"));
        if (f.sinCaja)
            pregunta = "FACTURA ANTERIOR (no mueve la caja)\nFecha: " + f.fecha.texto() + "\n\n" + pregunta +
                       "\n\nLo pagado (" + formatoLempiras(f.pagado) + ") NO se resta de la caja." +
                       (f.saldo > 0 ? " El saldo se anota en Deudas." : "");
        if (f.pagado > 0 && f.fecha == Fecha::hoy() && !f.sinCaja) {
            App::instancia().actualizarCaja();
            const Centavos enCaja = App::instancia().saldoCaja();
            if (f.pagado > enCaja)
                pregunta += "\n\n¡ATENCIÓN! En caja solo hay " + formatoLempiras(enCaja) +
                            ". Si el dinero viene de otro lado (banco, dueño), regístrelo primero en Caja > "
                            "\"Entrada / salida manual\" para que la caja no quede en negativo.";
        }
        if (!confirmar(h_, pregunta)) return;
        if (!intentar(h_, [&] { repo().registrarFactura(f); })) return;
        const std::string numero = f.numeroTexto();
        const long id = f.id;
        limpiar();
        if (f.pagado > 0 && !f.sinCaja) App::instancia().avisarCajaBaja(h_);
        // Copia en PDF en la carpeta del cliente (Documentos\Facturas\<cliente>).
        std::string avisoPdf;
        if (repo().config("GuardarPdfComprobante", "1") == "1") {
            try {
                CursorEspera espera;
                guardarPdfComprobante(id);
            } catch (const std::exception& e) {
                avisoPdf = std::string("\n\n(No se pudo guardar el PDF: ") + e.what() + ")";
            }
        }
        if (imprimir) {
            // Directo a la impresora, sin cuadros de diálogo.
            try {
                CursorEspera espera;
                const std::wstring impresora = imprimirComprobante(id);
                mostrarInfo(h_, "Factura " + numero + " guardada e impresa en \"" + U(impresora) +
                                    "\"." + avisoPdf);
            } catch (const std::exception& e) {
                if (confirmar(h_, "La factura " + numero + " se guardó, pero no se pudo imprimir:\n" +
                                      e.what() + "\n\n¿Desea verlo en pantalla?"))
                    verComprobante(h_, id);
            }
        } else {
            if (!avisoPdf.empty()) mostrarAviso(h_, "Comprobante guardado." + avisoPdf);
            verComprobante(h_, id);  // se muestra dentro del programa
        }
    }

    // Número que tendrá la factura (U- o P- según el tipo de café) y su tipo, bien visible.
    void actualizarNumero() {
        const int categoria = categoriaDe(lineas_.empty() ? tipoActual() : lineas_.front().tipoCafe);
        ponerTexto(h_, IDC_F_NUMERO, numeroFactura(categoria, repo().siguienteNumeroFactura(categoria)) + "  ·  " +
                                         (categoria == CATEGORIA_UVA ? "UVA" : "PERGAMINO"));
        colorTexto(IDC_F_NUMERO, categoria == CATEGORIA_UVA ? RGB(155, 27, 48) : RGB(138, 90, 60));
    }

    BuscadorCliente cliente_;
    std::vector<LineaFactura> lineas_;
    PreciosDia precios_;
    bool pagadoEditado_ = false;
    bool taraEditada_ = false;   // la tara se escribió a mano (ya no se calcula con los sacos)
    bool poniendoTara_ = false;
    bool actualizando_ = false;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaFactura() { return std::make_unique<PaginaFactura>(); }

}  // namespace bu::win
