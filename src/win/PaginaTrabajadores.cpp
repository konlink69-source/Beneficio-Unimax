// Pestaña "Trabajadores": registro de trabajadores, pagos por día o por hora y anticipos.
// Todo el dinero sale de la caja de operaciones y administración.
#include <algorithm>

#include "core/Documentos.h"
#include "core/Texto.h"
#include "win/App.h"
#include "win/Dialogos.h"
#include "win/Excel.h"
#include "win/Impresion.h"
#include "win/Paginas.h"
#include "win/Periodo.h"
#include "win/Sesion.h"
#include "win/resource.h"

namespace bu::win {

namespace {

std::string textoCantidad(double cantidad, int modalidad) {
    return formatoDecimal(cantidad, 2) + " " + unidadModalidad(modalidad, cantidad);
}

Centavos saldoOperaciones(const Fecha& f) { return repo().resumenCaja(f, CAJA_OPERACIONES).esperado; }

// ================================================================ Datos del trabajador
class DlgTrabajador : public DialogoModal {
public:
    explicit DlgTrabajador(Trabajador t) : t_(std::move(t)) {}
    Trabajador t_;

protected:
    void alIniciar() override {
        if (t_.id) SetWindowTextW(h_, W("Datos de " + t_.nombre).c_str());
        ponerTexto(h_, IDC_TJ_NOMBRE, t_.nombre);
        ponerTexto(h_, IDC_TJ_IDENTIDAD, t_.identidad);
        ponerTexto(h_, IDC_TJ_TELEFONO, t_.telefono);
        ponerTexto(h_, IDC_TJ_CARGO, t_.cargo);
        ponerTexto(h_, IDC_TJ_DIA, t_.tarifaDia ? formatoMonto(t_.tarifaDia) : std::string());
        ponerTexto(h_, IDC_TJ_HORA, t_.tarifaHora ? formatoMonto(t_.tarifaHora) : std::string());
        CheckDlgButton(h_, IDC_TJ_ACTIVO, t_.activo ? BST_CHECKED : BST_UNCHECKED);
        enfocar(h_, IDC_TJ_NOMBRE);
    }
    bool alAceptar() override {
        const auto dia = vacio(h_, IDC_TJ_DIA) ? std::optional<Centavos>(0) : leerMonto(h_, IDC_TJ_DIA);
        const auto hora = vacio(h_, IDC_TJ_HORA) ? std::optional<Centavos>(0) : leerMonto(h_, IDC_TJ_HORA);
        if (!dia || !hora) {
            mostrarAviso(h_, "Revise las tarifas: escriba solo números.");
            return false;
        }
        Trabajador t = t_;
        t.nombre = texto(h_, IDC_TJ_NOMBRE);
        t.identidad = texto(h_, IDC_TJ_IDENTIDAD);
        t.telefono = texto(h_, IDC_TJ_TELEFONO);
        t.cargo = texto(h_, IDC_TJ_CARGO);
        t.tarifaDia = *dia;
        t.tarifaHora = *hora;
        t.activo = IsDlgButtonChecked(h_, IDC_TJ_ACTIVO) == BST_CHECKED;
        if (!intentar(h_, [&] { repo().guardarTrabajador(t); })) return false;
        t_ = t;
        return true;
    }
};

// ================================================================ Anticipo
class DlgAnticipo : public DialogoModal {
public:
    explicit DlgAnticipo(Trabajador t) : t_(std::move(t)) {}
    long anticipoId = 0;

protected:
    void alIniciar() override {
        configurarFecha(h_, IDC_AT_FECHA);
        ponerFecha(h_, IDC_AT_FECHA, Fecha::hoy());
        ponerFuente(h_, IDC_AT_TRAB, fuenteNegrita());
        ponerTexto(h_, IDC_AT_TRAB, t_.nombre + (t_.cargo.empty() ? std::string() : " (" + t_.cargo + ")"));
        intentar(h_, [&] {
            const auto r = repo().resumenTrabajador(t_.id);
            ponerTexto(h_, IDC_AT_INFO, "Anticipos pendientes de descontar: " + formatoLempiras(r.anticiposPendientes) +
                                            ".\nEn la caja de operaciones hay " + formatoLempiras(saldoOperaciones(Fecha::hoy())) +
                                            ". El anticipo se descuenta completo en un próximo pago.");
        });
        enfocar(h_, IDC_AT_MONTO);
    }
    bool alAceptar() override {
        const auto monto = leerMonto(h_, IDC_AT_MONTO);
        if (!monto || *monto <= 0) {
            mostrarAviso(h_, "Escriba el monto del anticipo.");
            enfocar(h_, IDC_AT_MONTO);
            return false;
        }
        AnticipoTrabajador a;
        a.trabajadorId = t_.id;
        a.fecha = leerFecha(h_, IDC_AT_FECHA);
        a.monto = *monto;
        a.observaciones = texto(h_, IDC_AT_OBS);
        if (!confirmar(h_, "¿Dar a " + t_.nombre + " un anticipo de " + formatoLempiras(a.monto) +
                               "?\n\nSale de la caja de operaciones y queda pendiente de descontar."))
            return false;
        if (!intentarConSaldo(h_, [&] { repo().registrarAnticipo(a); })) return false;
        anticipoId = a.id;
        return true;
    }

private:
    Trabajador t_;
};

// ================================================================ Pago
class DlgPago : public DialogoModal {
public:
    explicit DlgPago(Trabajador t) : t_(std::move(t)) {}
    long pagoId = 0;

protected:
    void alIniciar() override {
        configurarFecha(h_, IDC_PT_FECHA);
        configurarFecha(h_, IDC_PT_DESDE);
        configurarFecha(h_, IDC_PT_HASTA);
        ponerFecha(h_, IDC_PT_FECHA, Fecha::hoy());
        ponerFechaOpc(h_, IDC_PT_DESDE, std::nullopt);
        ponerFechaOpc(h_, IDC_PT_HASTA, std::nullopt);
        ponerFuente(h_, IDC_PT_TRAB, fuenteNegrita());
        ponerFuente(h_, IDC_PT_CALCULO, fuenteNegrita());
        ponerTexto(h_, IDC_PT_TRAB, t_.nombre + "   ·   por día " + formatoLempiras(t_.tarifaDia) + ",  por hora " +
                                        formatoLempiras(t_.tarifaHora));
        // Si solo tiene una tarifa, se empieza con esa.
        const int modalidad = t_.tarifaDia == 0 && t_.tarifaHora > 0 ? PAGO_POR_HORA : PAGO_POR_DIA;
        CheckRadioButton(h_, IDC_PT_DIA, IDC_PT_HORA, modalidad == PAGO_POR_HORA ? IDC_PT_HORA : IDC_PT_DIA);
        lvConfigurar(h_, IDC_PT_ANTICIPOS, {{L"Número", 70}, {L"Fecha", 64}, {L"Monto", 70, true}, {L"Nota", 120}});
        ListView_SetExtendedListViewStyleEx(GetDlgItem(h_, IDC_PT_ANTICIPOS), LVS_EX_CHECKBOXES, LVS_EX_CHECKBOXES);
        intentar(h_, [&] {
            anticipos_ = repo().anticipos(t_.id, true);
            std::reverse(anticipos_.begin(), anticipos_.end());  // los más viejos primero
            for (const auto& a : anticipos_) {
                const int fila = lvAgregar(h_, IDC_PT_ANTICIPOS,
                                           {numeroAnticipoTrabajador(a.numero), a.fecha.texto(), formatoLempiras(a.monto),
                                            a.observaciones},
                                           a.id);
                ListView_SetCheckState(GetDlgItem(h_, IDC_PT_ANTICIPOS), fila, TRUE);  // por defecto se descuentan
            }
            ponerTexto(h_, IDC_PT_CAJA, "En la caja de operaciones hay " + formatoLempiras(saldoOperaciones(Fecha::hoy())) + ".");
        });
        listo_ = true;
        cambiarModalidad();
        enfocar(h_, IDC_PT_CANTIDAD);
    }
    bool alComando(int id, int codigo) override {
        switch (id) {
            case IDC_PT_DIA:
            case IDC_PT_HORA:
                if (codigo == BN_CLICKED) cambiarModalidad();
                return true;
            case IDC_PT_CANTIDAD:
            case IDC_PT_TARIFA:
                if (codigo == EN_CHANGE) calcular();
                return true;
            default:
                return false;
        }
    }
    bool alNotificar(NMHDR* nm, LRESULT&) override {
        if (nm->idFrom == IDC_PT_ANTICIPOS && nm->code == LVN_ITEMCHANGED && listo_) {
            calcular();
            return true;
        }
        return false;
    }
    bool alAceptar() override {
        PagoTrabajador p;
        p.trabajadorId = t_.id;
        p.fecha = leerFecha(h_, IDC_PT_FECHA);
        p.modalidad = modalidad();
        p.desde = leerFechaOpc(h_, IDC_PT_DESDE);
        p.hasta = leerFechaOpc(h_, IDC_PT_HASTA);
        const auto cantidad = leerDecimal(h_, IDC_PT_CANTIDAD);
        const auto tarifa = leerMonto(h_, IDC_PT_TARIFA);
        if (!cantidad || *cantidad <= 0) {
            mostrarAviso(h_, p.modalidad == PAGO_POR_HORA ? "Escriba las horas trabajadas." : "Escriba los días trabajados.");
            enfocar(h_, IDC_PT_CANTIDAD);
            return false;
        }
        if (!tarifa || *tarifa <= 0) {
            mostrarAviso(h_, "Escriba la tarifa.");
            enfocar(h_, IDC_PT_TARIFA);
            return false;
        }
        p.cantidad = redondear(*cantidad, 2);
        p.tarifa = *tarifa;
        p.observaciones = texto(h_, IDC_PT_OBS);
        const auto ids = elegidos();
        const Centavos bruto = calcularPagoTrabajador(p.cantidad, p.tarifa);
        const Centavos ant = sumaElegidos();
        // Resumen para confirmar antes de pagar.
        std::string r = "¿Pagar a " + t_.nombre + "?\n\n" + nombreModalidad(p.modalidad) + ": " +
                        textoCantidad(p.cantidad, p.modalidad) + " x " + formatoLempiras(p.tarifa) + " = " +
                        formatoLempiras(bruto);
        if (p.desde || p.hasta)
            r += "\nPeríodo: " + (p.desde ? p.desde->texto() : std::string("?")) + " al " +
                 (p.hasta ? p.hasta->texto() : std::string("?"));
        if (ant > 0) r += "\nMenos anticipos (" + std::to_string(ids.size()) + "): " + formatoLempiras(ant);
        r += "\n\nSE ENTREGA: " + formatoLempiras(bruto - ant) + "\nSale de la caja de operaciones y administración.";
        if (bruto - ant < 0) {
            mostrarAviso(h_, "Los anticipos marcados son más que lo ganado. Quite alguno.");
            return false;
        }
        if (!confirmar(h_, r)) return false;
        if (!intentarConSaldo(h_, [&] { repo().registrarPagoTrabajador(p, ids); })) return false;
        pagoId = p.id;
        return true;
    }

private:
    int modalidad() const { return IsDlgButtonChecked(h_, IDC_PT_HORA) == BST_CHECKED ? PAGO_POR_HORA : PAGO_POR_DIA; }
    void cambiarModalidad() {
        const int m = modalidad();
        ponerTexto(h_, IDC_PT_LBL_CANT, m == PAGO_POR_HORA ? "Horas trabajadas:" : "Días trabajados:");
        const Centavos tarifa = t_.tarifa(m);
        ponerTexto(h_, IDC_PT_TARIFA, tarifa > 0 ? formatoMonto(tarifa) : std::string());
        calcular();
    }
    std::vector<long> elegidos() const {
        std::vector<long> r;
        HWND lv = GetDlgItem(h_, IDC_PT_ANTICIPOS);
        const int n = ListView_GetItemCount(lv);
        for (int i = 0; i < n; ++i)
            if (ListView_GetCheckState(lv, i)) r.push_back(static_cast<long>(lvDato(h_, IDC_PT_ANTICIPOS, i)));
        return r;
    }
    Centavos sumaElegidos() const {
        Centavos s = 0;
        for (long id : elegidos())
            for (const auto& a : anticipos_)
                if (a.id == id) s += a.monto;
        return s;
    }
    void calcular() {
        if (!listo_) return;
        const auto cantidad = leerDecimal(h_, IDC_PT_CANTIDAD);
        const auto tarifa = leerMonto(h_, IDC_PT_TARIFA);
        const Centavos ant = sumaElegidos();
        if (!cantidad || !tarifa || *cantidad <= 0 || *tarifa <= 0) {
            ponerTexto(h_, IDC_PT_CALCULO, ant > 0 ? "Anticipos a descontar: " + formatoLempiras(ant) : std::string());
            colorTexto(IDC_PT_CALCULO, COLOR_GRIS);
            return;
        }
        const int m = modalidad();
        const Centavos bruto = calcularPagoTrabajador(redondear(*cantidad, 2), *tarifa);
        std::string t = "Ganado: " + textoCantidad(redondear(*cantidad, 2), m) + " x " + formatoLempiras(*tarifa) + " = " +
                        formatoLempiras(bruto);
        t += "\nMenos anticipos: " + formatoLempiras(ant);
        t += "\nSe entrega: " + formatoLempiras(bruto - ant);
        ponerTexto(h_, IDC_PT_CALCULO, t);
        colorTexto(IDC_PT_CALCULO, bruto - ant < 0 ? COLOR_ROJO : COLOR_CAFE);
        InvalidateRect(GetDlgItem(h_, IDC_PT_CALCULO), nullptr, TRUE);
    }
    Trabajador t_;
    std::vector<AnticipoTrabajador> anticipos_;
    bool listo_ = false;
};

// ================================================================ Pestaña
class PaginaTrabajadores : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Trabajadores"; }

