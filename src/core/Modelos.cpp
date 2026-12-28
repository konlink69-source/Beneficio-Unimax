#include "core/Modelos.h"

#include <cmath>

#include "core/Texto.h"

#include <algorithm>
#include <cstdio>

namespace bu {

std::string numeroPeso(int tipoCafe, double libras) {
    if (!usaQuintales(tipoCafe)) return formatoDecimal(libras, 2);
    // Libras con 2 decimales = quintales con 4: se muestran solo los decimales que hacen falta (mínimo 2).
    std::string s = formatoDecimal(aQuintales(redondear(libras, 2)), 4);
    while (s.size() > 3 && s.back() == '0' && s[s.size() - 3] != '.') s.pop_back();
    return s;
}

double LineaFactura::librasPagadas() const {
    const double lb = redondear(libras * (100.0 - descuento) / 100.0, 2);
    return usaQuintales(tipoCafe) ? redondear(lb, 0) : lb;
}

std::string textoPeso(int tipoCafe, double libras) { return numeroPeso(tipoCafe, libras) + " " + abrevUnidad(tipoCafe); }

std::string numeroPrecio(double precio) {
    if (redondear(precio, 2) == redondear(precio, 4)) return formatoDecimal(precio, 2);
    std::string s = formatoDecimal(precio, 4);
    while (!s.empty() && s.back() == '0') s.pop_back();
    return s;
}

std::string textoPrecio(int tipoCafe, double precioLibra) {
    return "L " + numeroPrecio(precioEnUnidad(tipoCafe, precioLibra)) + " / " + abrevUnidad(tipoCafe);
}

std::string formatoPorcentaje(double p) {
    std::string s = formatoDecimal(p, 2);
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    return s + " %";
}

const char* nombreTipoCafe(int tipo) {
    switch (tipo) {
        case CAFE_UVA: return "Uva";
        case CAFE_HUMEDO: return "Pergamino húmedo";
        case CAFE_SECO: return "Pergamino seco";
        default: return "?";
    }
}

int categoriaDe(int tipoCafe) { return tipoCafe == CAFE_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO; }

const char* nombreCategoria(int categoria) { return categoria == CATEGORIA_UVA ? "UVA" : "PERGAMINO"; }

std::string numeroFactura(int categoria, long numero) {
    char buf[24];
    std::snprintf(buf, sizeof buf, "%c-%06ld", categoria == CATEGORIA_UVA ? 'U' : 'P', numero);
    return buf;
}

std::string Deposito::numeroTexto() const {
    char buf[24];
    std::snprintf(buf, sizeof buf, "D-%06ld", numero);
    return buf;
}

double Deposito::librasPendientes() const {
    if (anulado) return 0;
    const double r = redondear(libras - librasVendidas, 2);
    return r > 0 ? r : 0;
}

std::vector<ResumenDia> resumirPorDia(const std::vector<FilaCompra>& filas) {
    std::vector<ResumenDia> r;
    std::vector<std::pair<int, long>> contados;  // comprobantes ya contados en el día
    for (const auto& f : filas) {
        auto it = std::find_if(r.begin(), r.end(), [&](const ResumenDia& d) { return d.fecha == f.fecha; });
        if (it == r.end()) {
            r.emplace_back();
            r.back().fecha = f.fecha;
            it = r.end() - 1;
            contados.clear();
        }
        const int t = f.linea.tipoCafe;
        if (t >= 1 && t <= NUM_TIPOS_CAFE) {
            it->libras[t] += f.linea.libras;
            it->monto[t] += f.linea.subtotal;
        }
        const std::pair<int, long> clave{f.categoria, f.numero};
        if (std::find(contados.begin(), contados.end(), clave) == contados.end()) {
            contados.push_back(clave);
            if (f.categoria == CATEGORIA_UVA) ++it->comprobantesUva;
            else ++it->comprobantesPergamino;
        }
    }
    std::sort(r.begin(), r.end(), [](const ResumenDia& a, const ResumenDia& b) { return a.fecha < b.fecha; });
    return r;
}

ResumenDia sumarResumenes(const std::vector<ResumenDia>& dias) {
    ResumenDia t;
    for (const auto& d : dias) {
        for (int i = 1; i <= NUM_TIPOS_CAFE; ++i) {
            t.libras[i] += d.libras[i];
            t.monto[i] += d.monto[i];
        }
        t.comprobantesUva += d.comprobantesUva;
        t.comprobantesPergamino += d.comprobantesPergamino;
    }
    return t;
}

Fecha inicioCosecha(const Fecha& f) { return Fecha(f.mes >= 10 ? f.anio : f.anio - 1, 10, 1); }

const char* nombreTipoCliente(int tipo) {
    switch (tipo) {
        case CLIENTE_PRODUCTOR: return "Productor";
        case CLIENTE_COMPRADOR: return "Comprador";
        case CLIENTE_AMBOS: return "Productor y comprador";
        default: return "?";
    }
}

void recalcularFactura(Factura& f) {
    f.total = 0;
    f.totalLibras = 0;
    if (!f.lineas.empty()) f.categoria = categoriaDe(f.lineas.front().tipoCafe);
    for (auto& l : f.lineas) {
        l.libras = redondear(l.libras, 2);
        l.galones = redondear(l.galones, 2);
        l.tara = redondear(l.tara, 2);
        l.precioLibra = redondear(l.precioLibra, 4);
        l.descuento = llevaDescuento(l.tipoCafe) ? redondear(l.descuento, 2) : 0.0;
        l.subtotal = calcularSubtotal(l.librasPagadas(), l.precioLibra);
        f.total += l.subtotal;
        f.totalLibras += l.libras;
    }
    f.saldo = f.total - f.pagado;
}

std::string validarFactura(const Factura& f) {
    if (f.clienteId <= 0) return "Seleccione o registre el cliente.";
    if (!f.fecha.valida()) return "La fecha del comprobante no es válida.";
    if (f.lineas.empty()) return "Agregue al menos una línea de café pesado.";
    if (static_cast<int>(f.lineas.size()) > MAX_LINEAS_FACTURA)
        return "Un comprobante admite como máximo " + std::to_string(MAX_LINEAS_FACTURA) + " líneas.";
    for (const auto& l : f.lineas) {
        if (l.tipoCafe < 1 || l.tipoCafe > NUM_TIPOS_CAFE) return "Hay una línea con tipo de café inválido.";
        if (l.libras <= 0) return "Hay una línea sin peso (las libras deben ser mayores que cero).";
        if (l.galones < 0) return "Los galones no pueden ser negativos.";
        if (l.sacos < 0 || l.tara < 0) return "Los sacos y la tara no pueden ser negativos.";
        if (l.descuento < 0 || l.descuento >= 100) return "El descuento debe estar entre 0 y 99.99 %.";
        if (l.precioLibra <= 0) return "Hay una línea sin precio por libra.";
        if (categoriaDe(l.tipoCafe) != categoriaDe(f.lineas.front().tipoCafe))
            return "Las facturas de uva y de pergamino van aparte. Guarde una factura solo con uva y otra solo con "
                   "pergamino (húmedo y seco pueden ir juntos).";
    }
    if (f.total <= 0) return "El total del comprobante debe ser mayor que cero.";
    if (f.pagado < 0) return "El monto pagado no puede ser negativo.";
    if (f.pagado > f.total) return "El monto pagado no puede ser mayor que el total.";
    return std::string();
}

const char* nombreTipoDeuda(TipoDeuda t) {
    return t == TipoDeuda::PorPagar ? "Beneficio debe" : "Cliente debe";
}

const char* descripcionTipoDeuda(TipoDeuda t) {
    return t == TipoDeuda::PorPagar ? "Por pagar (el beneficio le debe al cliente)"
                                    : "Por cobrar (el cliente le debe al beneficio)";
}

int urgenciaDeuda(const Deuda& d, const Fecha& hoy, int dias) {
    if (!d.pendiente() || !d.vencimiento) return 2;
    const int k = hoy.diasHasta(*d.vencimiento);
    if (k < 0) return -1;
    if (k == 0) return 0;
    if (k <= dias) return 1;
    return 2;
}

std::string estadoDeuda(const Deuda& d, const Fecha& hoy) {
    if (d.anulada) return "Anulada";
    if (d.saldo <= 0) return "Pagada";
    if (!d.vencimiento) return "Pendiente";
    const int k = hoy.diasHasta(*d.vencimiento);
    if (k < 0) return "Vencida hace " + std::to_string(-k) + (k == -1 ? " día" : " días");
    if (k == 0) return "Vence hoy";
    if (k == 1) return "Vence mañana";
    return "Vence en " + std::to_string(k) + " días";
}

std::string nombreOrigenMovimiento(const std::string& origen) {
    if (origen == "COMPRA") return "Compra de café";
    if (origen == "VENTA") return "Venta de café";
    if (origen == "ABONO") return "Abono a deuda";
    if (origen == "PRESTAMO") return "Préstamo / deuda";
    if (origen == "ANULACION") return "Anulación";
    if (origen == "MANUAL") return "Manual";
    if (origen == "TRASPASO") return "Traspaso entre cajas";
    if (origen == "PAGO_TRABAJADOR") return "Pago a trabajador";
    if (origen == "ANTICIPO") return "Anticipo a trabajador";
    return origen;
}

const char* nombreModalidad(int modalidad) { return modalidad == PAGO_POR_HORA ? "Por hora" : "Por día"; }

const char* unidadModalidad(int modalidad, double cantidad) {
    const bool uno = cantidad > 0.999 && cantidad < 1.001;
    if (modalidad == PAGO_POR_HORA) return uno ? "hora" : "horas";
    return uno ? "día" : "días";
}

namespace {
std::string numeroConPrefijo(const char* prefijo, long numero) {
    std::string n = std::to_string(numero);
    if (n.size() < 6) n.insert(0, 6 - n.size(), '0');
    return std::string(prefijo) + n;
}
}  // namespace

std::string numeroPagoTrabajador(long numero) { return numeroConPrefijo("PT-", numero); }
std::string numeroAnticipoTrabajador(long numero) { return numeroConPrefijo("AT-", numero); }

Centavos calcularPagoTrabajador(double cantidad, Centavos tarifa) {
    return static_cast<Centavos>(std::llround(cantidad * static_cast<double>(tarifa)));
}

std::string Recordatorio::resumenCorto() const {
    std::string r;
    auto agregar = [&r](const std::string& s) {
        if (!r.empty()) r += " · ";
        r += s;
    };
    if (!vencidas.empty())
        agregar(std::to_string(vencidas.size()) + (vencidas.size() == 1 ? " deuda vencida" : " deudas vencidas"));
    if (!venceHoy.empty())
        agregar(std::to_string(venceHoy.size()) + (venceHoy.size() == 1 ? " vence hoy" : " vencen hoy"));
    if (!proximas.empty())
        agregar(std::to_string(proximas.size()) + (proximas.size() == 1 ? " vence pronto" : " vencen pronto"));
    if (faltaPrecioHoy) agregar("falta el precio del café de hoy");
    if (diaSinCerrar) agregar("caja del " + diaSinCerrar->texto() + " sin cerrar");
    if (diaSinCerrarOperaciones) agregar("caja de operaciones del " + diaSinCerrarOperaciones->texto() + " sin cerrar");
    return r;
}

const char* nombreRol(int rol) { return rol == ROL_ADMINISTRADOR ? "Administrador" : "Operador"; }

const char* nombreMarcaAgua(int marca) {
    switch (marca) {
        case MARCA_DIAGONAL: return "Opción 1: UNIMAX en diagonal con granos de café";
        case MARCA_SELLO: return "Opción 2: sello redondo con grano de café";
        default: return "Sin marca de agua";
    }
}

std::string Empresa::lineaDatos() const {
    std::string r;
    auto agregar = [&r](const std::string& s) {
        if (s.empty()) return;
        if (!r.empty()) r += "  ·  ";
        r += s;
    };
    if (!recortar(rtn).empty()) agregar("RTN " + recortar(rtn));
    agregar(recortar(direccion));
    if (!recortar(telefono).empty()) agregar("Tel. " + recortar(telefono));
    return r;
}

}  // namespace bu

namespace bu {
int Deuda::caja() const { return (facturaId || ventaId) ? CAJA_CAFE : CAJA_OPERACIONES; }

const char* nombreCaja(int caja) {
    return caja == CAJA_OPERACIONES ? "Caja de operaciones y administración" : "Caja de compra de café";
}
const char* nombreCortoCaja(int caja) { return caja == CAJA_OPERACIONES ? "Operaciones" : "Compra de café"; }

const char* nombreCuenta(int categoria) {
    return categoria == CATEGORIA_UVA ? "Uva" : (categoria == CATEGORIA_PERGAMINO ? "Pergamino" : "General");
}
}  // namespace bu
