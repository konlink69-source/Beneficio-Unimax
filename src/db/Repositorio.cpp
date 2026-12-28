#include "db/Repositorio.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "core/Identificacion.h"
#include "core/Texto.h"

namespace bu {

using db::Sentencia;

namespace {

const char* const SELECT_DEUDA =
    "SELECT d.Id, d.ClienteId, c.Nombre, c.DNI, d.Tipo, d.Origen, d.FacturaId, d.VentaId, d.Fecha, "
    "d.Vencimiento, d.Monto, d.Saldo, d.Concepto, d.AfectoCaja, d.Anulada, d.Categoria "
    "FROM Deudas AS d INNER JOIN Clientes AS c ON d.ClienteId = c.Id";

Deuda leerDeuda(const Sentencia& s) {
    Deuda d;
    d.id = s.entero(1);
    d.clienteId = s.entero(2);
    d.clienteNombre = s.texto(3);
    d.clienteDni = s.texto(4);
    d.tipo = s.entero(5) == 1 ? TipoDeuda::PorPagar : TipoDeuda::PorCobrar;
    d.origen = s.texto(6);
    d.facturaId = s.entero(7);
    d.ventaId = s.entero(8);
    d.fecha = s.fecha(9).value_or(Fecha());
    d.vencimiento = s.fecha(10);
    d.monto = s.dinero(11);
    d.saldo = s.dinero(12);
    d.concepto = s.texto(13);
    d.afectoCaja = s.entero(14) != 0;
    d.anulada = s.entero(15) != 0;
    d.categoria = s.entero(16) == CATEGORIA_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO;
    return d;
}

const char* const SELECT_FACTURA =
    "SELECT f.Id, f.Numero, f.Fecha, f.HoraRegistro, f.ClienteId, c.Nombre, c.DNI, f.Total, f.Pagado, "
    "f.Saldo, f.Observaciones, f.Anulada, "
    "(SELECT SUM(x.Libras) FROM FacturaDetalle AS x WHERE x.FacturaId = f.Id), f.Usuario, f.Categoria, f.SinCaja "
    "FROM Facturas AS f INNER JOIN Clientes AS c ON f.ClienteId = c.Id";

Factura leerFactura(const Sentencia& s) {
    Factura f;
    f.id = s.entero(1);
    f.numero = s.entero(2);
    f.fecha = s.fecha(3).value_or(Fecha());
    f.hora = s.texto(4);
    f.clienteId = s.entero(5);
    f.clienteNombre = s.texto(6);
    f.clienteDni = s.texto(7);
    f.total = s.dinero(8);
    f.pagado = s.dinero(9);
    f.saldo = s.dinero(10);
    f.observaciones = s.texto(11);
    f.anulada = s.entero(12) != 0;
    f.totalLibras = s.decimal(13);
    f.usuario = s.texto(14);
    f.categoria = s.entero(15) == CATEGORIA_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO;
    f.sinCaja = s.entero(16) != 0;
    return f;
}

// Cliente interno (oculto) para las ventas sin comprador: la tabla Ventas exige un cliente.
const char* const DNI_SIN_COMPRADOR = "SIN-COMPRADOR";

const char* const SELECT_VENTA =
    "SELECT v.Id, v.Numero, v.Fecha, v.ClienteId, c.Nombre, c.DNI, v.TipoCafeId, v.Libras, v.PrecioLibra, "
    "v.Total, v.Recibido, v.Saldo, v.Observaciones, v.Anulada "
    "FROM Ventas AS v INNER JOIN Clientes AS c ON v.ClienteId = c.Id";

Venta leerVenta(const Sentencia& s) {
    Venta v;
    v.id = s.entero(1);
    v.numero = s.entero(2);
    v.fecha = s.fecha(3).value_or(Fecha());
    v.clienteId = s.entero(4);
    v.clienteNombre = s.texto(5);
    v.clienteDni = s.texto(6);
    v.tipoCafe = static_cast<int>(s.entero(7));
    v.libras = s.decimal(8);
    v.precioLibra = s.decimal(9);
    v.total = s.dinero(10);
    v.recibido = s.dinero(11);
    v.saldo = s.dinero(12);
    v.observaciones = s.texto(13);
    v.anulada = s.entero(14) != 0;
    if (v.clienteDni == DNI_SIN_COMPRADOR) {  // venta sin comprador
        v.clienteId = 0;
        v.clienteNombre.clear();
        v.clienteDni.clear();
    }
    return v;
}

// Cada caja guarda sus aperturas y cierres en su propia tabla.
const char* tablaCierres(int caja) { return caja == CAJA_OPERACIONES ? "CierresOperaciones" : "CierresCaja"; }
const char* tablaAperturas(int caja) { return caja == CAJA_OPERACIONES ? "AperturasOperaciones" : "AperturasCaja"; }

std::string selectCierre(int caja) {
    return std::string("SELECT Fecha, Hora, SaldoInicial, Ingresos, Egresos, SaldoEsperado, EfectivoContado, Diferencia, Notas, "
                       "Combinado FROM ") + tablaCierres(caja);
}

CierreCaja leerCierre(const Sentencia& s) {
    CierreCaja c;
    c.fecha = s.fecha(1).value_or(Fecha());
    c.hora = s.texto(2);
    c.saldoInicial = s.dinero(3);
    c.ingresos = s.dinero(4);
    c.egresos = s.dinero(5);
    c.saldoEsperado = s.dinero(6);
    c.efectivoContado = s.dinero(7);
    c.diferencia = s.dinero(8);
    c.notas = s.texto(9);
    c.combinado = s.entero(10) != 0;
    return c;
}

int anioActual() { return Fecha::hoy().anio; }

std::string tipoDeudaTexto(TipoDeuda t) { return t == TipoDeuda::PorCobrar ? "nos debe" : "le debemos"; }

}  // namespace

// ================================================================ Bitácora
void Repositorio::anotar(const std::string& tipo, const std::string& accion, const std::string& detalle) {
    anotarComo(usuario_, tipo, accion, detalle);
}

void Repositorio::anotarComo(const std::string& usuario, const std::string& tipo, const std::string& accion,
                             const std::string& detalle) {
    try {
        c_.preparar("INSERT INTO Bitacora (Fecha, Hora, Usuario, Equipo, Tipo, Accion, Detalle) VALUES (?, ?, ?, ?, ?, ?, ?)")
            .pFecha(Fecha::hoy())
            .pTexto(horaActual())
            .pTexto(limitarTexto(usuario, 50))
            .pTexto(limitarTexto(equipo_, 60))
            .pTexto(limitarTexto(tipo, 30))
            .pTexto(limitarTexto(accion))
            .pTexto(limitarTexto(detalle))
            .ejecutar();
    } catch (...) {
        // La bitácora nunca debe impedir trabajar.
    }
}

std::vector<EntradaBitacora> Repositorio::bitacora(const Fecha& desde, const Fecha& hasta, const std::string& usuario,
                                                   const std::string& tipo) {
    std::string sql =
        "SELECT Id, Fecha, Hora, Usuario, Equipo, Tipo, Accion, Detalle FROM Bitacora WHERE Fecha >= ? AND Fecha <= ?";
    if (!usuario.empty()) sql += " AND Usuario = ?";
    if (!tipo.empty()) sql += " AND Tipo = ?";
    sql += " ORDER BY Fecha DESC, Hora DESC, Id DESC";
    auto s = c_.preparar(sql);
    s.pFecha(desde).pFecha(hasta);
    if (!usuario.empty()) s.pTexto(usuario);
    if (!tipo.empty()) s.pTexto(tipo);
    s.ejecutar();
    std::vector<EntradaBitacora> r;
    while (s.siguiente()) {
        EntradaBitacora e;
        e.id = s.entero(1);
        e.fecha = s.fecha(2).value_or(Fecha());
        e.hora = s.texto(3);
        e.usuario = s.texto(4);
        e.equipo = s.texto(5);
        e.tipo = s.texto(6);
        e.accion = s.texto(7);
        e.detalle = s.texto(8);
        r.push_back(e);
    }
    return r;
}

std::vector<std::string> Repositorio::usuariosEnBitacora() {
    auto s = c_.preparar("SELECT DISTINCT Usuario FROM Bitacora WHERE Usuario IS NOT NULL ORDER BY Usuario");
    s.ejecutar();
    std::vector<std::string> r;
    while (s.siguiente())
        if (!s.texto(1).empty()) r.push_back(s.texto(1));
    return r;
}

// ================================================================ Configuración
std::string Repositorio::config(const std::string& clave, const std::string& porDefecto) {
    auto s = c_.preparar("SELECT Valor FROM Configuracion WHERE Clave = ?");
    s.pTexto(clave).ejecutar();
    if (s.siguiente()) return s.texto(1);
    return porDefecto;
}

long Repositorio::configEntero(const std::string& clave, long porDefecto) {
    const std::string v = recortar(config(clave));
    if (v.empty()) return porDefecto;
    try {
        return std::stol(v);
    } catch (...) {
        return porDefecto;
    }
}

void Repositorio::setConfig(const std::string& clave, const std::string& valor) {
    auto u = c_.preparar("UPDATE Configuracion SET Valor = ? WHERE Clave = ?");
    u.pTexto(valor).pTexto(clave).ejecutar();
    if (u.filasAfectadas() == 0)
        c_.preparar("INSERT INTO Configuracion (Clave, Valor) VALUES (?, ?)").pTexto(clave).pTexto(valor).ejecutar();
}

Empresa Repositorio::empresa() {
    Empresa e;
    e.nombre = config("EmpresaNombre", "Beneficio Unimax");
    if (recortar(e.nombre).empty()) e.nombre = "Beneficio Unimax";
    e.rtn = config("EmpresaRTN");
    e.direccion = config("EmpresaDireccion");
    e.telefono = config("EmpresaTelefono");
    return e;
}

long Repositorio::ultimoId() {
    auto s = c_.preparar(d_ == db::Dialecto::Access ? "SELECT @@IDENTITY" : "SELECT last_insert_rowid()");
    s.ejecutar();
    if (!s.siguiente()) throw db::ErrorBD("No se pudo obtener el número del registro nuevo.");
    return s.entero(1);
}

// ================================================================ Clientes
std::vector<Cliente> Repositorio::clientes(bool incluirInactivos) {
    std::string sql = "SELECT Id, Nombre, DNI, Telefono, Direccion, Tipo, Activo, RTN, Carnet FROM Clientes WHERE DNI <> '" +
                      std::string(DNI_SIN_COMPRADOR) + "'";
    if (!incluirInactivos) sql += " AND Activo = 1";
    sql += " ORDER BY Nombre";
    auto s = c_.preparar(sql);
    s.ejecutar();
    std::vector<Cliente> r;
    while (s.siguiente()) {
        Cliente c;
        c.id = s.entero(1);
        c.nombre = s.texto(2);
        c.dni = s.texto(3);
        c.telefono = s.texto(4);
        c.direccion = s.texto(5);
        c.tipo = static_cast<int>(s.entero(6));
        c.activo = s.entero(7) != 0;
        c.rtn = s.texto(8);
        c.carnet = s.texto(9);
        r.push_back(c);
    }
    return r;
}

std::optional<Cliente> Repositorio::clientePorId(long id) {
    auto s = c_.preparar("SELECT Id, Nombre, DNI, Telefono, Direccion, Tipo, Activo, RTN, Carnet FROM Clientes WHERE Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    Cliente c;
    c.id = s.entero(1);
    c.nombre = s.texto(2);
    c.dni = s.texto(3);
    c.telefono = s.texto(4);
    c.direccion = s.texto(5);
    c.tipo = static_cast<int>(s.entero(6));
    c.activo = s.entero(7) != 0;
    c.rtn = s.texto(8);
    c.carnet = s.texto(9);
    return c;
}

std::optional<Cliente> Repositorio::clientePorDni(const std::string& dni) {
    const auto v = validarIdentificacion(dni, anioActual());
    if (!v.valido) return std::nullopt;
    auto s = c_.preparar("SELECT Id FROM Clientes WHERE DNI = ?");
    s.pTexto(v.formateado).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return clientePorId(s.entero(1));
}

long Repositorio::guardarCliente(Cliente& c) {
    c.nombre = recortar(c.nombre);
    c.telefono = recortar(c.telefono);
    c.direccion = recortar(c.direccion);
    if (c.nombre.empty()) throw ErrorNegocio("Escriba el nombre del cliente.");
    const auto v = validarIdentificacion(c.dni, anioActual());
    if (!v.valido) throw ErrorNegocio(v.error);
    c.dni = v.formateado;
    if (c.tipo < CLIENTE_PRODUCTOR || c.tipo > CLIENTE_AMBOS) c.tipo = CLIENTE_PRODUCTOR;
    c.rtn = recortar(c.rtn);
    if (!c.rtn.empty()) {
        if (soloDigitos(c.rtn).size() != 14)
            throw ErrorNegocio("El RTN debe tener 14 dígitos (o déjelo vacío si el cliente no tiene).");
        c.rtn = validarIdentificacion(c.rtn, anioActual()).formateado;
    }
    c.carnet = recortar(c.carnet);
    if (c.carnet.size() > 30) throw ErrorNegocio("El carnet IHCAFE es demasiado largo.");

    auto dup = c_.preparar("SELECT Id, Nombre FROM Clientes WHERE DNI = ? AND Id <> ?");
    dup.pTexto(c.dni).pEntero(c.id).ejecutar();
    if (dup.siguiente())
        throw ErrorNegocio("Ya existe un cliente con el DNI/RTN " + c.dni + ": " + dup.texto(2) + ".");

    if (c.id == 0) {
        c_.preparar(
              "INSERT INTO Clientes (Nombre, DNI, Telefono, Direccion, Tipo, Activo, FechaRegistro, RTN, Carnet) "
              "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)")
            .pTexto(c.nombre)
            .pTexto(c.dni)
            .pTexto(c.telefono)
            .pTexto(c.direccion)
            .pEntero(c.tipo)
            .pEntero(c.activo ? 1 : 0)
            .pFecha(Fecha::hoy())
            .pTexto(c.rtn)
            .pTexto(c.carnet)
            .ejecutar();
        c.id = ultimoId();
        anotar("Cliente", "Registró al cliente " + c.nombre, "DNI/RTN " + c.dni + (c.telefono.empty() ? "" : ", teléfono " + c.telefono));
    } else {
        c_.preparar("UPDATE Clientes SET Nombre = ?, DNI = ?, Telefono = ?, Direccion = ?, Tipo = ?, Activo = ?, RTN = ?, "
                    "Carnet = ? WHERE Id = ?")
            .pTexto(c.nombre)
            .pTexto(c.dni)
            .pTexto(c.telefono)
            .pTexto(c.direccion)
            .pEntero(c.tipo)
            .pEntero(c.activo ? 1 : 0)
            .pTexto(c.rtn)
            .pTexto(c.carnet)
            .pEntero(c.id)
            .ejecutar();
        anotar("Cliente", std::string(c.activo ? "Modificó los datos de " : "Desactivó al cliente ") + c.nombre,
               "DNI/RTN " + c.dni + (c.telefono.empty() ? "" : ", teléfono " + c.telefono) +
                   (c.direccion.empty() ? "" : ", " + c.direccion));
    }
    return c.id;
}

ResultadoEliminar Repositorio::eliminarCliente(long id) {
    long usos = 0;
    for (const char* tabla : {"Facturas", "Ventas", "Deudas", "Depositos"}) {
        auto s = c_.preparar(std::string("SELECT COUNT(*) FROM ") + tabla + " WHERE ClienteId = ?");
        s.pEntero(id).ejecutar();
        if (s.siguiente()) usos += s.entero(1);
    }
    const auto c = clientePorId(id);
    const std::string nombre = c ? c->nombre + " (" + c->dni + ")" : "#" + std::to_string(id);
    if (usos > 0) {
        c_.preparar("UPDATE Clientes SET Activo = 0 WHERE Id = ?").pEntero(id).ejecutar();
        anotar("Cliente", "Desactivó al cliente " + nombre, "Tiene movimientos, por eso no se borró.");
        return ResultadoEliminar::Desactivado;
    }
    c_.preparar("DELETE FROM Clientes WHERE Id = ?").pEntero(id).ejecutar();
    anotar("Cliente", "Eliminó al cliente " + nombre);
    return ResultadoEliminar::Eliminado;
}

Cliente Repositorio::obtenerORegistrarCliente(const std::string& dni, const std::string& nombre,
                                              const std::string& telefono, int tipo) {
    const auto v = validarIdentificacion(dni, anioActual());
    if (!v.valido) throw ErrorNegocio(v.error);
    if (auto c = clientePorDni(v.formateado)) {
        bool cambiar = !c->activo;
        c->activo = true;
        if ((tipo == CLIENTE_PRODUCTOR && c->tipo == CLIENTE_COMPRADOR) ||
            (tipo == CLIENTE_COMPRADOR && c->tipo == CLIENTE_PRODUCTOR)) {
            c->tipo = CLIENTE_AMBOS;
            cambiar = true;
        }
        if (c->telefono.empty() && !recortar(telefono).empty()) {
            c->telefono = telefono;
            cambiar = true;
        }
        if (cambiar) guardarCliente(*c);
        return *c;
    }
    Cliente n;
    n.dni = v.formateado;
    n.nombre = nombre;
    n.telefono = telefono;
    n.tipo = tipo;
    guardarCliente(n);
    return n;
}

double Repositorio::descuentoPredeterminado(int tipoCafe) {
    if (!llevaDescuento(tipoCafe)) return 0.0;
    const bool humedo = tipoCafe == CAFE_HUMEDO;
    std::string v = config(humedo ? "DescuentoHumedo" : "DescuentoSeco");
    for (char& c : v) if (c == ',') c = '.';  // "52,5" también vale
    char* fin = nullptr;
    const double d = std::strtod(v.c_str(), &fin);
    if (v.empty() || fin == v.c_str() || d < 0 || d >= 100)
        return humedo ? DESCUENTO_HUMEDO_PREDETERMINADO : DESCUENTO_SECO_PREDETERMINADO;
    return d;
}

// ================================================================ Precios
void Repositorio::guardarPrecios(const PreciosDia& p) {
    if (!p.fecha.valida()) throw ErrorNegocio("La fecha no es válida.");
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t)
        if (p.precioLibra[t] < 0) throw ErrorNegocio("Los precios no pueden ser negativos.");
    if (p.vacio()) throw ErrorNegocio("Escriba al menos un precio.");
    db::Transaccion tx(c_);
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) {
        c_.preparar("DELETE FROM PreciosDia WHERE Fecha = ? AND TipoCafeId = ?").pFecha(p.fecha).pEntero(t).ejecutar();
        if (p.tiene(t))
            c_.preparar("INSERT INTO PreciosDia (Fecha, TipoCafeId, PrecioLibra) VALUES (?, ?, ?)")
                .pFecha(p.fecha)
                .pEntero(t)
                .pDecimal(redondear(p.precioLibra[t], 4))
                .ejecutar();
    }
    std::string detalle;
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t)
        if (p.tiene(t))
            detalle += (detalle.empty() ? "" : "; ") + std::string(nombreTipoCafe(t)) + ": L " + formatoDecimal(p.precioLibra[t], 2) + "/lb";
    anotar("Precios", "Guardó los precios del " + p.fecha.texto(), detalle);
    tx.confirmar();
}

