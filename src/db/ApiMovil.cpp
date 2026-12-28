#include "db/ApiMovil.h"

#include <cmath>

#include "core/Identificacion.h"
#include "core/Texto.h"

namespace bu {

namespace {

using Reloj = std::chrono::steady_clock;
constexpr auto DURACION_SESION = std::chrono::hours(12);  // sin usar el teléfono, hay que volver a ingresar
constexpr int MAX_FALLOS = 5;
constexpr auto BLOQUEO = std::chrono::minutes(2);
constexpr size_t MAX_HECHOS = 300;

// Número del cuerpo: acepta número o texto ("1,250.5"). nullopt si falta o no es válido.
std::optional<double> numero(const Json& j, const std::string& clave) {
    if (!j.tiene(clave)) return std::nullopt;
    const Json& v = j[clave];
    if (v.tipo() == Json::Tipo::Numero) return std::isfinite(v.numero()) ? std::optional<double>(v.numero()) : std::nullopt;
    if (v.tipo() == Json::Tipo::Texto) {
        std::string t;
        for (char c : v.texto())
            if (c != ',' && c != ' ') t += c;
        if (t.empty()) return std::nullopt;
        try {
            size_t usado = 0;
            const double d = std::stod(t, &usado);
            if (usado == t.size() && std::isfinite(d)) return d;
        } catch (...) {
        }
    }
    return std::nullopt;
}

bool vacioEn(const Json& j, const std::string& clave) {
    if (!j.tiene(clave) || j[clave].esNulo()) return true;
    return j[clave].tipo() == Json::Tipo::Texto && recortar(j[clave].texto()).empty();
}

Json jsonCliente(const Cliente& c) {
    Json o = Json::objeto();
    o["id"] = c.id;
    o["nombre"] = c.nombre;
    o["dni"] = c.dni;
    o["telefono"] = c.telefono;
    return o;
}

}  // namespace

ResultadoMovil ApiMovil::error(int estado, const std::string& mensaje) {
    ResultadoMovil r;
    r.estado = estado;
    r.cuerpo["error"] = mensaje;
    return r;
}

void ApiMovil::vencerSesiones() {
    for (auto& s : sesiones_) s.second.ultimo = Reloj::now() - DURACION_SESION - std::chrono::minutes(1);
}

const ApiMovil::Sesion* ApiMovil::sesion(const PeticionWeb& p) {
    const std::string ficha = p.encabezado("x-ficha");
    const auto it = sesiones_.find(ficha);
    if (ficha.empty() || it == sesiones_.end()) return nullptr;
    if (Reloj::now() - it->second.ultimo > DURACION_SESION) {
        sesiones_.erase(it);
        return nullptr;
    }
    // El usuario pudo ser desactivado en la computadora.
    const auto u = r_->usuarioPorId(it->second.usuarioId);
    if (!u || !u->activo) {
        sesiones_.erase(it);
        return nullptr;
    }
    it->second.ultimo = Reloj::now();
    return &it->second;
}

ResultadoMovil ApiMovil::atender(const PeticionWeb& p) {
    Json j = Json::objeto();
    if (p.metodo == "POST") {
        try {
            j = p.cuerpo.empty() ? Json::objeto() : Json::parsear(p.cuerpo);
        } catch (...) {
            return error(400, "Los datos enviados no son válidos.");
        }
        if (!j.esObjeto()) return error(400, "Los datos enviados no son válidos.");
    }
    try {
        if (p.ruta == "/api/ingresar" && p.metodo == "POST") return ingresar(p, j);
        const Sesion* s = sesion(p);
        if (!s) return error(401, "Ingrese con su usuario y contraseña del programa.");
        const Sesion copia = *s;
        if (p.ruta == "/api/salir" && p.metodo == "POST") {
            sesiones_.erase(p.encabezado("x-ficha"));
            ResultadoMovil r;
            r.cuerpo["ok"] = true;
            return r;
        }
        if (p.ruta == "/api/estado" && p.metodo == "GET") return estado();
        if (p.ruta == "/api/clientes" && p.metodo == "GET") {
            const auto it = p.consulta.find("q");
            return buscarClientes(it == p.consulta.end() ? std::string() : it->second);
        }
        if (p.ruta == "/api/calcular" && p.metodo == "POST") return calcular(j);
        const bool escribe = p.metodo == "POST" && (p.ruta == "/api/clientes" || p.ruta == "/api/comprobante" ||
                                                     p.ruta == "/api/deposito");
        if (escribe && soloConsulta_)
            return error(409, "La computadora está en SOLO CONSULTA y no puede guardar nada" +
                                  (motivoConsulta_.empty() ? std::string(".") : ": " + motivoConsulta_));
        // Lo que se guarda queda a nombre del usuario del teléfono.
        const std::string anterior = r_->usuarioActual();
        struct Restaurar {
            Repositorio& r;
            std::string u;
            ~Restaurar() { r.usarUsuario(u); }
        } restaurar{*r_, anterior};
        r_->usarUsuario(copia.usuario);
        ResultadoMovil r;
        if (p.ruta == "/api/clientes" && p.metodo == "POST")
            r = nuevoCliente(j);
        else if (p.ruta == "/api/comprobante" && p.metodo == "POST")
            r = comprobante(j, copia);
        else if (p.ruta == "/api/deposito" && p.metodo == "POST")
            r = deposito(j, copia);
        else if (p.ruta == "/api/reimprimir" && p.metodo == "POST")
            r = reimprimir(j);
        else
            return error(404, "No existe esa opción.");
        r.usuario = copia.nombre.empty() ? copia.usuario : copia.nombre;
        return r;
    } catch (const SaldoInsuficiente& e) {
        return error(409, std::string(e.what()) +
                              "\n\nPida que registren una entrada de dinero en la caja (en la computadora) o deje "
                              "parte como saldo pendiente.");
    } catch (const ErrorNegocio& e) {
        return error(400, e.what());
    } catch (const std::exception& e) {
        return error(500, std::string("No se pudo completar en la computadora: ") + e.what());
    }
}

ResultadoMovil ApiMovil::ingresar(const PeticionWeb& p, const Json& j) {
    Intentos& in = intentos_[p.ip];
    const auto ahora = Reloj::now();
    if (in.bloqueadoHasta > ahora)
        return error(429, "Demasiados intentos con datos equivocados. Espere dos minutos y vuelva a intentar.");
    const std::string usuario = recortar(j["usuario"].texto());
    const std::string contrasena = j["contrasena"].texto();
    if (usuario.empty() || contrasena.empty()) return error(400, "Escriba su usuario y su contraseña.");
    const auto u = r_->autenticar(usuario, contrasena);
    if (!u) {
        if (++in.fallos >= MAX_FALLOS) {
            in.fallos = 0;
            in.bloqueadoHasta = ahora + BLOQUEO;
        }
        r_->anotarComo(usuario, "Teléfono", "Intento fallido de ingresar desde un teléfono", "Equipo " + p.ip);
        return error(401, "Usuario o contraseña incorrectos.");
    }
    intentos_.erase(p.ip);
    Sesion s;
    s.usuarioId = u->id;
    s.usuario = u->usuario;
    s.nombre = u->nombre;
    s.ip = p.ip;
    s.ultimo = ahora;
    const std::string ficha = fichaAleatoria();
    sesiones_[ficha] = s;
    r_->anotarComo(u->usuario, "Teléfono", "Ingresó desde un teléfono", "Equipo " + p.ip);
    ResultadoMovil r;
    r.cuerpo["ficha"] = ficha;
    r.cuerpo["usuario"] = u->usuario;
    r.cuerpo["nombre"] = u->nombre.empty() ? u->usuario : u->nombre;
    r.cuerpo["empresa"] = r_->empresa().nombre;
    return r;
}

PreciosDia ApiMovil::precios() {
    PreciosDia p = r_->preciosDelDia(Fecha::hoy());
    if (p.vacio()) p = r_->ultimosPrecios(Fecha::hoy());
    return p;
}

double ApiMovil::pesoSaco() {
    const auto t = r_->config("PesoSaco", "1");
    try {
        const double d = std::stod(t);
        return d >= 0 ? d : PESO_SACO_PREDETERMINADO;
    } catch (...) {
        return PESO_SACO_PREDETERMINADO;
    }
}

ResultadoMovil ApiMovil::estado() {
    ResultadoMovil r;
    const Fecha hoy = Fecha::hoy();
    const PreciosDia p = precios();
    r.cuerpo["empresa"] = r_->empresa().nombre;
    r.cuerpo["fecha"] = hoy.texto();
    r.cuerpo["preciosDe"] = p.vacio() ? std::string() : p.fecha.texto();
    r.cuerpo["preciosHoy"] = !p.vacio() && p.fecha == hoy;
    r.cuerpo["pesoSaco"] = pesoSaco();
    r.cuerpo["soloConsulta"] = soloConsulta_;
    // Dinero en la caja de compra de café (para avisar antes de pagar más de lo que hay).
    const Centavos caja = r_->resumenCaja(hoy, CAJA_CAFE).esperado;
    r.cuerpo["caja"] = static_cast<long long>(caja);
    r.cuerpo["cajaTexto"] = formatoLempiras(caja);
    Json tipos = Json::lista();
    for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) {
        Json o = Json::objeto();
        o["tipo"] = t;
        o["nombre"] = nombreTipoCafe(t);
        o["pergamino"] = usaQuintales(t);
        o["unidad"] = abrevUnidad(t);
        o["nombreUnidad"] = nombreUnidad(t);
        o["precio"] = p.tiene(t) ? redondear(precioEnUnidad(t, p.precioLibra[t]), 2) : 0.0;
        o["descuento"] = llevaDescuento(t) ? r_->descuentoPredeterminado(t) : 0.0;
        tipos.agregar(o);
    }
    r.cuerpo["tipos"] = tipos;
    r.cuerpo["siguienteUva"] = numeroFactura(CATEGORIA_UVA, r_->siguienteNumeroFactura(CATEGORIA_UVA));
    r.cuerpo["siguientePergamino"] = numeroFactura(CATEGORIA_PERGAMINO, r_->siguienteNumeroFactura(CATEGORIA_PERGAMINO));
    Deposito d;
    d.numero = r_->siguienteNumeroDeposito();
    r.cuerpo["siguienteDeposito"] = d.numeroTexto();
    return r;
}

