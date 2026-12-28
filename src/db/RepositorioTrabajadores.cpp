// Trabajadores: registro, pagos por día o por hora y anticipos. Todo el dinero sale de la caja de operaciones.
#include <algorithm>

#include "core/Texto.h"
#include "db/Repositorio.h"

namespace bu {

using db::Sentencia;

namespace {

const char* const SELECT_TRABAJADOR =
    "SELECT Id, Nombre, Identidad, Telefono, Cargo, TarifaDia, TarifaHora, Activo, FechaRegistro FROM Trabajadores";

Trabajador leerTrabajador(const Sentencia& s) {
    Trabajador t;
    t.id = s.entero(1);
    t.nombre = s.texto(2);
    t.identidad = s.texto(3);
    t.telefono = s.texto(4);
    t.cargo = s.texto(5);
    t.tarifaDia = s.dinero(6);
    t.tarifaHora = s.dinero(7);
    t.activo = s.entero(8) != 0;
    t.fechaRegistro = s.fecha(9).value_or(Fecha());
    return t;
}

const char* const SELECT_ANTICIPO =
    "SELECT a.Id, a.Numero, a.TrabajadorId, t.Nombre, a.Fecha, a.HoraRegistro, a.Monto, a.Observaciones, a.PagoId, "
    "a.Anulado, a.MotivoAnulacion, a.Usuario, p.Numero "
    "FROM (AnticiposTrabajadores AS a INNER JOIN Trabajadores AS t ON a.TrabajadorId = t.Id) "
    "LEFT JOIN PagosTrabajadores AS p ON a.PagoId = p.Id";

AnticipoTrabajador leerAnticipo(const Sentencia& s) {
    AnticipoTrabajador a;
    a.id = s.entero(1);
    a.numero = s.entero(2);
    a.trabajadorId = s.entero(3);
    a.trabajadorNombre = s.texto(4);
    a.fecha = s.fecha(5).value_or(Fecha());
    a.hora = s.texto(6);
    a.monto = s.dinero(7);
    a.observaciones = s.texto(8);
    a.pagoId = s.esNulo(9) ? 0 : s.entero(9);
    a.anulado = s.entero(10) != 0;
    a.motivoAnulacion = s.texto(11);
    a.usuario = s.texto(12);
    a.pagoNumero = s.esNulo(13) ? 0 : s.entero(13);
    return a;
}

const char* const SELECT_PAGO =
    "SELECT p.Id, p.Numero, p.TrabajadorId, t.Nombre, t.Identidad, t.Cargo, p.Fecha, p.HoraRegistro, p.Modalidad, "
    "p.Desde, p.Hasta, p.Cantidad, p.Tarifa, p.Bruto, p.Anticipos, p.Neto, p.Observaciones, p.Anulado, "
    "p.MotivoAnulacion, p.Usuario "
    "FROM PagosTrabajadores AS p INNER JOIN Trabajadores AS t ON p.TrabajadorId = t.Id";

PagoTrabajador leerPago(const Sentencia& s) {
    PagoTrabajador p;
    p.id = s.entero(1);
    p.numero = s.entero(2);
    p.trabajadorId = s.entero(3);
    p.trabajadorNombre = s.texto(4);
    p.trabajadorIdentidad = s.texto(5);
    p.trabajadorCargo = s.texto(6);
    p.fecha = s.fecha(7).value_or(Fecha());
    p.hora = s.texto(8);
    p.modalidad = static_cast<int>(s.entero(9)) == PAGO_POR_HORA ? PAGO_POR_HORA : PAGO_POR_DIA;
    p.desde = s.fecha(10);
    p.hasta = s.fecha(11);
    p.cantidad = s.decimal(12);
    p.tarifa = s.dinero(13);
    p.bruto = s.dinero(14);
    p.anticipos = s.dinero(15);
    p.neto = s.dinero(16);
    p.observaciones = s.texto(17);
    p.anulado = s.entero(18) != 0;
    p.motivoAnulacion = s.texto(19);
    p.usuario = s.texto(20);
    return p;
}

std::string textoCantidad(double cantidad, int modalidad) {
    return formatoDecimal(cantidad, 2) + " " + unidadModalidad(modalidad, cantidad);
}

}  // namespace

// ================================================================ Registro de trabajadores
std::vector<Trabajador> Repositorio::trabajadores(bool incluirInactivos) {
    auto s = c_.preparar(std::string(SELECT_TRABAJADOR) + (incluirInactivos ? "" : " WHERE Activo = 1") + " ORDER BY Nombre");
    s.ejecutar();
    std::vector<Trabajador> r;
    while (s.siguiente()) r.push_back(leerTrabajador(s));
    return r;
}

std::optional<Trabajador> Repositorio::trabajadorPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_TRABAJADOR) + " WHERE Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerTrabajador(s);
}

