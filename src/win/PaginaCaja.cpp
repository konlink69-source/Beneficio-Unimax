// Pestaña "Caja": las dos cajas (compra de café y operaciones), cada una con su apertura, entradas, salidas,
// dinero contado y cierre. Se elige cuál ver arriba.
#include "core/Documentos.h"
#include "win/App.h"
#include "win/Dialogos.h"
#include "win/Excel.h"
#include "win/Nube.h"
#include "win/Paginas.h"
#include "win/Sesion.h"
#include "win/Tema.h"
#include "win/resource.h"

namespace bu::win {

namespace {

class PaginaCaja : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Caja"; }

    void alIniciar() override {
        controlEstirable_ = IDC_K_LISTA;
        comboAgregar(h_, IDC_K_CAJA, nombreCaja(CAJA_CAFE), CAJA_CAFE);
        comboAgregar(h_, IDC_K_CAJA, nombreCaja(CAJA_OPERACIONES), CAJA_OPERACIONES);
        comboSeleccionar(h_, IDC_K_CAJA, CAJA_CAFE);
        configurarFecha(h_, IDC_K_FECHA);
        ponerFecha(h_, IDC_K_FECHA, Fecha::hoy());
        lvConfigurar(h_, IDC_K_LISTA,
                     {{L"Hora", 36},
                      {L"Tipo", 44},
                      {L"Cuenta", 56},
                      {L"Origen", 76},
                      {L"Concepto", 200},
                      {L"Referencia", 80},
                      {L"Entrada", 70, true},
                      {L"Salida", 70, true},
                      {L"Usuario", 54}});
        ponerFuente(h_, IDC_K_ESTADO, fuenteNegrita());
        ponerFuente(h_, IDC_K_ESPERADO, fuenteGrande());
        ponerFuente(h_, IDC_K_DIFERENCIA, fuenteNegrita());
        colorTexto(IDC_K_ESPERADO, COLOR_CAFE);
        colorTexto(IDC_K_AVISO, COLOR_ROJO);
        colorTexto(IDC_K_CUENTAS, tema::CAFE_CLARO);
        ponerFuente(h_, IDC_K_APERTURA_INFO, fuenteNegrita());
        ponerFuente(h_, IDC_K_CUENTAS, fuenteNegrita());
    }

    void alMostrar() override {
        // Desde Inicio se puede pedir ver una caja en particular.
        if (const int c = App::instancia().tomarCajaPedida()) comboSeleccionar(h_, IDC_K_CAJA, c);
        cargar(true);
    }

    bool alComando(int id, int codigo) override {
        switch (id) {
            case IDC_K_CAJA:
                if (codigo == CBN_SELCHANGE) cargar(true);
                return true;
            case IDC_K_TRASPASO:
                if (dialogoTraspaso(h_, leerFecha(h_, IDC_K_FECHA), caja())) cargar(false);
                return true;
            case IDC_K_HOY:
                ponerFecha(h_, IDC_K_FECHA, Fecha::hoy());
                cargar(true);
                return true;
            case IDC_K_CONTADO:
                if (codigo == EN_CHANGE) actualizarDiferencia();
                return true;
            case IDC_K_CERRAR:
                cerrar();
                return true;
            case IDC_K_ABRIR:
                registrarApertura();
                return true;
            case IDC_K_REABRIR:
                reabrir();
                return true;
            case IDC_K_MOV:
                if (dialogoMovimiento(h_, leerFecha(h_, IDC_K_FECHA), caja())) cargar(false);
                return true;
            case IDC_K_ELIMINAR:
                eliminar();
                return true;
            case IDC_K_REPORTE:
                imprimir();
                return true;
            default:
                return false;
        }
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (nm->idFrom == IDC_K_FECHA && nm->code == DTN_DATETIMECHANGE) {
            cargar(true);
            r = 0;
            return true;
        }
        if (nm->idFrom == IDC_K_LISTA) return colorearFilas(nm, colores_, r);
        return false;
    }

    void alAceptar() override {
        if (GetFocus() == GetDlgItem(h_, IDC_K_CONTADO) && IsWindowEnabled(GetDlgItem(h_, IDC_K_CERRAR))) cerrar();
        if (GetFocus() == GetDlgItem(h_, IDC_K_APERTURA) && IsWindowEnabled(GetDlgItem(h_, IDC_K_ABRIR))) registrarApertura();
    }

private:
    int caja() const { return static_cast<int>(comboDato(h_, IDC_K_CAJA, CAJA_CAFE)); }