    void alIniciar() override {
        controlEstirable_ = IDC_W_HIST;
        lvConfigurar(h_, IDC_W_LISTA,
                     {{L"Nombre", 110}, {L"Cargo", 56}, {L"Por día", 52, true}, {L"Por hora", 48, true},
                      {L"Anticipos", 56, true}});
        lvConfigurar(h_, IDC_W_HIST,
                     {{L"Número", 62},
                      {L"Fecha", 56},
                      {L"Trabajador", 120},
                      {L"Tipo", 50},
                      {L"Detalle", 150},
                      {L"Ganado", 66, true},
                      {L"Anticipos", 60, true},
                      {L"Entregado", 68, true},
                      {L"Estado", 90}});
        periodo_.configurar(h_, IDC_W_PERIODO, IDC_W_DESDE, IDC_W_A, IDC_W_HASTA, PERIODO_MES);
        ponerFuente(h_, IDC_W_NOMBRE, fuenteNegrita());
        colorTexto(IDC_W_NOMBRE, COLOR_CAFE);
    }

    void alMostrar() override {
        periodo_.actualizar();
        listarTrabajadores();
        listarHistorial();
    }

    bool alComando(int id, int codigo) override {
        if (periodo_.comando(id, codigo)) {
            listarHistorial();
            return true;
        }
        switch (id) {
            case IDC_W_NUEVO:
                nuevo();
                return true;
            case IDC_W_EDITAR:
                editar();
                return true;
            case IDC_W_ACTIVAR:
                activar();
                return true;
            case IDC_W_INACTIVOS:
                listarTrabajadores();
                return true;
            case IDC_W_SOLO:
                listarHistorial();
                return true;
            case IDC_W_PAGAR:
                pagar();
                return true;
            case IDC_W_ANTICIPO:
                anticipo();
                return true;
            case IDC_W_VER:
                verComprobante();
                return true;
            case IDC_W_ANULAR:
                anular();
                return true;
            case IDC_W_REPORTE:
                reporte();
                return true;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (periodo_.notificacion(nm)) {
            listarHistorial();
            r = 0;
            return true;
        }
        if (nm->idFrom == IDC_W_LISTA) {
            if (nm->code == LVN_ITEMCHANGED) {
                const auto* it = reinterpret_cast<NMLISTVIEW*>(nm);
                if (it->uChanged & LVIF_STATE) {
                    mostrarResumen();
                    if (IsDlgButtonChecked(h_, IDC_W_SOLO) == BST_CHECKED) listarHistorial();
                }
                return false;
            }
            if (nm->code == NM_DBLCLK) {
                editar();
                return true;
            }
            return colorearFilas(nm, coloresTrab_, r);
        }
        if (nm->idFrom == IDC_W_HIST) {
            if (nm->code == NM_DBLCLK) {
                verComprobante();
                return true;
            }
            return colorearFilas(nm, coloresHist_, r);
        }
        return false;
    }

private:
    // En el historial, los anticipos llevan el Id en negativo para distinguirlos de los pagos.
    long trabajadorElegido() const { return static_cast<long>(lvDatoSeleccionado(h_, IDC_W_LISTA, 0)); }
    std::optional<Trabajador> elegido() const {
        const long id = trabajadorElegido();
        for (const auto& t : trabajadores_)
            if (t.id == id) return t;
        return std::nullopt;
    }

    void listarTrabajadores(long seleccionar = -1) {
        const long antes = seleccionar >= 0 ? seleccionar : trabajadorElegido();
        intentar(h_, [&] {
            trabajadores_ = repo().trabajadores(IsDlgButtonChecked(h_, IDC_W_INACTIVOS) == BST_CHECKED);
            lvLimpiar(h_, IDC_W_LISTA);
            coloresTrab_.clear();
            int fila = 0, elegir = -1;
            for (const auto& t : trabajadores_) {
                const auto r = repo().resumenTrabajador(t.id);
                lvAgregar(h_, IDC_W_LISTA,
                          {t.nombre + (t.activo ? "" : " (desactivado)"), t.cargo,
                           t.tarifaDia ? formatoLempiras(t.tarifaDia) : "—", t.tarifaHora ? formatoLempiras(t.tarifaHora) : "—",
                           r.anticiposPendientes ? formatoLempiras(r.anticiposPendientes) : ""},
                          t.id);
                if (!t.activo) coloresTrab_[t.id] = COLOR_GRIS;
                if (t.id == antes) elegir = fila;
                ++fila;
            }
            if (elegir < 0 && !trabajadores_.empty()) elegir = 0;
            if (elegir >= 0) lvSeleccionar(h_, IDC_W_LISTA, elegir);
        });
        mostrarResumen();
    }

    void mostrarResumen() {
        const auto t = elegido();
        habilitar(h_, IDC_W_EDITAR, t.has_value());
        habilitar(h_, IDC_W_ACTIVAR, t.has_value());
        habilitar(h_, IDC_W_PAGAR, t && t->activo);
        habilitar(h_, IDC_W_ANTICIPO, t && t->activo);
        if (!t) {
            ponerTexto(h_, IDC_W_NOMBRE, trabajadores_.empty() ? "Todavía no hay trabajadores" : "Elija un trabajador");
            ponerTexto(h_, IDC_W_RESUMEN, trabajadores_.empty() ? "Registre a cada trabajador con \"Nuevo...\": nombre y "
                                                                  "su tarifa por día o por hora."
                                                                : "");
            ponerTexto(h_, IDC_W_ACTIVAR, "Desactivar");
            return;
        }
        ponerTexto(h_, IDC_W_ACTIVAR, t->activo ? "Desactivar" : "Activar");
        ponerTexto(h_, IDC_W_NOMBRE, t->nombre + (t->activo ? "" : "  (desactivado)"));
        intentar(h_, [&] {
            const auto r = repo().resumenTrabajador(t->id);
            ponerTexto(h_, IDC_W_RESUMEN,
                       "Pagos hechos: " + std::to_string(r.pagos) + "   ·   ganado " + formatoLempiras(r.bruto) +
                           "\nEntregado en pagos: " + formatoLempiras(r.pagado) +
                           "\nAnticipos dados: " + formatoLempiras(r.anticiposEntregados) +
                           "\nYa descontados: " + formatoLempiras(r.anticiposDescontados) +
                           "\nPendientes de descontar: " + formatoLempiras(r.anticiposPendientes));
            colorTexto(IDC_W_RESUMEN, r.anticiposPendientes > 0 ? COLOR_NARANJA : COLOR_CAFE);
        });
    }

    void listarHistorial() {
        const long soloDe = IsDlgButtonChecked(h_, IDC_W_SOLO) == BST_CHECKED ? trabajadorElegido() : 0;
        if (IsDlgButtonChecked(h_, IDC_W_SOLO) == BST_CHECKED && !soloDe) {
            lvLimpiar(h_, IDC_W_HIST);
            ponerTexto(h_, IDC_W_TOTALES, "Elija un trabajador arriba.");
            return;
        }
        intentar(h_, [&] {
            pagos_ = repo().pagosTrabajadores(periodo_.desde(), periodo_.hasta(), soloDe);
            anticipos_ = repo().anticiposEntre(periodo_.desde(), periodo_.hasta(), soloDe);
        });
        struct Fila {
            Fecha fecha;
            std::string numero;
            std::vector<std::string> celdas;
            LPARAM dato;
            COLORREF color;
        };
        std::vector<Fila> filas;
        Centavos pagado = 0, entregadoAnt = 0, ganado = 0;
        int nPagos = 0;
        for (const auto& p : pagos_) {
            std::string detalle = textoCantidad(p.cantidad, p.modalidad) + " x " + formatoLempiras(p.tarifa);
            filas.push_back({p.fecha, numeroPagoTrabajador(p.numero),
                             {numeroPagoTrabajador(p.numero), p.fecha.texto(), p.trabajadorNombre, "Pago", detalle,
                              formatoLempiras(p.bruto), p.anticipos ? formatoLempiras(p.anticipos) : "",
                              formatoLempiras(p.neto), p.anulado ? "Anulado" : "Pagado"},
                             static_cast<LPARAM>(p.id), p.anulado ? COLOR_GRIS : COLOR_CAFE});
            if (!p.anulado) {
                ++nPagos;
                pagado += p.neto;
                ganado += p.bruto;
            }
        }
        for (const auto& a : anticipos_) {
            const std::string estado = a.anulado ? "Anulado"
                                       : a.pagoId ? "Descontado (" + numeroPagoTrabajador(a.pagoNumero) + ")"
                                                  : std::string("Pendiente");
            filas.push_back({a.fecha, numeroAnticipoTrabajador(a.numero),
                             {numeroAnticipoTrabajador(a.numero), a.fecha.texto(), a.trabajadorNombre, "Anticipo",
                              a.observaciones, "", "", formatoLempiras(a.monto), estado},
                             static_cast<LPARAM>(-a.id), a.anulado ? COLOR_GRIS : (a.pagoId ? COLOR_CAFE : COLOR_NARANJA)});
            if (!a.anulado) entregadoAnt += a.monto;
        }
        std::stable_sort(filas.begin(), filas.end(), [](const Fila& x, const Fila& y) {
            if (x.fecha != y.fecha) return y.fecha < x.fecha;  // más recientes primero
            return y.numero < x.numero;
        });
        lvLimpiar(h_, IDC_W_HIST);
        coloresHist_.clear();
        for (const auto& f : filas) {
            lvAgregar(h_, IDC_W_HIST, f.celdas, f.dato);
            coloresHist_[f.dato] = f.color;
        }
        ponerTexto(h_, IDC_W_TOTALES,
                   std::to_string(nPagos) + (nPagos == 1 ? " pago" : " pagos") + " · ganado " + formatoLempiras(ganado) +
                       " · entregado en pagos " + formatoLempiras(pagado) + " · anticipos dados " +
                       formatoLempiras(entregadoAnt) + " · salió de la caja " + formatoLempiras(pagado + entregadoAnt));
    }

    void nuevo() {
        Trabajador t;
        DlgTrabajador d(t);
        if (d.mostrar(h_, IDD_TRABAJADOR) != IDOK) return;
        listarTrabajadores(d.t_.id);
    }

    void editar() {
        const auto t = elegido();
        if (!t) {
            mostrarAviso(h_, "Elija un trabajador de la lista.");
            return;
        }
        DlgTrabajador d(*t);
        if (d.mostrar(h_, IDD_TRABAJADOR) == IDOK) listarTrabajadores(t->id);
    }

    void activar() {
        const auto t = elegido();
        if (!t) return;
        if (t->activo) {
            const auto r = repo().resumenTrabajador(t->id);
            std::string q = "¿Desactivar a " + t->nombre + "? Ya no aparecerá para pagarle; su historial se conserva.";
            if (r.anticiposPendientes > 0)
                q += "\n\n¡Atención! Tiene " + formatoLempiras(r.anticiposPendientes) + " en anticipos sin descontar.";
            if (!confirmar(h_, q)) return;
        }
        if (intentar(h_, [&] { repo().activarTrabajador(t->id, !t->activo); })) listarTrabajadores(t->id);
    }

    void pagar() {
        const auto t = elegido();
        if (!t) return;
        DlgPago d(*t);
        if (d.mostrar(h_, IDD_PAGO_TRABAJADOR) != IDOK) return;
        listarTrabajadores(t->id);
        listarHistorial();
        if (confirmar(h_, "Pago registrado. ¿Ver el comprobante para imprimirlo y que el trabajador lo firme?"))
            verComprobantePago(h_, d.pagoId);
    }

    void anticipo() {
        const auto t = elegido();
        if (!t) return;
        DlgAnticipo d(*t);
        if (d.mostrar(h_, IDD_ANTICIPO) != IDOK) return;
        listarTrabajadores(t->id);
        listarHistorial();
        if (confirmar(h_, "Anticipo registrado. ¿Ver el comprobante para imprimirlo y que el trabajador lo firme?"))
            verComprobanteAnticipo(h_, d.anticipoId);
    }

    void verComprobante() {
        const LPARAM dato = lvDatoSeleccionado(h_, IDC_W_HIST, 0);
        if (!dato) {
            mostrarAviso(h_, "Elija un pago o un anticipo de la lista de abajo.");
            return;
        }
        if (dato > 0)
            verComprobantePago(h_, static_cast<long>(dato));
        else
            verComprobanteAnticipo(h_, static_cast<long>(-dato));
    }

    void anular() {
        const LPARAM dato = lvDatoSeleccionado(h_, IDC_W_HIST, 0);
        if (!dato) {
            mostrarAviso(h_, "Elija en la lista de abajo el pago o el anticipo que desea anular.");
            return;
        }
        std::string pregunta;
        if (dato > 0) {
            const auto p = repo().pagoTrabajadorPorId(static_cast<long>(dato));
            if (!p) return;
            if (p->anulado) return mostrarInfo(h_, "Ese pago ya está anulado.");
            pregunta = "¿Anular el pago " + numeroPagoTrabajador(p->numero) + " a " + p->trabajadorNombre + "?\n\n" +
                       formatoLempiras(p->neto) + " regresan a la caja de operaciones (con fecha de hoy).";
            if (p->anticipos > 0) pregunta += "\nLos anticipos que se descontaron vuelven a quedar pendientes.";
        } else {
            const auto a = repo().anticipoPorId(static_cast<long>(-dato));
            if (!a) return;
            if (a->anulado) return mostrarInfo(h_, "Ese anticipo ya está anulado.");
            if (a->pagoId)
                return mostrarAviso(h_, "Ese anticipo ya se descontó en el pago " + numeroPagoTrabajador(a->pagoNumero) +
                                            ". Para anularlo, primero anule ese pago.");
            pregunta = "¿Anular el anticipo " + numeroAnticipoTrabajador(a->numero) + " de " + a->trabajadorNombre + "?\n\n" +
                       formatoLempiras(a->monto) + " regresan a la caja de operaciones (con fecha de hoy).";
        }
        pregunta += "\nQueda en el historial marcado como anulado.";
        if (!confirmar(h_, pregunta)) return;
        if (!autorizar(h_, dato > 0 ? "anular un pago a trabajador" : "anular un anticipo")) return;
        const auto motivo = pedirTexto(h_, "Anular", "Escriba el motivo de la anulación:");
        if (!motivo) return;
        const bool ok = intentar(h_, [&] {
            if (dato > 0)
                repo().anularPagoTrabajador(static_cast<long>(dato), *motivo, Fecha::hoy());
            else
                repo().anularAnticipo(static_cast<long>(-dato), *motivo, Fecha::hoy());
        });
        if (ok) {
            listarTrabajadores();
            listarHistorial();
        }
    }

    void reporte() {
        const long soloDe = IsDlgButtonChecked(h_, IDC_W_SOLO) == BST_CHECKED ? trabajadorElegido() : 0;
        std::string nombre;
        if (soloDe)
            if (const auto t = elegido()) nombre = t->nombre;
        Documento doc;
        if (intentar(h_, [&] {
                doc = docReporteTrabajadores(repo().empresa(), periodo_.desde(), periodo_.hasta(), nombre, pagos_, anticipos_,
                                             repo().resumenTrabajador(soloDe).anticiposPendientes);
            }))
            generarYMostrar(h_, doc);
    }

    SelectorPeriodo periodo_;
    std::vector<Trabajador> trabajadores_;
    std::vector<PagoTrabajador> pagos_;
    std::vector<AnticipoTrabajador> anticipos_;
    std::map<LPARAM, COLORREF> coloresTrab_, coloresHist_;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaTrabajadores() { return std::make_unique<PaginaTrabajadores>(); }

}  // namespace bu::win