long Repositorio::guardarTrabajador(Trabajador& t) {
    t.nombre = limitarTexto(recortar(t.nombre), 150);
    t.identidad = limitarTexto(recortar(t.identidad), 30);
    t.telefono = limitarTexto(recortar(t.telefono), 30);
    t.cargo = limitarTexto(recortar(t.cargo), 60);
    if (t.nombre.empty()) throw ErrorNegocio("Escriba el nombre del trabajador.");
    if (t.tarifaDia < 0 || t.tarifaHora < 0) throw ErrorNegocio("Las tarifas no pueden ser negativas.");
    if (t.tarifaDia == 0 && t.tarifaHora == 0)
        throw ErrorNegocio("Escriba la tarifa por día, la tarifa por hora o las dos.");
    if (!t.identidad.empty()) {
        auto s = c_.preparar("SELECT Nombre FROM Trabajadores WHERE Identidad = ? AND Id <> ?");
        s.pTexto(t.identidad).pEntero(t.id).ejecutar();
        if (s.siguiente())
            throw ErrorNegocio("Ya hay un trabajador con la identidad " + t.identidad + ": " + s.texto(1) + ".");
    }
    db::Transaccion tx(c_);
    if (t.id == 0) {
        t.fechaRegistro = Fecha::hoy();
        c_.preparar(
              "INSERT INTO Trabajadores (Nombre, Identidad, Telefono, Cargo, TarifaDia, TarifaHora, Activo, FechaRegistro, "
              "Usuario) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)")
            .pTexto(t.nombre)
            .pTexto(t.identidad)
            .pTexto(t.telefono)
            .pTexto(t.cargo)
            .pDinero(t.tarifaDia)
            .pDinero(t.tarifaHora)
            .pEntero(t.activo ? 1 : 0)
            .pFecha(t.fechaRegistro)
            .pTexto(usuario_)
            .ejecutar();
        t.id = ultimoId();
        anotar("Trabajadores", "Registró al trabajador " + t.nombre,
               "Día " + formatoLempiras(t.tarifaDia) + ", hora " + formatoLempiras(t.tarifaHora));
    } else {
        const auto antes = trabajadorPorId(t.id);
        if (!antes) throw ErrorNegocio("El trabajador no existe.");
        c_.preparar(
              "UPDATE Trabajadores SET Nombre = ?, Identidad = ?, Telefono = ?, Cargo = ?, TarifaDia = ?, TarifaHora = ?, "
              "Activo = ? WHERE Id = ?")
            .pTexto(t.nombre)
            .pTexto(t.identidad)
            .pTexto(t.telefono)
            .pTexto(t.cargo)
            .pDinero(t.tarifaDia)
            .pDinero(t.tarifaHora)
            .pEntero(t.activo ? 1 : 0)
            .pEntero(t.id)
            .ejecutar();
        std::string detalle;
        if (antes->tarifaDia != t.tarifaDia)
            detalle += "Tarifa por día: " + formatoLempiras(antes->tarifaDia) + " → " + formatoLempiras(t.tarifaDia) + ". ";
        if (antes->tarifaHora != t.tarifaHora)
            detalle += "Tarifa por hora: " + formatoLempiras(antes->tarifaHora) + " → " + formatoLempiras(t.tarifaHora) + ". ";
        anotar("Trabajadores", "Modificó los datos de " + t.nombre, detalle);
    }
    tx.confirmar();
    return t.id;
}