ResultadoMovil ApiMovil::buscarClientes(const std::string& q) {
    ResultadoMovil r;
    Json lista = Json::lista();
    const std::string filtro = recortar(q);
    const std::string digitos = soloDigitos(filtro);
    const bool porDni = !digitos.empty() && !tieneLetras(filtro);
    if (filtro.size() >= 2) {
        size_t n = 0;
        for (const auto& c : r_->clientes()) {
            if (c.tipo == CLIENTE_COMPRADOR) continue;
            const bool coincide = porDni ? (!digitos.empty() && soloDigitos(c.dni).find(digitos) != std::string::npos)
                                         : coincideBusqueda(c.nombre, filtro);
            if (!coincide) continue;
            lista.agregar(jsonCliente(c));
            if (++n >= 25) break;
        }
    }
    r.cuerpo["clientes"] = lista;
    return r;
}

ResultadoMovil ApiMovil::nuevoCliente(const Json& j) {
    const std::string nombre = recortar(j["nombre"].texto());
    const std::string dni = recortar(j["dni"].texto());
    if (nombre.empty() || !tieneLetras(nombre)) return error(400, "Escriba el nombre completo del productor.");
    if (dni.empty()) return error(400, "Escriba el DNI (13 números) o el RTN (14 números) del productor.");
    const auto v = validarIdentificacion(dni, Fecha::hoy().anio);
    if (!v.valido) return error(400, v.error);
    const bool existia = r_->clientePorDni(v.formateado).has_value();
    const Cliente c = r_->obtenerORegistrarCliente(v.formateado, nombre, recortar(j["telefono"].texto()), CLIENTE_PRODUCTOR);
    ResultadoMovil r;
    r.cuerpo["cliente"] = jsonCliente(c);
    r.cuerpo["existia"] = existia;
    if (!existia) r.aviso = "Registró al productor " + c.nombre + " (" + c.dni + ")";
    return r;
}