    void cargar(bool limpiarContado) {
        const Fecha f = leerFecha(h_, IDC_K_FECHA);
        const int k = caja();
        resumen_ = repo().resumenCaja(f, k);
        ponerTexto(h_, IDC_K_INICIAL, formatoLempiras(resumen_.cierre ? resumen_.cierre->saldoInicial : resumen_.saldoInicial));
        ponerTexto(h_, IDC_K_INGRESOS, formatoLempiras(resumen_.ingresos));
        ponerTexto(h_, IDC_K_EGRESOS, formatoLempiras(resumen_.egresos));
        ponerTexto(h_, IDC_K_ESPERADO, formatoLempiras(resumen_.cierre ? resumen_.cierre->saldoEsperado : resumen_.esperado));

        const bool cerrada = resumen_.cierre.has_value();
        if (cerrada) {
            ponerTexto(h_, IDC_K_ESTADO, resumen_.cierre->combinado ? "CERRADA (con las dos cajas juntas)"
                                                                  : "CAJA CERRADA (" + resumen_.cierre->hora.substr(0, 5) + ")");
            colorTexto(IDC_K_ESTADO, COLOR_ROJO);
            ponerTexto(h_, IDC_K_CONTADO, formatoMonto(resumen_.cierre->efectivoContado));
            ponerTexto(h_, IDC_K_NOTAS, resumen_.cierre->notas);
        } else if (resumen_.bloqueada) {
            ponerTexto(h_, IDC_K_ESTADO, "BLOQUEADA (hay un cierre posterior)");
            colorTexto(IDC_K_ESTADO, COLOR_GRIS);
        } else {
            ponerTexto(h_, IDC_K_ESTADO, "CAJA ABIERTA");
            colorTexto(IDC_K_ESTADO, COLOR_VERDE);
            if (limpiarContado) {
                ponerTexto(h_, IDC_K_CONTADO, "");
                ponerTexto(h_, IDC_K_NOTAS, "");
            }
        }
        // Apertura: lo que escribió la cajera comparado con lo que quedó del cierre anterior.
        ponerTexto(h_, IDC_K_ANTERIOR, formatoLempiras(resumen_.saldoAnterior));
        if (resumen_.apertura) {
            ponerTexto(h_, IDC_K_APERTURA, formatoMonto(*resumen_.apertura));
            const Centavos dif = *resumen_.apertura - resumen_.saldoAnterior;
            if (dif == 0) {
                ponerTexto(h_, IDC_K_APERTURA_INFO, "Apertura registrada: coincide con lo que quedó.");
                colorTexto(IDC_K_APERTURA_INFO, COLOR_VERDE);
            } else {
                ponerTexto(h_, IDC_K_APERTURA_INFO, "Abre con " + formatoLempiras(dif > 0 ? dif : -dif) +
                                                        (dif > 0 ? " más" : " menos") + " de lo que quedó.");
                colorTexto(IDC_K_APERTURA_INFO, COLOR_ROJO);
            }
            ponerTexto(h_, IDC_K_ABRIR, "Corregir apertura");
        } else {
            if (limpiarContado) ponerTexto(h_, IDC_K_APERTURA, "");
            ponerTexto(h_, IDC_K_APERTURA_INFO,
                       cerrada || resumen_.bloqueada ? "" : "Cuente el dinero al abrir y regístrelo aquí.");
            colorTexto(IDC_K_APERTURA_INFO, COLOR_GRIS);
            ponerTexto(h_, IDC_K_ABRIR, "Registrar apertura");
        }
        soloLectura(h_, IDC_K_APERTURA, cerrada || resumen_.bloqueada);
        habilitar(h_, IDC_K_ABRIR, !cerrada && !resumen_.bloqueada);
        // Caja de café: salidas por cuenta (uva y pergamino). Caja de operaciones: qué se registra en ella.
        if (k == CAJA_CAFE) {
            auto cuenta = [&](const char* nombre, int i) {
                return std::string(nombre) + " +" + formatoLempiras(resumen_.ingresosCuenta[i]) + " −" +
                       formatoLempiras(resumen_.egresosCuenta[i]);
            };
            ponerTexto(h_, IDC_K_CUENTAS, cuenta("Uva", CATEGORIA_UVA) + "   " + cuenta("Pergamino", CATEGORIA_PERGAMINO));
        } else {
            ponerTexto(h_, IDC_K_CUENTAS, "Préstamos, adelantos, abonos y pagos a trabajadores.");
        }
        soloLectura(h_, IDC_K_CONTADO, cerrada || resumen_.bloqueada);
        soloLectura(h_, IDC_K_NOTAS, cerrada || resumen_.bloqueada);
        habilitar(h_, IDC_K_CERRAR, !resumen_.bloqueada);
        habilitar(h_, IDC_K_REABRIR, cerrada && !resumen_.cierre->combinado);
        habilitar(h_, IDC_K_MOV, !resumen_.bloqueada);
        habilitar(h_, IDC_K_TRASPASO, !resumen_.bloqueada);
        habilitar(h_, IDC_K_ELIMINAR, !resumen_.bloqueada);
        actualizarDiferencia();

        std::string aviso;
        if (!resumen_.cierreAnterior)
            aviso = k == CAJA_CAFE
                        ? "Primer día de uso: el saldo inicial es el \"Saldo inicial de la caja\" de la pestaña Configuración."
                        : "Primer día de esta caja: empieza en cero. Ponga el dinero con \"Entrada / salida manual\" o con un traspaso.";
        if (const auto pendiente = repo().diaSinCerrar(f, k))
            aviso = "¡Atención! La caja del " + pendiente->texto() +
                    " no se cerró; sus movimientos ya están sumados en el saldo inicial de este día.";
        if ((resumen_.cierre ? resumen_.cierre->efectivoContado : resumen_.esperado) < 0)
            aviso = "¡Atención! Esta caja está en negativo." + (aviso.empty() ? "" : "\n" + aviso);
        if (f == Fecha::hoy() && k == CAJA_CAFE) {
            App::instancia().actualizarCaja();
            if (App::instancia().cajaBaja())
                aviso = "¡Atención! Hay " + formatoLempiras(resumen_.cierre ? resumen_.cierre->efectivoContado : resumen_.esperado) +
                        " en caja, menos del mínimo de " + formatoLempiras(App::instancia().minimoCaja()) + "." +
                        (aviso.empty() ? "" : "\n" + aviso);
        }
        ponerTexto(h_, IDC_K_AVISO, aviso);

        lvLimpiar(h_, IDC_K_LISTA);
        colores_.clear();
        movimientos_ = repo().movimientos(f, k);
        for (const auto& m : movimientos_) {
            const bool entrada = m.tipo == TipoMovimiento::Ingreso;
            lvAgregar(h_, IDC_K_LISTA,
                      {m.hora.substr(0, 5), entrada ? "Entrada" : "Salida", nombreCuenta(m.categoria),
                       nombreOrigenMovimiento(m.origen), m.concepto,
                       m.referencia, entrada ? formatoLempiras(m.monto) : std::string(),
                       entrada ? std::string() : formatoLempiras(m.monto), m.usuario},
                      m.id);
            colores_[m.id] = entrada ? COLOR_VERDE : COLOR_ROJO;
        }
    }