void Repositorio::activarTrabajador(long id, bool activo) {
    auto t = trabajadorPorId(id);
    if (!t) throw ErrorNegocio("El trabajador no existe.");
    c_.preparar("UPDATE Trabajadores SET Activo = ? WHERE Id = ?").pEntero(activo ? 1 : 0).pEntero(id).ejecutar();
    anotar("Trabajadores", std::string(activo ? "Volvió a activar a " : "Desactivó a ") + t->nombre);
}

// ================================================================ Anticipos
long Repositorio::registrarAnticipo(AnticipoTrabajador& a) {
    const auto t = trabajadorPorId(a.trabajadorId);
    if (!t) throw ErrorNegocio("Seleccione el trabajador.");
    if (!t->activo) throw ErrorNegocio(t->nombre + " está desactivado. Actívelo para darle un anticipo.");
    if (a.monto <= 0) throw ErrorNegocio("El monto del anticipo debe ser mayor que cero.");
    if (!a.fecha.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (a.fecha > Fecha::hoy()) throw ErrorNegocio("El anticipo no puede tener fecha futura.");
    exigirCajaAbierta(CAJA_OPERACIONES, a.fecha, "dar el anticipo");
    exigirSaldo(CAJA_OPERACIONES, a.fecha, a.monto, "dar ese anticipo");

    db::Transaccion tx(c_);
    {
        auto s = c_.preparar("SELECT MAX(Numero) FROM AnticiposTrabajadores");
        s.ejecutar();
        a.numero = (s.siguiente() && !s.esNulo(1) ? s.entero(1) : 0) + 1;
    }
    a.observaciones = limitarTexto(recortar(a.observaciones));
    a.hora = horaActual();
    a.pagoId = 0;
    a.pagoNumero = 0;
    a.anulado = false;
    a.trabajadorNombre = t->nombre;
    a.usuario = usuario_;
    c_.preparar(
          "INSERT INTO AnticiposTrabajadores (Numero, TrabajadorId, Fecha, HoraRegistro, Monto, Observaciones, PagoId, "
          "Anulado, Usuario) VALUES (?, ?, ?, ?, ?, ?, NULL, 0, ?)")
        .pEntero(a.numero)
        .pEntero(a.trabajadorId)
        .pFecha(a.fecha)
        .pTexto(a.hora)
        .pDinero(a.monto)
        .pTexto(a.observaciones)
        .pTexto(usuario_)
        .ejecutar();
    a.id = ultimoId();
    const std::string ref = "Anticipo " + numeroAnticipoTrabajador(a.numero);
    insertarMovimiento(CAJA_OPERACIONES, 0, a.fecha, TipoMovimiento::Egreso, "ANTICIPO",
                       "Anticipo a " + t->nombre + (a.observaciones.empty() ? "" : ": " + a.observaciones), ref, a.monto);
    anotar("Trabajadores", "Dio el anticipo " + numeroAnticipoTrabajador(a.numero) + " a " + t->nombre,
           formatoLempiras(a.monto) + " de la " + nombreCaja(CAJA_OPERACIONES));
    tx.confirmar();
    return a.id;
}

std::vector<AnticipoTrabajador> Repositorio::anticipos(long trabajadorId, bool soloPendientes) {
    std::string sql = std::string(SELECT_ANTICIPO) + " WHERE 1 = 1";
    if (trabajadorId > 0) sql += " AND a.TrabajadorId = ?";
    if (soloPendientes) sql += " AND a.Anulado = 0 AND a.PagoId IS NULL";
    sql += " ORDER BY a.Fecha DESC, a.Numero DESC";
    auto s = c_.preparar(sql);
    if (trabajadorId > 0) s.pEntero(trabajadorId);
    s.ejecutar();
    std::vector<AnticipoTrabajador> r;
    while (s.siguiente()) r.push_back(leerAnticipo(s));
    return r;
}

std::vector<AnticipoTrabajador> Repositorio::anticiposEntre(const Fecha& desde, const Fecha& hasta, long trabajadorId) {
    std::string sql = std::string(SELECT_ANTICIPO) + " WHERE a.Fecha >= ? AND a.Fecha <= ?";
    if (trabajadorId > 0) sql += " AND a.TrabajadorId = ?";
    sql += " ORDER BY a.Fecha, a.Numero";
    auto s = c_.preparar(sql);
    s.pFecha(desde).pFecha(hasta);
    if (trabajadorId > 0) s.pEntero(trabajadorId);
    s.ejecutar();
    std::vector<AnticipoTrabajador> r;
    while (s.siguiente()) r.push_back(leerAnticipo(s));
    return r;
}

std::vector<AnticipoTrabajador> Repositorio::anticiposDePago(long pagoId) {
    auto s = c_.preparar(std::string(SELECT_ANTICIPO) + " WHERE a.PagoId = ? ORDER BY a.Fecha, a.Numero");
    s.pEntero(pagoId).ejecutar();
    std::vector<AnticipoTrabajador> r;
    while (s.siguiente()) r.push_back(leerAnticipo(s));
    return r;
}

std::optional<AnticipoTrabajador> Repositorio::anticipoPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_ANTICIPO) + " WHERE a.Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerAnticipo(s);
}