PreciosDia Repositorio::preciosDelDia(const Fecha& f) {
    PreciosDia p;
    p.fecha = f;
    auto s = c_.preparar("SELECT TipoCafeId, PrecioLibra FROM PreciosDia WHERE Fecha = ?");
    s.pFecha(f).ejecutar();
    while (s.siguiente()) {
        const long t = s.entero(1);
        if (t >= 1 && t <= NUM_TIPOS_CAFE) p.precioLibra[t] = s.decimal(2);
    }
    return p;
}

PreciosDia Repositorio::ultimosPrecios(const Fecha& f) {
    auto s = c_.preparar("SELECT MAX(Fecha) FROM PreciosDia WHERE Fecha <= ?");
    s.pFecha(f).ejecutar();
    if (s.siguiente()) {
        if (auto fecha = s.fecha(1)) return preciosDelDia(*fecha);
    }
    return PreciosDia();
}

std::vector<PreciosDia> Repositorio::historialPrecios(const Fecha& desde, const Fecha& hasta) {
    auto s = c_.preparar(
        "SELECT Fecha, TipoCafeId, PrecioLibra FROM PreciosDia WHERE Fecha >= ? AND Fecha <= ? "
        "ORDER BY Fecha DESC, TipoCafeId");
    s.pFecha(desde).pFecha(hasta).ejecutar();
    std::vector<PreciosDia> r;
    while (s.siguiente()) {
        const Fecha f = s.fecha(1).value_or(Fecha());
        if (r.empty() || r.back().fecha != f) {
            r.emplace_back();
            r.back().fecha = f;
        }
        const long t = s.entero(2);
        if (t >= 1 && t <= NUM_TIPOS_CAFE) r.back().precioLibra[t] = s.decimal(3);
    }
    return r;
}

// ================================================================ Compras
long Repositorio::siguienteNumeroFactura(int categoria) {
    auto s = c_.preparar("SELECT MAX(Numero) FROM Facturas WHERE Categoria = ?");
    s.pEntero(categoria == CATEGORIA_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO).ejecutar();
    long n = 0;
    if (s.siguiente()) n = s.entero(1);
    return std::max(n + 1, numeroInicialFactura(categoria));
}

long Repositorio::numeroInicialFactura(int categoria) {
    // Antes había un solo número de inicio para las dos cuentas: sirve de valor por defecto.
    const long comun = configEntero("NumeroInicialFactura", 1);
    return configEntero(categoria == CATEGORIA_UVA ? "NumeroInicialFacturaUva" : "NumeroInicialFacturaPergamino", comun);
}

long Repositorio::registrarFactura(Factura& f) {
    recalcularFactura(f);
    const std::string error = validarFactura(f);
    if (!error.empty()) throw ErrorNegocio(error);
    const auto cliente = clientePorId(f.clienteId);
    if (!cliente) throw ErrorNegocio("El cliente seleccionado no existe.");
    if (f.saldo > 0 && f.vencimientoSaldo && *f.vencimientoSaldo < f.fecha)
        throw ErrorNegocio("La fecha de pago del saldo no puede ser anterior a la fecha del comprobante.");
    if (f.saldo <= 0) f.vencimientoSaldo.reset();
    if (f.fecha > Fecha::hoy())
        throw ErrorNegocio(f.sinCaja ? "Una factura anterior no puede tener fecha futura."
                                     : "El comprobante no puede tener fecha futura (" + f.fecha.texto() + ").");
    if (f.pagado > 0 && !f.sinCaja) exigirCajaAbierta(CAJA_CAFE, f.fecha, "registrar un comprobante con pago en efectivo");

    db::Transaccion tx(c_);
    insertarFactura(f, *cliente);
    {
        std::string cafe;
        for (const auto& l : f.lineas)
            cafe += (cafe.empty() ? "" : "; ") + std::string(nombreTipoCafe(l.tipoCafe)) + " " + formatoDecimal(l.libras, 2) + " lb" +
                    (l.descuento > 0 ? " - " + formatoDecimal(l.descuento, 2) + "% = " + formatoDecimal(l.librasPagadas(), 2) + " lb pagadas" : "");
        anotar("Compra",
               std::string(f.sinCaja ? "Pasó la factura anterior " : "Registró el comprobante ") + f.numeroTexto() + " de " +
                   cliente->nombre,
               "Total " + formatoLempiras(f.total) + ", pagado " + formatoLempiras(f.pagado) +
                   (f.saldo > 0 ? ", queda debiendo " + formatoLempiras(f.saldo) : "") + ". " + cafe +
                   (f.fecha != Fecha::hoy() ? ". Fecha " + f.fecha.texto() : ""));
    }
    tx.confirmar();
    return f.id;
}