    void actualizarDiferencia() {
        const Centavos esperado = resumen_.cierre ? resumen_.cierre->saldoEsperado : resumen_.esperado;
        if (vacio(h_, IDC_K_CONTADO)) {
            ponerTexto(h_, IDC_K_DIFERENCIA, "Cuente el dinero y escríbalo.");
            colorTexto(IDC_K_DIFERENCIA, COLOR_GRIS);
            return;
        }
        const auto contado = leerMonto(h_, IDC_K_CONTADO);
        if (!contado) {
            ponerTexto(h_, IDC_K_DIFERENCIA, "Monto inválido");
            colorTexto(IDC_K_DIFERENCIA, COLOR_ROJO);
            return;
        }
        const Centavos d = *contado - esperado;
        if (d == 0) {
            ponerTexto(h_, IDC_K_DIFERENCIA, "Cuadra exacto");
            colorTexto(IDC_K_DIFERENCIA, COLOR_VERDE);
        } else {
            ponerTexto(h_, IDC_K_DIFERENCIA, (d > 0 ? "Sobran " : "Faltan ") + formatoLempiras(d > 0 ? d : -d));
            colorTexto(IDC_K_DIFERENCIA, COLOR_ROJO);
        }
    }

    void cerrar() {
        const Fecha f = leerFecha(h_, IDC_K_FECHA);
        const auto contado = leerMonto(h_, IDC_K_CONTADO);
        if (!contado) {
            mostrarAviso(h_, "Escriba el dinero contado en caja antes de cerrar.");
            enfocar(h_, IDC_K_CONTADO);
            return;
        }
        const Centavos diferencia = *contado - resumen_.esperado;
        std::string pregunta = "¿Cerrar la " + std::string(nombreCaja(caja())) + " del " + f.texto() + "?\n\nDebe haber: " + formatoLempiras(resumen_.esperado) +
                               "\nContado: " + formatoLempiras(*contado) + "\nDiferencia: " + formatoLempiras(diferencia) +
                               "\n\nDespués del cierre no se pueden registrar más movimientos con esa fecha "
                               "(salvo que reabra la caja). Lo contado será el saldo inicial del día siguiente.";
        if (!confirmar(h_, pregunta)) return;
        if (!intentar(h_, [&] { repo().cerrarCaja(f, *contado, texto(h_, IDC_K_NOTAS), caja()); })) return;
        // Respaldo con fecha en Google Drive (en segundo plano, no hay que esperar).
        App::instancia().respaldoAutomatico();
        Nube::instancia().respaldoCierreCaja();
        cargar(false);
        if (confirmar(h_, "Caja cerrada. ¿Desea abrir el reporte del cierre en Excel para imprimirlo?")) imprimir();
    }