void Repositorio::anularAnticipo(long id, const std::string& motivo, const Fecha& hoy) {
    const auto a = anticipoPorId(id);
    if (!a) throw ErrorNegocio("El anticipo no existe.");
    const std::string num = numeroAnticipoTrabajador(a->numero);
    if (a->anulado) throw ErrorNegocio("El anticipo " + num + " ya está anulado.");
    if (a->pagoId)
        throw ErrorNegocio("El anticipo " + num + " ya se descontó en el pago " + numeroPagoTrabajador(a->pagoNumero) +
                           ". Para anularlo, primero anule ese pago.");
    if (recortar(motivo).empty()) throw ErrorNegocio("Escriba el motivo de la anulación.");
    exigirCajaAbierta(CAJA_OPERACIONES, hoy, "anular el anticipo");

    db::Transaccion tx(c_);
    c_.preparar("UPDATE AnticiposTrabajadores SET Anulado = 1, FechaAnulacion = ?, MotivoAnulacion = ? WHERE Id = ?")
        .pFecha(hoy)
        .pTexto(limitarTexto(recortar(motivo)))
        .pEntero(id)
        .ejecutar();
    insertarMovimiento(CAJA_OPERACIONES, 0, hoy, TipoMovimiento::Ingreso, "ANULACION",
                       "Anulación del anticipo " + num + " de " + a->trabajadorNombre, "Anticipo " + num, a->monto);
    anotar("Trabajadores", "Anuló el anticipo " + num + " de " + a->trabajadorNombre,
           formatoLempiras(a->monto) + " regresaron a la caja. Motivo: " + recortar(motivo));
    tx.confirmar();
}

