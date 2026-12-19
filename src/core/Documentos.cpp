#include "core/Documentos.h"

#include <algorithm>
#include <cstdio>

#include "core/Identificacion.h"
#include "core/NumeroLetras.h"
#include "core/Texto.h"

namespace bu {

const char* const FMT_TEXTO = "@";
const char* const FMT_LEMPIRAS = "\"L \"#,##0.00";
const char* const FMT_PESO = "#,##0.00";
const char* const FMT_PRECIO = "#,##0.00##";
const char* const FMT_FECHA = "dd/mm/yyyy";
const char* const FMT_ENTERO = "0";

namespace {

Valor L(Centavos c) { return aLempiras(c); }
Valor T(const std::string& s) { return s; }
Valor N(double d) { return d; }
Valor F(const Fecha& f) { return f.vacia() ? Valor() : Valor(f); }
Valor FO(const std::optional<Fecha>& f) { return f ? Valor(*f) : Valor(std::string("Sin fecha")); }


std::string rango(const Fecha& desde, const Fecha& hasta) { return desde.iso() + "_a_" + hasta.iso(); }

void encabezado(Documento& d, const Empresa& e) {
    d.celdas.push_back({"EMPRESA", T(e.nombre)});
    d.celdas.push_back({"EMPRESA_DATOS", T(e.lineaDatos())});
}

}  // namespace

// ------------------------------------------------------------------ Comprobante de compra
Documento docComprobanteCompra(const Empresa& e, const Factura& f, const Cliente& c) {
    Documento d;
    d.plantilla = "Factura.xlsx";
    d.subcarpeta = "Facturas\\" + nombreCarpetaCliente(c.nombre, c.dni);  // una carpeta por cliente
    d.nombreArchivo = "Comprobante_" + f.numeroTexto();
    encabezado(d, e);
    d.celdas.push_back({"NUMERO", T(f.numeroTexto())});
    d.celdas.push_back({"FECHA", F(f.fecha)});
    d.celdas.push_back({"CLIENTE", T(c.nombre)});
    d.celdas.push_back({"DNI", T(c.dni)});
    d.celdas.push_back({"TELEFONO", T(c.telefono)});
    double libras = 0;
    double pagadas = 0;
    double tara = 0;
    int sacos = 0;
    TablaDocumento t;
    t.nombre = "DETALLE";
    // Peso neto (de la báscula) en libras. Lo que se paga y el precio: pergamino por quintal, uva por libra.
    const int tipoU = f.categoria == CATEGORIA_UVA ? CAFE_UVA : CAFE_SECO;
    const auto P = [&](double libras) { return N(redondear(pesoEnUnidad(tipoU, libras), 4)); };
    d.celdas.push_back({"UNIDAD", T(usaQuintales(tipoU) ? "Peso neto en libras; A pagar en quintales (1 qq = 100 lb); precio por quintal."
                                                         : "Pesos en libras; precio por libra.")});
    t.formatos = {FMT_TEXTO, FMT_PRECIO, FMT_TEXTO, FMT_PRECIO, FMT_PRECIO, FMT_LEMPIRAS};
    for (const auto& l : f.lineas) {
        t.filas.push_back({T(nombreTipoCafe(l.tipoCafe)), N(redondear(l.libras, 2)),
                           T(l.descuento > 0 ? formatoPorcentaje(l.descuento) : std::string("—")),
                           P(l.librasPagadas()), N(redondear(precioEnUnidad(tipoU, l.precioLibra), 4)), L(l.subtotal)});
        libras += l.libras;
        pagadas += l.librasPagadas();
        tara += l.tara;
        sacos += l.sacos;
    }
    d.tablas.push_back(t);
    d.celdas.push_back({"TOTAL_BRUTO", N(redondear(libras + tara, 2))});
    d.celdas.push_back({"TOTAL_TARA", N(redondear(tara, 2))});
    d.celdas.push_back({"TOTAL_SACOS", N(sacos)});
    d.celdas.push_back({"TOTAL_LIBRAS", N(redondear(libras, 2))});
    d.celdas.push_back({"TOTAL_PAGAR", P(pagadas)});
    d.celdas.push_back({"TOTAL", L(f.total)});
    d.celdas.push_back({"PAGADO", L(f.pagado)});
    d.celdas.push_back({"SALDO", L(f.saldo)});
    d.celdas.push_back({"VENCE", f.saldo > 0 ? FO(f.vencimientoSaldo) : Valor(std::string("—"))});
    d.celdas.push_back({"TOTAL_LETRAS", T(montoEnLetras(f.total))});
    d.celdas.push_back({"OBSERVACIONES", T(f.observaciones)});
    d.celdas.push_back({"ESTADO", T(f.anulada ? "ANULADO" : "")});
    return d;
}

// ------------------------------------------------------------------ Cierre de caja
Documento docCierreCaja(const Empresa& e, const ResumenCaja& r, const std::vector<MovimientoCaja>& movimientos) {
    Documento d;
    d.plantilla = "CierreCaja.xlsx";
    d.subcarpeta = "Caja";
    d.nombreArchivo = std::string(r.caja == CAJA_OPERACIONES ? "Caja_operaciones_" : "Caja_cafe_") + r.fecha.iso();
    encabezado(d, e);
    d.celdas.push_back({"CAJA", T(nombreCaja(r.caja))});
    d.celdas.push_back({"FECHA", F(r.fecha)});
    d.celdas.push_back({"ESTADO", T(r.cierre ? "CERRADA a las " + r.cierre->hora.substr(0, 5) : "ABIERTA (sin cerrar)")});
    d.celdas.push_back({"SALDO_INICIAL", L(r.cierre ? r.cierre->saldoInicial : r.saldoInicial)});
    d.celdas.push_back({"ANTERIOR", L(r.saldoAnterior)});
    d.celdas.push_back({"INGRESOS", L(r.ingresos)});
    d.celdas.push_back({"EGRESOS", L(r.egresos)});
    d.celdas.push_back({"ESPERADO", L(r.cierre ? r.cierre->saldoEsperado : r.esperado)});
    d.celdas.push_back({"CONTADO", r.cierre ? L(r.cierre->efectivoContado) : Valor(std::string("—"))});
    d.celdas.push_back({"DIFERENCIA", r.cierre ? L(r.cierre->diferencia) : Valor(std::string("—"))});
    d.celdas.push_back({"NOTAS", T(r.cierre ? r.cierre->notas : std::string())});
    // Entradas y salidas de cada cuenta (uva, pergamino y general).
    const char* claves[] = {"GEN", "UVA", "PERG"};
    for (int i = 0; i < 3; ++i) {
        d.celdas.push_back({std::string("ENT_") + claves[i], L(r.ingresosCuenta[i])});
        d.celdas.push_back({std::string("SAL_") + claves[i], L(r.egresosCuenta[i])});
    }
    TablaDocumento t;
    t.nombre = "MOVIMIENTOS";
    t.formatos = {FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_LEMPIRAS, FMT_LEMPIRAS};
    for (const auto& m : movimientos) {
        const bool entrada = m.tipo == TipoMovimiento::Ingreso;
        t.filas.push_back({T(m.hora.substr(0, 5)), T(entrada ? "Entrada" : "Salida"), T(nombreCuenta(m.categoria)),
                           T(nombreOrigenMovimiento(m.origen)), T(m.concepto), T(m.referencia),
                           entrada ? L(m.monto) : Valor(), entrada ? Valor() : L(m.monto)});
    }
    d.tablas.push_back(t);
    return d;
}

// ------------------------------------------------------------------ Estado de cuenta
Documento docEstadoCuenta(const Empresa& e, const Cliente& c, const std::vector<Deuda>& deudas,
                          const std::vector<std::vector<Abono>>& abonosPorDeuda, const Fecha& hoy) {
    Documento d;
    d.plantilla = "EstadoCuenta.xlsx";
    d.subcarpeta = "Estados de cuenta";
    d.nombreArchivo = "EstadoCuenta_" + soloDigitos(c.dni) + "_" + hoy.iso();
    encabezado(d, e);
    d.celdas.push_back({"FECHA", F(hoy)});
    d.celdas.push_back({"CLIENTE", T(c.nombre)});
    d.celdas.push_back({"DNI", T(c.dni)});
    d.celdas.push_back({"TELEFONO", T(c.telefono)});

    Centavos porPagar = 0;
    Centavos porCobrar = 0;
    TablaDocumento td;
    td.nombre = "DEUDAS";
    td.formatos = {FMT_ENTERO, FMT_FECHA, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_FECHA,
                   FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_TEXTO};
    TablaDocumento ta;
    ta.nombre = "ABONOS";
    ta.formatos = {FMT_FECHA, FMT_ENTERO, FMT_TEXTO, FMT_LEMPIRAS, FMT_TEXTO, FMT_TEXTO};
    for (size_t i = 0; i < deudas.size(); ++i) {
        const Deuda& x = deudas[i];
        Centavos abonado = 0;
        if (i < abonosPorDeuda.size()) {
            for (const auto& a : abonosPorDeuda[i]) {
                if (!a.anulado) abonado += a.monto;
                ta.filas.push_back({F(a.fecha), N(static_cast<double>(x.id)), T(nombreTipoDeuda(x.tipo)), L(a.monto),
                                    T(a.nota), T(a.anulado ? "Anulado" : "Válido")});
            }
        }
        if (x.pendiente()) {
            if (x.tipo == TipoDeuda::PorPagar)
                porPagar += x.saldo;
            else
                porCobrar += x.saldo;
        }
        td.filas.push_back({N(static_cast<double>(x.id)), F(x.fecha), T(nombreTipoDeuda(x.tipo)), T(x.origen), T(x.concepto),
                            x.vencimiento ? Valor(*x.vencimiento) : Valor(), L(x.monto), L(abonado),
                            L(x.anulada ? 0 : x.saldo), T(estadoDeuda(x, hoy))});
    }
    d.tablas.push_back(td);
    d.tablas.push_back(ta);
    d.celdas.push_back({"POR_PAGAR", L(porPagar)});
    d.celdas.push_back({"POR_COBRAR", L(porCobrar)});
    std::string conclusion;
    const Centavos neto = porCobrar - porPagar;
    if (neto > 0)
        conclusion = "En total, el cliente le debe al beneficio " + formatoLempiras(neto) + ".";
    else if (neto < 0)
        conclusion = "En total, el beneficio le debe al cliente " + formatoLempiras(-neto) + ".";
    else
        conclusion = (porPagar == 0) ? "El cliente no tiene saldos pendientes." : "Los saldos a favor y en contra se compensan.";
    d.celdas.push_back({"CONCLUSION", T(conclusion)});
    return d;
}

// ------------------------------------------------------------------ Deudas pendientes
Documento docDeudasPendientes(const Empresa& e, const std::vector<Deuda>& deudas, const Fecha& hoy, int categoria) {
    Documento d;
    d.plantilla = "ReporteDeudas.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = "Deudas_pendientes_" + hoy.iso() + (categoria ? std::string("_") + nombreCuenta(categoria) : "");
    encabezado(d, e);
    d.celdas.push_back({"CUENTA", T(categoria ? std::string("Cuenta de ") + (categoria == CATEGORIA_UVA ? "uva" : "pergamino")
                                              : std::string("Cuentas de uva y de pergamino"))});
    d.celdas.push_back({"FECHA", F(hoy)});
    Centavos porPagar = 0;
    Centavos porCobrar = 0;
    int cantPagar = 0;
    int cantCobrar = 0;
    int vencidas = 0;
    TablaDocumento t;
    t.nombre = "DEUDAS";
    t.formatos = {FMT_ENTERO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO,
                  FMT_FECHA, FMT_FECHA, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_TEXTO};
    for (const auto& x : deudas) {
        if (!x.pendiente()) continue;
        if (x.tipo == TipoDeuda::PorPagar) {
            porPagar += x.saldo;
            ++cantPagar;
        } else {
            porCobrar += x.saldo;
            ++cantCobrar;
        }
        if (urgenciaDeuda(x, hoy, 0) == -1) ++vencidas;
        t.filas.push_back({N(static_cast<double>(x.id)), T(x.clienteNombre), T(x.clienteDni),
                           T(std::string(nombreTipoDeuda(x.tipo)) + " · " + nombreCuenta(x.categoria)),
                           T(x.origen), T(x.concepto), F(x.fecha), x.vencimiento ? Valor(*x.vencimiento) : Valor(),
                           L(x.monto), L(x.saldo), T(estadoDeuda(x, hoy))});
    }
    d.tablas.push_back(t);
    d.celdas.push_back({"POR_PAGAR", L(porPagar)});
    d.celdas.push_back({"POR_COBRAR", L(porCobrar)});
    d.celdas.push_back({"CANT_POR_PAGAR", N(cantPagar)});
    d.celdas.push_back({"CANT_POR_COBRAR", N(cantCobrar)});
    d.celdas.push_back({"CANT_VENCIDAS", N(vencidas)});
    return d;
}

// ------------------------------------------------------------------ Compras del período
Documento docReporteCompras(const Empresa& e, const Fecha& desde, const Fecha& hasta,
                            const std::vector<Factura>& todas, const std::vector<FilaCompra>& todasFilas, int categoria) {
    // Solo la cuenta pedida (uva o pergamino), o las dos.
    std::vector<Factura> facturas;
    std::vector<FilaCompra> filas;
    for (const auto& f : todas)
        if (!categoria || f.categoria == categoria) facturas.push_back(f);
    for (const auto& f : todasFilas)
        if (!categoria || f.categoria == categoria) filas.push_back(f);
    Documento d;
    d.plantilla = "ReporteCompras.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = "Compras_" + rango(desde, hasta) + (categoria ? std::string("_") + nombreCuenta(categoria) : "");
    encabezado(d, e);
    d.celdas.push_back({"CUENTA", T(categoria ? std::string("Solo café ") + (categoria == CATEGORIA_UVA ? "uva" : "pergamino")
                                              : std::string("Café uva y pergamino"))});
    d.celdas.push_back({"DESDE", F(desde)});
    d.celdas.push_back({"HASTA", F(hasta)});

    int cantidad = 0;
    Centavos total = 0, pagado = 0, saldo = 0;
    for (const auto& f : facturas) {
        if (f.anulada) continue;
        ++cantidad;
        total += f.total;
        pagado += f.pagado;
        saldo += f.saldo;
    }
    double libras[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    double sacos[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    Centavos monto[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    TablaDocumento det;
    det.nombre = "DETALLE";
    det.formatos = {FMT_ENTERO, FMT_FECHA, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO,
                    FMT_PESO, FMT_PRECIO, FMT_ENTERO, FMT_PRECIO, FMT_LEMPIRAS};
    double totalUva = 0, totalPergamino = 0;  // en libras
    for (const auto& fc : filas) {
        const int t = fc.linea.tipoCafe;
        if (t >= 1 && t <= NUM_TIPOS_CAFE) {
            libras[t] += fc.linea.libras;
            sacos[t] += fc.linea.sacos;
            monto[t] += fc.linea.subtotal;
        }
        (usaQuintales(t) ? totalPergamino : totalUva) += fc.linea.libras;
        det.filas.push_back({N(static_cast<double>(fc.numero)), F(fc.fecha), T(fc.clienteNombre), T(fc.clienteDni),
                             T(std::string(nombreTipoCafe(t)) +
                               (fc.linea.descuento > 0 ? " (-" + formatoPorcentaje(fc.linea.descuento) + ")" : std::string())),
                             N(fc.linea.libras),
                             usaQuintales(t) ? N(redondear(fc.linea.quintales(), 4)) : Valor(),
                             fc.linea.sacos > 0 ? N(fc.linea.sacos) : Valor(),
                             N(redondear(precioEnUnidad(t, fc.linea.precioLibra), 4)), L(fc.linea.subtotal)});
    }
    TablaDocumento res;
    res.nombre = "RESUMEN";
    res.formatos = {FMT_TEXTO, FMT_PESO, FMT_PRECIO, FMT_ENTERO, FMT_PRECIO, FMT_LEMPIRAS};
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) {
        const double promedio = libras[t] > 0 ? precioEnUnidad(t, aLempiras(monto[t]) / libras[t]) : 0.0;
        res.filas.push_back({T(nombreTipoCafe(t)), N(libras[t]),
                             usaQuintales(t) ? N(redondear(aQuintales(libras[t]), 4)) : Valor(), N(sacos[t]),
                             libras[t] > 0 ? N(redondear(promedio, 4)) : Valor(), L(monto[t])});
    }
    d.tablas.push_back(res);
    d.tablas.push_back(det);
    d.celdas.push_back({"CANT_COMPROBANTES", N(cantidad)});
    d.celdas.push_back({"TOTAL_LIBRAS", N(redondear(totalUva, 2))});
    d.celdas.push_back({"TOTAL_LIBRAS_PERGAMINO", N(redondear(totalPergamino, 2))});
    d.celdas.push_back({"TOTAL_QUINTALES", N(redondear(aQuintales(totalPergamino), 4))});
    d.celdas.push_back({"TOTAL_MONTO", L(total)});
    d.celdas.push_back({"TOTAL_PAGADO", L(pagado)});
    d.celdas.push_back({"TOTAL_SALDO", L(saldo)});
    return d;
}

// ------------------------------------------------------------------ Ventas del período
Documento docReporteVentas(const Empresa& e, const Fecha& desde, const Fecha& hasta, const std::vector<Venta>& ventas) {
    Documento d;
    d.plantilla = "ReporteVentas.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = "Ventas_" + rango(desde, hasta);
    encabezado(d, e);
    d.celdas.push_back({"DESDE", F(desde)});
    d.celdas.push_back({"HASTA", F(hasta)});
    int cantidad = 0;
    double totalUva = 0, totalPergamino = 0;  // en libras
    Centavos total = 0, recibido = 0, saldo = 0;
    double libras[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    Centavos monto[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    TablaDocumento det;
    det.nombre = "DETALLE";
    det.formatos = {FMT_ENTERO, FMT_FECHA, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_PESO,
                    FMT_PRECIO, FMT_PRECIO, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS};
    // Del más antiguo al más reciente.
    for (auto it = ventas.rbegin(); it != ventas.rend(); ++it) {
        const Venta& v = *it;
        if (v.anulada) continue;
        ++cantidad;
        (usaQuintales(v.tipoCafe) ? totalPergamino : totalUva) += v.libras;
        total += v.total;
        recibido += v.recibido;
        saldo += v.saldo;
        if (v.tipoCafe >= 1 && v.tipoCafe <= NUM_TIPOS_CAFE) {
            libras[v.tipoCafe] += v.libras;
            monto[v.tipoCafe] += v.total;
        }
        det.filas.push_back({N(static_cast<double>(v.numero)), F(v.fecha), T(v.clienteNombre), T(v.clienteDni),
                             T(nombreTipoCafe(v.tipoCafe)), N(v.libras),
                             usaQuintales(v.tipoCafe) ? N(redondear(aQuintales(v.libras), 4)) : Valor(),
                             N(redondear(precioEnUnidad(v.tipoCafe, v.precioLibra), 4)), L(v.total), L(v.recibido),
                             L(v.saldo)});
    }
    TablaDocumento res;
    res.nombre = "RESUMEN";
    res.formatos = {FMT_TEXTO, FMT_PESO, FMT_PRECIO, FMT_LEMPIRAS};
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t)
        res.filas.push_back({T(nombreTipoCafe(t)), N(libras[t]),
                             usaQuintales(t) ? N(redondear(aQuintales(libras[t]), 4)) : Valor(), L(monto[t])});
    d.tablas.push_back(res);
    d.tablas.push_back(det);
    d.celdas.push_back({"CANT_VENTAS", N(cantidad)});
    d.celdas.push_back({"TOTAL_LIBRAS", N(redondear(totalUva, 2))});
    d.celdas.push_back({"TOTAL_LIBRAS_PERGAMINO", N(redondear(totalPergamino, 2))});
    d.celdas.push_back({"TOTAL_QUINTALES", N(redondear(aQuintales(totalPergamino), 4))});
    d.celdas.push_back({"TOTAL_MONTO", L(total)});
    d.celdas.push_back({"TOTAL_RECIBIDO", L(recibido)});
    d.celdas.push_back({"TOTAL_SALDO", L(saldo)});
    return d;
}

// ------------------------------------------------------------------ Caja del período
Documento docReporteCaja(const Empresa& e, const Fecha& desde, const Fecha& hasta, const std::vector<CierreCaja>& cierres,
                         int caja) {
    Documento d;
    d.plantilla = "ReporteCaja.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = std::string(caja == CAJA_OPERACIONES ? "Caja_operaciones_" : "Caja_cafe_") + rango(desde, hasta);
    encabezado(d, e);
    d.celdas.push_back({"CAJA", T(nombreCaja(caja))});
    d.celdas.push_back({"DESDE", F(desde)});
    d.celdas.push_back({"HASTA", F(hasta)});
    Centavos entradas = 0, salidas = 0, diferencias = 0;
    TablaDocumento t;
    t.nombre = "DIAS";
    t.formatos = {FMT_FECHA, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_TEXTO};
    for (const auto& c : cierres) {
        entradas += c.ingresos;
        salidas += c.egresos;
        diferencias += c.diferencia;
        t.filas.push_back({F(c.fecha), L(c.saldoInicial), L(c.ingresos), L(c.egresos), L(c.saldoEsperado),
                           L(c.efectivoContado), L(c.diferencia), T(c.notas)});
    }
    d.tablas.push_back(t);
    d.celdas.push_back({"DIAS_CERRADOS", N(static_cast<double>(cierres.size()))});
    d.celdas.push_back({"TOTAL_ENTRADAS", L(entradas)});
    d.celdas.push_back({"TOTAL_SALIDAS", L(salidas)});
    d.celdas.push_back({"TOTAL_DIFERENCIAS", L(diferencias)});
    return d;
}

// ------------------------------------------------------------------ Movimientos de caja (con filtros)
Documento docReporteMovimientos(const Empresa& e, const Fecha& desde, const Fecha& hasta, int caja, const std::string& filtro,
                                const std::vector<MovimientoCaja>& movimientos) {
    Documento d;
    d.plantilla = "ReporteMovimientos.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = std::string("Movimientos_") +
                      (caja == CAJA_CAFE ? "cafe_" : caja == CAJA_OPERACIONES ? "operaciones_" : "") + rango(desde, hasta);
    encabezado(d, e);
    d.celdas.push_back({"DESDE", F(desde)});
    d.celdas.push_back({"HASTA", F(hasta)});
    d.celdas.push_back({"CAJA", T(caja == CAJA_CAFE || caja == CAJA_OPERACIONES ? std::string(nombreCaja(caja))
                                                                                  : std::string("Las dos cajas"))});
    d.celdas.push_back({"FILTRO", T(filtro)});
    Centavos entradas = 0, salidas = 0;
    TablaDocumento t;
    t.nombre = "MOVIMIENTOS";
    t.formatos = {FMT_FECHA, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO,
                  FMT_TEXTO, FMT_TEXTO, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_TEXTO};
    for (const auto& m : movimientos) {
        const bool entrada = m.tipo == TipoMovimiento::Ingreso;
        (entrada ? entradas : salidas) += m.monto;
        t.filas.push_back({F(m.fecha), T(m.hora.substr(0, 5)), T(nombreCortoCaja(m.caja)), T(entrada ? "Entrada" : "Salida"),
                           T(nombreCuenta(m.categoria)), T(nombreOrigenMovimiento(m.origen)), T(m.concepto),
                           T(m.referencia), entrada ? L(m.monto) : Valor(), entrada ? Valor() : L(m.monto), T(m.usuario)});
    }
    d.tablas.push_back(t);
    d.celdas.push_back({"CANT", N(static_cast<double>(movimientos.size()))});
    d.celdas.push_back({"TOTAL_ENTRADAS", L(entradas)});
    d.celdas.push_back({"TOTAL_SALIDAS", L(salidas)});
    d.celdas.push_back({"NETO", L(entradas - salidas)});
    return d;
}

// ------------------------------------------------------------------ Trabajadores (pagos y anticipos)
Documento docReporteTrabajadores(const Empresa& e, const Fecha& desde, const Fecha& hasta, const std::string& trabajador,
                                 const std::vector<PagoTrabajador>& pagos, const std::vector<AnticipoTrabajador>& anticipos,
                                 Centavos pendientes) {
    Documento d;
    d.plantilla = "ReporteTrabajadores.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = "Trabajadores_" + rango(desde, hasta);
    encabezado(d, e);
    d.celdas.push_back({"DESDE", F(desde)});
    d.celdas.push_back({"HASTA", F(hasta)});
    d.celdas.push_back({"TRABAJADOR", T(trabajador.empty() ? std::string("Todos los trabajadores") : "Trabajador: " + trabajador)});
    // Pagos y anticipos juntos, por fecha.
    struct Fila {
        Fecha fecha;
        std::string numero;
        std::vector<Valor> valores;
    };
    std::vector<Fila> filas;
    int cantPagos = 0;
    Centavos bruto = 0, descontado = 0, pagado = 0, entregados = 0, yaDescontados = 0;
    for (const auto& p : pagos) {
        if (!p.anulado) {
            ++cantPagos;
            bruto += p.bruto;
            descontado += p.anticipos;
            pagado += p.neto;
        }
        std::string detalle = std::string(nombreModalidad(p.modalidad)) + ": " + formatoDecimal(p.cantidad, 2) + " " +
                              unidadModalidad(p.modalidad, p.cantidad) + " x " + formatoLempiras(p.tarifa);
        if (p.desde && p.hasta) detalle += " (" + p.desde->texto() + " al " + p.hasta->texto() + ")";
        filas.push_back({p.fecha, numeroPagoTrabajador(p.numero),
                         {T(numeroPagoTrabajador(p.numero)), F(p.fecha), T(p.trabajadorNombre), T("Pago"), T(detalle),
                          L(p.bruto), L(p.anticipos), L(p.neto), T(p.anulado ? "ANULADO" : "Pagado")}});
    }
    for (const auto& a : anticipos) {
        if (!a.anulado) {
            entregados += a.monto;
            if (a.pagoId) yaDescontados += a.monto;
        }
        const std::string estado = a.anulado ? "ANULADO"
                                   : a.pagoId ? "Descontado en " + numeroPagoTrabajador(a.pagoNumero)
                                              : std::string("Pendiente");
        filas.push_back({a.fecha, numeroAnticipoTrabajador(a.numero),
                         {T(numeroAnticipoTrabajador(a.numero)), F(a.fecha), T(a.trabajadorNombre), T("Anticipo"),
                          T(a.observaciones), Valor(), Valor(), L(a.monto), T(estado)}});
    }
    std::stable_sort(filas.begin(), filas.end(), [](const Fila& x, const Fila& y) {
        if (x.fecha != y.fecha) return x.fecha < y.fecha;
        return x.numero < y.numero;
    });
    TablaDocumento t;
    t.nombre = "DETALLE";
    t.formatos = {FMT_TEXTO, FMT_FECHA, FMT_TEXTO, FMT_TEXTO, FMT_TEXTO, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_LEMPIRAS, FMT_TEXTO};
    for (auto& f : filas) t.filas.push_back(std::move(f.valores));
    d.tablas.push_back(t);
    d.celdas.push_back({"CANT_PAGOS", N(static_cast<double>(cantPagos))});
    d.celdas.push_back({"TOTAL_BRUTO", L(bruto)});
    d.celdas.push_back({"TOTAL_DESCONTADO", L(descontado)});
    d.celdas.push_back({"TOTAL_PAGADO", L(pagado)});
    d.celdas.push_back({"ANT_ENTREGADOS", L(entregados)});
    d.celdas.push_back({"ANT_DESCONTADOS", L(yaDescontados)});
    d.celdas.push_back({"ANT_PENDIENTES", L(pendientes)});
    d.celdas.push_back({"TOTAL_CAJA", L(pagado + entregados)});
    return d;
}

// ------------------------------------------------------------------ Reporte general (una fila por día)
Documento docReporteGeneral(const Empresa& e, const Fecha& desde, const Fecha& hasta, const std::vector<ResumenDia>& dias) {
    Documento d;
    d.plantilla = "ReporteGeneral.xlsx";
    d.subcarpeta = "Reportes";
    d.nombreArchivo = "Reporte_general_" + rango(desde, hasta);
    encabezado(d, e);
    d.celdas.push_back({"DESDE", F(desde)});
    d.celdas.push_back({"HASTA", F(hasta)});
    TablaDocumento t;
    t.nombre = "DIAS";
    // Todo en libras; el pergamino además en quintales.
    t.formatos = {FMT_FECHA, FMT_PESO, FMT_PESO,   FMT_PRECIO, FMT_PESO,
                  FMT_PRECIO, FMT_PESO, FMT_PRECIO, FMT_ENTERO, FMT_ENTERO};
    const auto Q = [](double libras) { return N(redondear(aQuintales(libras), 4)); };
    for (const auto& x : dias)
        t.filas.push_back({F(x.fecha), N(x.libras[CAFE_UVA]), N(x.libras[CAFE_HUMEDO]), Q(x.libras[CAFE_HUMEDO]),
                           N(x.libras[CAFE_SECO]), Q(x.libras[CAFE_SECO]), N(x.librasPergamino()),
                           Q(x.librasPergamino()), N(x.comprobantesUva), N(x.comprobantesPergamino)});
    d.tablas.push_back(t);
    const ResumenDia total = sumarResumenes(dias);
    d.celdas.push_back({"UVA_LB", N(total.libras[CAFE_UVA])});
    d.celdas.push_back({"HUMEDO_LB", N(total.libras[CAFE_HUMEDO])});
    d.celdas.push_back({"HUMEDO_QQ", Q(total.libras[CAFE_HUMEDO])});
    d.celdas.push_back({"SECO_LB", N(total.libras[CAFE_SECO])});
    d.celdas.push_back({"SECO_QQ", Q(total.libras[CAFE_SECO])});
    d.celdas.push_back({"PERGAMINO_LB", N(total.librasPergamino())});
    d.celdas.push_back({"PERGAMINO_QQ", Q(total.librasPergamino())});
    d.celdas.push_back({"DIAS_COMPRA", N(static_cast<double>(dias.size()))});
    return d;
}

// ------------------------------------------------------------------ Nombres usados
std::vector<std::pair<std::string, std::vector<std::string>>> nombresPorPlantilla() {
    const Empresa e;
    const Fecha f = Fecha::hoy();
    Factura fac;
    fac.lineas.push_back(LineaFactura());
    std::vector<Documento> docs = {
        docComprobanteCompra(e, fac, Cliente()),
        docCierreCaja(e, ResumenCaja(), {}),
        docEstadoCuenta(e, Cliente(), {}, {}, f),
        docDeudasPendientes(e, {}, f),
        docReporteCompras(e, f, f, {}, {}),
        docReporteVentas(e, f, f, {}),
        docReporteCaja(e, f, f, {}),
        docReporteGeneral(e, f, f, {}),
        docReporteMovimientos(e, f, f, 0, "", {}),
        docReporteTrabajadores(e, f, f, "", {}, {}, 0),
    };
    std::vector<std::pair<std::string, std::vector<std::string>>> r;
    for (const auto& d : docs) {
        std::vector<std::string> nombres;
        for (const auto& c : d.celdas) nombres.push_back(c.first);
        for (const auto& t : d.tablas) nombres.push_back(t.nombre);
        r.push_back({d.plantilla, nombres});
    }
    return r;
}

}  // namespace bu