std::string ApiMovil::armarLinea(const Json& j, LineaFactura& l) {
    const long long tipo = j["tipo"].entero(0);
    if (tipo < 1 || tipo > NUM_TIPOS_CAFE) return "Elija el tipo de café.";
    l.tipoCafe = static_cast<int>(tipo);
    const auto bruto = numero(j, "bruto");
    if (!bruto || *bruto <= 0) return "Escriba el peso bruto en libras.";
    double sacos = 0;
    if (!vacioEn(j, "sacos")) {
        const auto s = numero(j, "sacos");
        if (!s || *s < 0 || *s != std::floor(*s) || *s > 100000) return "Los sacos deben ser un número entero (o déjelos vacíos).";
        sacos = *s;
    }
    l.sacos = static_cast<int>(sacos);
    double tara = redondear(sacos * pesoSaco(), 2);
    if (!vacioEn(j, "tara")) {
        const auto t = numero(j, "tara");
        if (!t || *t < 0) return "La tara debe ser un número de libras (o déjela vacía).";
        tara = *t;
    }
    l.tara = redondear(tara, 2);
    const double brutoLb = redondear(*bruto, 2);
    if (l.tara >= brutoLb)
        return "La tara (" + textoLibras(l.tara) + ") no puede ser igual o mayor que el peso bruto (" + textoLibras(brutoLb) + ").";
    l.libras = redondear(brutoLb - l.tara, 2);
    l.descuento = 0;
    if (llevaDescuento(l.tipoCafe)) {
        l.descuento = r_->descuentoPredeterminado(l.tipoCafe);
        if (!vacioEn(j, "descuento")) {
            const auto d = numero(j, "descuento");
            if (!d || *d < 0 || *d >= 100) return "El descuento debe ser un porcentaje de 0 a 99.99 (por ejemplo 52 o 45).";
            l.descuento = *d;
        }
        l.descuento = redondear(l.descuento, 2);
    }
    double precioUnidad = 0;
    if (!vacioEn(j, "precio")) {
        const auto p = numero(j, "precio");
        if (!p || *p <= 0) return std::string("El precio por ") + nombreUnidad(l.tipoCafe) + " no es válido.";
        precioUnidad = *p;
    } else {
        const PreciosDia p = precios();
        if (!p.tiene(l.tipoCafe))
            return std::string("No hay precio registrado para el ") + nombreTipoCafe(l.tipoCafe) + ". Escriba el precio por " +
                   nombreUnidad(l.tipoCafe) + ".";
        precioUnidad = precioEnUnidad(l.tipoCafe, p.precioLibra[l.tipoCafe]);
    }
    l.precioLibra = redondear(precioPorLibra(l.tipoCafe, precioUnidad), 4);
    if (l.precioLibra <= 0) return "El precio es demasiado pequeño.";
    l.subtotal = calcularSubtotal(l.librasPagadas(), l.precioLibra);
    return std::string();
}