    void registrarApertura() {
        const Fecha f = leerFecha(h_, IDC_K_FECHA);
        const auto monto = leerMonto(h_, IDC_K_APERTURA);
        if (!monto || *monto < 0) {
            mostrarAviso(h_, "Escriba el dinero con que abre la caja.");
            enfocar(h_, IDC_K_APERTURA);
            return;
        }
        const Centavos dif = *monto - resumen_.saldoAnterior;
        if (dif != 0 && !confirmar(h_, "Lo que escribió (" + formatoLempiras(*monto) + ") no coincide con lo que quedó en el "
                                       "cierre anterior (" + formatoLempiras(resumen_.saldoAnterior) + "). Diferencia: " +
                                       formatoLempiras(dif) + ".\n\n¿Registrar la apertura de todas formas?"))
            return;
        if (intentar(h_, [&] { repo().registrarApertura(f, *monto, caja()); })) cargar(false);
    }

    void reabrir() {
        const Fecha f = leerFecha(h_, IDC_K_FECHA);
        if (!confirmar(h_, "¿Reabrir la " + std::string(nombreCaja(caja())) + " del " + f.texto() +
                               "? Se borrará el cierre y podrá registrar movimientos de nuevo."))
            return;
        if (!autorizar(h_, "reabrir la caja")) return;
        if (intentar(h_, [&] { repo().reabrirCaja(f, caja()); })) cargar(false);
    }

    void eliminar() {
        const long id = static_cast<long>(lvDatoSeleccionado(h_, IDC_K_LISTA, 0));
        if (!id) {
            mostrarAviso(h_, "Seleccione en la lista el movimiento que desea eliminar o anular.");
            return;
        }
        const MovimientoCaja* m = nullptr;
        for (const auto& x : movimientos_)
            if (x.id == id) m = &x;
        if (!m) return;
        // Traspaso: se anula (quedan a la vista el traspaso y su devolución).
        if (m->origen == "TRASPASO") {
            if (!confirmar(h_, "¿Anular el " + m->referencia + " por " + formatoLempiras(m->monto) +
                                   "? El dinero regresa a la caja de donde salió (con fecha de hoy)."))
                return;
            if (!autorizar(h_, "anular un traspaso entre cajas")) return;
            if (intentarConSaldo(h_, [&] { repo().anularTraspaso(id, Fecha::hoy()); })) cargar(false);
            return;
        }
        if (m->origen == "PAGO_TRABAJADOR" || m->origen == "ANTICIPO") {
            mostrarInfo(h_, "Este movimiento es de " + m->referencia +
                                ". Se anula en la pestaña Trabajadores (así el pago o el anticipo queda anulado también).");
            return;
        }
        if (m->origen == "PRESTAMO" || m->origen == "ABONO") {
            mostrarInfo(h_, "Este movimiento es de una deuda (" + m->referencia +
                                "). Se anula en la pestaña Deudas: anulando el abono o la deuda.");
            return;
        }
        if (m->origen == "ANULACION") {
            mostrarInfo(h_, "Es una anulación: deja a la vista que algo se devolvió. No se borra.");
            return;
        }
        // Pago de un comprobante: se borra el comprobante completo (si no, la caja y la factura no cuadran).
        std::optional<long> factura;
        intentar(h_, [&] { factura = repo().facturaDeMovimiento(id); });
        if (factura) {
            if (borrarComprobante(h_, *factura)) cargar(false);
            return;
        }
        if (!confirmar(h_, "¿Eliminar el movimiento seleccionado?")) return;
        if (!autorizar(h_, "eliminar un movimiento de caja")) return;
        if (intentar(h_, [&] { repo().eliminarMovimientoManual(id); })) cargar(false);
    }

    void imprimir() {
        const Fecha f = leerFecha(h_, IDC_K_FECHA);
        Documento doc;
        const int k = caja();
        if (intentar(h_, [&] { doc = docCierreCaja(repo().empresa(), repo().resumenCaja(f, k), repo().movimientos(f, k)); }))
            generarYMostrar(h_, doc);
    }

    ResumenCaja resumen_;
    std::vector<MovimientoCaja> movimientos_;
    std::map<LPARAM, COLORREF> colores_;
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaCaja() { return std::make_unique<PaginaCaja>(); }

}  // namespace bu::win