// ================================================================ Pagos
long Repositorio::registrarPagoTrabajador(PagoTrabajador& p, const std::vector<long>& anticipoIds) {
    const auto t = trabajadorPorId(p.trabajadorId);
    if (!t) throw ErrorNegocio("Seleccione el trabajador.");
    if (!t->activo) throw ErrorNegocio(t->nombre + " está desactivado. Actívelo para pagarle.");
    if (p.modalidad != PAGO_POR_DIA && p.modalidad != PAGO_POR_HORA) throw ErrorNegocio("Elija si se paga por día o por hora.");
    if (!p.fecha.valida()) throw ErrorNegocio("La fecha no es válida.");
    if (p.fecha > Fecha::hoy()) throw ErrorNegocio("El pago no puede tener fecha futura.");
    if (p.desde && p.hasta && *p.hasta < *p.desde) throw ErrorNegocio("El período trabajado termina antes de empezar.");
    p.cantidad = redondear(p.cantidad, 2);
    if (p.cantidad <= 0)
        throw ErrorNegocio(p.modalidad == PAGO_POR_HORA ? "Escriba las horas trabajadas." : "Escriba los días trabajados.");
    if (p.tarifa <= 0) p.tarifa = t->tarifa(p.modalidad);
    if (p.tarifa <= 0)
        throw ErrorNegocio(t->nombre + " no tiene tarifa " + (p.modalidad == PAGO_POR_HORA ? "por hora" : "por día") +
                           ". Escríbala en el pago o en los datos del trabajador.");
    p.bruto = calcularPagoTrabajador(p.cantidad, p.tarifa);

    // Anticipos a descontar: deben ser de este trabajador y estar pendientes (así nunca se descuentan dos veces).
    std::vector<long> ids = anticipoIds;
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::vector<AnticipoTrabajador> descontar;
    p.anticipos = 0;
    for (long id : ids) {
        const auto a = anticipoPorId(id);
        if (!a || a->trabajadorId != p.trabajadorId) throw ErrorNegocio("Uno de los anticipos elegidos no es de este trabajador.");
        if (!a->pendiente())
            throw ErrorNegocio("El anticipo " + numeroAnticipoTrabajador(a->numero) +
                               (a->anulado ? " está anulado." : " ya se descontó en otro pago."));
        p.anticipos += a->monto;
        descontar.push_back(*a);
    }
    p.neto = p.bruto - p.anticipos;
    if (p.neto < 0)
        throw ErrorNegocio("Los anticipos elegidos (" + formatoLempiras(p.anticipos) + ") son más que lo ganado (" +
                           formatoLempiras(p.bruto) + "). Quite alguno para que el pago no quede en negativo.");
    exigirCajaAbierta(CAJA_OPERACIONES, p.fecha, "registrar el pago");
    if (p.neto > 0) exigirSaldo(CAJA_OPERACIONES, p.fecha, p.neto, "hacer ese pago");

    db::Transaccion tx(c_);
    {
        auto s = c_.preparar("SELECT MAX(Numero) FROM PagosTrabajadores");
        s.ejecutar();
        p.numero = (s.siguiente() && !s.esNulo(1) ? s.entero(1) : 0) + 1;
    }
    p.observaciones = limitarTexto(recortar(p.observaciones));
    p.hora = horaActual();
    p.anulado = false;
    p.trabajadorNombre = t->nombre;
    p.trabajadorIdentidad = t->identidad;
    p.trabajadorCargo = t->cargo;
    p.usuario = usuario_;
    c_.preparar(
          "INSERT INTO PagosTrabajadores (Numero, TrabajadorId, Fecha, HoraRegistro, Modalidad, Desde, Hasta, Cantidad, "
          "Tarifa, Bruto, Anticipos, Neto, Observaciones, Anulado, Usuario) "
          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?)")
        .pEntero(p.numero)
        .pEntero(p.trabajadorId)
        .pFecha(p.fecha)
        .pTexto(p.hora)
        .pEntero(p.modalidad)
        .pFechaOpc(p.desde)
        .pFechaOpc(p.hasta)
        .pDecimal(p.cantidad)
        .pDinero(p.tarifa)
        .pDinero(p.bruto)
        .pDinero(p.anticipos)
        .pDinero(p.neto)
        .pTexto(p.observaciones)
        .pTexto(usuario_)
        .ejecutar();
    p.id = ultimoId();
    for (const auto& a : descontar)
        c_.preparar("UPDATE AnticiposTrabajadores SET PagoId = ? WHERE Id = ? AND PagoId IS NULL AND Anulado = 0")
            .pEntero(p.id)
            .pEntero(a.id)
            .ejecutar();
    const std::string num = numeroPagoTrabajador(p.numero);
    if (p.neto > 0)
        insertarMovimiento(CAJA_OPERACIONES, 0, p.fecha, TipoMovimiento::Egreso, "PAGO_TRABAJADOR",
                           "Pago a " + t->nombre + ": " + textoCantidad(p.cantidad, p.modalidad) + " x " +
                               formatoLempiras(p.tarifa) +
                               (p.anticipos > 0 ? " - anticipos " + formatoLempiras(p.anticipos) : std::string()),
                           "Pago " + num, p.neto);
    anotar("Trabajadores", "Pagó " + num + " a " + t->nombre,
           textoCantidad(p.cantidad, p.modalidad) + " x " + formatoLempiras(p.tarifa) + " = " + formatoLempiras(p.bruto) +
               ". Anticipos: " + formatoLempiras(p.anticipos) + ". Entregado: " + formatoLempiras(p.neto) + ".");
    tx.confirmar();
    return p.id;
}