// Guarda un comprobante ya validado, con su deuda y su pago en caja (dentro de la transacción de quien llama).
void Repositorio::insertarFactura(Factura& f, const Cliente& cliente) {
    f.numero = siguienteNumeroFactura(f.categoria);
    f.hora = horaActual();
    f.clienteNombre = cliente.nombre;
    f.clienteDni = cliente.dni;
    f.anulada = false;
    f.observaciones = limitarTexto(f.observaciones);
    c_.preparar(
          "INSERT INTO Facturas (Numero, Fecha, HoraRegistro, ClienteId, Total, Pagado, Saldo, Observaciones, Anulada, "
          "Usuario, Categoria, SinCaja) VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, ?, ?, ?)")
        .pEntero(f.numero)
        .pFecha(f.fecha)
        .pTexto(f.hora)
        .pEntero(f.clienteId)
        .pDinero(f.total)
        .pDinero(f.pagado)
        .pDinero(f.saldo)
        .pTexto(f.observaciones)
        .pTexto(usuario_)
        .pEntero(f.categoria)
        .pEntero(f.sinCaja ? 1 : 0)
        .ejecutar();
    f.id = ultimoId();
    f.usuario = usuario_;
    for (const auto& l : f.lineas) {
        c_.preparar(
              "INSERT INTO FacturaDetalle (FacturaId, TipoCafeId, Libras, Galones, PrecioLibra, Subtotal, Sacos, Tara, "
              "Descuento) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)")
            .pEntero(f.id)
            .pEntero(l.tipoCafe)
            .pDecimal(l.libras)
            .pDecimal(l.galones)
            .pDecimal(l.precioLibra)
            .pDinero(l.subtotal)
            .pEntero(l.sacos)
            .pDecimal(l.tara)
            .pDecimal(l.descuento)
            .ejecutar();
    }
    const std::string ref = "Comprobante " + f.numeroTexto();
    if (f.saldo > 0) {
        Deuda d;
        d.clienteId = f.clienteId;
        d.tipo = TipoDeuda::PorPagar;
        d.origen = "Compra";
        d.facturaId = f.id;
        d.fecha = f.fecha;
        d.vencimiento = f.vencimientoSaldo;
        d.monto = f.saldo;
        d.saldo = f.saldo;
        d.concepto = "Saldo pendiente del comprobante de compra " + f.numeroTexto();
        d.categoria = f.categoria;
        insertarDeuda(d);
    }
    if (f.pagado > 0 && !f.sinCaja)
        insertarMovimiento(CAJA_CAFE, f.categoria, f.fecha, TipoMovimiento::Egreso, "COMPRA", "Pago de café a " + cliente.nombre, ref, f.pagado);
}

std::optional<Factura> Repositorio::facturaPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_FACTURA) + " WHERE f.Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    Factura f = leerFactura(s);
    auto l = c_.preparar(
        "SELECT TipoCafeId, Libras, Galones, PrecioLibra, Subtotal, Sacos, Tara, Descuento FROM FacturaDetalle "
        "WHERE FacturaId = ? "
        "ORDER BY Id");
    l.pEntero(id).ejecutar();
    while (l.siguiente()) {
        LineaFactura lf;
        lf.tipoCafe = static_cast<int>(l.entero(1));
        lf.libras = l.decimal(2);
        lf.galones = l.decimal(3);
        lf.precioLibra = l.decimal(4);
        lf.subtotal = l.dinero(5);
        lf.sacos = static_cast<int>(l.entero(6));
        lf.tara = l.decimal(7);
        lf.descuento = l.decimal(8);
        f.lineas.push_back(lf);
    }
    if (auto d = deudaDeComprobante("FacturaId", id)) f.vencimientoSaldo = d->vencimiento;
    return f;
}

std::vector<Factura> Repositorio::facturas(const Fecha& desde, const Fecha& hasta) {
    auto s = c_.preparar(std::string(SELECT_FACTURA) + " WHERE f.Fecha >= ? AND f.Fecha <= ? ORDER BY f.Numero DESC");
    s.pFecha(desde).pFecha(hasta).ejecutar();
    std::vector<Factura> r;
    while (s.siguiente()) r.push_back(leerFactura(s));
    return r;
}

Inventario Repositorio::inventario(const Fecha& hasta) {
    Inventario inv;
    {
        auto s = c_.preparar(
            "SELECT d.TipoCafeId, SUM(d.Libras) FROM FacturaDetalle AS d INNER JOIN Facturas AS f ON d.FacturaId = f.Id "
            "WHERE f.Anulada = 0 AND f.Fecha <= ? GROUP BY d.TipoCafeId");
        s.pFecha(hasta).ejecutar();
        while (s.siguiente()) {
            const long t = s.entero(1);
            if (t >= 1 && t <= NUM_TIPOS_CAFE) inv.comprado[t] = s.decimal(2);
        }
    }
    {
        auto s = c_.preparar("SELECT TipoCafeId, SUM(Libras) FROM Ventas WHERE Anulada = 0 AND Fecha <= ? GROUP BY TipoCafeId");
        s.pFecha(hasta).ejecutar();
        while (s.siguiente()) {
            const long t = s.entero(1);
            if (t >= 1 && t <= NUM_TIPOS_CAFE) inv.vendido[t] = s.decimal(2);
        }
    }
    // Depósitos: lo recibido menos lo que ya se vendió (facturas no anuladas) hasta esa fecha.
    {
        auto s = c_.preparar(
            "SELECT TipoCafeId, SUM(Libras) FROM Depositos WHERE Anulado = 0 AND Fecha <= ? GROUP BY TipoCafeId");
        s.pFecha(hasta).ejecutar();
        while (s.siguiente()) {
            const long t = s.entero(1);
            if (t >= 1 && t <= NUM_TIPOS_CAFE) inv.enDeposito[t] += s.decimal(2);
        }
    }
    {
        auto s = c_.preparar(
            "SELECT d.TipoCafeId, SUM(l.Libras) FROM (LiquidacionesDeposito AS l INNER JOIN Depositos AS d ON "
            "l.DepositoId = d.Id) INNER JOIN Facturas AS f ON l.FacturaId = f.Id "
            "WHERE f.Anulada = 0 AND d.Anulado = 0 AND f.Fecha <= ? GROUP BY d.TipoCafeId");
        s.pFecha(hasta).ejecutar();
        while (s.siguiente()) {
            const long t = s.entero(1);
            if (t >= 1 && t <= NUM_TIPOS_CAFE) inv.enDeposito[t] -= s.decimal(2);
        }
    }
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) inv.enDeposito[t] = std::max(0.0, redondear(inv.enDeposito[t], 2));
    return inv;
}

// ================================================================ Depósitos
namespace {
const char* const SELECT_DEPOSITO =
    "SELECT d.Id, d.Numero, d.Fecha, d.HoraRegistro, d.ClienteId, c.Nombre, c.DNI, d.TipoCafeId, d.Libras, d.Sacos, "
    "d.Tara, d.Observaciones, d.Anulado, d.Usuario, "
    "(SELECT SUM(l.Libras) FROM LiquidacionesDeposito AS l INNER JOIN Facturas AS f ON l.FacturaId = f.Id "
    "WHERE l.DepositoId = d.Id AND f.Anulada = 0) "
    "FROM Depositos AS d INNER JOIN Clientes AS c ON d.ClienteId = c.Id";

Deposito leerDeposito(const Sentencia& s) {
    Deposito d;
    d.id = s.entero(1);
    d.numero = s.entero(2);
    d.fecha = s.fecha(3).value_or(Fecha());
    d.hora = s.texto(4);
    d.clienteId = s.entero(5);
    d.clienteNombre = s.texto(6);
    d.clienteDni = s.texto(7);
    d.tipoCafe = static_cast<int>(s.entero(8));
    d.libras = s.decimal(9);
    d.sacos = static_cast<int>(s.entero(10));
    d.tara = s.decimal(11);
    d.observaciones = s.texto(12);
    d.anulado = s.entero(13) != 0;
    d.usuario = s.texto(14);
    d.librasVendidas = redondear(s.decimal(15), 2);
    return d;
}
}  // namespace

long Repositorio::siguienteNumeroDeposito() {
    auto s = c_.preparar("SELECT MAX(Numero) FROM Depositos");
    s.ejecutar();
    long n = 0;
    if (s.siguiente()) n = s.entero(1);
    return std::max(n + 1, configEntero("NumeroInicialDeposito", 1));
}

long Repositorio::registrarDeposito(Deposito& d) {
    if (!d.fecha.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (d.fecha > Fecha::hoy()) throw ErrorNegocio("El depósito no puede tener fecha futura.");
    if (d.tipoCafe < 1 || d.tipoCafe > NUM_TIPOS_CAFE) throw ErrorNegocio("Elija el tipo de café.");
    d.libras = redondear(d.libras, 2);
    d.tara = redondear(d.tara, 2);
    if (d.libras <= 0) throw ErrorNegocio("Escriba el peso del café que deja en depósito.");
    if (d.tara < 0) throw ErrorNegocio("La tara no puede ser negativa.");
    if (d.sacos < 0) throw ErrorNegocio("Los sacos no pueden ser negativos.");
    const auto cliente = clientePorId(d.clienteId);
    if (!cliente) throw ErrorNegocio("El cliente seleccionado no existe.");
    d.observaciones = limitarTexto(d.observaciones);

    db::Transaccion tx(c_);
    d.numero = siguienteNumeroDeposito();
    d.hora = horaActual();
    d.clienteNombre = cliente->nombre;
    d.clienteDni = cliente->dni;
    d.anulado = false;
    d.librasVendidas = 0;
    c_.preparar(
          "INSERT INTO Depositos (Numero, Fecha, HoraRegistro, ClienteId, TipoCafeId, Libras, Sacos, Tara, Observaciones, "
          "Anulado, Usuario) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?)")
        .pEntero(d.numero)
        .pFecha(d.fecha)
        .pTexto(d.hora)
        .pEntero(d.clienteId)
        .pEntero(d.tipoCafe)
        .pDecimal(d.libras)
        .pEntero(d.sacos)
        .pDecimal(d.tara)
        .pTexto(d.observaciones)
        .pTexto(usuario_)
        .ejecutar();
    d.id = ultimoId();
    d.usuario = usuario_;
    anotar("Depósito", "Recibió el depósito " + d.numeroTexto() + " de " + cliente->nombre,
           std::string(nombreTipoCafe(d.tipoCafe)) + " " + formatoDecimal(d.libras, 2) + " lb, " + std::to_string(d.sacos) +
               " sacos" + (d.observaciones.empty() ? "" : ". " + d.observaciones));
    tx.confirmar();
    return d.id;
}

std::optional<Deposito> Repositorio::depositoPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_DEPOSITO) + " WHERE d.Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerDeposito(s);
}

std::vector<Deposito> Repositorio::depositos(bool soloPendientes, long clienteId) {
    std::string sql = SELECT_DEPOSITO;
    if (clienteId) sql += " WHERE d.ClienteId = ?";
    sql += " ORDER BY d.Numero DESC";
    auto s = c_.preparar(sql);
    if (clienteId) s.pEntero(clienteId);
    s.ejecutar();
    std::vector<Deposito> r;
    while (s.siguiente()) {
        Deposito d = leerDeposito(s);
        if (!soloPendientes || d.pendiente()) r.push_back(d);
    }
    return r;
}

std::vector<LiquidacionDeposito> Repositorio::liquidaciones(long depositoId) {
    auto s = c_.preparar(
        "SELECT l.Id, l.DepositoId, l.FacturaId, f.Categoria, f.Numero, f.Fecha, l.Libras, f.Total, f.Anulada "
        "FROM LiquidacionesDeposito AS l INNER JOIN Facturas AS f ON l.FacturaId = f.Id "
        "WHERE l.DepositoId = ? ORDER BY l.Id");
    s.pEntero(depositoId).ejecutar();
    std::vector<LiquidacionDeposito> r;
    while (s.siguiente()) {
        LiquidacionDeposito l;
        l.id = s.entero(1);
        l.depositoId = s.entero(2);
        l.facturaId = s.entero(3);
        l.facturaNumero = numeroFactura(static_cast<int>(s.entero(4)), s.entero(5));
        l.fecha = s.fecha(6).value_or(Fecha());
        l.libras = s.decimal(7);
        l.total = s.dinero(8);
        l.anulada = s.entero(9) != 0;
        l.precioLibra = l.libras > 0 ? redondear(aLempiras(l.total) / l.libras, 4) : 0;
        r.push_back(l);
    }
    return r;
}