ResultadoMovil ApiMovil::calcular(const Json& j) {
    LineaFactura l;
    const std::string e = armarLinea(j, l);
    if (!e.empty()) return error(400, e);
    ResultadoMovil r;
    r.cuerpo["tara"] = l.tara;
    r.cuerpo["neto"] = l.libras;
    r.cuerpo["netoTexto"] = textoLibras(l.libras);
    r.cuerpo["descuento"] = l.descuento;
    r.cuerpo["pagar"] = l.librasPagadas();
    r.cuerpo["pagarTexto"] = textoPeso(l.tipoCafe, l.librasPagadas());
    r.cuerpo["precioTexto"] = textoPrecio(l.tipoCafe, l.precioLibra);
    r.cuerpo["subtotal"] = static_cast<long long>(l.subtotal);
    r.cuerpo["subtotalTexto"] = formatoLempiras(l.subtotal);
    return r;
}

ResultadoMovil ApiMovil::comprobante(const Json& j, const Sesion& s) {
    const std::string clave = j["clave"].texto();
    if (!clave.empty() && hechos_.count(clave)) {
        ResultadoMovil r;
        r.cuerpo = hechos_[clave];
        r.cuerpo["repetido"] = true;
        return r;
    }
    Factura f;
    f.clienteId = static_cast<long>(j["clienteId"].entero(0));
    if (f.clienteId <= 0 || !r_->clientePorId(f.clienteId)) return error(400, "Busque y elija el productor.");
    const Json& lineas = j["lineas"];
    if (!lineas.esLista() || lineas.tamano() == 0) return error(400, "Agregue al menos una pesada de café.");
    if (lineas.tamano() > static_cast<size_t>(MAX_LINEAS_FACTURA))
        return error(400, "Un comprobante admite como máximo " + std::to_string(MAX_LINEAS_FACTURA) + " pesadas.");
    for (size_t i = 0; i < lineas.tamano(); ++i) {
        LineaFactura l;
        const std::string e = armarLinea(lineas[i], l);
        if (!e.empty()) return error(400, "Pesada " + std::to_string(i + 1) + ": " + e);
        f.lineas.push_back(l);
    }
    f.fecha = Fecha::hoy();
    recalcularFactura(f);
    if (vacioEn(j, "pagado")) {
        f.pagado = f.total;
    } else {
        const auto p = numero(j, "pagado");
        if (!p || *p < 0) return error(400, "El monto pagado no es válido.");
        f.pagado = static_cast<Centavos>(std::llround(*p * 100.0));
    }
    if (!vacioEn(j, "vence")) {
        const auto v = Fecha::desdeIso(j["vence"].texto());
        if (!v || !v->valida()) return error(400, "La fecha de pago del saldo no es válida.");
        f.vencimientoSaldo = *v;
    }
    f.observaciones = limitarTexto(recortar(j["observaciones"].texto()));
    r_->registrarFactura(f);
    const auto c = r_->clientePorId(f.clienteId);
    ResultadoMovil r;
    r.facturaId = f.id;
    r.cuerpo["id"] = f.id;
    r.cuerpo["numero"] = f.numeroTexto();
    r.cuerpo["productor"] = c ? c->nombre : std::string();
    r.cuerpo["total"] = formatoLempiras(f.total);
    r.cuerpo["pagado"] = formatoLempiras(f.pagado);
    r.cuerpo["saldo"] = formatoLempiras(f.saldo);
    r.cuerpo["haySaldo"] = f.saldo > 0;
    const Centavos caja = r_->resumenCaja(f.fecha, CAJA_CAFE).esperado;
    if (f.pagado > 0 && caja < 0) {
        r.cuerpo["avisoCaja"] = "La caja de compra de café quedó en negativo (" + formatoLempiras(caja) + ")" +
                                ". Registre en la computadora la entrada del dinero que se usó.";
    }
    r.aviso = "Comprobante " + f.numeroTexto() + " de " + (c ? c->nombre : std::string()) + " por " +
              formatoLempiras(f.total) + " (desde el teléfono de " + (s.nombre.empty() ? s.usuario : s.nombre) + ")" +
              (caja < 0 && f.pagado > 0 ? ". ¡La caja quedó en negativo!" : "");
    if (!clave.empty()) {
        hechos_[clave] = r.cuerpo;
        ordenHechos_.push_back(clave);
        if (ordenHechos_.size() > MAX_HECHOS) {
            hechos_.erase(ordenHechos_.front());
            ordenHechos_.pop_front();
        }
    }
    return r;
}