std::optional<PagoTrabajador> Repositorio::pagoTrabajadorPorId(long id) {
    auto s = c_.preparar(std::string(SELECT_PAGO) + " WHERE p.Id = ?");
    s.pEntero(id).ejecutar();
    if (!s.siguiente()) return std::nullopt;
    return leerPago(s);
}

std::vector<PagoTrabajador> Repositorio::pagosTrabajadores(const Fecha& desde, const Fecha& hasta, long trabajadorId) {
    std::string sql = std::string(SELECT_PAGO) + " WHERE p.Fecha >= ? AND p.Fecha <= ?";
    if (trabajadorId > 0) sql += " AND p.TrabajadorId = ?";
    sql += " ORDER BY p.Fecha, p.Numero";
    auto s = c_.preparar(sql);
    s.pFecha(desde).pFecha(hasta);
    if (trabajadorId > 0) s.pEntero(trabajadorId);
    s.ejecutar();
    std::vector<PagoTrabajador> r;
    while (s.siguiente()) r.push_back(leerPago(s));
    return r;
}

void Repositorio::anularPagoTrabajador(long id, const std::string& motivo, const Fecha& hoy) {
    const auto p = pagoTrabajadorPorId(id);
    if (!p) throw ErrorNegocio("El pago no existe.");
    const std::string num = numeroPagoTrabajador(p->numero);
    if (p->anulado) throw ErrorNegocio("El pago " + num + " ya está anulado.");
    if (recortar(motivo).empty()) throw ErrorNegocio("Escriba el motivo de la anulación.");
    exigirCajaAbierta(CAJA_OPERACIONES, hoy, "anular el pago");

    db::Transaccion tx(c_);
    c_.preparar("UPDATE PagosTrabajadores SET Anulado = 1, FechaAnulacion = ?, MotivoAnulacion = ? WHERE Id = ?")
        .pFecha(hoy)
        .pTexto(limitarTexto(recortar(motivo)))
        .pEntero(id)
        .ejecutar();
    // Los anticipos descontados vuelven a quedar pendientes.
    c_.preparar("UPDATE AnticiposTrabajadores SET PagoId = NULL WHERE PagoId = ?").pEntero(id).ejecutar();
    if (p->neto > 0)
        insertarMovimiento(CAJA_OPERACIONES, 0, hoy, TipoMovimiento::Ingreso, "ANULACION",
                           "Anulación del pago " + num + " a " + p->trabajadorNombre, "Pago " + num, p->neto);
    anotar("Trabajadores", "Anuló el pago " + num + " de " + p->trabajadorNombre,
           formatoLempiras(p->neto) + " regresaron a la caja" +
               (p->anticipos > 0 ? "; los anticipos descontados vuelven a quedar pendientes" : std::string()) +
               ". Motivo: " + recortar(motivo));
    tx.confirmar();
}

ResumenTrabajador Repositorio::resumenTrabajador(long trabajadorId) {
    ResumenTrabajador r;
    {
        std::string sql = "SELECT COUNT(*), SUM(Bruto), SUM(Neto) FROM PagosTrabajadores WHERE Anulado = 0";
        if (trabajadorId > 0) sql += " AND TrabajadorId = ?";
        auto s = c_.preparar(sql);
        if (trabajadorId > 0) s.pEntero(trabajadorId);
        s.ejecutar();
        if (s.siguiente()) {
            r.pagos = static_cast<int>(s.entero(1));
            r.bruto = s.esNulo(2) ? 0 : s.dinero(2);
            r.pagado = s.esNulo(3) ? 0 : s.dinero(3);
        }
    }
    for (const auto& a : anticipos(trabajadorId, false)) {
        if (a.anulado) continue;
        r.anticiposEntregados += a.monto;
        if (a.pagoId)
            r.anticiposDescontados += a.monto;
        else
            r.anticiposPendientes += a.monto;
    }
    return r;
}

}  // namespace bu