long Repositorio::liquidarDeposito(long depositoId, const Fecha& fecha, double libras, double precioLibra, Centavos pagado,
                                   const std::optional<Fecha>& vencimiento, const std::string& observaciones,
                                   std::optional<double> descuento) {
    const auto d = depositoPorId(depositoId);
    if (!d) throw ErrorNegocio("El depósito no existe.");
    if (d->anulado) throw ErrorNegocio("El depósito " + d->numeroTexto() + " está anulado.");
    libras = redondear(libras, 2);
    if (libras <= 0) throw ErrorNegocio("Escriba cuántas libras del depósito se venden.");
    const double quedan = d->librasPendientes();
    if (libras > quedan + 0.001)
        throw ErrorNegocio("En el depósito " + d->numeroTexto() + " solo quedan " + formatoDecimal(quedan, 2) + " lb (" +
                           formatoDecimal(aQuintales(quedan), 2) + " qq).");
    if (fecha < d->fecha) throw ErrorNegocio("La venta no puede tener fecha anterior al depósito.");
    if (fecha > Fecha::hoy()) throw ErrorNegocio("La venta no puede tener fecha futura.");
    const auto cliente = clientePorId(d->clienteId);
    if (!cliente) throw ErrorNegocio("El cliente del depósito no existe.");

    Factura f;
    f.clienteId = d->clienteId;
    f.fecha = fecha;
    f.pagado = pagado;
    f.vencimientoSaldo = vencimiento;
    LineaFactura l;
    l.tipoCafe = d->tipoCafe;
    l.libras = libras;
    l.precioLibra = precioLibra;
    l.descuento = descuento ? *descuento : descuentoPredeterminado(d->tipoCafe);
    f.lineas.push_back(l);
    const std::string obs = recortar(observaciones);
    f.observaciones = limitarTexto("Venta de café en depósito " + d->numeroTexto() + (obs.empty() ? "" : ". " + obs));
    recalcularFactura(f);
    const std::string error = validarFactura(f);
    if (!error.empty()) throw ErrorNegocio(error);
    if (f.saldo > 0 && f.vencimientoSaldo && *f.vencimientoSaldo < f.fecha)
        throw ErrorNegocio("La fecha de pago del saldo no puede ser anterior a la fecha de la venta.");
    if (f.saldo <= 0) f.vencimientoSaldo.reset();
    if (f.pagado > 0) exigirCajaAbierta(CAJA_CAFE, f.fecha, "pagar café en depósito");

    db::Transaccion tx(c_);
    insertarFactura(f, *cliente);
    c_.preparar("INSERT INTO LiquidacionesDeposito (DepositoId, FacturaId, Libras) VALUES (?, ?, ?)")
        .pEntero(depositoId)
        .pEntero(f.id)
        .pDecimal(libras)
        .ejecutar();
    anotar("Depósito", "Compró café del depósito " + d->numeroTexto() + " (comprobante " + f.numeroTexto() + ")",
           formatoDecimal(libras, 2) + " lb a L " + formatoDecimal(precioLibra, 2) + "/lb. Total " + formatoLempiras(f.total) +
               ", pagado " + formatoLempiras(f.pagado));
    tx.confirmar();
    return f.id;
}

void Repositorio::anularDeposito(long id, const std::string& motivo, const Fecha& hoy) {
    const auto d = depositoPorId(id);
    if (!d) throw ErrorNegocio("El depósito no existe.");
    if (d->anulado) throw ErrorNegocio("El depósito " + d->numeroTexto() + " ya está anulado.");
    if (recortar(motivo).empty()) throw ErrorNegocio("Escriba el motivo de la anulación.");
    if (d->librasVendidas > 0)
        throw ErrorNegocio("El depósito " + d->numeroTexto() +
                           " ya tiene café vendido. Para anularlo, anule primero esas facturas en la pestaña Facturas.");
    c_.preparar("UPDATE Depositos SET Anulado = 1, FechaAnulacion = ?, MotivoAnulacion = ? WHERE Id = ?")
        .pFecha(hoy)
        .pTexto(limitarTexto(motivo))
        .pEntero(id)
        .ejecutar();
    anotar("Depósito", "Anuló el depósito " + d->numeroTexto() + " de " + d->clienteNombre, "Motivo: " + recortar(motivo));
}

std::vector<FilaCompra> Repositorio::detalleCompras(const Fecha& desde, const Fecha& hasta) {
    auto s = c_.preparar(
        "SELECT f.Numero, f.Fecha, c.Nombre, c.DNI, d.TipoCafeId, d.Libras, d.Galones, d.PrecioLibra, d.Subtotal, "
        "f.Categoria, d.Sacos, d.Tara, d.Descuento "
        "FROM (Facturas AS f INNER JOIN Clientes AS c ON f.ClienteId = c.Id) "
        "INNER JOIN FacturaDetalle AS d ON d.FacturaId = f.Id "
        "WHERE f.Anulada = 0 AND f.Fecha >= ? AND f.Fecha <= ? ORDER BY f.Numero, d.Id");
    s.pFecha(desde).pFecha(hasta).ejecutar();
    std::vector<FilaCompra> r;
    while (s.siguiente()) {
        FilaCompra fc;
        fc.numero = s.entero(1);
        fc.fecha = s.fecha(2).value_or(Fecha());
        fc.clienteNombre = s.texto(3);
        fc.clienteDni = s.texto(4);
        fc.linea.tipoCafe = static_cast<int>(s.entero(5));
        fc.linea.libras = s.decimal(6);
        fc.linea.galones = s.decimal(7);
        fc.linea.precioLibra = s.decimal(8);
        fc.linea.subtotal = s.dinero(9);
        fc.categoria = s.entero(10) == CATEGORIA_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO;
        fc.linea.sacos = static_cast<int>(s.entero(11));
        fc.linea.tara = s.decimal(12);
        fc.linea.descuento = s.decimal(13);
        r.push_back(fc);
    }
    return r;
}

void Repositorio::anularFactura(long id, const std::string& motivo, const Fecha& hoy) {
    const auto f = facturaPorId(id);
    if (!f) throw ErrorNegocio("El comprobante no existe.");
    if (f->anulada) throw ErrorNegocio("El comprobante " + f->numeroTexto() + " ya está anulado.");
    if (recortar(motivo).empty()) throw ErrorNegocio("Escriba el motivo de la anulación.");
    const auto d = deudaDeComprobante("FacturaId", id);
    if (d && !d->anulada && abonosActivos(d->id) > 0)
        throw ErrorNegocio(
            "El saldo de este comprobante ya tiene abonos registrados. "
            "Anule primero esos abonos en la pestaña Deudas.");
    // Una factura anterior no sacó dinero de la caja: al anularla no se devuelve nada a la caja.
    const bool devolverPago = f->pagado > 0 && !f->sinCaja;
    if (devolverPago) exigirCajaAbierta(CAJA_CAFE, hoy, "anular el comprobante");

    db::Transaccion tx(c_);
    c_.preparar("UPDATE Facturas SET Anulada = 1, FechaAnulacion = ?, MotivoAnulacion = ? WHERE Id = ?")
        .pFecha(hoy)
        .pTexto(limitarTexto(motivo))
        .pEntero(id)
        .ejecutar();
    if (d && !d->anulada) c_.preparar("UPDATE Deudas SET Anulada = 1 WHERE Id = ?").pEntero(d->id).ejecutar();
    const std::string ref = "Comprobante " + f->numeroTexto();
    if (devolverPago)
        insertarMovimiento(CAJA_CAFE, f->categoria, hoy, TipoMovimiento::Ingreso, "ANULACION",
                           "Anulación del comprobante " + f->numeroTexto() + " (devolución del pago)", ref,
                           f->pagado);
    anotar("Compra", "Anuló el comprobante " + f->numeroTexto() + " de " + f->clienteNombre,
           "Motivo: " + recortar(motivo) + ". Total " + formatoLempiras(f->total));
    tx.confirmar();
}

void Repositorio::eliminarFactura(long id, const std::string& motivo) {
    const auto f = facturaPorId(id);
    if (!f) throw ErrorNegocio("El comprobante no existe.");
    if (recortar(motivo).empty()) throw ErrorNegocio("Escriba por qué se borra el comprobante.");
    const auto d = deudaDeComprobante("FacturaId", id);
    if (d) {
        auto a = c_.preparar("SELECT COUNT(*) FROM Abonos WHERE DeudaId = ?");
        a.pEntero(d->id).ejecutar();
        if (a.siguiente() && a.entero(1) > 0)
            throw ErrorNegocio("El saldo de este comprobante tiene abonos registrados (aunque estén anulados). "
                               "No se puede borrar; puede anularlo.");
    }
    // Movimientos de caja del comprobante: su pago y, si se anuló, la devolución.
    const std::string ref = "Comprobante " + f->numeroTexto();
    std::vector<std::pair<long, Fecha>> movs;
    {
        auto s = c_.preparar("SELECT Id, Fecha FROM MovimientosCaja WHERE Referencia = ? AND Origen IN ('COMPRA', 'ANULACION')");
        s.pTexto(ref).ejecutar();
        while (s.siguiente()) movs.emplace_back(s.entero(1), s.fecha(2).value_or(Fecha()));
    }
    for (const auto& m : movs) exigirCajaAbierta(CAJA_CAFE, m.second, "borrar el comprobante");

    db::Transaccion tx(c_);
    for (const auto& m : movs) c_.preparar("DELETE FROM MovimientosCaja WHERE Id = ?").pEntero(m.first).ejecutar();
    if (d) c_.preparar("DELETE FROM Deudas WHERE Id = ?").pEntero(d->id).ejecutar();
    // Si venía de un depósito, el café vuelve al depósito.
    c_.preparar("DELETE FROM LiquidacionesDeposito WHERE FacturaId = ?").pEntero(id).ejecutar();
    c_.preparar("DELETE FROM FacturaDetalle WHERE FacturaId = ?").pEntero(id).ejecutar();
    c_.preparar("DELETE FROM Facturas WHERE Id = ?").pEntero(id).ejecutar();
    std::string detalle = "Motivo: " + recortar(motivo) + ". Era del " + f->fecha.texto() + ", total " +
                          formatoLempiras(f->total) + ", pagado " + formatoLempiras(f->pagado) +
                          (f->anulada ? " (ya estaba anulado)" : "") + ". Líneas:";
    for (const auto& l : f->lineas)
        detalle += std::string(" ") + nombreTipoCafe(l.tipoCafe) + " " + formatoDecimal(l.libras, 2) + " lb a L " +
                   formatoDecimal(l.precioLibra, 4) + ";";
    anotar("Compra", "Borró el comprobante " + f->numeroTexto() + " de " + f->clienteNombre, detalle);
    tx.confirmar();
}

std::optional<long> Repositorio::facturaDeMovimiento(long movimientoId) {
    auto s = c_.preparar("SELECT Origen, Referencia FROM MovimientosCaja WHERE Id = ?");
    s.pEntero(movimientoId).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    const std::string origen = s.texto(1), ref = s.texto(2);
    const std::string pre = "Comprobante ";
    if ((origen != "COMPRA" && origen != "ANULACION") || ref.rfind(pre, 0) != 0 || ref.size() < pre.size() + 3)
        return std::nullopt;
    const std::string num = ref.substr(pre.size());  // "P-000123"
    const int categoria = num[0] == 'U' ? CATEGORIA_UVA : num[0] == 'P' ? CATEGORIA_PERGAMINO : 0;
    if (!categoria || num[1] != '-') return std::nullopt;
    const long numero = std::strtol(num.c_str() + 2, nullptr, 10);
    auto f = c_.preparar("SELECT Id FROM Facturas WHERE Categoria = ? AND Numero = ?");
    f.pEntero(categoria).pEntero(numero).ejecutar();
    if (!f.siguiente()) return std::nullopt;
    return f.entero(1);
}

// ================================================================ Ventas
long Repositorio::siguienteNumeroVenta() {
    auto s = c_.preparar("SELECT MAX(Numero) FROM Ventas");
    s.ejecutar();
    long n = 0;
    if (s.siguiente()) n = s.entero(1);
    return std::max(n + 1, configEntero("NumeroInicialVenta", 1));
}

long Repositorio::idSinComprador() {
    auto s = c_.preparar("SELECT Id FROM Clientes WHERE DNI = ?");
    s.pTexto(DNI_SIN_COMPRADOR).ejecutar();
    if (s.siguiente()) return s.entero(1);
    c_.preparar("INSERT INTO Clientes (Nombre, DNI, Telefono, Direccion, Tipo, Activo, FechaRegistro) VALUES (?, ?, '', '', ?, 0, ?)")
        .pTexto("(Venta sin comprador)")
        .pTexto(DNI_SIN_COMPRADOR)
        .pEntero(CLIENTE_COMPRADOR)
        .pFecha(Fecha::hoy())
        .ejecutar();
    return ultimoId();
}