ResultadoMovil ApiMovil::deposito(const Json& j, const Sesion& s) {
    const std::string clave = j["clave"].texto();
    if (!clave.empty() && hechos_.count(clave)) {
        ResultadoMovil r;
        r.cuerpo = hechos_[clave];
        r.cuerpo["repetido"] = true;
        return r;
    }
    Deposito d;
    d.clienteId = static_cast<long>(j["clienteId"].entero(0));
    const auto c = d.clienteId > 0 ? r_->clientePorId(d.clienteId) : std::nullopt;
    if (!c) return error(400, "Busque y elija el productor.");
    // Se usan las mismas reglas de peso que en la compra (sin precio ni descuento).
    Json linea = j;
    linea["precio"] = 1.0;
    linea["descuento"] = 0.0;
    LineaFactura l;
    const std::string e = armarLinea(linea, l);
    if (!e.empty()) return error(400, e);
    d.fecha = Fecha::hoy();
    d.tipoCafe = l.tipoCafe;
    d.sacos = l.sacos;
    d.tara = l.tara;
    d.libras = l.libras;
    d.observaciones = limitarTexto(recortar(j["observaciones"].texto()));
    r_->registrarDeposito(d);
    ResultadoMovil r;
    r.depositoId = d.id;
    r.cuerpo["id"] = d.id;
    r.cuerpo["numero"] = d.numeroTexto();
    r.cuerpo["productor"] = c->nombre;
    r.cuerpo["peso"] = textoPeso(d.tipoCafe, d.libras);
    r.cuerpo["tipo"] = nombreTipoCafe(d.tipoCafe);
    r.aviso = "Depósito " + d.numeroTexto() + " de " + c->nombre + ": " + nombreTipoCafe(d.tipoCafe) + " " +
              textoPeso(d.tipoCafe, d.libras) + " (desde el teléfono de " + (s.nombre.empty() ? s.usuario : s.nombre) + ")";
    if (!clave.empty()) {
        hechos_[clave] = r.cuerpo;
        ordenHechos_.push_back(clave);
        if (ordenHechos_.size() > MAX_HECHOS) {
            hechos_.erase(ordenHechos_.front());
            ordenHechos_.pop_front();
        }
    }
    return r;
}

ResultadoMovil ApiMovil::reimprimir(const Json& j) {
    const std::string tipo = j["tipo"].texto();
    const long id = static_cast<long>(j["id"].entero(0));
    ResultadoMovil r;
    r.reimpresion = true;
    if (tipo == "comprobante") {
        if (id <= 0) return error(400, "Falta el comprobante.");
        r.facturaId = id;
    } else if (tipo == "deposito") {
        if (id <= 0 || !r_->depositoPorId(id)) return error(400, "No se encontró ese depósito.");
        r.depositoId = id;
    } else {
        return error(400, "No se sabe qué imprimir.");
    }
    r.cuerpo["ok"] = true;
    return r;
}

}  // namespace bu