// La venta solo registra lo vendido y el dinero que entró (para saber cuánto se ha ganado).
// Es totalmente aparte: NO mueve ninguna caja ni crea deudas. El comprador es opcional.
long Repositorio::registrarVenta(Venta& v) {
    v.libras = redondear(v.libras, 2);
    v.precioLibra = redondear(v.precioLibra, 4);
    v.total = calcularSubtotal(v.libras, v.precioLibra);
    v.recibido = v.total;
    v.saldo = 0;
    v.vencimientoSaldo.reset();
    std::optional<Cliente> cliente;
    if (v.clienteId) {
        cliente = clientePorId(v.clienteId);
        if (!cliente) throw ErrorNegocio("El comprador elegido no existe.");
    }
    if (!v.fecha.valida()) throw ErrorNegocio("La fecha de la venta no es válida.");
    if (v.fecha > Fecha::hoy()) throw ErrorNegocio("La venta no puede tener fecha futura.");
    if (v.tipoCafe < 1 || v.tipoCafe > NUM_TIPOS_CAFE) throw ErrorNegocio("Seleccione el tipo de café.");
    if (v.libras <= 0) throw ErrorNegocio("Escriba el peso vendido.");
    if (v.precioLibra <= 0) throw ErrorNegocio("Escriba el precio.");

    db::Transaccion tx(c_);
    const long clienteId = cliente ? cliente->id : idSinComprador();
    v.numero = siguienteNumeroVenta();
    v.clienteNombre = cliente ? cliente->nombre : std::string();
    v.clienteDni = cliente ? cliente->dni : std::string();
    v.anulada = false;
    v.observaciones = limitarTexto(v.observaciones);
    c_.preparar(
          "INSERT INTO Ventas (Numero, Fecha, ClienteId, TipoCafeId, Libras, PrecioLibra, Total, Recibido, Saldo, "
          "Observaciones, Anulada, Usuario) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?)")
        .pEntero(v.numero)
        .pFecha(v.fecha)
        .pEntero(clienteId)
        .pEntero(v.tipoCafe)
        .pDecimal(v.libras)
        .pDecimal(v.precioLibra)
        .pDinero(v.total)
        .pDinero(v.recibido)
        .pDinero(v.saldo)
        .pTexto(v.observaciones)
        .pTexto(usuario_)
        .ejecutar();
    v.id = ultimoId();
    anotar("Venta", "Registró la venta #" + std::to_string(v.numero) + (cliente ? " a " + cliente->nombre : std::string()),
           std::string(nombreTipoCafe(v.tipoCafe)) + " " + formatoDecimal(v.libras, 2) + " lb. Total " +
               formatoLempiras(v.total) + ". No mueve la caja.");
    tx.confirmar();
    return v.id;
}

std::vector<Venta> Repositorio::ventas(const Fecha& desde, const Fecha& hasta) {
    auto s = c_.preparar(std::string(SELECT_VENTA) + " WHERE v.Fecha >= ? AND v.Fecha <= ? ORDER BY v.Numero DESC");
    s.pFecha(desde).pFecha(hasta).ejecutar();
    std::vector<Venta> r;
    while (s.siguiente()) r.push_back(leerVenta(s));
    for (auto& v : r)
        if (auto d = deudaDeComprobante("VentaId", v.id)) v.vencimientoSaldo = d->vencimiento;
    return r;
}

void Repositorio::anularVenta(long id, const std::string& motivo, const Fecha& hoy) {
    auto s = c_.preparar(std::string(SELECT_VENTA) + " WHERE v.Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) throw ErrorNegocio("La venta no existe.");
    const Venta v = leerVenta(s);
    if (v.anulada) throw ErrorNegocio("La venta #" + std::to_string(v.numero) + " ya está anulada.");
    if (recortar(motivo).empty()) throw ErrorNegocio("Escriba el motivo de la anulación.");
    const auto d = deudaDeComprobante("VentaId", id);
    if (d && !d->anulada && abonosActivos(d->id) > 0)
        throw ErrorNegocio("El saldo de esta venta ya tiene abonos. Anule primero esos abonos en la pestaña Deudas.");
    // Las ventas de antes (cuando la venta entraba a la caja) tienen su movimiento: se devuelve.
    // Las de ahora no mueven ninguna caja.
    std::optional<std::pair<int, int>> movOriginal;  // caja, cuenta
    {
        auto m = c_.preparar("SELECT Caja, Categoria FROM MovimientosCaja WHERE Origen = 'VENTA' AND Referencia = ?");
        m.pTexto("Venta #" + std::to_string(v.numero)).ejecutar();
        if (m.siguiente()) movOriginal = std::make_pair(static_cast<int>(m.entero(1)), static_cast<int>(m.entero(2)));
    }
    if (movOriginal && v.recibido > 0) exigirCajaAbierta(movOriginal->first, hoy, "anular la venta");

    db::Transaccion tx(c_);
    c_.preparar("UPDATE Ventas SET Anulada = 1, FechaAnulacion = ?, MotivoAnulacion = ? WHERE Id = ?")
        .pFecha(hoy)
        .pTexto(limitarTexto(motivo))
        .pEntero(id)
        .ejecutar();
    if (d && !d->anulada) c_.preparar("UPDATE Deudas SET Anulada = 1 WHERE Id = ?").pEntero(d->id).ejecutar();
    if (movOriginal && v.recibido > 0)
        insertarMovimiento(movOriginal->first, movOriginal->second, hoy, TipoMovimiento::Egreso, "ANULACION",
                           "Anulación de la venta #" + std::to_string(v.numero) + " (devolución del cobro)",
                           "Venta #" + std::to_string(v.numero), v.recibido);
    anotar("Venta", "Anuló la venta #" + std::to_string(v.numero) + (v.clienteNombre.empty() ? "" : " a " + v.clienteNombre),
           "Motivo: " + recortar(motivo) + ". Total " + formatoLempiras(v.total));
    tx.confirmar();
}

// ================================================================ Deudas
long Repositorio::insertarDeuda(const Deuda& d) {
    auto s = c_.preparar(
        "INSERT INTO Deudas (ClienteId, Tipo, Origen, FacturaId, VentaId, Fecha, Vencimiento, Monto, Saldo, "
        "Concepto, AfectoCaja, Anulada, Usuario, Categoria) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    s.pEntero(d.clienteId).pEntero(static_cast<long>(d.tipo)).pTexto(d.origen);
    if (d.facturaId) s.pEntero(d.facturaId); else s.pNulo();
    if (d.ventaId) s.pEntero(d.ventaId); else s.pNulo();
    s.pFecha(d.fecha)
        .pFechaOpc(d.vencimiento)
        .pDinero(d.monto)
        .pDinero(d.saldo)
        .pTexto(limitarTexto(d.concepto))
        .pEntero(d.afectoCaja ? 1 : 0)
        .pEntero(d.anulada ? 1 : 0)
        .pTexto(usuario_)
        .pEntero(d.categoria == CATEGORIA_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO)
        .ejecutar();
    return ultimoId();
}

long Repositorio::registrarDeuda(Deuda& d, bool afectaCaja) {
    const auto cliente = clientePorId(d.clienteId);
    if (!cliente) throw ErrorNegocio("Seleccione o registre el cliente.");
    if (d.monto <= 0) throw ErrorNegocio("El monto debe ser mayor que cero.");
    if (!d.fecha.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (d.fecha > Fecha::hoy()) throw ErrorNegocio("La deuda no puede tener fecha futura.");
    if (d.vencimiento && *d.vencimiento < d.fecha)
        throw ErrorNegocio("La fecha de pago no puede ser anterior a la fecha de la deuda.");
    d.origen = recortar(d.origen);
    if (d.origen.empty()) d.origen = "Otro";
    d.concepto = limitarTexto(d.concepto);
    if (d.concepto.empty()) d.concepto = d.origen;
    if (afectaCaja) {
        exigirCajaAbierta(CAJA_OPERACIONES, d.fecha, "registrar un préstamo que mueve dinero de caja");
        if (d.tipo == TipoDeuda::PorCobrar) exigirSaldo(CAJA_OPERACIONES, d.fecha, d.monto, "entregar ese préstamo");
    }

    db::Transaccion tx(c_);
    d.saldo = d.monto;
    d.afectoCaja = afectaCaja;
    d.anulada = false;
    d.facturaId = 0;
    d.ventaId = 0;
    d.clienteNombre = cliente->nombre;
    d.clienteDni = cliente->dni;
    d.id = insertarDeuda(d);
    const std::string ref = "Deuda #" + std::to_string(d.id);
    if (afectaCaja) {
        if (d.tipo == TipoDeuda::PorCobrar)
            insertarMovimiento(CAJA_OPERACIONES, d.categoria, d.fecha, TipoMovimiento::Egreso, "PRESTAMO",
                               d.origen + " a " + cliente->nombre + ": " + d.concepto, ref, d.monto);
        else
            insertarMovimiento(CAJA_OPERACIONES, d.categoria, d.fecha, TipoMovimiento::Ingreso, "PRESTAMO",
                               "Dinero recibido de " + cliente->nombre + ": " + d.concepto, ref, d.monto);
    }
    anotar("Deuda", "Registró una deuda de " + cliente->nombre + " (" + tipoDeudaTexto(d.tipo) + ")",
           formatoLempiras(d.monto) + ": " + d.concepto + (afectaCaja ? ". Movió dinero de la caja." : ""));
    tx.confirmar();
    return d.id;
}

std::vector<Deuda> Repositorio::deudas(const FiltroDeudas& filtro) {
    std::string sql = std::string(SELECT_DEUDA) + " WHERE 1 = 1";
    if (filtro.tipo == 1 || filtro.tipo == 2) sql += " AND d.Tipo = ?";
    if (filtro.soloPendientes) sql += " AND d.Anulada = 0 AND d.Saldo > 0";
    if (filtro.clienteId > 0) sql += " AND d.ClienteId = ?";
    if (filtro.categoria == CATEGORIA_UVA || filtro.categoria == CATEGORIA_PERGAMINO) sql += " AND d.Categoria = ?";
    sql += " ORDER BY d.Fecha, d.Id";
    auto s = c_.preparar(sql);
    if (filtro.tipo == 1 || filtro.tipo == 2) s.pEntero(filtro.tipo);
    if (filtro.clienteId > 0) s.pEntero(filtro.clienteId);
    if (filtro.categoria == CATEGORIA_UVA || filtro.categoria == CATEGORIA_PERGAMINO) s.pEntero(filtro.categoria);
    s.ejecutar();
    std::vector<Deuda> r;
    while (s.siguiente()) r.push_back(leerDeuda(s));
    // Pendientes primero, ordenadas por fecha de pago (las sin fecha al final).
    std::stable_sort(r.begin(), r.end(), [](const Deuda& a, const Deuda& b) {
        if (a.pendiente() != b.pendiente()) return a.pendiente();
        if (a.pendiente()) {
            if (a.vencimiento.has_value() != b.vencimiento.has_value()) return a.vencimiento.has_value();
            if (a.vencimiento && *a.vencimiento != *b.vencimiento) return *a.vencimiento < *b.vencimiento;
            return false;
        }
        return a.fecha > b.fecha;
    });
    return r;
}

std::optional<Deuda> Repositorio::deudaPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_DEUDA) + " WHERE d.Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerDeuda(s);
}

std::optional<Deuda> Repositorio::deudaDeComprobante(const char* columna, long id) {
    auto s = c_.preparar(std::string(SELECT_DEUDA) + " WHERE d." + columna + " = ? ORDER BY d.Id DESC");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerDeuda(s);
}

int Repositorio::abonosActivos(long deudaId) {
    auto s = c_.preparar("SELECT COUNT(*) FROM Abonos WHERE DeudaId = ? AND Anulado = 0");
    s.pEntero(deudaId).ejecutar();
    return s.siguiente() ? static_cast<int>(s.entero(1)) : 0;
}

long Repositorio::registrarAbono(long deudaId, const Fecha& fecha, Centavos monto, const std::string& nota) {
    const auto d = deudaPorId(deudaId);
    if (!d) throw ErrorNegocio("La deuda no existe.");
    if (d->anulada) throw ErrorNegocio("La deuda está anulada.");
    if (d->saldo <= 0) throw ErrorNegocio("Esta deuda ya está pagada.");
    if (monto <= 0) throw ErrorNegocio("El abono debe ser mayor que cero.");
    if (monto > d->saldo)
        throw ErrorNegocio("El abono (" + formatoLempiras(monto) + ") es mayor que el saldo pendiente (" +
                           formatoLempiras(d->saldo) + ").");
    if (!fecha.valida()) throw ErrorNegocio("La fecha del abono no es válida.");
    if (fecha < d->fecha)
        throw ErrorNegocio("La fecha del abono no puede ser anterior a la fecha de la deuda (" + d->fecha.texto() + ").");
    if (fecha > Fecha::hoy()) throw ErrorNegocio("El abono no puede tener fecha futura.");
    exigirCajaAbierta(d->caja(), fecha, "registrar el abono");
    // En la caja de operaciones no se puede quedar en negativo sin autorización. Los pagos de café (saldos
    // de comprobantes) siguen como las compras: se avisa en pantalla si la caja queda baja.
    if (d->tipo == TipoDeuda::PorPagar && d->caja() == CAJA_OPERACIONES)
        exigirSaldo(CAJA_OPERACIONES, fecha, monto, "pagar ese abono");

    db::Transaccion tx(c_);
    c_.preparar(
          "INSERT INTO Abonos (DeudaId, Fecha, HoraRegistro, Monto, Nota, Anulado, Usuario) VALUES (?, ?, ?, ?, ?, 0, ?)")
        .pEntero(deudaId)
        .pFecha(fecha)
        .pTexto(horaActual())
        .pDinero(monto)
        .pTexto(limitarTexto(nota))
        .pTexto(usuario_)
        .ejecutar();
    const long abonoId = ultimoId();
    // Se resta sobre el saldo guardado (no sobre el leído antes), por si otra computadora abonó al mismo tiempo.
    auto u = c_.preparar("UPDATE Deudas SET Saldo = Saldo - ? WHERE Id = ? AND Saldo >= ? AND Anulada = 0");
    // Medio centavo de margen: el monto viaja como número con decimales y no debe fallar por redondeo.
    u.pDinero(monto).pEntero(deudaId).pDecimal(aLempiras(monto) - 0.005).ejecutar();
    if (u.filasAfectadas() != 1)
        throw ErrorNegocio("El saldo de la deuda cambió mientras se registraba el abono. Vuelva a abrir la deuda e intente de nuevo.");
    const std::string ref = "Deuda #" + std::to_string(deudaId);
    if (d->tipo == TipoDeuda::PorCobrar)
        insertarMovimiento(d->caja(), d->categoria, fecha, TipoMovimiento::Ingreso, "ABONO", "Abono de " + d->clienteNombre + " a su deuda", ref,
                           monto);
    else
        insertarMovimiento(d->caja(), d->categoria, fecha, TipoMovimiento::Egreso, "ABONO", "Pago a " + d->clienteNombre + " (deuda del beneficio)",
                           ref, monto);
    anotar("Deuda",
           std::string(d->tipo == TipoDeuda::PorCobrar ? "Recibió un abono de " : "Pagó un abono a ") + d->clienteNombre,
           formatoLempiras(monto) + ". Saldo anterior " + formatoLempiras(d->saldo) + (recortar(nota).empty() ? "" : ". " + recortar(nota)));
    tx.confirmar();
    return abonoId;
}

std::vector<Abono> Repositorio::abonos(long deudaId) {
    auto s = c_.preparar(
        "SELECT Id, DeudaId, Fecha, HoraRegistro, Monto, Nota, Anulado FROM Abonos WHERE DeudaId = ? ORDER BY Fecha, Id");
    s.pEntero(deudaId).ejecutar();
    std::vector<Abono> r;
    while (s.siguiente()) {
        Abono a;
        a.id = s.entero(1);
        a.deudaId = s.entero(2);
        a.fecha = s.fecha(3).value_or(Fecha());
        a.hora = s.texto(4);
        a.monto = s.dinero(5);
        a.nota = s.texto(6);
        a.anulado = s.entero(7) != 0;
        r.push_back(a);
    }
    return r;
}

void Repositorio::anularAbono(long abonoId, const Fecha& hoy) {
    auto s = c_.preparar("SELECT DeudaId, Monto, Anulado FROM Abonos WHERE Id = ?");
    s.pEntero(abonoId).ejecutar();
    if (!s.siguiente()) throw ErrorNegocio("El abono no existe.");
    const long deudaId = s.entero(1);
    const Centavos monto = s.dinero(2);
    if (s.entero(3) != 0) throw ErrorNegocio("El abono ya está anulado.");
    const auto d = deudaPorId(deudaId);
    if (!d) throw ErrorNegocio("La deuda del abono no existe.");
    exigirCajaAbierta(d->caja(), hoy, "anular el abono");

    db::Transaccion tx(c_);
    auto a = c_.preparar("UPDATE Abonos SET Anulado = 1 WHERE Id = ? AND Anulado = 0");
    a.pEntero(abonoId).ejecutar();
    if (a.filasAfectadas() != 1) throw ErrorNegocio("El abono ya está anulado.");
    c_.preparar("UPDATE Deudas SET Saldo = Saldo + ? WHERE Id = ?").pDinero(monto).pEntero(deudaId).ejecutar();
    const std::string ref = "Deuda #" + std::to_string(deudaId);
    if (d->tipo == TipoDeuda::PorCobrar)
        insertarMovimiento(d->caja(), d->categoria, hoy, TipoMovimiento::Egreso, "ANULACION", "Anulación de abono de " + d->clienteNombre, ref,
                           monto);
    else
        insertarMovimiento(d->caja(), d->categoria, hoy, TipoMovimiento::Ingreso, "ANULACION", "Anulación de pago a " + d->clienteNombre, ref,
                           monto);
    anotar("Deuda", "Anuló un abono de " + formatoLempiras(monto) + " (" + d->clienteNombre + ")");
    tx.confirmar();
}

void Repositorio::anularDeuda(long deudaId, const Fecha& hoy) {
    const auto d = deudaPorId(deudaId);
    if (!d) throw ErrorNegocio("La deuda no existe.");
    if (d->anulada) throw ErrorNegocio("La deuda ya está anulada.");
    if (d->facturaId)
        throw ErrorNegocio(
            "Esta deuda es el saldo de un comprobante de compra. Para quitarla, anule el comprobante en la pestaña "
            "Facturas.");
    if (d->ventaId)
        throw ErrorNegocio("Esta deuda es el saldo de una venta. Para quitarla, anule la venta en la pestaña Ventas.");
    if (abonosActivos(deudaId) > 0) throw ErrorNegocio("La deuda tiene abonos. Anule primero los abonos.");
    if (d->afectoCaja) exigirCajaAbierta(d->caja(), hoy, "anular la deuda");

    db::Transaccion tx(c_);
    c_.preparar("UPDATE Deudas SET Anulada = 1 WHERE Id = ?").pEntero(deudaId).ejecutar();
    const std::string ref = "Deuda #" + std::to_string(deudaId);
    if (d->afectoCaja) {
        if (d->tipo == TipoDeuda::PorCobrar)
            insertarMovimiento(d->caja(), d->categoria, hoy, TipoMovimiento::Ingreso, "ANULACION",
                               "Anulación de préstamo a " + d->clienteNombre + " (devolución)", ref, d->monto);
        else
            insertarMovimiento(d->caja(), d->categoria, hoy, TipoMovimiento::Egreso, "ANULACION",
                               "Anulación de dinero recibido de " + d->clienteNombre + " (devolución)", ref, d->monto);
    }
    anotar("Deuda", "Anuló la deuda de " + d->clienteNombre, formatoLempiras(d->monto) + ": " + d->concepto);
    tx.confirmar();
}

ResumenDeudas Repositorio::resumenDeudas(long clienteId, int categoria) {
    std::string sql = "SELECT Tipo, SUM(Saldo), COUNT(*) FROM Deudas WHERE Anulada = 0 AND Saldo > 0";
    if (clienteId > 0) sql += " AND ClienteId = ?";
    if (categoria == CATEGORIA_UVA || categoria == CATEGORIA_PERGAMINO) sql += " AND Categoria = ?";
    sql += " GROUP BY Tipo";
    auto s = c_.preparar(sql);
    if (clienteId > 0) s.pEntero(clienteId);
    if (categoria == CATEGORIA_UVA || categoria == CATEGORIA_PERGAMINO) s.pEntero(categoria);
    s.ejecutar();
    ResumenDeudas r;
    while (s.siguiente()) {
        if (s.entero(1) == 1) {
            r.porPagar = s.dinero(2);
            r.cantPorPagar = static_cast<int>(s.entero(3));
        } else {
            r.porCobrar = s.dinero(2);
            r.cantPorCobrar = static_cast<int>(s.entero(3));
        }
    }
    return r;
}

std::map<long, ResumenDeudas> Repositorio::resumenDeudasPorCliente() {
    auto s = c_.preparar(
        "SELECT ClienteId, Tipo, SUM(Saldo), COUNT(*) FROM Deudas WHERE Anulada = 0 AND Saldo > 0 "
        "GROUP BY ClienteId, Tipo");
    s.ejecutar();
    std::map<long, ResumenDeudas> r;
    while (s.siguiente()) {
        auto& rd = r[s.entero(1)];
        if (s.entero(2) == 1) {
            rd.porPagar = s.dinero(3);
            rd.cantPorPagar = static_cast<int>(s.entero(4));
        } else {
            rd.porCobrar = s.dinero(3);
            rd.cantPorCobrar = static_cast<int>(s.entero(4));
        }
    }
    return r;
}

// ================================================================ Caja
long Repositorio::insertarMovimiento(int caja, int categoria, const Fecha& f, TipoMovimiento t, const std::string& origen,
                                     const std::string& concepto, const std::string& referencia, Centavos monto) {
    c_.preparar(
          "INSERT INTO MovimientosCaja (Fecha, Hora, Tipo, Origen, Concepto, Referencia, Monto, Usuario, Categoria, Caja) "
          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)")
        .pFecha(f)
        .pTexto(horaActual())
        .pEntero(static_cast<long>(t))
        .pTexto(origen)
        .pTexto(limitarTexto(concepto.empty() ? origen : concepto))
        .pTexto(limitarTexto(referencia, 50))
        .pDinero(monto)
        .pTexto(usuario_)
        .pEntero(categoria)
        .pEntero(caja == CAJA_OPERACIONES ? CAJA_OPERACIONES : CAJA_CAFE)
        .ejecutar();
    return ultimoId();
}

std::optional<Fecha> Repositorio::ultimoCierre(const std::optional<Fecha>& antesDe, int caja) {
    std::string sql = std::string("SELECT MAX(Fecha) FROM ") + tablaCierres(caja);
    if (antesDe) sql += " WHERE Fecha < ?";
    auto s = c_.preparar(sql);
    if (antesDe) s.pFecha(*antesDe);
    s.ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return s.fecha(1);
}

bool Repositorio::cajaBloqueada(const Fecha& f, int caja) {
    auto s = c_.preparar(std::string("SELECT COUNT(*) FROM ") + tablaCierres(caja) + " WHERE Fecha >= ?");
    s.pFecha(f).ejecutar();
    if (s.siguiente() && s.entero(1) > 0) return true;
    if (caja == CAJA_OPERACIONES) {
        // Los días que se cerraron con las dos cajas juntas (antes de separarlas) quedan cerrados también aquí.
        auto c = c_.preparar("SELECT COUNT(*) FROM CierresCaja WHERE Fecha >= ? AND Combinado = 1");
        c.pFecha(f).ejecutar();
        return c.siguiente() && c.entero(1) > 0;
    }
    return false;
}

void Repositorio::exigirCajaAbierta(int caja, const Fecha& f, const std::string& accion) {
    if (cajaBloqueada(f, caja))
        throw ErrorNegocio(std::string("La ") + nombreCaja(caja) + " del " + f.texto() + " ya está cerrada. Para " + accion +
                           " con esa fecha, primero reabra esa caja en la pestaña Caja "
                           "(solo se puede reabrir el último cierre).");
}

void Repositorio::exigirSaldo(int caja, const Fecha& f, Centavos salida, const std::string& accion) {
    if (permitirNegativo_) return;
    const Centavos saldo = resumenCaja(f, caja).esperado;
    if (saldo - salida < 0)
        throw SaldoInsuficiente(std::string("En la ") + nombreCaja(caja) + " hay " + formatoLempiras(saldo) + " y para " + accion +
                                " se necesitan " + formatoLempiras(salida) + ". La caja quedaría en " +
                                formatoLempiras(saldo - salida) + ".");
}

std::pair<Centavos, Centavos> Repositorio::sumarMovimientos(int caja, const std::string& condicion,
                                                            const std::vector<Fecha>& fechas) {
    auto s = c_.preparar("SELECT Tipo, SUM(Monto) FROM MovimientosCaja WHERE Caja = ? AND " + condicion + " GROUP BY Tipo");
    s.pEntero(caja);
    for (const auto& f : fechas) s.pFecha(f);
    s.ejecutar();
    std::pair<Centavos, Centavos> r{0, 0};
    while (s.siguiente()) {
        if (s.entero(1) == static_cast<long>(TipoMovimiento::Ingreso))
            r.first = s.dinero(2);
        else
            r.second = s.dinero(2);
    }
    return r;
}

Centavos Repositorio::saldoInicial(const Fecha& f, int caja) {
    const auto anterior = ultimoCierre(f, caja);
    Centavos base = 0;
    std::pair<Centavos, Centavos> sumas;
    if (anterior) {
        const auto c = cierre(*anterior, caja);
        base = c->efectivoContado;
        if (c->combinado) {
            // Ese día se contó el dinero de las dos cajas juntas: lo que era de la caja de operaciones
            // (préstamos y abonos hasta esa fecha) no es de esta caja.
            const auto otra = sumarMovimientos(CAJA_OPERACIONES, "Fecha <= ?", {*anterior});
            base -= otra.first - otra.second;
        }
        sumas = sumarMovimientos(caja, "Fecha > ? AND Fecha < ?", {*anterior, f});
    } else {
        base = parsearMonto(config(caja == CAJA_OPERACIONES ? "SaldoAperturaOperaciones" : "SaldoAperturaCaja", "0")).value_or(0);
        sumas = sumarMovimientos(caja, "Fecha < ?", {f});
    }
    return base + sumas.first - sumas.second;
}

std::vector<MovimientoCaja> Repositorio::movimientos(const Fecha& f, int caja) {
    return movimientosEntre(f, f, caja);
}

std::vector<MovimientoCaja> Repositorio::movimientosEntre(const Fecha& desde, const Fecha& hasta, int caja) {
    auto s = c_.preparar(
        "SELECT Id, Fecha, Hora, Tipo, Origen, Concepto, Referencia, Monto, Usuario, Categoria, Caja FROM MovimientosCaja "
        "WHERE Caja = ? AND Fecha >= ? AND Fecha <= ? ORDER BY Fecha, Hora, Id");
    s.pEntero(caja).pFecha(desde).pFecha(hasta).ejecutar();
    std::vector<MovimientoCaja> r;
    while (s.siguiente()) {
        MovimientoCaja m;
        m.id = s.entero(1);
        m.fecha = s.fecha(2).value_or(Fecha());
        m.hora = s.texto(3);
        m.tipo = s.entero(4) == 1 ? TipoMovimiento::Ingreso : TipoMovimiento::Egreso;
        m.origen = s.texto(5);
        m.concepto = s.texto(6);
        m.referencia = s.texto(7);
        m.monto = s.dinero(8);
        m.usuario = s.texto(9);
        m.categoria = static_cast<int>(s.entero(10));
        m.caja = static_cast<int>(s.entero(11));
        r.push_back(m);
    }
    return r;
}

void Repositorio::registrarApertura(const Fecha& f, Centavos monto, int caja) {
    if (!f.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (monto < 0) throw ErrorNegocio("El dinero de apertura no puede ser negativo.");
    exigirCajaAbierta(caja, f, "registrar la apertura");
    const Centavos anterior = saldoInicial(f, caja);
    db::Transaccion tx(c_);
    c_.preparar(std::string("DELETE FROM ") + tablaAperturas(caja) + " WHERE Fecha = ?").pFecha(f).ejecutar();
    c_.preparar(std::string("INSERT INTO ") + tablaAperturas(caja) +
                " (Fecha, Hora, Monto, SaldoAnterior, Usuario) VALUES (?, ?, ?, ?, ?)")
        .pFecha(f)
        .pTexto(horaActual())
        .pDinero(monto)
        .pDinero(anterior)
        .pTexto(usuario_)
        .ejecutar();
    anotar("Caja", std::string("Abrió la c") + (nombreCaja(caja) + 1) + " del " + f.texto() + " con " + formatoLempiras(monto),
           monto == anterior ? "Coincide con lo que quedó." : "Quedaron " + formatoLempiras(anterior) + " (diferencia " +
                                                                 formatoLempiras(monto - anterior) + ").");
    tx.confirmar();
}

std::optional<Centavos> Repositorio::apertura(const Fecha& f, int caja) {
    auto s = c_.preparar(std::string("SELECT Monto FROM ") + tablaAperturas(caja) + " WHERE Fecha = ?");
    s.pFecha(f).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return s.dinero(1);
}

ResumenCaja Repositorio::resumenCaja(const Fecha& f, int caja) {
    ResumenCaja r;
    r.fecha = f;
    r.caja = caja;
    r.saldoAnterior = saldoInicial(f, caja);
    r.apertura = apertura(f, caja);
    // Si la cajera registró la apertura, el día empieza con ese dinero.
    r.saldoInicial = r.apertura ? *r.apertura : r.saldoAnterior;
    {
        auto s = c_.preparar(
            "SELECT Categoria, Tipo, SUM(Monto) FROM MovimientosCaja WHERE Caja = ? AND Fecha = ? GROUP BY Categoria, Tipo");
        s.pEntero(caja).pFecha(f).ejecutar();
        while (s.siguiente()) {
            const long cat = s.entero(1);
            const int i = (cat == CATEGORIA_UVA || cat == CATEGORIA_PERGAMINO) ? static_cast<int>(cat) : 0;
            if (s.entero(2) == static_cast<long>(TipoMovimiento::Ingreso)) r.ingresosCuenta[i] += s.dinero(3);
            else r.egresosCuenta[i] += s.dinero(3);
        }
    }
    const auto sumas = sumarMovimientos(caja, "Fecha = ?", {f});
    r.ingresos = sumas.first;
    r.egresos = sumas.second;
    r.esperado = r.saldoInicial + r.ingresos - r.egresos;
    r.cierre = cierre(f, caja);
    r.bloqueada = cajaBloqueada(f, caja);
    r.cierreAnterior = ultimoCierre(f, caja);
    return r;
}

std::optional<CierreCaja> Repositorio::cierre(const Fecha& f, int caja) {
    auto s = c_.preparar(selectCierre(caja) + " WHERE Fecha = ?");
    s.pFecha(f).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    auto c = leerCierre(s);
    c.caja = caja;
    return c;
}

std::vector<CierreCaja> Repositorio::cierres(const Fecha& desde, const Fecha& hasta, int caja) {
    auto s = c_.preparar(selectCierre(caja) + " WHERE Fecha >= ? AND Fecha <= ? ORDER BY Fecha");
    s.pFecha(desde).pFecha(hasta).ejecutar();
    std::vector<CierreCaja> r;
    while (s.siguiente()) {
        r.push_back(leerCierre(s));
        r.back().caja = caja;
    }
    return r;
}

void Repositorio::cerrarCaja(const Fecha& f, Centavos efectivoContado, const std::string& notas, int caja) {
    if (!f.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (f > Fecha::hoy()) throw ErrorNegocio("No se puede cerrar la caja de una fecha futura.");
    if (efectivoContado < 0) throw ErrorNegocio("El dinero contado no puede ser negativo.");
    exigirCajaAbierta(caja, f, "cerrar la caja");
    const ResumenCaja r = resumenCaja(f, caja);
    c_.preparar(std::string("INSERT INTO ") + tablaCierres(caja) +
                " (Fecha, Hora, SaldoInicial, Ingresos, Egresos, SaldoEsperado, EfectivoContado, "
                "Diferencia, Notas, Usuario, Combinado) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0)")
        .pFecha(f)
        .pTexto(horaActual())
        .pDinero(r.saldoInicial)
        .pDinero(r.ingresos)
        .pDinero(r.egresos)
        .pDinero(r.esperado)
        .pDinero(efectivoContado)
        .pDinero(efectivoContado - r.esperado)
        .pTexto(limitarTexto(notas))
        .pTexto(usuario_)
        .ejecutar();
    anotar("Caja", std::string("Cerró la c") + (nombreCaja(caja) + 1) + " del " + f.texto(),
           "Contado " + formatoLempiras(efectivoContado) + ", esperado " + formatoLempiras(r.esperado) +
               (efectivoContado == r.esperado ? "" : ", diferencia " + formatoLempiras(efectivoContado - r.esperado)) +
               (recortar(notas).empty() ? "" : ". " + recortar(notas)));
}

void Repositorio::reabrirCaja(const Fecha& f, int caja) {
    const auto c = cierre(f, caja);
    if (!c) throw ErrorNegocio(std::string("La ") + nombreCaja(caja) + " del " + f.texto() + " no está cerrada.");
    if (c->combinado)
        throw ErrorNegocio("Ese cierre es de antes de separar las cajas (se contaron las dos juntas). Ya no se puede reabrir.");
    const auto ultimo = ultimoCierre(std::nullopt, caja);
    if (ultimo && *ultimo != f)
        throw ErrorNegocio("Solo se puede reabrir el último cierre de esta caja (" + ultimo->texto() + ").");
    c_.preparar(std::string("DELETE FROM ") + tablaCierres(caja) + " WHERE Fecha = ?").pFecha(f).ejecutar();
    anotar("Caja", std::string("Reabrió la c") + (nombreCaja(caja) + 1) + " del " + f.texto());
}

long Repositorio::registrarMovimientoManual(const Fecha& f, TipoMovimiento tipo, Centavos monto,
                                            const std::string& concepto, int caja) {
    if (!f.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (monto <= 0) throw ErrorNegocio("El monto debe ser mayor que cero.");
    if (f > Fecha::hoy()) throw ErrorNegocio("El movimiento no puede tener fecha futura.");
    if (recortar(concepto).empty()) throw ErrorNegocio("Escriba el concepto del movimiento.");
    exigirCajaAbierta(caja, f, "registrar el movimiento");
    if (tipo == TipoMovimiento::Egreso) exigirSaldo(caja, f, monto, "sacar ese dinero");
    const long id = insertarMovimiento(caja, 0, f, tipo, "MANUAL", recortar(concepto), "", monto);
    anotar("Caja",
           std::string(tipo == TipoMovimiento::Ingreso ? "Metió " : "Sacó ") + formatoLempiras(monto) +
               (tipo == TipoMovimiento::Ingreso ? " a la " : " de la ") + nombreCaja(caja),
           recortar(concepto));
    return id;
}

void Repositorio::eliminarMovimientoManual(long id) {
    auto s = c_.preparar("SELECT Fecha, Origen, Concepto, Monto, Caja FROM MovimientosCaja WHERE Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) throw ErrorNegocio("El movimiento no existe.");
    const Fecha f = s.fecha(1).value_or(Fecha());
    const std::string concepto = s.texto(3);
    const Centavos monto = s.dinero(4);
    const int caja = static_cast<int>(s.entero(5));
    if (s.texto(2) != "MANUAL")
        throw ErrorNegocio(
            "Solo se pueden eliminar movimientos manuales. Los demás se corrigen anulando el comprobante, el abono, "
            "la deuda, el traspaso o el pago que los generó.");
    exigirCajaAbierta(caja, f, "eliminar el movimiento");
    c_.preparar("DELETE FROM MovimientosCaja WHERE Id = ?").pEntero(id).ejecutar();
    anotar("Caja", std::string("Borró un movimiento de la ") + nombreCaja(caja) + " de " + formatoLempiras(monto),
           concepto + " (" + f.texto() + ")");
}

long Repositorio::traspasarEntreCajas(int origen, const Fecha& f, Centavos monto, const std::string& concepto) {
    const int destino = otraCaja(origen);
    if (!f.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (f > Fecha::hoy()) throw ErrorNegocio("El traspaso no puede tener fecha futura.");
    if (monto <= 0) throw ErrorNegocio("El monto del traspaso debe ser mayor que cero.");
    exigirCajaAbierta(origen, f, "hacer el traspaso");
    exigirCajaAbierta(destino, f, "hacer el traspaso");
    exigirSaldo(origen, f, monto, "el traspaso");
    db::Transaccion tx(c_);
    const long numero = configEntero("SiguienteTraspaso", 1);
    setConfig("SiguienteTraspaso", std::to_string(numero + 1));
    const std::string ref = "Traspaso #" + std::to_string(numero);
    const std::string nota = recortar(concepto).empty() ? std::string() : ": " + recortar(concepto);
    const long id = insertarMovimiento(origen, 0, f, TipoMovimiento::Egreso, "TRASPASO",
                                       std::string("Traspaso a la ") + nombreCaja(destino) + nota, ref, monto);
    insertarMovimiento(destino, 0, f, TipoMovimiento::Ingreso, "TRASPASO",
                       std::string("Traspaso desde la ") + nombreCaja(origen) + nota, ref, monto);
    anotar("Caja", "Traspasó " + formatoLempiras(monto) + " de la " + nombreCaja(origen) + " a la " + nombreCaja(destino),
           ref + nota);
    tx.confirmar();
    return id;
}

void Repositorio::anularTraspaso(long movimientoId, const Fecha& hoy) {
    auto s = c_.preparar("SELECT Origen, Referencia, Monto, Caja, Tipo FROM MovimientosCaja WHERE Id = ?");
    s.pEntero(movimientoId).ejecutar();
    if (!s.siguiente() || s.texto(1) != "TRASPASO") throw ErrorNegocio("Ese movimiento no es un traspaso entre cajas.");
    const std::string ref = s.texto(2);
    const Centavos monto = s.dinero(3);
    const int caja = static_cast<int>(s.entero(4));
    // La caja que había entregado el dinero es la del egreso.
    const int origen = s.entero(5) == static_cast<long>(TipoMovimiento::Egreso) ? caja : otraCaja(caja);
    const int destino = otraCaja(origen);
    {
        auto a = c_.preparar("SELECT COUNT(*) FROM MovimientosCaja WHERE Origen = 'ANULACION' AND Referencia = ?");
        a.pTexto(ref).ejecutar();
        if (a.siguiente() && a.entero(1) > 0) throw ErrorNegocio("El " + ref + " ya está anulado.");
    }
    exigirCajaAbierta(origen, hoy, "anular el traspaso");
    exigirCajaAbierta(destino, hoy, "anular el traspaso");
    exigirSaldo(destino, hoy, monto, "devolver el traspaso");
    db::Transaccion tx(c_);
    insertarMovimiento(destino, 0, hoy, TipoMovimiento::Egreso, "ANULACION", "Anulación del " + ref + " (se devuelve)", ref, monto);
    insertarMovimiento(origen, 0, hoy, TipoMovimiento::Ingreso, "ANULACION", "Anulación del " + ref + " (regresa)", ref, monto);
    anotar("Caja", "Anuló el " + ref, formatoLempiras(monto) + " regresaron a la " + nombreCaja(origen));
    tx.confirmar();
}

void Repositorio::vaciarParaPractica() {
    db::Transaccion tx(c_);
    for (const char* t : {"LiquidacionesDeposito", "Abonos", "Deudas", "FacturaDetalle", "Facturas", "Ventas", "Depositos",
                          "MovimientosCaja", "AperturasCaja", "CierresCaja", "AperturasOperaciones", "CierresOperaciones",
                          "AnticiposTrabajadores", "PagosTrabajadores", "Trabajadores", "PreciosDia", "Clientes", "Bitacora"})
        c_.ejecutar(std::string("DELETE FROM ") + t);
    tx.confirmar();
}

std::optional<Fecha> Repositorio::diaSinCerrar(const Fecha& hoy, int caja) {
    auto ultimo = ultimoCierre(std::nullopt, caja);
    if (caja == CAJA_OPERACIONES) {
        // Lo cerrado con las dos cajas juntas también cuenta como cerrado.
        auto s = c_.preparar("SELECT MAX(Fecha) FROM CierresCaja WHERE Combinado = 1");
        s.ejecutar();
        if (s.siguiente())
            if (const auto comb = s.fecha(1); comb && (!ultimo || *comb > *ultimo)) ultimo = comb;
    }
    std::string sql = "SELECT MIN(Fecha) FROM MovimientosCaja WHERE Caja = ? AND Fecha < ?";
    if (ultimo) sql += " AND Fecha > ?";
    auto s = c_.preparar(sql);
    s.pEntero(caja).pFecha(hoy);
    if (ultimo) s.pFecha(*ultimo);
    s.ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return s.fecha(1);
}

// ================================================================ Recordatorio
Recordatorio Repositorio::recordatorio(const Fecha& hoy) {
    Recordatorio r;
    r.hoy = hoy;
    r.diasAnticipacion = static_cast<int>(std::max(0L, configEntero("DiasAnticipacion", 3)));
    for (const auto& d : deudas(FiltroDeudas{})) {
        if (!d.vencimiento) {
            ++r.pendientesSinFecha;
            continue;
        }
        switch (urgenciaDeuda(d, hoy, r.diasAnticipacion)) {
            case -1: r.vencidas.push_back(d); break;
            case 0: r.venceHoy.push_back(d); break;
            case 1: r.proximas.push_back(d); break;
            default: break;
        }
    }
    r.totales = resumenDeudas();
    r.faltaPrecioHoy = preciosDelDia(hoy).vacio();
    r.diaSinCerrar = diaSinCerrar(hoy, CAJA_CAFE);
    r.diaSinCerrarOperaciones = diaSinCerrar(hoy, CAJA_OPERACIONES);
    return r;
}

// ================================================================ Usuarios
namespace {
const char* const SELECT_USUARIO = "SELECT Id, Usuario, Nombre, Rol, Activo, DebeCambiar, Hash FROM Usuarios";

Usuario leerUsuario(const Sentencia& s) {
    Usuario u;
    u.id = s.entero(1);
    u.usuario = s.texto(2);
    u.nombre = s.texto(3);
    u.rol = s.entero(4) == ROL_ADMINISTRADOR ? ROL_ADMINISTRADOR : ROL_OPERADOR;
    u.activo = s.entero(5) != 0;
    u.debeCambiar = s.entero(6) != 0;
    return u;
}

std::string normalizarUsuario(const std::string& usuario) {
    std::string r;
    for (char ch : recortar(usuario)) r += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return r;
}
}  // namespace

void Repositorio::asegurarUsuarioMaestro(const std::vector<uint8_t>& sal) {
    auto s = c_.preparar("SELECT COUNT(*) FROM Usuarios");
    s.ejecutar();
    if (s.siguiente() && s.entero(1) > 0) return;
    Usuario u;
    u.usuario = USUARIO_MAESTRO;
    u.nombre = "Administrador";
    u.rol = ROL_ADMINISTRADOR;
    u.activo = true;
    u.debeCambiar = true;
    c_.preparar(
          "INSERT INTO Usuarios (Usuario, Nombre, Hash, Rol, Activo, DebeCambiar, FechaRegistro) "
          "VALUES (?, ?, ?, ?, 1, 1, ?)")
        .pTexto(u.usuario)
        .pTexto(u.nombre)
        .pTexto(crearHashContrasena(CONTRASENA_INICIAL, sal, iteraciones_))
        .pEntero(u.rol)
        .pFecha(Fecha::hoy())
        .ejecutar();
}

std::vector<Usuario> Repositorio::usuarios() {
    auto s = c_.preparar(std::string(SELECT_USUARIO) + " ORDER BY Usuario");
    s.ejecutar();
    std::vector<Usuario> r;
    while (s.siguiente()) r.push_back(leerUsuario(s));
    return r;
}

std::optional<Usuario> Repositorio::usuarioPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_USUARIO) + " WHERE Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerUsuario(s);
}

std::optional<Usuario> Repositorio::autenticar(const std::string& usuario, const std::string& contrasena) {
    auto s = c_.preparar(std::string(SELECT_USUARIO) + " WHERE Usuario = ?");
    s.pTexto(normalizarUsuario(usuario)).ejecutar();
    if (!s.siguiente()) {
        // Se calcula igual un hash para que el tiempo de respuesta no revele si el usuario existe.
        verificarContrasena(contrasena, crearHashContrasena("x", {1, 2, 3, 4}, iteraciones_));
        return std::nullopt;
    }
    Usuario u = leerUsuario(s);
    const std::string hash = s.texto(7);
    if (!u.activo || !verificarContrasena(contrasena, hash)) return std::nullopt;
    c_.preparar("UPDATE Usuarios SET UltimoIngreso = ? WHERE Id = ?").pFecha(Fecha::hoy()).pEntero(u.id).ejecutar();
    return u;
}

long Repositorio::crearUsuario(Usuario& u, const std::string& contrasena, const std::vector<uint8_t>& sal) {
    u.usuario = normalizarUsuario(u.usuario);
    u.nombre = recortar(u.nombre);
    u.nombre = limitarTexto(u.nombre, 150);
    if (u.usuario.size() < 3) throw ErrorNegocio("El usuario debe tener al menos 3 letras.");
    if (u.usuario.size() > 30) throw ErrorNegocio("El usuario puede tener como máximo 30 letras.");
    for (char ch : u.usuario)
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '.' && ch != '_' && ch != '-')
            throw ErrorNegocio("El usuario solo puede tener letras sin tilde, números, punto, guion y guion bajo.");
    const std::string error = validarContrasenaNueva(contrasena, u.usuario);
    if (!error.empty()) throw ErrorNegocio(error);
    auto dup = c_.preparar("SELECT COUNT(*) FROM Usuarios WHERE Usuario = ?");
    dup.pTexto(u.usuario).ejecutar();
    if (dup.siguiente() && dup.entero(1) > 0) throw ErrorNegocio("Ya existe el usuario \"" + u.usuario + "\".");
    c_.preparar(
          "INSERT INTO Usuarios (Usuario, Nombre, Hash, Rol, Activo, DebeCambiar, FechaRegistro) "
          "VALUES (?, ?, ?, ?, ?, ?, ?)")
        .pTexto(u.usuario)
        .pTexto(u.nombre)
        .pTexto(crearHashContrasena(contrasena, sal, iteraciones_))
        .pEntero(u.rol == ROL_ADMINISTRADOR ? ROL_ADMINISTRADOR : ROL_OPERADOR)
        .pEntero(u.activo ? 1 : 0)
        .pEntero(u.debeCambiar ? 1 : 0)
        .pFecha(Fecha::hoy())
        .ejecutar();
    u.id = ultimoId();
    anotar("Usuarios", "Creó el usuario " + u.usuario, std::string(nombreRol(u.rol)) + (u.nombre.empty() ? "" : ", " + u.nombre));
    return u.id;
}

int Repositorio::administradoresActivos(long excepto) {
    auto s = c_.preparar("SELECT COUNT(*) FROM Usuarios WHERE Rol = ? AND Activo = 1 AND Id <> ?");
    s.pEntero(ROL_ADMINISTRADOR).pEntero(excepto).ejecutar();
    return s.siguiente() ? static_cast<int>(s.entero(1)) : 0;
}

void Repositorio::guardarUsuario(const Usuario& u) {
    const auto actual = usuarioPorId(u.id);
    if (!actual) throw ErrorNegocio("El usuario no existe.");
    const bool quedaAdmin = u.activo && u.rol == ROL_ADMINISTRADOR;
    if (actual->esAdministrador() && actual->activo && !quedaAdmin && administradoresActivos(u.id) == 0)
        throw ErrorNegocio("Debe quedar al menos un administrador activo.");
    c_.preparar("UPDATE Usuarios SET Nombre = ?, Rol = ?, Activo = ? WHERE Id = ?")
        .pTexto(limitarTexto(u.nombre, 150))
        .pEntero(u.rol == ROL_ADMINISTRADOR ? ROL_ADMINISTRADOR : ROL_OPERADOR)
        .pEntero(u.activo ? 1 : 0)
        .pEntero(u.id)
        .ejecutar();
    anotar("Usuarios", "Modificó el usuario " + actual->usuario,
           std::string(nombreRol(u.rol == ROL_ADMINISTRADOR ? ROL_ADMINISTRADOR : ROL_OPERADOR)) + (u.activo ? ", activo" : ", desactivado"));
}

void Repositorio::cambiarContrasena(long id, const std::string& nueva, const std::vector<uint8_t>& sal,
                                    bool debeCambiar) {
    const auto u = usuarioPorId(id);
    if (!u) throw ErrorNegocio("El usuario no existe.");
    const std::string error = validarContrasenaNueva(nueva, u->usuario);
    if (!error.empty()) throw ErrorNegocio(error);
    c_.preparar("UPDATE Usuarios SET Hash = ?, DebeCambiar = ? WHERE Id = ?")
        .pTexto(crearHashContrasena(nueva, sal, iteraciones_))
        .pEntero(debeCambiar ? 1 : 0)
        .pEntero(id)
        .ejecutar();
    anotar("Usuarios", u->usuario == usuario_ ? "Cambió su contraseña" : "Cambió la contraseña de " + u->usuario);
}

void Repositorio::guardarCodigoRecuperacion(const std::string& codigo, const std::vector<uint8_t>& sal) {
    setConfig("CodigoRecuperacion", crearHashContrasena(normalizarCodigo(codigo), sal, iteraciones_));
}

bool Repositorio::verificarCodigoRecuperacion(const std::string& codigo) {
    const std::string guardado = config("CodigoRecuperacion");
    return !guardado.empty() && verificarContrasena(normalizarCodigo(codigo), guardado);
}

}  // namespace bu
