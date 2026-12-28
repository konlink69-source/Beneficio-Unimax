#include <algorithm>
// Pruebas automáticas del núcleo (cálculos) y del repositorio (base de datos).
// En Linux usan SQLite por ODBC; en Windows usan un archivo de Access temporal,
// así que también sirven para comprobar que el controlador de Access funciona.
//
//   pruebas                      -> ejecuta todo
//   pruebas --nombres            -> imprime los nombres de celda que usa cada plantilla
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <set>
#include <string>

#include "core/Documentos.h"
#include "core/Grafico.h"
#include "core/Seguridad.h"
#include "core/Json.h"
#include "core/Sincronizacion.h"
#include "core/Panel.h"
#include "core/Identificacion.h"
#include "core/NumeroLetras.h"
#include "core/Texto.h"
#include "db/ApiMovil.h"
#include "db/Repositorio.h"
#include "core/ServidorWeb.h"

#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace bu;

static int g_total = 0;
static int g_fallos = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        ++g_total;                                                                 \
        if (!(cond)) {                                                             \
            ++g_fallos;                                                            \
            std::cout << "FALLA " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
        }                                                                          \
    } while (0)

#define CHECK_EQ(a, b)                                                                                    \
    do {                                                                                                  \
        ++g_total;                                                                                        \
        const auto _a = (a);                                                                              \
        const auto _b = (b);                                                                              \
        if (!(_a == _b)) {                                                                                \
            ++g_fallos;                                                                                   \
            std::cout << "FALLA " << __FILE__ << ":" << __LINE__ << ": " #a " == " #b "\n   obtenido: [" \
                      << _a << "]\n   esperado: [" << _b << "]\n";                                         \
        }                                                                                                 \
    } while (0)

#define CHECK_ERROR_NEGOCIO(expr)                                                                       \
    do {                                                                                                \
        ++g_total;                                                                                      \
        bool _lanzo = false;                                                                            \
        try {                                                                                           \
            expr;                                                                                       \
        } catch (const ErrorNegocio&) {                                                                 \
            _lanzo = true;                                                                              \
        }                                                                                               \
        if (!_lanzo) {                                                                                  \
            ++g_fallos;                                                                                 \
            std::cout << "FALLA " << __FILE__ << ":" << __LINE__ << ": se esperaba ErrorNegocio en " #expr "\n"; \
        }                                                                                               \
    } while (0)

// ====================================================================== Núcleo
static void pruebasFecha() {
    CHECK_EQ(Fecha(1970, 1, 1).numeroDia(), 0L);
    CHECK_EQ(Fecha::desdeNumeroDia(Fecha(2026, 11, 21).numeroDia()).iso(), std::string("2026-11-21"));
    CHECK(Fecha(2024, 2, 29).valida());
    CHECK(!Fecha(2023, 2, 29).valida());
    CHECK(!Fecha(2026, 13, 1).valida());
    CHECK_EQ(Fecha(2026, 12, 31).sumarDias(1).iso(), std::string("2027-01-01"));
    CHECK_EQ(Fecha(2024, 3, 1).sumarDias(-1).iso(), std::string("2024-02-29"));
    CHECK_EQ(Fecha(2026, 11, 21).diasHasta(Fecha(2026, 12, 1)), 10);
    CHECK_EQ(Fecha(2026, 11, 21).fechaOle(), 46347.0);
    CHECK_EQ(Fecha(2026, 11, 5).texto(), std::string("05/11/2026"));
    CHECK(Fecha::desdeIso("2026-11-21 00:00:00.000").value() == Fecha(2026, 11, 21));
    CHECK(Fecha::desdeTexto("21/11/2026").value() == Fecha(2026, 11, 21));
    CHECK(!Fecha::desdeIso("hola").has_value());
    CHECK(Fecha(2026, 1, 2) < Fecha(2026, 2, 1));
}

static void pruebasUnidades() {
    // Pergamino en quintales, uva en libras.
    CHECK(usaQuintales(CAFE_SECO) && usaQuintales(CAFE_HUMEDO) && !usaQuintales(CAFE_UVA));
    CHECK_EQ(textoPeso(CAFE_SECO, 272.25), std::string("2.7225 qq"));
    CHECK_EQ(textoPeso(CAFE_SECO, 500), std::string("5.00 qq"));
    CHECK_EQ(textoPeso(CAFE_HUMEDO, 1250.5), std::string("12.505 qq"));
    CHECK_EQ(textoPeso(CAFE_UVA, 1250.5), std::string("1,250.50 lb"));
    // El peso de la báscula va siempre en libras (también el pergamino): 500 lb de pergamino seco
    // con 5 lb de tara y 45 % de descuento = 272.25 lb, redondeado a 2.72 qq (272 lb) a pagar.
    CHECK_EQ(textoLibras(500), std::string("500.00 lb"));
    CHECK_EQ(numeroLibras(495), std::string("495.00"));
    {
        LineaFactura l;
        l.tipoCafe = CAFE_SECO;
        l.tara = 5;
        l.libras = 500 - l.tara;
        l.descuento = 45;
        CHECK_EQ(textoLibras(l.bruto()), std::string("500.00 lb"));
        CHECK_EQ(l.librasPagadas(), 272.0);
        CHECK_EQ(textoPeso(l.tipoCafe, l.librasPagadas()), std::string("2.72 qq"));
        l.tipoCafe = CAFE_UVA;  // la uva no se redondea
        l.descuento = 0;
        l.libras = 272.25;
        CHECK_EQ(l.librasPagadas(), 272.25);
    }
    CHECK_EQ(textoPrecio(CAFE_SECO, 45), std::string("L 4,500.00 / qq"));
    CHECK_EQ(textoPrecio(CAFE_UVA, 8.5), std::string("L 8.50 / lb"));
    CHECK_EQ(precioPorLibra(CAFE_SECO, 4512.37), 45.1237);
    CHECK_EQ(precioPorLibra(CAFE_UVA, 8.5), 8.5);
    // Mismo pago escrito en quintales que en libras: 2.7225 qq x L 6,000 = 272.25 lb x L 60.
    CHECK_EQ(calcularSubtotal(aLibras(2.7225, Unidad::Quintales), precioPorLibra(CAFE_SECO, 6000)), 1633500LL);
}

static void pruebasDinero() {
    CHECK_EQ(formatoMonto(123456), std::string("1,234.56"));
    CHECK_EQ(formatoMonto(-5), std::string("-0.05"));
    CHECK_EQ(formatoMonto(0), std::string("0.00"));
    CHECK_EQ(formatoLempiras(100000000), std::string("L 1,000,000.00"));
    CHECK_EQ(formatoLempiras(-150), std::string("-L 1.50"));
    CHECK_EQ(parsearMonto("L 1,234.5").value(), 123450LL);
    CHECK_EQ(parsearMonto("1234.567").value(), 123457LL);
    CHECK_EQ(parsearMonto("-20").value(), -2000LL);
    CHECK_EQ(parsearMonto(".5").value(), 50LL);
    CHECK(!parsearMonto("abc").has_value());
    CHECK(!parsearMonto("").has_value());
    CHECK(!parsearMonto("12.3.4").has_value());
    CHECK_EQ(parsearDecimal("1,250.75").value(), 1250.75);
    CHECK(!parsearDecimal("12a").has_value());
    CHECK_EQ(formatoDecimal(1234.5, 2), std::string("1,234.50"));
    CHECK_EQ(formatoDecimal(-0.001, 2), std::string("0.00"));
    CHECK_EQ(formatoDecimal(1.255, 2), std::string("1.26"));
    CHECK_EQ(formatoDecimal(aQuintales(125.5), 2), std::string("1.26"));
    CHECK_EQ(aLibras(2.5, Unidad::Quintales), 250.0);
    CHECK_EQ(aQuintales(125.0), 1.25);
    // 125.5 lb x L 45.75 = 5741.625 -> 5741.63
    CHECK_EQ(calcularSubtotal(125.5, 45.75), 574163LL);
    CHECK_EQ(calcularSubtotal(100, 8.5), 85000LL);
    // Precio por quintal 4567.50 -> 45.675 por libra; 1 qq = 4567.50
    CHECK_EQ(calcularSubtotal(100, 45.675), 456750LL);
    CHECK_EQ(calcularSubtotal(0.1, 0.1), 1LL);
}

static void pruebasIdentificacion() {
    auto r = validarDni("0801199012345", 2026);
    CHECK(r.valido);
    CHECK_EQ(r.formateado, std::string("0801-1990-12345"));
    CHECK(validarDni("0801-1990-12345", 2026).valido);
    CHECK(!validarDni("0801-1990-1234", 2026).valido);
    CHECK(!validarDni("1901-1990-12345", 2026).valido);
    CHECK(!validarDni("0800-1990-12345", 2026).valido);
    CHECK(!validarDni("0801-2099-12345", 2026).valido);
    CHECK(!validarDni("08A1-1990-12345", 2026).valido);
    auto rtn = validarIdentificacion("08019002267079", 2026);
    CHECK(rtn.valido);
    CHECK(rtn.esRtn);
    CHECK_EQ(rtn.formateado, std::string("0801-9002-267079"));
    CHECK(!validarIdentificacion("123", 2026).valido);
}

static void pruebasNumeroLetras() {
    CHECK_EQ(numeroEnLetras(0), std::string("CERO"));
    CHECK_EQ(numeroEnLetras(21), std::string("VEINTIUNO"));
    CHECK_EQ(numeroEnLetras(100), std::string("CIEN"));
    CHECK_EQ(numeroEnLetras(101), std::string("CIENTO UNO"));
    CHECK_EQ(numeroEnLetras(1000), std::string("MIL"));
    CHECK_EQ(numeroEnLetras(21000), std::string("VEINTIÚN MIL"));
    CHECK_EQ(numeroEnLetras(2531001), std::string("DOS MILLONES QUINIENTOS TREINTA Y UN MIL UNO"));
    CHECK_EQ(montoEnLetras(100), std::string("UN LEMPIRA CON 00/100"));
    CHECK_EQ(montoEnLetras(2100), std::string("VEINTIÚN LEMPIRAS CON 00/100"));
    CHECK_EQ(montoEnLetras(457550), std::string("CUATRO MIL QUINIENTOS SETENTA Y CINCO LEMPIRAS CON 50/100"));
    CHECK_EQ(montoEnLetras(100000000), std::string("UN MILLÓN DE LEMPIRAS CON 00/100"));
    CHECK_EQ(montoEnLetras(5), std::string("CERO LEMPIRAS CON 05/100"));
}

static void pruebasTextoYModelos() {
    CHECK_EQ(normalizarBusqueda("José PEÑA Ú"), std::string("jose pena u"));
    CHECK(coincideBusqueda("0801-1990-12345", "08011990"));
    CHECK(coincideBusqueda("María López", "maria lo"));
    CHECK(!coincideBusqueda("Juan Pérez", "pedro"));
    CHECK(coincideBusqueda("cualquiera", "  "));
    CHECK_EQ(recortar("  hola \n"), std::string("hola"));

    Factura f;
    f.clienteId = 1;
    f.fecha = Fecha(2026, 11, 21);
    f.lineas.push_back({CAFE_SECO, 125.5, 0, 45.75, 0});  // pergamino: se pagan 126 lb (1.26 qq)
    f.lineas.push_back({CAFE_HUMEDO, 300, 40, 8.0, 0});
    f.pagado = 700000;
    recalcularFactura(f);
    CHECK_EQ(f.total, 576450LL + 240000LL);
    CHECK_EQ(f.saldo, 816450LL - 700000LL);
    CHECK_EQ(f.totalLibras, 425.5);
    CHECK(validarFactura(f).empty());
    CHECK_EQ(f.categoria, static_cast<int>(CATEGORIA_PERGAMINO));
    {
        Factura mezcla = f;
        mezcla.lineas.push_back({CAFE_UVA, 10, 0, 8.0, 0});
        recalcularFactura(mezcla);
        CHECK(!validarFactura(mezcla).empty());  // uva y pergamino van aparte
    }
    CHECK_EQ(numeroFactura(CATEGORIA_UVA, 5), std::string("U-000005"));
    CHECK_EQ(inicioCosecha(Fecha(2026, 11, 25)).iso(), std::string("2026-10-01"));
    CHECK_EQ(inicioCosecha(Fecha(2027, 3, 2)).iso(), std::string("2026-10-01"));
    {
        std::vector<FilaCompra> filas(3);
        filas[0].fecha = filas[1].fecha = Fecha(2026, 11, 25);
        filas[2].fecha = Fecha(2026, 11, 24);
        filas[0].numero = 1;
        filas[0].categoria = CATEGORIA_UVA;
        filas[0].linea = {CAFE_UVA, 100, 0, 8, 0};
        filas[1].numero = 1;
        filas[1].categoria = CATEGORIA_PERGAMINO;
        filas[1].linea = {CAFE_SECO, 50, 0, 46, 0};
        filas[2].numero = 2;
        filas[2].linea = {CAFE_HUMEDO, 30, 0, 30, 0};
        const auto dias = resumirPorDia(filas);
        CHECK_EQ(dias.size(), static_cast<size_t>(2));
        CHECK(dias[0].fecha == Fecha(2026, 11, 24));
        CHECK_EQ(dias[1].libras[CAFE_UVA], 100.0);
        CHECK_EQ(dias[1].comprobantesUva, 1);
        CHECK_EQ(dias[1].comprobantesPergamino, 1);
        CHECK_EQ(sumarResumenes(dias).librasPergamino(), 80.0);
    }
    f.pagado = f.total + 1;
    recalcularFactura(f);
    CHECK(!validarFactura(f).empty());

    Deuda d;
    d.monto = d.saldo = 1000;
    const Fecha hoy(2026, 11, 21);
    CHECK_EQ(estadoDeuda(d, hoy), std::string("Pendiente"));
    d.vencimiento = Fecha(2026, 11, 18);
    CHECK_EQ(estadoDeuda(d, hoy), std::string("Vencida hace 3 días"));
    CHECK_EQ(urgenciaDeuda(d, hoy, 3), -1);
    d.vencimiento = hoy;
    CHECK_EQ(estadoDeuda(d, hoy), std::string("Vence hoy"));
    d.vencimiento = Fecha(2026, 11, 23);
    CHECK_EQ(urgenciaDeuda(d, hoy, 3), 1);
    CHECK_EQ(urgenciaDeuda(d, hoy, 1), 2);
    d.saldo = 0;
    CHECK_EQ(estadoDeuda(d, hoy), std::string("Pagada"));

    Empresa e;
    e.rtn = "08019002267079";
    e.telefono = "2222-3333";
    CHECK_EQ(e.lineaDatos(), std::string("RTN 08019002267079  ·  Tel. 2222-3333"));
}

static std::string hexDe(const Sha256& h) { return aHex(h.data(), h.size()); }

static void pruebasSeguridad() {
    CHECK_EQ(hexDe(sha256("", 0)), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK_EQ(hexDe(sha256("abc", 3)), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    const std::string largo = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK_EQ(hexDe(sha256(largo.data(), largo.size())),
             std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    const std::string datos = "what do ya want for nothing?";
    CHECK_EQ(hexDe(hmacSha256({'J', 'e', 'f', 'e'}, datos.data(), datos.size())),
             std::string("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
    // RFC 7914 (PBKDF2-HMAC-SHA256), primeros 32 bytes
    CHECK_EQ(hexDe(pbkdf2Sha256("passwd", {'s', 'a', 'l', 't'}, 1)),
             std::string("55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"));
    CHECK_EQ(hexDe(pbkdf2Sha256("Password", {'N', 'a', 'C', 'l'}, 80000)),
             std::string("4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56"));
    const std::string h = crearHashContrasena("Cafe2026", {9, 8, 7, 6, 5, 4, 3, 2}, 1000);
    CHECK(verificarContrasena("Cafe2026", h));
    CHECK(!verificarContrasena("cafe2026", h));
    CHECK(!verificarContrasena("Cafe2026", "basura"));
    CHECK(!validarContrasenaNueva("abc", "juan").empty());
    CHECK(!validarContrasenaNueva("solotexto", "juan").empty());
    CHECK(!validarContrasenaNueva(CONTRASENA_INICIAL, "admin").empty());
    CHECK(validarContrasenaNueva("Beneficio25", "admin").empty());
    const std::string codigo = codigoRecuperacion({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
    CHECK_EQ(codigo.size(), static_cast<size_t>(14));
    CHECK_EQ(normalizarCodigo(" " + codigo.substr(0, 4) + " " + codigo.substr(5)), normalizarCodigo(codigo));
    CHECK_EQ(nombreCarpetaCliente("Juan: Pérez / López?", "0801-1990-12345"),
             std::string("Juan Pérez López (0801-1990-12345)"));
    CHECK(tieneLetras("José"));
    CHECK(!tieneLetras("0801-1990"));
}

// ====================================================================== Base de datos
static void pruebasSincronizacion() {
    // JSON
    const Json j = Json::parsear(R"({"a": 1, "b": "hóla \"x\"", "c": [true, null, 2.5], "d": {"e": "5"}})");
    CHECK_EQ(j["a"].entero(), 1LL);
    CHECK_EQ(j["b"].texto(), std::string("hóla \"x\""));
    CHECK_EQ(j["c"].tamano(), static_cast<size_t>(3));
    CHECK(j["c"][0].booleano());
    CHECK(j["c"][1].esNulo());
    CHECK_EQ(j["d"]["e"].entero(), 5LL);
    CHECK(j["zz"]["y"].esNulo());
    CHECK_EQ(Json::parsear(j.serializar()).serializar(), j.serializar());
    bool lanzo = false;
    try {
        Json::parsear("{\"a\": }");
    } catch (const std::exception&) {
        lanzo = true;
    }
    CHECK(lanzo);

    // Fechas RFC 3339
    CHECK_EQ(momentoDesdeRfc3339("1970-01-02T00:00:00Z"), 86400LL);
    CHECK_EQ(momentoDesdeRfc3339("2026-11-27T21:30:05.123Z"), momentoDesdeRfc3339("2026-11-27T15:30:05-06:00"));
    CHECK_EQ(momentoRfc3339(momentoDesdeRfc3339("2026-11-27T21:30:05Z")), std::string("2026-11-27T21:30:05Z"));
    CHECK_EQ(momentoTexto(momentoDesdeRfc3339("2026-11-27T21:30:05Z"), -6 * 3600), std::string("27/11/2026 15:30"));

    // Bloqueo
    Bloqueo b;
    CHECK(evaluarBloqueo(b, "A", 1000) == EstadoBloqueo::Libre);
    b.dispositivo = "B";
    b.latido = 1000;
    CHECK(evaluarBloqueo(b, "A", 1000 + 60) == EstadoBloqueo::Ajeno);
    CHECK(evaluarBloqueo(b, "B", 1000 + 60) == EstadoBloqueo::Propio);
    CHECK(evaluarBloqueo(b, "A", 1000 + BLOQUEO_VENCE_SEGUNDOS + 1) == EstadoBloqueo::Vencido);

    // Estados en JSON
    EstadoNube n;
    n.version = 7;
    n.equipo = "PC-OFICINA";
    n.subido = 1800000000;
    n.bloqueo = b;
    n.bloqueo.equipo = "LAPTOP";
    const EstadoNube n2 = estadoNubeDesdeJson(Json::parsear(aJson(n).serializar()));
    CHECK_EQ(n2.version, 7LL);
    CHECK_EQ(n2.equipo, std::string("PC-OFICINA"));
    CHECK_EQ(n2.subido, 1800000000LL);
    CHECK_EQ(n2.bloqueo.equipo, std::string("LAPTOP"));
    CHECK_EQ(n2.bloqueo.latido, 1000LL);
    EstadoNube sinBloqueo;
    CHECK(estadoNubeDesdeJson(Json::parsear(aJson(sinBloqueo).serializar())).bloqueo.vacio());
    EstadoLocal l;
    l.dispositivo = "X";
    l.versionBase = 3;
    l.pendiente = true;
    l.archivosSubidos = {"Documentos/a.pdf|10|5"};
    const EstadoLocal l2 = estadoLocalDesdeJson(Json::parsear(aJson(l).serializar()));
    CHECK_EQ(l2.versionBase, 3LL);
    CHECK(l2.pendiente);
    CHECK_EQ(l2.archivosSubidos.size(), static_cast<size_t>(1));

    // Decisión al abrir
    EstadoLocal loc;
    EstadoNube nube;
    CHECK(decidirAlAbrir(loc, false, nube, true) == AccionAlAbrir::PrimeraSubida);
    CHECK(decidirAlAbrir(loc, false, nube, false) == AccionAlAbrir::Nada);
    nube.version = 5;
    CHECK(decidirAlAbrir(loc, true, nube, false) == AccionAlAbrir::Descargar);
    CHECK(decidirAlAbrir(loc, true, nube, true) == AccionAlAbrir::Conflicto);  // nunca sincronizada y con datos
    loc.versionBase = 4;
    CHECK(decidirAlAbrir(loc, true, nube, true) == AccionAlAbrir::Descargar);
    loc.pendiente = true;
    CHECK(decidirAlAbrir(loc, true, nube, true) == AccionAlAbrir::Conflicto);
    loc.versionBase = 5;
    CHECK(decidirAlAbrir(loc, true, nube, true) == AccionAlAbrir::Subir);
    loc.pendiente = false;
    CHECK(decidirAlAbrir(loc, true, nube, true) == AccionAlAbrir::Nada);

    // Respaldos: uno por hora durante 90 días
    const Momento ahora = momentoDesdeRfc3339("2026-11-27T18:00:00Z");
    std::vector<ArchivoRespaldo> rs;
    for (int h = 0; h < 24 * 90; ++h) rs.push_back({std::to_string(h), ahora - h * 3600LL});
    const auto borrar = respaldosABorrar(rs, ahora, -6 * 3600);
    std::set<std::string> borrados(borrar.begin(), borrar.end());
    CHECK(!borrados.count("0"));
    CHECK(!borrados.count("47"));   // dentro de 48 horas
    CHECK(!borrados.count("9"));
    const size_t quedan = rs.size() - borrar.size();
    CHECK(quedan >= 49 + 28 && quedan <= 49 + 31 + 3);  // 48 h + ~1 por día de 30 días + ~2 meses
    CHECK(respaldosABorrar({{"a", ahora - 400 * 86400LL}}, ahora, 0).empty());  // siempre quedan los 10 últimos
    CHECK_EQ(nombreRespaldo(momentoDesdeRfc3339("2026-11-27T21:05:00Z"), -6 * 3600, "cierre de caja"),
             std::string("Respaldo 2026-11-27 15.05 (cierre de caja).accdb"));

    // version.txt
    const InfoVersion v = parsearInfoVersion("version=57\r\nsha256=" + std::string(64, 'A') +
                                             "\ntamano=1234\n---\nFacturas nuevas\nOtra línea\n");
    CHECK_EQ(v.numero, 57);
    CHECK_EQ(v.sha256, std::string(64, 'a'));
    CHECK_EQ(v.tamano, 1234LL);
    CHECK_EQ(v.notas, std::string("Facturas nuevas\nOtra línea"));
    CHECK(v.valida());
    CHECK(!parsearInfoVersion("<html>Not found</html>").valida());

    // Red
    CHECK_EQ(base64(reinterpret_cast<const uint8_t*>("foobar"), 6), std::string("Zm9vYmFy"));
    CHECK_EQ(base64(reinterpret_cast<const uint8_t*>("fo"), 2), std::string("Zm8="));
    const uint8_t raros[] = {0xfb, 0xff};
    CHECK_EQ(base64Url(raros, 2), std::string("-_8"));
    CHECK_EQ(codificarUrl("a b/ñ"), std::string("a%20b%2F%C3%B1"));
    CHECK_EQ(decodificarUrl(codificarUrl("a b/ñ=&")), std::string("a b/ñ=&"));
    CHECK_EQ(parametroConsulta("state=x&code=4%2F0Ab&scope=y", "code"), std::string("4/0Ab"));
    CHECK_EQ(parametroConsulta("state=x", "code"), std::string());
    // Ejemplo del RFC 7636 (apéndice B).
    CHECK_EQ(desafioPkce("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"),
             std::string("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
}

static void pruebasPanel() {
    const Fecha hoy(2026, 11, 27);
    auto fila = [](Fecha f, const char* nombre, int tipo, double lb, Centavos monto) {
        FilaCompra c;
        c.fecha = f;
        c.clienteNombre = nombre;
        c.clienteDni = std::string("0801-") + nombre;
        c.categoria = tipo == CAFE_UVA ? CATEGORIA_UVA : CATEGORIA_PERGAMINO;
        c.linea.tipoCafe = tipo;
        c.linea.libras = lb;
        c.linea.subtotal = monto;
        return c;
    };
    std::vector<FilaCompra> filas = {
        fila(Fecha(2026, 10, 5), "Ana", CAFE_UVA, 1000, 850000),
        fila(Fecha(2026, 11, 3), "Ana", CAFE_SECO, 200, 920000),
        fila(Fecha(2026, 11, 27), "Beto", CAFE_UVA, 300, 255000),
        fila(Fecha(2026, 11, 27), "Carla", CAFE_HUMEDO, 150.5, 120000),
        fila(Fecha(2026, 9, 30), "Viejo", CAFE_UVA, 999, 1),  // cosecha anterior: no cuenta
    };
    const DatosPanel d = calcularPanel(filas, hoy);
    CHECK(d.inicioCosecha == Fecha(2026, 10, 1));
    CHECK_EQ(d.mesActual, 1);
    CHECK_EQ(d.montoUva[0], static_cast<Centavos>(850000));
    CHECK_EQ(d.montoUva[1], static_cast<Centavos>(255000));
    CHECK_EQ(d.montoPergamino[1], static_cast<Centavos>(1040000));
    CHECK_EQ(d.deHoy.libras[CAFE_UVA], 300.0);
    CHECK_EQ(d.deHoy.librasPergamino(), 150.5);
    CHECK_EQ(d.delMes.libras[CAFE_SECO], 200.0);
    CHECK_EQ(d.mejoresDelMes.size(), static_cast<size_t>(3));
    CHECK_EQ(d.mejoresDelMes[0].nombre, std::string("Ana"));
    CHECK_EQ(std::string(mesCosecha(0)), std::string("Oct"));
    CHECK_EQ(std::string(mesCosecha(11)), std::string("Sep"));
    CHECK_EQ(montoCorto(95000), std::string("L 950"));
    CHECK_EQ(montoCorto(5850000), std::string("L 58.5 mil"));
    CHECK_EQ(montoCorto(125000000), std::string("L 1.25 M"));
    CHECK_EQ(formatoLibras(3250), std::string("3,250 lb"));
    CHECK_EQ(formatoLibras(1475.5), std::string("1,475.5 lb"));
    // Períodos (el 27/11/2026 es viernes).
    CHECK(rangoPeriodo(PERIODO_SEMANA, hoy).first == Fecha(2026, 11, 23));
    CHECK(rangoPeriodo(PERIODO_SEMANA, Fecha(2026, 11, 23)).first == Fecha(2026, 11, 23));
    CHECK(rangoPeriodo(PERIODO_MES_ANTERIOR, hoy).first == Fecha(2026, 10, 1));
    CHECK(rangoPeriodo(PERIODO_MES_ANTERIOR, hoy).second == Fecha(2026, 10, 31));
    CHECK(rangoPeriodo(PERIODO_COSECHA, Fecha(2027, 2, 3)).first == Fecha(2026, 10, 1));
    CHECK(rangoPeriodo(PERIODO_ANIO, hoy).first == Fecha(2026, 1, 1));
    CHECK(rangoPeriodo(PERIODO_HOY, hoy).first == hoy);
}

static void pruebasRepositorio(db::Conexion& con, db::Dialecto dialecto) {
    db::crearEsquema(con, dialecto);
    db::crearEsquema(con, dialecto);  // debe poder repetirse sin error
    Repositorio repo(con, dialecto);

    const Fecha hoy = Fecha::hoy();
    const Fecha ayer = hoy.sumarDias(-1);
    const Fecha anteayer = hoy.sumarDias(-2);

    // --- Aviso de cambios (sincronización) y modo solo consulta
    {
        int cambios = 0;
        con.alModificar = [&] { ++cambios; };
        // Volver a abrir una base al día no debe contar como cambio (si no, se subiría cada hora sin motivo).
        repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 7));
        cambios = 0;
        db::crearEsquema(con, dialecto);
        repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 7));
        CHECK_EQ(cambios, 0);
        (void)repo.config("EmpresaNombre");
        CHECK_EQ(cambios, 0);
        repo.setConfig("PruebaNube", "1");
        CHECK(cambios > 0);
        con.alModificar = nullptr;
        con.soloLectura = true;
        bool lanzo = false;
        try {
            repo.setConfig("PruebaNube", "2");
        } catch (const db::ErrorBD&) {
            lanzo = true;
        }
        CHECK(lanzo);
        CHECK_EQ(repo.config("PruebaNube"), std::string("1"));  // leer sigue funcionando
        con.soloLectura = false;
    }

    // --- Configuración
    CHECK_EQ(repo.config("EmpresaNombre"), std::string("Beneficio Unimax"));
    repo.setConfig("SaldoAperturaCaja", "1000.00");
    repo.setConfig("NumeroInicialFactura", "100");
    repo.setConfig("ClaveNueva", "x");
    CHECK_EQ(repo.config("ClaveNueva"), std::string("x"));
    CHECK_EQ(repo.configEntero("NumeroInicialFactura", 1), 100L);

    // --- Usuarios
    repo.usarIteracionesHash(1000);
    const std::vector<uint8_t> sal = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    repo.asegurarUsuarioMaestro(sal);
    repo.asegurarUsuarioMaestro(sal);  // no crea otro
    CHECK_EQ(repo.usuarios().size(), static_cast<size_t>(1));
    auto admin = repo.autenticar("ADMIN ", CONTRASENA_INICIAL);
    CHECK(admin.has_value());
    CHECK(admin && admin->esAdministrador() && admin->debeCambiar);
    CHECK(!repo.autenticar("admin", "otra").has_value());
    CHECK(!repo.autenticar("nadie", CONTRASENA_INICIAL).has_value());
    CHECK_ERROR_NEGOCIO(repo.cambiarContrasena(admin->id, CONTRASENA_INICIAL, sal));
    repo.cambiarContrasena(admin->id, "Maestra2026", sal);
    CHECK(!repo.autenticar("admin", CONTRASENA_INICIAL).has_value());
    CHECK(!repo.autenticar("admin", "Maestra2026")->debeCambiar);
    Usuario cajero;
    cajero.usuario = "Cajero1";
    cajero.nombre = "Ana Cruz";
    cajero.rol = ROL_OPERADOR;
    repo.crearUsuario(cajero, "Caja2026", sal);
    CHECK_EQ(cajero.usuario, std::string("cajero1"));
    CHECK_ERROR_NEGOCIO(repo.crearUsuario(cajero, "Caja2026", sal));  // repetido
    Usuario malo;
    malo.usuario = "con espacio";
    CHECK_ERROR_NEGOCIO(repo.crearUsuario(malo, "Caja2026", sal));
    // El usuario cabe en las columnas "Usuario" (máximo 30 letras) y el nombre se recorta a 150.
    Usuario largo;
    largo.usuario = std::string(31, 'a');
    CHECK_ERROR_NEGOCIO(repo.crearUsuario(largo, "Caja2026", sal));
    largo.usuario = std::string(30, 'b');
    largo.nombre = std::string(200, 'x');
    repo.crearUsuario(largo, "Caja2026", sal);
    CHECK_EQ(repo.usuarioPorId(largo.id)->nombre.size(), size_t(150));
    CHECK(repo.autenticar("cajero1", "Caja2026").has_value());
    // No se puede dejar el sistema sin administradores.
    Usuario soloAdmin = *repo.usuarioPorId(admin->id);
    soloAdmin.activo = false;
    CHECK_ERROR_NEGOCIO(repo.guardarUsuario(soloAdmin));
    soloAdmin.activo = true;
    soloAdmin.rol = ROL_OPERADOR;
    CHECK_ERROR_NEGOCIO(repo.guardarUsuario(soloAdmin));
    cajero.activo = false;
    repo.guardarUsuario(cajero);
    CHECK(!repo.autenticar("cajero1", "Caja2026").has_value());
    repo.guardarCodigoRecuperacion("ABCD-EFGH-JKLM", sal);
    CHECK(repo.verificarCodigoRecuperacion("abcd efgh jklm"));
    CHECK(!repo.verificarCodigoRecuperacion("ABCD-EFGH-JKLN"));
    repo.usarUsuario("admin");

    // --- Clientes
    Cliente juan;
    juan.nombre = "  Juan Pérez ";
    juan.dni = "0801199012345";
    juan.telefono = "9999-0000";
    juan.rtn = "123";
    CHECK_ERROR_NEGOCIO(repo.guardarCliente(juan));  // RTN incompleto
    juan.rtn = "08011990123456";
    juan.carnet = " IH-12345 ";
    repo.guardarCliente(juan);
    CHECK_EQ(repo.clientePorId(juan.id)->rtn, std::string("0801-1990-123456"));
    CHECK_EQ(repo.clientePorId(juan.id)->carnet, std::string("IH-12345"));
    CHECK(juan.id > 0);
    CHECK_EQ(juan.dni, std::string("0801-1990-12345"));
    CHECK_EQ(juan.nombre, std::string("Juan Pérez"));
    Cliente duplicado;
    duplicado.nombre = "Otro";
    duplicado.dni = "0801-1990-12345";
    CHECK_ERROR_NEGOCIO(repo.guardarCliente(duplicado));
    Cliente sinDni;
    sinDni.nombre = "Sin DNI";
    sinDni.dni = "123";
    CHECK_ERROR_NEGOCIO(repo.guardarCliente(sinDni));
    CHECK(repo.clientePorDni("0801 1990 12345").has_value());
    CHECK_EQ(repo.clientePorDni("0801199012345")->nombre, std::string("Juan Pérez"));

    Cliente maria = repo.obtenerORegistrarCliente("0703-1985-00456", "María López", "", CLIENTE_PRODUCTOR);
    CHECK(maria.id > 0);
    Cliente maria2 = repo.obtenerORegistrarCliente("0703198500456", "otro nombre", "", CLIENTE_COMPRADOR);
    CHECK_EQ(maria2.id, maria.id);
    CHECK_EQ(repo.clientePorId(maria.id)->tipo, static_cast<int>(CLIENTE_AMBOS));
    Cliente exportadora = repo.obtenerORegistrarCliente("08019002267079", "Exportadora de Café S.A.", "", CLIENTE_COMPRADOR);
    CHECK_EQ(exportadora.dni, std::string("0801-9002-267079"));
    CHECK_EQ(repo.clientes().size(), static_cast<size_t>(3));

    // --- Precios
    PreciosDia p;
    p.fecha = hoy;
    p.precioLibra[CAFE_UVA] = 8.5;
    p.precioLibra[CAFE_HUMEDO] = 30;
    p.precioLibra[CAFE_SECO] = 45.75;
    repo.guardarPrecios(p);
    p.precioLibra[CAFE_SECO] = 46.0;  // corregir el mismo día
    repo.guardarPrecios(p);
    PreciosDia leido = repo.preciosDelDia(hoy);
    CHECK_EQ(leido.precioLibra[CAFE_SECO], 46.0);
    CHECK_EQ(leido.precioLibra[CAFE_UVA], 8.5);
    CHECK(repo.preciosDelDia(ayer).vacio());
    CHECK_EQ(repo.ultimosPrecios(hoy.sumarDias(5)).fecha.iso(), hoy.iso());
    CHECK(repo.ultimosPrecios(ayer).vacio());
    PreciosDia vacio;
    vacio.fecha = hoy;
    CHECK_ERROR_NEGOCIO(repo.guardarPrecios(vacio));
    CHECK_EQ(repo.historialPrecios(hoy.sumarDias(-30), hoy).size(), static_cast<size_t>(1));

    // --- Comprobante de compra con pago parcial
    Factura f;
    f.clienteId = juan.id;
    f.fecha = hoy;
    f.lineas.push_back({CAFE_SECO, 125.5, 0, 46.0, 0});   // 126 lb (1.26 qq) x 46 = 5796.00
    f.lineas.push_back({CAFE_HUMEDO, 300, 40, 8.5, 0});    // 2550.00
    f.pagado = 500000;                                     // paga L 5,000.00
    f.vencimientoSaldo = hoy.sumarDias(2);
    f.observaciones = "Primera entrega";
    repo.registrarFactura(f);
    CHECK(f.id > 0);
    CHECK_EQ(f.numero, 100L);
    CHECK_EQ(f.usuario, std::string("admin"));
    CHECK_EQ(f.total, 834600LL);
    CHECK_EQ(f.saldo, 334600LL);
    auto fl = repo.facturaPorId(f.id);
    CHECK(fl.has_value());
    CHECK_EQ(fl->lineas.size(), static_cast<size_t>(2));
    CHECK_EQ(fl->lineas[1].galones, 40.0);
    CHECK_EQ(fl->total, 834600LL);
    CHECK_EQ(fl->totalLibras, 425.5);
    CHECK_EQ(fl->clienteNombre, std::string("Juan Pérez"));
    CHECK(fl->vencimientoSaldo.has_value() && *fl->vencimientoSaldo == hoy.sumarDias(2));
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_PERGAMINO), 101L);
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_UVA), 100L);  // cada tipo con su numeración
    // Cada cuenta puede empezar en su propio número; sin dato usa el número común de antes.
    CHECK_EQ(repo.numeroInicialFactura(CATEGORIA_UVA), 100L);
    repo.setConfig("NumeroInicialFacturaUva", "250");
    repo.setConfig("NumeroInicialFacturaPergamino", "40");
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_UVA), 250L);
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_PERGAMINO), 101L);  // ya hay facturas más altas
    repo.setConfig("NumeroInicialFacturaPergamino", "500");
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_PERGAMINO), 500L);
    repo.setConfig("NumeroInicialFacturaUva", "100");
    repo.setConfig("NumeroInicialFacturaPergamino", "100");

    // La deuda del beneficio con Juan quedó registrada.
    auto rd = repo.resumenDeudas(juan.id);
    CHECK_EQ(rd.porPagar, 334600LL);
    CHECK_EQ(rd.cantPorPagar, 1);

    // Factura inválida (pagado mayor que total).
    Factura mala = f;
    mala.id = 0;
    mala.pagado = 99999999;
    CHECK_ERROR_NEGOCIO(repo.registrarFactura(mala));

    // --- Préstamo a María (sale de caja)
    Deuda prestamo;
    prestamo.clienteId = maria.id;
    prestamo.tipo = TipoDeuda::PorCobrar;
    prestamo.origen = "Préstamo";
    prestamo.fecha = hoy;
    prestamo.vencimiento = ayer;  // ya vencido (para el recordatorio)
    prestamo.monto = 200000;
    prestamo.concepto = "Préstamo para abono";
    CHECK_ERROR_NEGOCIO(repo.registrarDeuda(prestamo, true));  // vence antes de la fecha
    prestamo.fecha = anteayer;
    // El préstamo sale de la caja de operaciones, que está vacía: hace falta la autorización del administrador.
    {
        bool sinSaldo = false;
        try {
            repo.registrarDeuda(prestamo, true);
        } catch (const SaldoInsuficiente&) {
            sinSaldo = true;
        }
        CHECK(sinSaldo);
        Repositorio::PermitirNegativo autorizado(repo);
        repo.registrarDeuda(prestamo, true);
    }
    CHECK(prestamo.id > 0);
    CHECK_EQ(repo.saldoInicial(hoy, CAJA_OPERACIONES), -200000LL);  // queda en negativo (autorizado)
    CHECK_EQ(repo.saldoInicial(hoy, CAJA_CAFE), 100000LL);           // la caja de café no se toca

    // Abonos al préstamo
    CHECK_ERROR_NEGOCIO(repo.registrarAbono(prestamo.id, hoy, 300000, ""));  // mayor que el saldo
    const long abono1 = repo.registrarAbono(prestamo.id, hoy, 50000, "Primer abono");
    CHECK(abono1 > 0);
    CHECK_EQ(repo.deudaPorId(prestamo.id)->saldo, 150000LL);

    // Abono del beneficio a Juan (saldo de la factura)
    auto deudasJuan = repo.deudas(FiltroDeudas{1, true, juan.id});
    CHECK_EQ(deudasJuan.size(), static_cast<size_t>(1));
    const long deudaFactura = deudasJuan[0].id;
    const long abono2 = repo.registrarAbono(deudaFactura, hoy, 100000, "");
    CHECK_EQ(repo.deudaPorId(deudaFactura)->saldo, 234600LL);

    // No se puede anular la factura con abonos; se anula primero el abono.
    CHECK_ERROR_NEGOCIO(repo.anularFactura(f.id, "Error de peso", hoy));
    CHECK_ERROR_NEGOCIO(repo.anularDeuda(deudaFactura, hoy));
    repo.anularAbono(abono2, hoy);
    CHECK_ERROR_NEGOCIO(repo.anularAbono(abono2, hoy));
    CHECK_EQ(repo.deudaPorId(deudaFactura)->saldo, 334600LL);
    CHECK_EQ(repo.abonos(deudaFactura).size(), static_cast<size_t>(1));

    // --- Venta: solo registra lo vendido y el dinero que entró. No mueve ninguna caja ni crea deudas.
    const ResumenCaja cafeAntesVenta = repo.resumenCaja(hoy, CAJA_CAFE);
    const ResumenCaja operAntesVenta = repo.resumenCaja(hoy, CAJA_OPERACIONES);
    Venta v;
    v.clienteId = exportadora.id;
    v.fecha = hoy;
    v.tipoCafe = CAFE_SECO;
    v.libras = 1000;
    v.precioLibra = 52.0;   // 52,000.00
    v.recibido = 4000000;   // se ignora: la venta es todo lo que entró
    repo.registrarVenta(v);
    CHECK_EQ(v.numero, 1L);
    CHECK_EQ(v.total, 5200000LL);
    CHECK_EQ(v.recibido, 5200000LL);
    CHECK_EQ(v.saldo, 0LL);
    CHECK_EQ(repo.ventas(hoy, hoy).size(), static_cast<size_t>(1));
    CHECK_EQ(repo.resumenDeudas(exportadora.id).porCobrar, 0LL);
    CHECK_EQ(repo.resumenCaja(hoy, CAJA_CAFE).esperado, cafeAntesVenta.esperado);
    CHECK_EQ(repo.resumenCaja(hoy, CAJA_OPERACIONES).esperado, operAntesVenta.esperado);
    {
        // Sin comprador: también se puede.
        Venta sin;
        sin.fecha = hoy;
        sin.tipoCafe = CAFE_UVA;
        sin.libras = 100;
        sin.precioLibra = 10;
        repo.registrarVenta(sin);
        CHECK_EQ(sin.numero, 2L);
        bool hallada = false;
        for (const auto& x : repo.ventas(hoy, hoy))
            if (x.id == sin.id) hallada = x.clienteId == 0 && x.clienteNombre.empty() && x.total == 100000;
        CHECK(hallada);
        CHECK_EQ(repo.clientes(true).size(), static_cast<size_t>(3));  // el comprador interno no aparece
        repo.anularVenta(sin.id, "prueba", hoy);
        CHECK_EQ(repo.resumenCaja(hoy, CAJA_CAFE).esperado, cafeAntesVenta.esperado);
    }
    {
        // Inventario: lo comprado menos lo vendido.
        const Inventario inv = repo.inventario(hoy);
        double compradoSeco = 0, compradoHumedo = 0;
        for (const auto& fc : repo.detalleCompras(Fecha(2000, 1, 1), hoy)) {
            if (fc.linea.tipoCafe == CAFE_SECO) compradoSeco += fc.linea.libras;
            if (fc.linea.tipoCafe == CAFE_HUMEDO) compradoHumedo += fc.linea.libras;
        }
        CHECK(std::fabs(inv.comprado[CAFE_SECO] - compradoSeco) < 1e-6);
        CHECK(std::fabs(inv.vendido[CAFE_SECO] - 1000.0) < 1e-6);
        CHECK(std::fabs(inv.existencia(CAFE_SECO) - (compradoSeco - 1000.0)) < 1e-6);
        CHECK(std::fabs(inv.existencia(CAFE_HUMEDO) - compradoHumedo) < 1e-6);
        CHECK(std::fabs(repo.inventario(hoy.sumarDias(-10)).total()) < 1e-6);
        const Lienzo li = lienzoInventario(repo.empresa(), hoy, inv);
        CHECK(li.elementos.size() > 20);
        for (const auto& e : li.elementos) CHECK(e.x >= 0 && e.y >= 0 && e.x + e.ancho <= li.ancho + 0.01 && e.y + e.alto <= li.alto + 0.01);
    }

    // --- Caja de compra de café de hoy
    // Apertura 1000; el préstamo de anteayer salió de la caja de operaciones => saldo inicial de hoy = 1000.
    CHECK_EQ(repo.saldoInicial(hoy), 100000LL);
    {
        // Movimientos por cuenta: el pago de la factura de pergamino y la venta de seco son de pergamino.
        const ResumenCaja porCuenta = repo.resumenCaja(hoy);
        CHECK_EQ(porCuenta.egresosCuenta[CATEGORIA_PERGAMINO] > 0, true);
        CHECK_EQ(porCuenta.ingresosCuenta[0] + porCuenta.ingresosCuenta[1] + porCuenta.ingresosCuenta[2], porCuenta.ingresos);
        CHECK_EQ(porCuenta.egresosCuenta[0] + porCuenta.egresosCuenta[1] + porCuenta.egresosCuenta[2], porCuenta.egresos);
        CHECK(!porCuenta.apertura);
        bool hayCuenta = false;
        for (const auto& m : repo.movimientos(hoy))
            if (m.origen == "COMPRA") hayCuenta = m.categoria == CATEGORIA_PERGAMINO;
        CHECK(hayCuenta);
    }
    // Hoy en la caja de café: entradas = anulación del pago a Juan 1000
    //      salidas  = pago factura 5000 + pago a Juan 1000 = 6000
    // (el abono de María, 500, entró a la caja de operaciones; la venta no mueve caja)
    ResumenCaja rc = repo.resumenCaja(hoy);
    CHECK_EQ(rc.ingresos, 100000LL);
    CHECK_EQ(rc.egresos, 600000LL);
    CHECK_EQ(rc.esperado, 100000LL + 100000LL - 600000LL);
    CHECK(!rc.bloqueada);
    CHECK_EQ(repo.movimientos(hoy).size(), static_cast<size_t>(3));
    {
        const ResumenCaja ro = repo.resumenCaja(hoy, CAJA_OPERACIONES);
        CHECK_EQ(ro.saldoInicial, -200000LL);
        CHECK_EQ(ro.ingresos, 50000LL);
        CHECK_EQ(ro.egresos, 0LL);
        CHECK_EQ(repo.movimientos(hoy, CAJA_OPERACIONES).size(), static_cast<size_t>(1));
        CHECK_EQ(repo.movimientos(hoy, CAJA_OPERACIONES)[0].origen, std::string("ABONO"));
    }
    CHECK_EQ(repo.movimientos(hoy)[0].usuario, std::string("admin"));
    CHECK_EQ(repo.facturaPorId(f.id)->usuario, std::string("admin"));

    // Movimiento manual y su eliminación
    const long manual = repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 1000000, "Fondo del dueño");
    CHECK_EQ(repo.resumenCaja(hoy).ingresos, 1100000LL);
    repo.eliminarMovimientoManual(manual);
    CHECK_EQ(repo.resumenCaja(hoy).ingresos, 100000LL);
    CHECK_ERROR_NEGOCIO(repo.eliminarMovimientoManual(repo.movimientos(hoy)[0].id));  // no es manual
    CHECK_ERROR_NEGOCIO(repo.registrarMovimientoManual(hoy, TipoMovimiento::Egreso, 0, "x"));

    // Día pendiente de cierre: anteayer tuvo movimiento (préstamo) en la caja de operaciones.
    CHECK(!repo.diaSinCerrar(hoy).has_value());
    CHECK(repo.diaSinCerrar(hoy, CAJA_OPERACIONES).has_value() && *repo.diaSinCerrar(hoy, CAJA_OPERACIONES) == anteayer);

    // --- Recordatorio
    Recordatorio rec = repo.recordatorio(hoy);
    CHECK_EQ(rec.vencidas.size(), static_cast<size_t>(1));   // préstamo de María
    CHECK_EQ(rec.proximas.size(), static_cast<size_t>(1));   // saldo de la factura (vence en 2 días)
    CHECK_EQ(rec.venceHoy.size(), static_cast<size_t>(0));
    CHECK_EQ(rec.pendientesSinFecha, 0);                     // la venta ya no deja saldo
    CHECK(!rec.faltaPrecioHoy);
    CHECK(rec.hayAlgo());
    CHECK(rec.diaSinCerrarOperaciones.has_value());
    CHECK_EQ(rec.totales.porCobrar, 150000LL);

    // --- Cierres de caja
    CHECK_ERROR_NEGOCIO(repo.cerrarCaja(hoy.sumarDias(1), 0, ""));  // fecha futura
    repo.cerrarCaja(anteayer, 0, "Sin efectivo");                     // contado 0 (esperado 1000)
    auto c1 = repo.cierre(anteayer);
    CHECK(c1.has_value());
    CHECK_EQ(c1->saldoEsperado, 100000LL);
    CHECK_EQ(c1->diferencia, -100000LL);
    CHECK(!c1->combinado);
    // La caja de operaciones se cierra aparte (contado -2000 no se puede: se cuenta 0).
    CHECK(repo.diaSinCerrar(hoy, CAJA_OPERACIONES).has_value());
    repo.cerrarCaja(anteayer, 0, "", CAJA_OPERACIONES);
    CHECK(!repo.diaSinCerrar(hoy, CAJA_OPERACIONES).has_value());
    CHECK_EQ(repo.cierre(anteayer, CAJA_OPERACIONES)->saldoEsperado, -200000LL);
    CHECK_EQ(repo.saldoInicial(hoy, CAJA_OPERACIONES), 0LL);
    CHECK(repo.cajaBloqueada(anteayer, CAJA_OPERACIONES));
    // Ahora el saldo inicial de hoy parte del efectivo contado anteayer (0).
    CHECK_EQ(repo.saldoInicial(hoy), 0LL);
    CHECK(repo.cajaBloqueada(ayer) == false);
    CHECK(repo.cajaBloqueada(anteayer));
    CHECK_ERROR_NEGOCIO(repo.registrarMovimientoManual(anteayer, TipoMovimiento::Ingreso, 100, "tarde"));

    // Apertura escrita por la cajera: el día empieza con ese dinero y se compara con lo de ayer.
    repo.registrarApertura(hoy, 50000);
    {
        const ResumenCaja ra = repo.resumenCaja(hoy);
        CHECK(ra.apertura.has_value());
        CHECK_EQ(ra.saldoInicial, 50000LL);
        CHECK_EQ(ra.saldoAnterior, 0LL);
        CHECK_EQ(ra.esperado, 50000LL + ra.ingresos - ra.egresos);
        repo.registrarApertura(hoy, 60000);  // se puede corregir
        CHECK_EQ(*repo.apertura(hoy), 60000LL);
        CHECK_ERROR_NEGOCIO(repo.registrarApertura(anteayer, 100));  // caja cerrada
        CHECK_ERROR_NEGOCIO(repo.registrarApertura(hoy, -5));
    }
    repo.cerrarCaja(hoy, 3500000, "");
    CHECK(repo.resumenCaja(hoy).bloqueada);
    CHECK_ERROR_NEGOCIO(repo.registrarAbono(deudaFactura, hoy, 100, ""));  // caja de café cerrada
    CHECK(!repo.cajaBloqueada(hoy, CAJA_OPERACIONES));                     // la de operaciones sigue abierta
    CHECK_ERROR_NEGOCIO(repo.cerrarCaja(hoy, 0, ""));       // ya cerrada
    CHECK_ERROR_NEGOCIO(repo.reabrirCaja(anteayer));        // no es el último cierre
    CHECK_EQ(repo.saldoInicial(hoy.sumarDias(1)), 3500000LL);
    CHECK_EQ(repo.cierres(anteayer, hoy).size(), static_cast<size_t>(2));
    repo.reabrirCaja(hoy);
    CHECK(!repo.resumenCaja(hoy).bloqueada);

    // --- Anular la factura (devuelve el pago a caja y anula su deuda)
    repo.anularFactura(f.id, "Error de peso", hoy);
    CHECK(repo.facturaPorId(f.id)->anulada);
    CHECK_EQ(repo.resumenDeudas(juan.id).porPagar, 0LL);
    CHECK_EQ(repo.resumenCaja(hoy).ingresos, 100000LL + 500000LL);
    CHECK_ERROR_NEGOCIO(repo.anularFactura(f.id, "otra vez", hoy));
    CHECK(repo.detalleCompras(hoy, hoy).empty());           // las anuladas no salen en el reporte
    CHECK_EQ(repo.facturas(hoy, hoy).size(), static_cast<size_t>(1));

    // --- Anular la venta
    CHECK_ERROR_NEGOCIO(repo.anularVenta(v.id, "", hoy));   // falta el motivo
    repo.anularVenta(v.id, "Devolución", hoy);
    CHECK_EQ(repo.resumenDeudas(exportadora.id).porCobrar, 0LL);

    // --- Anular préstamo con abonos: primero el abono
    CHECK_ERROR_NEGOCIO(repo.anularDeuda(prestamo.id, hoy));
    repo.anularAbono(abono1, hoy);
    repo.anularDeuda(prestamo.id, hoy);
    CHECK(repo.deudaPorId(prestamo.id)->anulada);
    CHECK(repo.deudas(FiltroDeudas{}).empty());
    CHECK_EQ(repo.deudas(FiltroDeudas{0, false, 0}).size(), static_cast<size_t>(2));  // la venta ya no deja deuda

    // --- Eliminar clientes
    Cliente nuevo = repo.obtenerORegistrarCliente("1503-2000-11111", "Cliente sin movimientos", "", CLIENTE_PRODUCTOR);
    CHECK(repo.eliminarCliente(nuevo.id) == ResultadoEliminar::Eliminado);
    CHECK(repo.eliminarCliente(juan.id) == ResultadoEliminar::Desactivado);
    CHECK_EQ(repo.clientes().size(), static_cast<size_t>(2));
    CHECK_EQ(repo.clientes(true).size(), static_cast<size_t>(3));

    // --- Documentos a partir de datos reales
    const Empresa emp = repo.empresa();
    Documento doc = docComprobanteCompra(emp, *repo.facturaPorId(f.id), *repo.clientePorId(juan.id));
    CHECK_EQ(doc.nombreArchivo, std::string("Comprobante_P-000100"));
    bool letras = false, anulado = false;
    for (const auto& c : doc.celdas) {
        if (c.first == "TOTAL_LETRAS")
            letras = std::get<std::string>(c.second) == "OCHO MIL TRESCIENTOS CUARENTA Y SEIS LEMPIRAS CON 00/100";
        if (c.first == "ESTADO") anulado = std::get<std::string>(c.second) == "ANULADO";
    }
    CHECK(letras);
    CHECK(anulado);
    CHECK_EQ(doc.tablas[0].filas.size(), static_cast<size_t>(2));
    CHECK_EQ(doc.subcarpeta, std::string("Facturas\\Juan Pérez (0801-1990-12345)"));
    const Lienzo lz = lienzoComprobante(emp, *repo.facturaPorId(f.id), *repo.clientePorId(juan.id), MARCA_DIAGONAL);
    bool hayNumero = false, hayAnulado = false, hayMarca = false;
    for (const auto& e : lz.elementos) {
        if (e.texto == "P-000100") hayNumero = true;
        if (e.texto == "ANULADO") hayAnulado = true;
        if (e.imagen == "marca1") hayMarca = true;
        CHECK(e.x >= 0 && e.y >= 0 && e.x + e.ancho <= lz.ancho + 0.01 && e.y + e.alto <= lz.alto + 0.01);
    }
    CHECK(hayNumero && hayAnulado && hayMarca);
    Factura fu;
    fu.clienteId = juan.id;
    fu.fecha = hoy;
    fu.lineas.push_back({CAFE_UVA, 200, 30, 8.5, 0});
    fu.lineas[0].sacos = 4;
    fu.lineas[0].tara = 4;  // 4 sacos x 1 lb; bruto 204, neto 200
    fu.pagado = 0;
    repo.registrarFactura(fu);
    CHECK_EQ(fu.numeroTexto(), std::string("U-000100"));
    {
        // Tara guardada y leída; el pago es sobre el peso neto.
        const auto leida = repo.facturaPorId(fu.id);
        CHECK_EQ(leida->lineas[0].sacos, 4);
        CHECK(std::fabs(leida->lineas[0].tara - 4) < 1e-9);
        CHECK(std::fabs(leida->lineas[0].bruto() - 204) < 1e-9);
        CHECK_EQ(leida->lineas[0].subtotal, 170000LL);  // 200 lb x 8.50
        // El saldo de una factura de uva va a la cuenta de uva.
        FiltroDeudas fd;
        fd.categoria = CATEGORIA_UVA;
        fd.clienteId = juan.id;
        const auto deudasUva = repo.deudas(fd);
        CHECK(!deudasUva.empty());
        for (const auto& d : deudasUva) CHECK_EQ(d.categoria, CATEGORIA_UVA);
        CHECK_EQ(repo.resumenDeudas(juan.id, CATEGORIA_UVA).porPagar, 170000LL);
        CHECK_EQ(repo.resumenDeudas(juan.id).porPagar,
                 repo.resumenDeudas(juan.id, CATEGORIA_UVA).porPagar + repo.resumenDeudas(juan.id, CATEGORIA_PERGAMINO).porPagar);
        Factura mala2 = fu;
        mala2.id = 0;
        mala2.lineas[0].tara = -1;
        CHECK_ERROR_NEGOCIO(repo.registrarFactura(mala2));
    }
    {
        // Descuento del pergamino: además de la tara se descuenta un % del peso según el tipo.
        CHECK_EQ(repo.descuentoPredeterminado(CAFE_SECO), 45.0);
        CHECK_EQ(repo.descuentoPredeterminado(CAFE_HUMEDO), 52.0);
        CHECK_EQ(repo.descuentoPredeterminado(CAFE_UVA), 0.0);
        Factura fd;
        fd.clienteId = juan.id;
        fd.fecha = hoy;
        // Seco: 500 lb en báscula, 5 sacos (5 lb de tara) -> neto 495 lb; menos 45 % -> 272.25 lb x L 60.
        LineaFactura seco{CAFE_SECO, 495, 0, 60, 0};
        seco.sacos = 5;
        seco.tara = 5;
        seco.descuento = repo.descuentoPredeterminado(CAFE_SECO);
        // Húmedo: 500 lb sin tara; menos 52 % -> 240 lb x L 30.
        LineaFactura humedo{CAFE_HUMEDO, 500, 0, 30, 0};
        humedo.descuento = repo.descuentoPredeterminado(CAFE_HUMEDO);
        fd.lineas = {seco, humedo};
        fd.pagado = 0;
        repo.registrarFactura(fd);
        const auto leida = repo.facturaPorId(fd.id);
        CHECK_EQ(leida->lineas.size(), static_cast<size_t>(2));
        CHECK_EQ(leida->lineas[0].bruto(), 500.0);
        CHECK_EQ(leida->lineas[0].libras, 495.0);          // la tara se resta primero
        CHECK_EQ(leida->lineas[0].descuento, 45.0);
        CHECK_EQ(leida->lineas[0].librasPagadas(), 272.0);  // 495 - 45 % = 272.25 -> 2.72 qq
        CHECK_EQ(leida->lineas[0].librasDescontadas(), 223.0);
        CHECK_EQ(leida->lineas[0].subtotal, 1632000LL);    // 2.72 qq x L 6,000 = L 16,320.00
        CHECK_EQ(leida->lineas[1].descuento, 52.0);
        CHECK_EQ(leida->lineas[1].librasPagadas(), 240.0);   // 500 - 52 %
        CHECK_EQ(leida->lineas[1].subtotal, 720000LL);     // 240 x 30 = L 7,200.00
        CHECK_EQ(leida->total, 2352000LL);
        // Al café uva nunca se le descuenta, aunque se escriba un %.
        Factura fv;
        fv.clienteId = juan.id;
        fv.fecha = hoy;
        LineaFactura uva{CAFE_UVA, 100, 0, 8, 0};
        uva.descuento = 45;
        fv.lineas = {uva};
        recalcularFactura(fv);
        CHECK_EQ(fv.lineas[0].descuento, 0.0);
        CHECK_EQ(fv.lineas[0].subtotal, 80000LL);
        // Descuento imposible: se rechaza.
        Factura fm = fd;
        fm.id = 0;
        fm.lineas[0].descuento = 100;
        CHECK_ERROR_NEGOCIO(repo.registrarFactura(fm));
        fm.lineas[0].descuento = -1;
        CHECK_ERROR_NEGOCIO(repo.registrarFactura(fm));
        // Se cambia el % en Configuración: las facturas nuevas lo usan, las viejas no cambian.
        repo.setConfig("DescuentoSeco", "40");
        CHECK_EQ(repo.descuentoPredeterminado(CAFE_SECO), 40.0);
        CHECK_EQ(repo.facturaPorId(fd.id)->lineas[0].subtotal, 1632000LL);
        repo.setConfig("DescuentoSeco", "basura");
        CHECK_EQ(repo.descuentoPredeterminado(CAFE_SECO), 45.0);  // valor raro -> el de fábrica
        repo.setConfig("DescuentoSeco", "45");
        // Borrar un comprobante: desaparece con su saldo en Deudas y su pago en la caja.
        const auto movsAntes = repo.movimientos(hoy).size();
        const Centavos porPagarAntes = repo.resumenDeudas(juan.id, CATEGORIA_PERGAMINO).porPagar;
        Factura fb;
        fb.clienteId = juan.id;
        fb.fecha = hoy;
        fb.lineas = {seco};
        fb.pagado = 1000000;  // L 10,000 de L 16,320: queda saldo
        repo.registrarFactura(fb);
        CHECK_EQ(repo.movimientos(hoy).size(), movsAntes + 1);
        long movPago = 0;
        for (const auto& m : repo.movimientos(hoy))
            if (m.referencia == "Comprobante " + fb.numeroTexto()) movPago = m.id;
        CHECK(repo.facturaDeMovimiento(movPago).has_value());
        CHECK_EQ(*repo.facturaDeMovimiento(movPago), fb.id);
        CHECK_EQ(repo.resumenDeudas(juan.id, CATEGORIA_PERGAMINO).porPagar, porPagarAntes + 632000);
        CHECK_ERROR_NEGOCIO(repo.eliminarFactura(fb.id, ""));  // pide el motivo
        repo.eliminarFactura(fb.id, "prueba de borrado");
        CHECK(!repo.facturaPorId(fb.id).has_value());
        CHECK_EQ(repo.resumenDeudas(juan.id, CATEGORIA_PERGAMINO).porPagar, porPagarAntes);
        CHECK_EQ(repo.movimientos(hoy).size(), movsAntes);
        bool anotado = false;
        for (const auto& b : repo.bitacora(hoy, hoy))
            if (b.accion.rfind("Borró el comprobante " + fb.numeroTexto(), 0) == 0) anotado = true;
        CHECK(anotado);
        repo.eliminarFactura(fd.id, "prueba de descuento");
        CHECK(!repo.facturaPorId(fd.id).has_value());
    }
    const auto diasCompra = resumirPorDia(repo.detalleCompras(hoy, hoy));
    CHECK_EQ(diasCompra.size(), static_cast<size_t>(1));
    CHECK_EQ(diasCompra[0].libras[CAFE_UVA], 200.0);
    const Lienzo inf = lienzoInformeDia(emp, hoy, diasCompra[0], diasCompra[0], diasCompra[0], inicioCosecha(hoy));
    CHECK(inf.elementos.size() > 20);
    Documento dc = docCierreCaja(emp, repo.resumenCaja(hoy), repo.movimientos(hoy));
    CHECK_EQ(dc.tablas[0].filas.size(), repo.movimientos(hoy).size());
    Documento dv = docReporteVentas(emp, hoy, hoy, repo.ventas(hoy, hoy));
    CHECK(dv.tablas[1].filas.empty());  // la única venta fue anulada
}


// Depósitos: el productor deja el café guardado y lo vende (en partes) cuando el precio le conviene.
static void pruebasDepositos(db::Conexion& con, db::Dialecto dialecto) {
    db::crearEsquema(con, dialecto);
    Repositorio repo(con, dialecto);
    repo.usarIteracionesHash(1000);
    repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 3));
    repo.usarUsuario("admin");
    repo.setConfig("SaldoAperturaCaja", "200000.00");
    const Fecha hoy = Fecha::hoy();
    Cliente pedro;
    pedro.nombre = "Pedro Díaz";
    pedro.dni = "0801-1980-55555";
    repo.guardarCliente(pedro);

    // Registrar: no paga nada ni mueve la caja.
    CHECK_EQ(repo.siguienteNumeroDeposito(), 1L);
    Deposito d;
    d.clienteId = pedro.id;
    d.fecha = hoy;
    d.tipoCafe = CAFE_SECO;
    d.libras = 2990;  // neto
    d.sacos = 10;
    d.tara = 10;
    d.observaciones = " Bodega 2 ";
    const long idD = repo.registrarDeposito(d);
    CHECK(idD > 0);
    CHECK_EQ(d.numero, 1L);
    CHECK_EQ(d.numeroTexto(), std::string("D-000001"));
    CHECK_EQ(repo.movimientos(hoy).size(), static_cast<size_t>(0));
    auto leido = repo.depositoPorId(idD);
    CHECK(leido.has_value());
    CHECK_EQ(leido->clienteNombre, std::string("Pedro Díaz"));
    CHECK_EQ(leido->libras, 2990.0);
    CHECK_EQ(leido->bruto(), 3000.0);
    CHECK_EQ(leido->sacos, 10);
    CHECK_EQ(leido->observaciones, std::string("Bodega 2"));
    CHECK_EQ(leido->librasPendientes(), 2990.0);
    CHECK(leido->pendiente());

    Deposito malo = d;
    malo.libras = 0;
    CHECK_ERROR_NEGOCIO(repo.registrarDeposito(malo));
    malo = d;
    malo.tipoCafe = 0;
    CHECK_ERROR_NEGOCIO(repo.registrarDeposito(malo));
    malo = d;
    malo.clienteId = 9999;
    CHECK_ERROR_NEGOCIO(repo.registrarDeposito(malo));
    malo = d;
    malo.tara = -1;
    CHECK_ERROR_NEGOCIO(repo.registrarDeposito(malo));

    // El café en depósito está en bodega pero no es del beneficio.
    Inventario inv = repo.inventario(hoy);
    CHECK_EQ(inv.enDeposito[CAFE_SECO], 2990.0);
    CHECK_EQ(inv.existencia(CAFE_SECO), 0.0);
    CHECK_EQ(repo.depositos(true).size(), static_cast<size_t>(1));

    {
        // Si se borra la factura de una venta del depósito, el café vuelve al depósito y el pago a la caja.
        const auto movs = repo.movimientos(hoy).size();
        const long fx = repo.liquidarDeposito(idD, hoy, 500, 60, 100000, std::nullopt, "");
        CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 2490.0);
        repo.eliminarFactura(fx, "venta equivocada");
        CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 2990.0);
        CHECK_EQ(repo.movimientos(hoy).size(), movs);
    }

    // Vender una parte: factura normal P- con el precio que se escriba, pago desde la caja.
    // Pergamino seco: se paga el peso menos el 45 % (1000 lb -> 550 lb x L 60 = L 33,000.00).
    const long f1 = repo.liquidarDeposito(idD, hoy, 1000, 60, 3300000, std::nullopt, "");
    auto fac1 = repo.facturaPorId(f1);
    CHECK(fac1.has_value());
    CHECK_EQ(fac1->categoria, static_cast<int>(CATEGORIA_PERGAMINO));
    CHECK_EQ(fac1->lineas.size(), static_cast<size_t>(1));
    CHECK_EQ(fac1->lineas[0].tipoCafe, static_cast<int>(CAFE_SECO));
    CHECK_EQ(fac1->lineas[0].libras, 1000.0);
    CHECK_EQ(fac1->lineas[0].descuento, 45.0);
    CHECK_EQ(fac1->lineas[0].librasPagadas(), 550.0);
    CHECK_EQ(fac1->total, 3300000LL);
    CHECK_EQ(fac1->saldo, 0LL);
    CHECK(fac1->observaciones.find("D-000001") != std::string::npos);
    CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 1990.0);
    CHECK_EQ(repo.movimientos(hoy).size(), static_cast<size_t>(1));
    CHECK_EQ(repo.movimientos(hoy)[0].monto, 3300000LL);
    inv = repo.inventario(hoy);
    CHECK_EQ(inv.enDeposito[CAFE_SECO], 1990.0);
    CHECK_EQ(inv.existencia(CAFE_SECO), 1000.0);

    // No se puede vender más de lo que queda, ni cero.
    CHECK_ERROR_NEGOCIO(repo.liquidarDeposito(idD, hoy, 1990.5, 60, 0, std::nullopt, ""));
    CHECK_ERROR_NEGOCIO(repo.liquidarDeposito(idD, hoy, 0, 60, 0, std::nullopt, ""));
    CHECK_ERROR_NEGOCIO(repo.liquidarDeposito(idD, hoy, 10, 0, 0, std::nullopt, ""));
    CHECK_ERROR_NEGOCIO(repo.liquidarDeposito(9999, hoy, 10, 60, 0, std::nullopt, ""));
    CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 1990.0);  // los intentos fallidos no dejan rastro

    // Otra parte sin pagar en efectivo: queda como deuda del beneficio con el productor.
    // Con otro descuento escrito a mano (40 %): 990 lb -> 594 lb x L 62 = L 36,828.00.
    const long f2 = repo.liquidarDeposito(idD, hoy, 990, 62, 0, hoy.sumarDias(8), "a plazo", 40.0);
    CHECK_EQ(repo.facturaPorId(f2)->lineas[0].descuento, 40.0);
    CHECK_EQ(repo.facturaPorId(f2)->saldo, 3682800LL);
    CHECK_EQ(repo.resumenDeudas(pedro.id).porPagar, 3682800LL);
    CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 1000.0);
    CHECK_EQ(repo.liquidaciones(idD).size(), static_cast<size_t>(2));
    CHECK_ERROR_NEGOCIO(repo.anularDeposito(idD, "x", hoy));  // ya tiene ventas

    // Si se anula la factura de una venta, esas libras vuelven al depósito.
    repo.anularFactura(f1, "error de precio", hoy);
    CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 2000.0);
    CHECK_EQ(repo.inventario(hoy).enDeposito[CAFE_SECO], 2000.0);
    auto liq = repo.liquidaciones(idD);
    CHECK_EQ(liq.size(), static_cast<size_t>(2));
    int anuladas = 0;
    for (const auto& l : liq) anuladas += l.anulada ? 1 : 0;
    CHECK_EQ(anuladas, 1);

    // Vender todo lo que queda: el depósito ya no aparece como pendiente.
    repo.liquidarDeposito(idD, hoy, 2000, 61, 0, std::nullopt, "");
    CHECK_EQ(repo.depositoPorId(idD)->librasPendientes(), 0.0);
    CHECK(!repo.depositoPorId(idD)->pendiente());
    CHECK_EQ(repo.depositos(true).size(), static_cast<size_t>(0));
    CHECK_EQ(repo.depositos(false).size(), static_cast<size_t>(1));

    // Uva: también se puede depositar; al venderla sale factura U-.
    Deposito u;
    u.clienteId = pedro.id;
    u.fecha = hoy;
    u.tipoCafe = CAFE_UVA;
    u.libras = 300;
    repo.registrarDeposito(u);
    CHECK_EQ(u.numeroTexto(), std::string("D-000002"));
    const long fu = repo.liquidarDeposito(u.id, hoy, 100, 9.5, 0, std::nullopt, "");
    CHECK_EQ(repo.facturaPorId(fu)->categoria, static_cast<int>(CATEGORIA_UVA));
    CHECK_EQ(repo.depositos(true, pedro.id).size(), static_cast<size_t>(1));

    // Anular un depósito sin ventas.
    Deposito h;
    h.clienteId = pedro.id;
    h.fecha = hoy;
    h.tipoCafe = CAFE_HUMEDO;
    h.libras = 500;
    repo.registrarDeposito(h);
    CHECK_EQ(repo.inventario(hoy).enDeposito[CAFE_HUMEDO], 500.0);
    repo.anularDeposito(h.id, "se registró dos veces", hoy);
    CHECK(repo.depositoPorId(h.id)->anulado);
    CHECK(!repo.depositoPorId(h.id)->pendiente());
    CHECK_EQ(repo.inventario(hoy).enDeposito[CAFE_HUMEDO], 0.0);
    CHECK_ERROR_NEGOCIO(repo.anularDeposito(h.id, "otra vez", hoy));
    CHECK_ERROR_NEGOCIO(repo.liquidarDeposito(h.id, hoy, 10, 40, 0, std::nullopt, ""));

    // Constancia impresa del depósito.
    const Lienzo lz = lienzoDeposito(repo.empresa(), *repo.depositoPorId(idD), pedro);
    CHECK(lz.elementos.size() > 15);

    // Factura anterior (de papel): número nuevo, no mueve la caja; el saldo sí va a Deudas.
    const Fecha antes = hoy.sumarDias(-40);
    const size_t movsAntes = repo.movimientos(antes).size();
    const long numPrevisto = repo.siguienteNumeroFactura(CATEGORIA_PERGAMINO);
    Factura fa;
    fa.clienteId = pedro.id;
    fa.fecha = antes;  // ese día no hubo apertura de caja: igual se acepta
    fa.lineas.push_back({CAFE_SECO, 100, 0, 40, 0, 2, 2});
    fa.pagado = 300000;  // L 3,000 de L 4,000
    fa.sinCaja = true;
    fa.observaciones = "Factura de papel No. 45";
    repo.registrarFactura(fa);
    CHECK_EQ(fa.numero, numPrevisto);
    CHECK_EQ(repo.movimientos(antes).size(), movsAntes);
    auto faLeida = repo.facturaPorId(fa.id);
    CHECK(faLeida && faLeida->sinCaja);
    FiltroDeudas fd;
    fd.clienteId = pedro.id;
    fd.tipo = 1;
    bool hayDeuda = false;
    for (const auto& dd : repo.deudas(fd))
        if (dd.facturaId == fa.id) hayDeuda = dd.saldo == 100000;
    CHECK(hayDeuda);
    // La siguiente factura normal sigue la numeración.
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_PERGAMINO), numPrevisto + 1);
    // Anularla no devuelve dinero a la caja de hoy.
    const size_t movsHoy = repo.movimientos(hoy).size();
    repo.anularFactura(fa.id, "prueba", hoy);
    CHECK_EQ(repo.movimientos(hoy).size(), movsHoy);
    CHECK(repo.facturaPorId(fa.id)->anulada);
    // Con la caja ya cerrada (días anteriores bloqueados): una factura normal con pago se rechaza,
    // una factura anterior se acepta.
    repo.cerrarCaja(hoy, repo.resumenCaja(hoy).esperado, "");
    Factura fn = fa;
    fn.id = 0;
    fn.sinCaja = false;
    CHECK_ERROR_NEGOCIO(repo.registrarFactura(fn));
    Factura fs = fa;
    fs.id = 0;
    repo.registrarFactura(fs);
    CHECK(fs.id > 0);
    CHECK_EQ(repo.movimientos(antes).size(), movsAntes);
    // No puede tener fecha futura.
    Factura ff = fa;
    ff.id = 0;
    ff.fecha = hoy.sumarDias(2);
    CHECK_ERROR_NEGOCIO(repo.registrarFactura(ff));
}

// Un día completo de trabajo, de principio a fin, revisando que la caja cuadre en cada paso.
static void pruebasDiaCompleto(db::Conexion& con, db::Dialecto dialecto) {
    db::crearEsquema(con, dialecto);
    Repositorio repo(con, dialecto);
    repo.usarIteracionesHash(1000);
    repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 5));
    repo.usarUsuario("admin");
    repo.setConfig("SaldoAperturaCaja", "50000.00");
    const Fecha hoy = Fecha::hoy();
    Centavos caja = 5000000;  // lo que debería haber en la caja, paso a paso
    auto cuadra = [&]() { return repo.resumenCaja(hoy).esperado == caja; };

    // Apertura: la cajera cuenta lo mismo que quedó.
    repo.registrarApertura(hoy, caja);
    CHECK_EQ(repo.apertura(hoy).value_or(-1), caja);
    CHECK(cuadra());

    // Precios del día.
    PreciosDia pd;
    pd.fecha = hoy;
    pd.precioLibra[CAFE_UVA] = 9;
    pd.precioLibra[CAFE_HUMEDO] = 30;
    pd.precioLibra[CAFE_SECO] = 60;
    repo.guardarPrecios(pd);
    CHECK_EQ(repo.preciosDelDia(hoy).precioLibra[CAFE_SECO], 60.0);

    // Entra dinero del banco.
    repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 10000000, "Retiro del banco");
    caja += 10000000;
    CHECK(cuadra());

    Cliente prod = repo.obtenerORegistrarCliente("0801-1975-11111", "Rosa Mejía", "9999-1111", 1);
    Cliente comp = repo.obtenerORegistrarCliente("0801-1960-22222", "Exportadora Sur", "", 2);
    CHECK(prod.id > 0 && comp.id > 0 && prod.id != comp.id);

    // Comprobante de pergamino seco: paga una parte, el resto queda en Deudas.
    Factura p1;
    p1.clienteId = prod.id;
    p1.fecha = hoy;
    p1.lineas.push_back({CAFE_SECO, 500, 0, 60, 0, 5, 5});
    p1.pagado = 2000000;
    p1.vencimientoSaldo = hoy.sumarDias(7);
    repo.registrarFactura(p1);
    CHECK_EQ(p1.total, 3000000LL);
    CHECK_EQ(p1.saldo, 1000000LL);
    caja -= 2000000;
    CHECK(cuadra());

    // Comprobante de uva pagado completo.
    Factura u1;
    u1.clienteId = prod.id;
    u1.fecha = hoy;
    u1.lineas.push_back({CAFE_UVA, 1000, 0, 9, 0, 0, 0});
    u1.pagado = 900000;
    repo.registrarFactura(u1);
    CHECK_EQ(u1.categoria, static_cast<int>(CATEGORIA_UVA));
    CHECK_EQ(u1.saldo, 0LL);
    caja -= 900000;
    CHECK(cuadra());

    // Factura anterior de papel: no toca la caja.
    Factura vieja;
    vieja.clienteId = prod.id;
    vieja.fecha = hoy.sumarDias(-20);
    vieja.lineas.push_back({CAFE_SECO, 100, 0, 55, 0, 1, 1});
    vieja.pagado = 550000;
    vieja.sinCaja = true;
    repo.registrarFactura(vieja);
    CHECK(cuadra());

    // Depósito y venta de una parte al precio del día.
    Deposito dep;
    dep.clienteId = prod.id;
    dep.fecha = hoy;
    dep.tipoCafe = CAFE_SECO;
    dep.libras = 1000;
    repo.registrarDeposito(dep);
    CHECK(cuadra());
    repo.liquidarDeposito(dep.id, hoy, 400, 62, 1364000, std::nullopt, "");  // 400 lb - 45 % = 220 lb x L 62
    caja -= 1364000;
    CHECK(cuadra());

    // Venta a la exportadora: se registra aparte, la caja no cambia.
    Venta v;
    v.clienteId = comp.id;
    v.fecha = hoy;
    v.tipoCafe = CAFE_SECO;
    v.libras = 300;
    v.precioLibra = 70;
    repo.registrarVenta(v);
    CHECK_EQ(v.total, 2100000LL);
    CHECK_EQ(v.saldo, 0LL);
    CHECK(cuadra());

    // Abonos: el beneficio paga parte de lo que debe y cobra lo que le deben.
    FiltroDeudas fp;
    fp.clienteId = prod.id;
    fp.tipo = 1;
    long deudaP1 = 0;
    for (const auto& d : repo.deudas(fp))
        if (d.facturaId == p1.id) deudaP1 = d.id;
    CHECK(deudaP1 > 0);
    repo.registrarAbono(deudaP1, hoy, 400000, "");
    caja -= 400000;
    CHECK(cuadra());
    CHECK_EQ(repo.deudaPorId(deudaP1)->saldo, 600000LL);
    FiltroDeudas fc;
    fc.clienteId = comp.id;
    fc.tipo = 2;
    CHECK_EQ(repo.deudas(fc).size(), static_cast<size_t>(0));  // la venta no deja deudas

    // Bodega: 500 + 400 (depósito vendido) + 100 (anterior) - 300 (venta) = 700 lb de seco propio.
    const Inventario inv = repo.inventario(hoy);
    CHECK_EQ(inv.existencia(CAFE_SECO), 700.0);
    CHECK_EQ(inv.existencia(CAFE_UVA), 1000.0);
    CHECK_EQ(inv.enDeposito[CAFE_SECO], 600.0);

    // Recordatorio y reportes con los datos reales del día.
    repo.recordatorio(hoy);
    const Empresa emp = repo.empresa();
    const ResumenCaja rc = repo.resumenCaja(hoy);
    CHECK(!docCierreCaja(emp, rc, repo.movimientos(hoy)).celdas.empty());
    CHECK(!docComprobanteCompra(emp, *repo.facturaPorId(p1.id), prod).celdas.empty());
    const auto filas = repo.detalleCompras(hoy.sumarDias(-30), hoy);
    CHECK_EQ(filas.size(), static_cast<size_t>(4));  // p1, u1, la anterior y la del depósito
    CHECK(!docReporteCompras(emp, hoy.sumarDias(-30), hoy, repo.facturas(hoy.sumarDias(-30), hoy), filas).tablas.empty());
    CHECK(!docReporteVentas(emp, hoy, hoy, repo.ventas(hoy, hoy)).tablas.empty());
    CHECK(lienzoVenta(emp, repo.ventas(hoy, hoy).at(0), comp).elementos.size() > 20);
    FiltroDeudas todas;
    CHECK(!docDeudasPendientes(emp, repo.deudas(todas), hoy).tablas.empty());
    CHECK(!docReporteGeneral(emp, hoy.sumarDias(-30), hoy, resumirPorDia(filas)).tablas.empty());

    // Cierre: lo contado es igual a lo esperado, sin diferencia.
    repo.cerrarCaja(hoy, caja, "todo bien");
    const auto ci = repo.cierre(hoy);
    CHECK(ci.has_value());
    CHECK_EQ(ci->saldoEsperado, caja);
    CHECK_EQ(ci->diferencia, 0LL);
    CHECK(!docReporteCaja(emp, hoy, hoy, repo.cierres(hoy, hoy)).tablas.empty());
    // Con la caja cerrada ya no se puede pagar desde ella.
    Factura tarde = u1;
    tarde.id = 0;
    CHECK_ERROR_NEGOCIO(repo.registrarFactura(tarde));
    CHECK_ERROR_NEGOCIO(repo.registrarMovimientoManual(hoy, TipoMovimiento::Egreso, 100, "x"));
    // Reabrir y volver a cerrar.
    repo.reabrirCaja(hoy);
    CHECK(!repo.cierre(hoy).has_value());
    repo.cerrarCaja(hoy, caja - 5000, "faltan L 50");
    CHECK_EQ(repo.cierre(hoy)->diferencia, -5000LL);
    repo.reabrirCaja(hoy);

    // Un cliente con café en depósito no se borra: solo se desactiva (si no, el depósito se perdería).
    Cliente soloDeposito = repo.obtenerORegistrarCliente("0801-1988-33333", "Luis Cruz", "", 1);
    Deposito dl;
    dl.clienteId = soloDeposito.id;
    dl.fecha = hoy;
    dl.tipoCafe = CAFE_HUMEDO;
    dl.libras = 200;
    repo.registrarDeposito(dl);
    CHECK(repo.eliminarCliente(soloDeposito.id) == ResultadoEliminar::Desactivado);
    CHECK(repo.depositoPorId(dl.id).has_value());

    // Nada con fecha futura.
    const Fecha manana = hoy.sumarDias(1);
    Factura ff = u1;
    ff.id = 0;
    ff.fecha = manana;
    CHECK_ERROR_NEGOCIO(repo.registrarFactura(ff));
    Venta vf = v;
    vf.id = 0;
    vf.fecha = manana;
    CHECK_ERROR_NEGOCIO(repo.registrarVenta(vf));
    Deposito df = dl;
    df.id = 0;
    df.fecha = manana;
    CHECK_ERROR_NEGOCIO(repo.registrarDeposito(df));
    CHECK_ERROR_NEGOCIO(repo.liquidarDeposito(dep.id, manana, 10, 60, 0, std::nullopt, ""));
    CHECK_ERROR_NEGOCIO(repo.registrarMovimientoManual(manana, TipoMovimiento::Ingreso, 100, "x"));
    CHECK_ERROR_NEGOCIO(repo.registrarAbono(deudaP1, manana, 100, ""));
    // Un abono no puede ser de antes que la deuda.
    CHECK_ERROR_NEGOCIO(repo.registrarAbono(deudaP1, hoy.sumarDias(-1), 100, ""));
    // Abonar exactamente el saldo (con centavos) funciona.
    Deuda chica;
    chica.clienteId = prod.id;
    chica.tipo = TipoDeuda::PorCobrar;
    chica.fecha = hoy;
    chica.monto = 30;  // L 0.30: no debe fallar por redondeo
    repo.registrarDeuda(chica, false);
    repo.registrarAbono(chica.id, hoy, 30, "");
    CHECK_EQ(repo.deudaPorId(chica.id)->saldo, 0LL);
    CHECK_ERROR_NEGOCIO(repo.registrarAbono(chica.id, hoy, 1, ""));

    // Textos muy largos (más de lo que cabe en Access) se recortan en vez de fallar.
    const std::string largo(400, 'x');
    Deuda dLarga;
    dLarga.clienteId = prod.id;
    dLarga.tipo = TipoDeuda::PorCobrar;
    dLarga.fecha = hoy;
    dLarga.monto = 10000;
    dLarga.origen = "Préstamo";
    dLarga.concepto = largo;
    // Los préstamos salen de la caja de operaciones: primero se le pone dinero.
    repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 20000, "Fondo de operaciones", CAJA_OPERACIONES);
    repo.registrarDeuda(dLarga, true);
    CHECK_EQ(repo.deudaPorId(dLarga.id)->concepto.size(), static_cast<size_t>(255));
    CHECK_EQ(limitarTexto("  José Peña  ", 4), std::string("José"));
    CHECK_EQ(limitarTexto("ñññ", 2), std::string("ññ"));

    // Bitácora: cada operación del día quedó anotada, con quién la hizo, en orden del más reciente.
    repo.usarEquipo("CAJA-1");
    repo.usarUsuario("cajera");
    repo.anotar("Impresión", "Imprimió el comprobante U-000001", "Impresora: Epson L3250, 1 copia");
    const auto todo = repo.bitacora(hoy, hoy);
    CHECK(todo.size() >= 10);
    CHECK_EQ(todo.front().tipo, std::string("Impresión"));
    CHECK_EQ(todo.front().usuario, std::string("cajera"));
    CHECK_EQ(todo.front().equipo, std::string("CAJA-1"));
    auto hay = [&](const std::string& tipo, const std::string& inicio) {
        for (const auto& e : todo)
            if (e.tipo == tipo && e.accion.rfind(inicio, 0) == 0) return true;
        return false;
    };
    CHECK(hay("Caja", "Abrió la caja"));
    CHECK(hay("Precios", "Guardó los precios"));
    CHECK(hay("Compra", "Registró el comprobante"));
    CHECK(hay("Venta", "Registró la venta"));
    CHECK(hay("Deuda", "Registró una deuda"));
    // Filtros por usuario y por tipo.
    const auto deCajera = repo.bitacora(hoy, hoy, "cajera");
    CHECK_EQ(deCajera.size(), static_cast<size_t>(1));
    for (const auto& e : repo.bitacora(hoy, hoy, "", "Caja")) CHECK_EQ(e.tipo, std::string("Caja"));
    const auto quienes = repo.usuariosEnBitacora();
    CHECK(std::find(quienes.begin(), quienes.end(), "admin") != quienes.end());
    // Una operación rechazada no se anota.
    const size_t antes = repo.bitacora(hoy, hoy).size();
    CHECK_ERROR_NEGOCIO(repo.registrarMovimientoManual(hoy, TipoMovimiento::Egreso, 0, "nada"));
    CHECK_EQ(repo.bitacora(hoy, hoy).size(), antes);
    // Textos largos se recortan sin fallar.
    repo.anotar("Impresión", std::string(400, 'a'), std::string(400, 'b'));
    CHECK_EQ(repo.bitacora(hoy, hoy).front().accion.size(), static_cast<size_t>(255));
    // Sin poder escribir (SOLO CONSULTA), anotar no falla.
    con.soloLectura = true;
    repo.anotar("Impresión", "no se guarda");
    con.soloLectura = false;
    CHECK(repo.bitacora(hoy, hoy).front().accion != "no se guarda");
    repo.usarUsuario("admin");

    // Modo práctica: la copia queda vacía, pero conserva usuarios y configuración, y se puede trabajar en ella.
    const auto usuariosAntes = repo.usuarios().size();
    const std::string empresaAntes = repo.config("EmpresaNombre");
    CHECK(!repo.clientes(true).empty());
    repo.vaciarParaPractica();
    CHECK(repo.clientes(true).empty());
    CHECK(repo.movimientos(hoy).empty());
    CHECK(repo.facturas(Fecha(2000, 1, 1), hoy).empty());
    CHECK(repo.depositos(false).empty());
    CHECK(repo.bitacora(hoy, hoy).empty());
    CHECK_EQ(repo.resumenDeudas(0).porPagar, 0LL);
    CHECK_EQ(repo.usuarios().size(), usuariosAntes);
    CHECK_EQ(repo.config("EmpresaNombre"), empresaAntes);
    {
        Cliente pc;
        pc.nombre = "Cliente de práctica";
        pc.dni = "0801-2000-00001";
        repo.guardarCliente(pc);
        Factura pf;
        pf.clienteId = pc.id;
        pf.fecha = hoy;
        LineaFactura pl{CAFE_SECO, 100, 0, 50, 0};
        pl.descuento = 45;
        pf.lineas = {pl};
        pf.pagado = 0;
        repo.registrarFactura(pf);
        CHECK_EQ(pf.total, 275000LL);  // 55 lb x 50
    }
}

// ---------------------------------------------------------------- Dos cajas y pago de trabajadores
// Las 8 pruebas pedidas: cada caja con su saldo, préstamos y abonos en la de operaciones, pagos a
// trabajadores por día y por hora, anticipos y anulaciones que dejan el historial.
static void pruebasCajasYTrabajadores(db::Conexion& con, db::Dialecto dialecto) {
    db::crearEsquema(con, dialecto);
    Repositorio repo(con, dialecto);
    repo.usarIteracionesHash(1000);
    repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 5));
    repo.usarUsuario("admin");
    const Fecha hoy = Fecha::hoy();
    auto saldo = [&](int caja) { return repo.resumenCaja(hoy, caja).esperado; };
    CHECK_EQ(saldo(CAJA_CAFE), 0LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 0LL);

    // 1. Caja 1: entran L 10,000 y se compra café por L 3,000 -> L 7,000. La caja 2 no cambia.
    repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 1000000, "Dinero para comprar café", CAJA_CAFE);
    Cliente prod = repo.obtenerORegistrarCliente("0801-1980-33333", "Juan Pérez", "", 1);
    Factura f;
    f.clienteId = prod.id;
    f.fecha = hoy;
    f.lineas.push_back({CAFE_UVA, 1000, 0, 3, 0, 0, 0});
    f.pagado = 300000;
    repo.registrarFactura(f);
    CHECK_EQ(f.total, 300000LL);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 0LL);

    // Una salida sin dinero en la caja 2 se detiene (pide autorización).
    Deuda sinFondo;
    sinFondo.clienteId = prod.id;
    sinFondo.tipo = TipoDeuda::PorCobrar;
    sinFondo.fecha = hoy;
    sinFondo.monto = 200000;
    sinFondo.origen = "Préstamo";
    bool pidio = false;
    try {
        repo.registrarDeuda(sinFondo, true);
    } catch (const SaldoInsuficiente&) {
        pidio = true;
    }
    CHECK(pidio);
    CHECK_EQ(repo.deudas(FiltroDeudas{}).size(), static_cast<size_t>(0));

    // Fondo de la caja 2 (por traspaso autorizado desde la caja 1).
    const long tr = repo.traspasarEntreCajas(CAJA_CAFE, hoy, 500000, "Fondo de operaciones");
    CHECK_EQ(saldo(CAJA_CAFE), 200000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 500000LL);
    CHECK_ERROR_NEGOCIO(repo.traspasarEntreCajas(CAJA_CAFE, hoy, 999999999, "Demasiado"));
    // Se anula el traspaso y vuelve; después se fondea con un ingreso directo.
    repo.anularTraspaso(tr, hoy);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 0LL);
    CHECK_ERROR_NEGOCIO(repo.anularTraspaso(tr, hoy));
    repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 1000000, "Fondo de operaciones", CAJA_OPERACIONES);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 1000000LL);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);

    // 2. Préstamo de L 2,000 al cliente: sale de la caja 2; la caja 1 no cambia.
    Deuda prestamo;
    prestamo.clienteId = prod.id;
    prestamo.tipo = TipoDeuda::PorCobrar;
    prestamo.fecha = hoy;
    prestamo.monto = 200000;
    prestamo.origen = "Préstamo";
    repo.registrarDeuda(prestamo, true);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 800000LL);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);
    CHECK_EQ(prestamo.caja(), static_cast<int>(CAJA_OPERACIONES));

    // 3. Abono de L 500 a la deuda de L 2,000: quedan L 1,500 y la caja 2 sube L 500.
    const long ab = repo.registrarAbono(prestamo.id, hoy, 50000, "Primer abono");
    CHECK_EQ(repo.deudaPorId(prestamo.id)->saldo, 150000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 850000LL);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);

    // 4. Trabajador por día: 5 días x L 350 = L 1,750 de la caja 2.
    Trabajador t;
    t.nombre = "Pedro López";
    t.identidad = "0801-1990-44444";
    t.cargo = "Patio";
    t.tarifaDia = 35000;
    t.tarifaHora = 5000;
    repo.guardarTrabajador(t);
    CHECK(t.id > 0);
    Trabajador repetido;
    repetido.nombre = "Otro";
    repetido.identidad = "0801-1990-44444";
    repetido.tarifaDia = 100;
    CHECK_ERROR_NEGOCIO(repo.guardarTrabajador(repetido));
    Trabajador sinTarifa;
    sinTarifa.nombre = "Sin tarifa";
    CHECK_ERROR_NEGOCIO(repo.guardarTrabajador(sinTarifa));

    PagoTrabajador pd;
    pd.trabajadorId = t.id;
    pd.fecha = hoy;
    pd.modalidad = PAGO_POR_DIA;
    pd.cantidad = 5;
    repo.registrarPagoTrabajador(pd, {});
    CHECK_EQ(pd.tarifa, 35000LL);
    CHECK_EQ(pd.bruto, 175000LL);
    CHECK_EQ(pd.neto, 175000LL);
    CHECK_EQ(numeroPagoTrabajador(pd.numero), std::string("PT-000001"));
    CHECK_EQ(saldo(CAJA_OPERACIONES), 675000LL);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);

    // 5. Por hora: 8 h x L 50 = L 400. Acepta decimales (2.5 h).
    PagoTrabajador ph;
    ph.trabajadorId = t.id;
    ph.fecha = hoy;
    ph.modalidad = PAGO_POR_HORA;
    ph.cantidad = 8;
    repo.registrarPagoTrabajador(ph, {});
    CHECK_EQ(ph.bruto, 40000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 635000LL);
    CHECK_EQ(calcularPagoTrabajador(2.5, 5000), 12500LL);

    // La tarifa usada queda copiada en el pago aunque después cambie la del trabajador.
    t.tarifaDia = 40000;
    repo.guardarTrabajador(t);
    CHECK_EQ(repo.pagoTrabajadorPorId(pd.id)->tarifa, 35000LL);

    // 6. Anticipo de L 500: sale de la caja 2 y queda pendiente.
    AnticipoTrabajador an;
    an.trabajadorId = t.id;
    an.fecha = hoy;
    an.monto = 50000;
    repo.registrarAnticipo(an);
    CHECK_EQ(numeroAnticipoTrabajador(an.numero), std::string("AT-000001"));
    CHECK_EQ(saldo(CAJA_OPERACIONES), 585000LL);
    CHECK_EQ(repo.anticipos(t.id, true).size(), static_cast<size_t>(1));
    auto rt = repo.resumenTrabajador(t.id);
    CHECK_EQ(rt.anticiposEntregados, 50000LL);
    CHECK_EQ(rt.anticiposPendientes, 50000LL);
    CHECK_EQ(rt.anticiposDescontados, 0LL);

    // Se descuenta en el siguiente pago: 2 días x L 400 = L 800 - L 500 = L 300 entregados.
    PagoTrabajador pa;
    pa.trabajadorId = t.id;
    pa.fecha = hoy;
    pa.modalidad = PAGO_POR_DIA;
    pa.cantidad = 2;
    repo.registrarPagoTrabajador(pa, {an.id});
    CHECK_EQ(pa.bruto, 80000LL);
    CHECK_EQ(pa.anticipos, 50000LL);
    CHECK_EQ(pa.neto, 30000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 555000LL);
    rt = repo.resumenTrabajador(t.id);
    CHECK_EQ(rt.anticiposPendientes, 0LL);
    CHECK_EQ(rt.anticiposDescontados, 50000LL);
    CHECK_EQ(rt.pagos, 3);
    // No se descuenta dos veces ni se anula un anticipo ya descontado.
    PagoTrabajador otra;
    otra.trabajadorId = t.id;
    otra.fecha = hoy;
    otra.cantidad = 1;
    CHECK_ERROR_NEGOCIO(repo.registrarPagoTrabajador(otra, {an.id}));
    CHECK_ERROR_NEGOCIO(repo.anularAnticipo(an.id, "error", hoy));
    // Anticipos mayores que lo ganado no se aceptan.
    AnticipoTrabajador grande;
    grande.trabajadorId = t.id;
    grande.fecha = hoy;
    grande.monto = 100000;
    repo.registrarAnticipo(grande);
    PagoTrabajador corto;
    corto.trabajadorId = t.id;
    corto.fecha = hoy;
    corto.modalidad = PAGO_POR_HORA;
    corto.cantidad = 1;
    CHECK_ERROR_NEGOCIO(repo.registrarPagoTrabajador(corto, {grande.id}));
    repo.anularAnticipo(grande.id, "Se lo devolvió", hoy);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 555000LL);
    CHECK(repo.anticipoPorId(grande.id)->anulado);

    // 7. Independencia: después de todo esto la caja 1 sigue igual; cada caja ve solo lo suyo.
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);
    for (const auto& m : repo.movimientos(hoy, CAJA_CAFE)) CHECK(m.origen != "PAGO_TRABAJADOR" && m.origen != "PRESTAMO");
    for (const auto& m : repo.movimientos(hoy, CAJA_OPERACIONES)) CHECK(m.origen != "COMPRA");
    // Cerrar una caja no cierra la otra.
    repo.cerrarCaja(hoy, 700000, "", CAJA_CAFE);
    CHECK(repo.cajaBloqueada(hoy, CAJA_CAFE));
    CHECK(!repo.cajaBloqueada(hoy, CAJA_OPERACIONES));
    repo.reabrirCaja(hoy, CAJA_CAFE);

    // 8. Anular revierte el efecto y deja el historial.
    const size_t movsAntes = repo.movimientos(hoy, CAJA_OPERACIONES).size();
    repo.anularPagoTrabajador(pa.id, "Se pagó mal", hoy);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 585000LL);
    CHECK(repo.pagoTrabajadorPorId(pa.id)->anulado);
    CHECK_EQ(repo.anticipos(t.id, true).size(), static_cast<size_t>(1));  // el anticipo vuelve a quedar pendiente
    CHECK_ERROR_NEGOCIO(repo.anularPagoTrabajador(pa.id, "otra vez", hoy));
    repo.anularAbono(ab, hoy);
    CHECK_EQ(repo.deudaPorId(prestamo.id)->saldo, 200000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 535000LL);
    repo.anularDeuda(prestamo.id, hoy);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 735000LL);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);
    CHECK_EQ(repo.movimientos(hoy, CAJA_OPERACIONES).size(), movsAntes + 3);  // nada se borró
    CHECK_EQ(repo.pagosTrabajadores(hoy, hoy, t.id).size(), static_cast<size_t>(3));

    // Desactivar: ya no aparece en la lista ni se le puede pagar, pero conserva su historial.
    repo.activarTrabajador(t.id, false);
    CHECK_EQ(repo.trabajadores().size(), static_cast<size_t>(0));
    CHECK_EQ(repo.trabajadores(true).size(), static_cast<size_t>(1));
    CHECK_ERROR_NEGOCIO(repo.registrarPagoTrabajador(otra, {}));
    CHECK_EQ(repo.resumenTrabajador(t.id).pagos, 2);

    // Una venta se anota aparte: no mueve ninguna de las dos cajas.
    Venta v;
    v.fecha = hoy;
    v.tipoCafe = CAFE_SECO;
    v.libras = 100;
    v.precioLibra = 70;
    repo.registrarVenta(v);
    CHECK_EQ(saldo(CAJA_CAFE), 700000LL);
    CHECK_EQ(saldo(CAJA_OPERACIONES), 735000LL);
}

// ---------------------------------------------------------------- Base de antes de separar las cajas
// Un préstamo y su abono pasan a la caja de operaciones; la compra y el abono de un comprobante se quedan en
// la de café. El cierre viejo (contado con las dos juntas) se respeta: la suma de las dos cajas da lo contado.
static void pruebasMigracionCajas(db::Conexion& con, db::Dialecto dialecto) {
    const std::string pk = dialecto == db::Dialecto::Access ? "COUNTER PRIMARY KEY" : "INTEGER PRIMARY KEY AUTOINCREMENT";
    con.ejecutar("CREATE TABLE MovimientosCaja (Id " + pk +
                 ", Fecha DATETIME NOT NULL, Hora TEXT(8) NOT NULL, Tipo LONG NOT NULL, Origen TEXT(20) NOT NULL, "
                 "Concepto TEXT(255) NOT NULL, Referencia TEXT(50), Monto CURRENCY NOT NULL, Categoria LONG, Usuario TEXT(50))");
    con.ejecutar(
        "CREATE TABLE CierresCaja (Fecha DATETIME NOT NULL PRIMARY KEY, Hora TEXT(8), SaldoInicial CURRENCY NOT NULL, "
        "Ingresos CURRENCY NOT NULL, Egresos CURRENCY NOT NULL, SaldoEsperado CURRENCY NOT NULL, "
        "EfectivoContado CURRENCY NOT NULL, Diferencia CURRENCY NOT NULL, Notas TEXT(255), Usuario TEXT(50))");
    con.ejecutar("CREATE TABLE Deudas (Id LONG NOT NULL PRIMARY KEY, ClienteId LONG NOT NULL, Tipo LONG NOT NULL, "
                 "Origen TEXT(30) NOT NULL, FacturaId LONG, VentaId LONG, Fecha DATETIME NOT NULL, Vencimiento DATETIME, "
                 "Monto CURRENCY NOT NULL, Saldo CURRENCY NOT NULL, Concepto TEXT(255), AfectoCaja LONG NOT NULL, "
                 "Anulada LONG NOT NULL, Categoria LONG, Usuario TEXT(50))");
    const Fecha hoy = Fecha::hoy();
    const Fecha ant = hoy.sumarDias(-2);
    auto mov = [&](int tipo, const char* origen, const char* ref, Centavos monto) {
        con.preparar("INSERT INTO MovimientosCaja (Fecha, Hora, Tipo, Origen, Concepto, Referencia, Monto, Categoria) "
                     "VALUES (?, '08:00:00', ?, ?, ?, ?, ?, 0)")
            .pFecha(ant)
            .pEntero(tipo)
            .pTexto(origen)
            .pTexto(origen)
            .pTexto(ref)
            .pDinero(monto)
            .ejecutar();
    };
    mov(1, "MANUAL", "", 1000000);
    mov(2, "PRESTAMO", "Deuda #1", 200000);
    mov(1, "ABONO", "Deuda #1", 50000);
    mov(2, "COMPRA", "P-000001", 300000);
    mov(1, "ABONO", "Deuda #2", 10000);
    auto deuda = [&](long id, const char* origen, long facturaId, Centavos monto, Centavos saldo) {
        auto s = con.preparar("INSERT INTO Deudas (Id, ClienteId, Tipo, Origen, FacturaId, VentaId, Fecha, Monto, Saldo, "
                              "Concepto, AfectoCaja, Anulada, Categoria) VALUES (?, 1, ?, ?, ?, NULL, ?, ?, ?, ?, 1, 0, 2)");
        s.pEntero(id).pEntero(facturaId ? 1 : 2).pTexto(origen);
        if (facturaId)
            s.pEntero(facturaId);
        else
            s.pNulo();
        s.pFecha(ant).pDinero(monto).pDinero(saldo).pTexto(origen).ejecutar();
    };
    deuda(1, "Préstamo", 0, 200000, 150000);
    deuda(2, "Compra", 5, 100000, 90000);
    con.preparar("INSERT INTO CierresCaja (Fecha, Hora, SaldoInicial, Ingresos, Egresos, SaldoEsperado, EfectivoContado, "
                 "Diferencia) VALUES (?, '18:00:00', 0, 10600, 5000, 5600, 5600, 0)")
        .pFecha(ant)
        .ejecutar();

    db::crearEsquema(con, dialecto);
    Repositorio repo(con, dialecto);
    repo.usarUsuario("admin");
    const Cliente cli = repo.obtenerORegistrarCliente("0801-1970-55555", "Ana Ruiz", "", 1);
    con.preparar("UPDATE Deudas SET ClienteId = ?").pEntero(cli.id).ejecutar();
    const auto movs1 = repo.movimientos(ant, CAJA_CAFE);
    const auto movs2 = repo.movimientos(ant, CAJA_OPERACIONES);
    CHECK_EQ(movs1.size(), static_cast<size_t>(3));  // manual, compra y abono del comprobante
    CHECK_EQ(movs2.size(), static_cast<size_t>(2));  // préstamo y su abono
    CHECK_EQ(repo.deudaPorId(1)->caja(), static_cast<int>(CAJA_OPERACIONES));
    CHECK_EQ(repo.deudaPorId(2)->caja(), static_cast<int>(CAJA_CAFE));
    // Lo contado en el cierre viejo (L 5,600) queda repartido entre las dos cajas.
    const Centavos s1 = repo.saldoInicial(hoy, CAJA_CAFE);
    const Centavos s2 = repo.saldoInicial(hoy, CAJA_OPERACIONES);
    CHECK_EQ(s2, -150000LL);
    CHECK_EQ(s1, 710000LL);
    CHECK_EQ(s1 + s2, 560000LL);
    // Ese día queda cerrado en las dos cajas y no se puede reabrir (se contó junto).
    CHECK(repo.cajaBloqueada(ant, CAJA_CAFE));
    CHECK(repo.cajaBloqueada(ant, CAJA_OPERACIONES));
    CHECK(repo.cierre(ant, CAJA_CAFE)->combinado);
    CHECK_ERROR_NEGOCIO(repo.reabrirCaja(ant, CAJA_CAFE));
    CHECK(!repo.diaSinCerrar(hoy, CAJA_CAFE).has_value());
    CHECK(!repo.diaSinCerrar(hoy, CAJA_OPERACIONES).has_value());
    // Volver a abrir la base no repite la migración.
    db::crearEsquema(con, dialecto);
    CHECK_EQ(repo.movimientos(ant, CAJA_OPERACIONES).size(), static_cast<size_t>(2));
}


// ====================================================================== Teléfonos (servidor web y API)
static PeticionWeb peticion(const std::string& metodo, const std::string& ruta, const std::string& cuerpo = "",
                            const std::string& ficha = "") {
    PeticionWeb p;
    p.metodo = metodo;
    const size_t q = ruta.find('?');
    p.ruta = ruta.substr(0, q);
    if (q != std::string::npos) {
        const std::string c = ruta.substr(q + 1);
        const size_t ig = c.find('=');
        p.consulta[c.substr(0, ig)] = decodificarUrl(c.substr(ig + 1));
    }
    p.cuerpo = cuerpo;
    p.ip = "192.168.1.50";
    if (!ficha.empty()) p.encabezados["x-ficha"] = ficha;
    return p;
}

static void pruebasServidorWeb() {
    PeticionWeb p;
    const std::string pet = "POST /api/calcular?q=Juan%20P%C3%A9rez&x=1+2 HTTP/1.1\r\nHost: a\r\nContent-Length: 7\r\nX-Ficha: abc\r\n\r\n{\"a\":1}";
    CHECK(parsearPeticion(pet.substr(0, 30), p) == ResultadoParseo::Incompleta);
    CHECK(parsearPeticion(pet.substr(0, pet.size() - 2), p) == ResultadoParseo::Incompleta);
    CHECK(parsearPeticion(pet, p) == ResultadoParseo::Completa);
    CHECK_EQ(p.metodo, std::string("POST"));
    CHECK_EQ(p.ruta, std::string("/api/calcular"));
    CHECK_EQ(p.consulta["q"], std::string("Juan Pérez"));
    CHECK_EQ(p.consulta["x"], std::string("1 2"));
    CHECK_EQ(p.encabezado("X-FICHA"), std::string("abc"));
    CHECK_EQ(p.cuerpo, std::string("{\"a\":1}"));
    CHECK(parsearPeticion("GET / HTTP/1.1\r\nContent-Length: 99999999\r\n\r\n", p) == ResultadoParseo::Grande);
    CHECK(parsearPeticion("BASURA\r\n\r\n", p) == ResultadoParseo::Invalida);
    CHECK(esIpLocal("192.168.0.10"));
    CHECK(esIpLocal("10.1.2.3"));
    CHECK(esIpLocal("172.20.0.1"));
    CHECK(esIpLocal("127.0.0.1"));
    CHECK(!esIpLocal("172.32.0.1"));
    CHECK(!esIpLocal("8.8.8.8"));
    CHECK(!esIpLocal("192.168.1"));
    CHECK_EQ(fichaAleatoria(8).size(), static_cast<size_t>(16));
    CHECK(fichaAleatoria() != fichaAleatoria());
    RespuestaWeb r;
    r.cuerpo = "{}";
    const std::string t = serializarRespuesta(r);
    CHECK(t.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
    CHECK(t.find("Content-Length: 2\r\n") != std::string::npos);

#ifndef _WIN32
    // Ida y vuelta de verdad por la red (en la misma computadora).
    ServidorWeb srv;
    std::string error;
    int puerto = 0;
    for (int intento = 0; intento < 20 && !srv.activo(); ++intento) {
        puerto = 18700 + intento;
        srv.iniciar(puerto, [](const PeticionWeb& p) {
            RespuestaWeb r;
            r.cuerpo = "{\"ruta\":" + jsonTexto(p.ruta) + ",\"cuerpo\":" + jsonTexto(p.cuerpo) + "}";
            return r;
        }, error);
    }
    CHECK(srv.activo());
    if (srv.activo()) {
        ServidorWeb otro;
        CHECK(!otro.iniciar(puerto, [](const PeticionWeb&) { return RespuestaWeb(); }, error));  // puerto ocupado
        CHECK(error.find("ocupado") != std::string::npos);
        const std::string orden = "curl -s -m 5 -X POST --data-binary 'hola' http://127.0.0.1:" + std::to_string(puerto) + "/api/eco";
        FILE* f = popen(orden.c_str(), "r");
        std::string salida;
        char b[256];
        while (f && fgets(b, sizeof b, f)) salida += b;
        if (f) pclose(f);
        CHECK_EQ(salida, std::string("{\"ruta\":\"/api/eco\",\"cuerpo\":\"hola\"}"));
        srv.detener();
        CHECK(!srv.activo());
    }
#endif
}

static void pruebasMovil(db::Conexion& con, db::Dialecto dialecto) {
    db::crearEsquema(con, dialecto);
    Repositorio repo(con, dialecto);
    repo.usarIteracionesHash(1000);
    repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 7));
    repo.usarUsuario("admin");
    const Fecha hoy = Fecha::hoy();
    PreciosDia pr;
    pr.fecha = hoy;
    pr.precioLibra[CAFE_UVA] = 8.5;
    pr.precioLibra[CAFE_HUMEDO] = 30;   // L 3,000 / qq
    pr.precioLibra[CAFE_SECO] = 60;     // L 6,000 / qq
    repo.guardarPrecios(pr);
    repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 5000000, "Fondo", CAJA_CAFE);
    const Cliente juan = repo.obtenerORegistrarCliente("0801-1980-33333", "Juan Pérez", "", CLIENTE_PRODUCTOR);
    repo.obtenerORegistrarCliente("0801-1981-44444", "María López", "", CLIENTE_PRODUCTOR);

    ApiMovil api(repo);
    // Sin ingresar no se puede nada.
    CHECK_EQ(api.atender(peticion("GET", "/api/estado")).estado, 401);
    CHECK_EQ(api.atender(peticion("GET", "/api/estado", "", "inventada")).estado, 401);
    // Contraseña equivocada, y bloqueo después de 5 intentos.
    CHECK_EQ(api.atender(peticion("POST", "/api/ingresar", "{\"usuario\":\"admin\",\"contrasena\":\"mala\"}")).estado, 401);
    for (int i = 0; i < 4; ++i) api.atender(peticion("POST", "/api/ingresar", "{\"usuario\":\"admin\",\"contrasena\":\"mala\"}"));
    CHECK_EQ(api.atender(peticion("POST", "/api/ingresar", std::string("{\"usuario\":\"admin\",\"contrasena\":\"") +
                                                                CONTRASENA_INICIAL + "\"}")).estado, 429);
    ApiMovil api2(repo);  // otra vez (como al reiniciar el programa)
    CHECK_EQ(api2.atender(peticion("POST", "/api/ingresar", "{basura")).estado, 400);
    const ResultadoMovil in = api2.atender(peticion("POST", "/api/ingresar", std::string("{\"usuario\":\"admin\",\"contrasena\":\"") +
                                                                                 CONTRASENA_INICIAL + "\"}"));
    CHECK_EQ(in.estado, 200);
    const std::string ficha = in.cuerpo["ficha"].texto();
    CHECK_EQ(ficha.size(), static_cast<size_t>(48));
    CHECK_EQ(api2.sesionesAbiertas(), static_cast<size_t>(1));

    // Estado: precios del día en su unidad (uva por libra, pergamino por quintal) y descuentos.
    const ResultadoMovil est = api2.atender(peticion("GET", "/api/estado", "", ficha));
    CHECK_EQ(est.estado, 200);
    CHECK(est.cuerpo["preciosHoy"].booleano());
    CHECK_EQ(est.cuerpo["tipos"].tamano(), static_cast<size_t>(3));
    CHECK_EQ(est.cuerpo["tipos"][static_cast<size_t>(0)]["precio"].numero(), 8.5);
    CHECK_EQ(est.cuerpo["tipos"][static_cast<size_t>(0)]["unidad"].texto(), std::string("lb"));
    CHECK_EQ(est.cuerpo["tipos"][2]["precio"].numero(), 6000.0);
    CHECK_EQ(est.cuerpo["tipos"][2]["unidad"].texto(), std::string("qq"));
    CHECK_EQ(est.cuerpo["tipos"][1]["descuento"].numero(), DESCUENTO_HUMEDO_PREDETERMINADO);
    CHECK_EQ(est.cuerpo["siguientePergamino"].texto(), numeroFactura(CATEGORIA_PERGAMINO, 1));

    // Buscar productores: por nombre (sin acentos) o por DNI.
    CHECK_EQ(api2.atender(peticion("GET", "/api/clientes?q=perez", "", ficha)).cuerpo["clientes"].tamano(), static_cast<size_t>(1));
    const ResultadoMovil porDni = api2.atender(peticion("GET", "/api/clientes?q=1981", "", ficha));
    const Json& primero = porDni.cuerpo["clientes"][static_cast<size_t>(0)];
    CHECK_EQ(primero["nombre"].texto(), std::string("María López"));
    CHECK_EQ(api2.atender(peticion("GET", "/api/clientes?q=zz", "", ficha)).cuerpo["clientes"].tamano(), static_cast<size_t>(0));

    // Productor nuevo desde el teléfono (DNI validado); si ya existe, se usa el mismo.
    CHECK_EQ(api2.atender(peticion("POST", "/api/clientes", "{\"nombre\":\"Pedro\",\"dni\":\"123\"}", ficha)).estado, 400);
    const ResultadoMovil nc = api2.atender(peticion("POST", "/api/clientes",
                                                    "{\"nombre\":\"Pedro Gómez\",\"dni\":\"0801199012345\",\"telefono\":\"9999-1111\"}", ficha));
    CHECK_EQ(nc.estado, 200);
    CHECK(!nc.cuerpo["existia"].booleano());
    CHECK_EQ(nc.cuerpo["cliente"]["dni"].texto(), std::string("0801-1990-12345"));
    CHECK(api2.atender(peticion("POST", "/api/clientes", "{\"nombre\":\"Otro\",\"dni\":\"0801-1990-12345\"}", ficha))
              .cuerpo["existia"].booleano());

    // Cálculo: pergamino seco, 10 sacos, bruto 1,010 lb -> tara 10 (1 lb por saco), neto 1,000, 45 % -> 550 lb = 5.50 qq.
    const ResultadoMovil cal = api2.atender(peticion("POST", "/api/calcular", "{\"tipo\":3,\"bruto\":\"1,010\",\"sacos\":10}", ficha));
    CHECK_EQ(cal.estado, 200);
    CHECK_EQ(cal.cuerpo["tara"].numero(), 10.0);
    CHECK_EQ(cal.cuerpo["neto"].numero(), 1000.0);
    CHECK_EQ(cal.cuerpo["pagar"].numero(), 550.0);
    CHECK_EQ(cal.cuerpo["subtotal"].entero(), 3300000LL);  // 5.5 qq x L 6,000
    // Igual que en la computadora: misma línea, mismo subtotal.
    LineaFactura ref{CAFE_SECO, 1000, 0, 60, 0, 10, 10, 45};
    CHECK_EQ(cal.cuerpo["subtotal"].entero(), static_cast<long long>(calcularSubtotal(ref.librasPagadas(), ref.precioLibra)));
    CHECK_EQ(api2.atender(peticion("POST", "/api/calcular", "{\"tipo\":3,\"bruto\":10,\"tara\":10}", ficha)).estado, 400);
    CHECK_EQ(api2.atender(peticion("POST", "/api/calcular", "{\"tipo\":1,\"bruto\":100,\"sacos\":1.5}", ficha)).estado, 400);
    CHECK_EQ(api2.atender(peticion("POST", "/api/calcular", "{\"tipo\":2,\"bruto\":100,\"descuento\":100}", ficha)).estado, 400);
    CHECK_EQ(api2.atender(peticion("POST", "/api/calcular", "{\"tipo\":9,\"bruto\":100}", ficha)).estado, 400);
    // Precio escrito a mano (por quintal en el pergamino).
    CHECK_EQ(api2.atender(peticion("POST", "/api/calcular", "{\"tipo\":3,\"bruto\":1000,\"descuento\":0,\"precio\":5000}", ficha))
                 .cuerpo["subtotal"].entero(), 5000000LL);

    // Comprobante: se guarda con las reglas de la computadora, a nombre del usuario del teléfono.
    const std::string cuerpo = "{\"clave\":\"c1\",\"clienteId\":" + std::to_string(juan.id) +
                               ",\"lineas\":[{\"tipo\":3,\"bruto\":1010,\"sacos\":10},{\"tipo\":2,\"bruto\":500}],"
                               "\"pagado\":20000,\"vence\":\"" + hoy.sumarDias(7).iso() + "\",\"observaciones\":\"Desde el celular\"}";
    const ResultadoMovil comp = api2.atender(peticion("POST", "/api/comprobante", cuerpo, ficha));
    CHECK_EQ(comp.estado, 200);
    CHECK(comp.facturaId > 0);
    CHECK_EQ(comp.cuerpo["numero"].texto(), numeroFactura(CATEGORIA_PERGAMINO, 1));
    CHECK(comp.aviso.find("Juan Pérez") != std::string::npos);
    const auto f = repo.facturaPorId(comp.facturaId);
    CHECK(f.has_value());
    if (f) {
        CHECK_EQ(f->lineas.size(), static_cast<size_t>(2));
        CHECK_EQ(f->pagado, 2000000LL);
        CHECK_EQ(f->total, 3300000LL + calcularSubtotal(LineaFactura{CAFE_HUMEDO, 500, 0, 30, 0, 0, 0, 52}.librasPagadas(), 30));
        CHECK(f->saldo > 0);
        CHECK(f->vencimientoSaldo.has_value());
        CHECK_EQ(f->usuario, std::string("admin"));
        CHECK_EQ(f->observaciones, std::string("Desde el celular"));
    }
    // Si el teléfono reintenta (se cortó el Wi-Fi), no se guarda dos veces.
    const ResultadoMovil rep = api2.atender(peticion("POST", "/api/comprobante", cuerpo, ficha));
    CHECK(rep.cuerpo["repetido"].booleano());
    CHECK_EQ(rep.facturaId, 0L);
    CHECK_EQ(repo.siguienteNumeroFactura(CATEGORIA_PERGAMINO), 2L);
    // Uva y pergamino no van juntos; sin productor no se guarda; pagado de más tampoco.
    const std::string base = "{\"clienteId\":" + std::to_string(juan.id) + ",\"lineas\":";
    CHECK_EQ(api2.atender(peticion("POST", "/api/comprobante", base + "[{\"tipo\":1,\"bruto\":100},{\"tipo\":3,\"bruto\":100}]}", ficha)).estado, 400);
    CHECK_EQ(api2.atender(peticion("POST", "/api/comprobante", "{\"lineas\":[{\"tipo\":1,\"bruto\":100}]}", ficha)).estado, 400);
    CHECK_EQ(api2.atender(peticion("POST", "/api/comprobante", base + "[{\"tipo\":1,\"bruto\":100}],\"pagado\":999999}", ficha)).estado, 400);
    CHECK_EQ(api2.atender(peticion("POST", "/api/comprobante", base + "[]}", ficha)).estado, 400);
    // Sin "pagado" se paga todo. Uva: 100 lb x 8.5 = L 850.
    const ResultadoMovil uva = api2.atender(peticion("POST", "/api/comprobante", base + "[{\"tipo\":1,\"bruto\":100}]}", ficha));
    CHECK_EQ(uva.estado, 200);
    CHECK_EQ(uva.cuerpo["numero"].texto(), numeroFactura(CATEGORIA_UVA, 1));
    CHECK(!uva.cuerpo["haySaldo"].booleano());
    // Como en la computadora, pagar más de lo que hay en la caja se permite, pero se avisa.
    CHECK_EQ(est.cuerpo["caja"].entero(), 5000000LL);
    const ResultadoMovil sinCaja = api2.atender(peticion("POST", "/api/comprobante", base + "[{\"tipo\":1,\"bruto\":900000}]}", ficha));
    CHECK_EQ(sinCaja.estado, 200);
    CHECK(sinCaja.cuerpo["avisoCaja"].texto().find("negativo") != std::string::npos);
    CHECK(sinCaja.aviso.find("negativo") != std::string::npos);
    CHECK(!uva.cuerpo.tiene("avisoCaja"));

    // Depósito: peso neto con la tara de los sacos, sin pagar nada.
    const Centavos cajaAntes = repo.resumenCaja(hoy).esperado;
    const ResultadoMovil dep = api2.atender(peticion("POST", "/api/deposito",
        "{\"clave\":\"d1\",\"clienteId\":" + std::to_string(juan.id) + ",\"tipo\":3,\"bruto\":2000,\"sacos\":20,\"observaciones\":\"Bodega 2\"}", ficha));
    CHECK_EQ(dep.estado, 200);
    CHECK(dep.depositoId > 0);
    const auto d = repo.depositoPorId(dep.depositoId);
    CHECK(d.has_value());
    if (d) {
        CHECK_EQ(d->libras, 1980.0);
        CHECK_EQ(d->tara, 20.0);
        CHECK_EQ(d->sacos, 20);
    }
    CHECK_EQ(repo.resumenCaja(hoy).esperado, cajaAntes);
    CHECK_EQ(api2.atender(peticion("POST", "/api/deposito", "{\"clave\":\"d1\",\"clienteId\":" + std::to_string(juan.id) +
                                                              ",\"tipo\":3,\"bruto\":2000}", ficha)).depositoId, 0L);
    CHECK_EQ(api2.atender(peticion("POST", "/api/deposito", "{\"clienteId\":0,\"tipo\":3,\"bruto\":2000}", ficha)).estado, 400);

    // Reimprimir pide a la computadora que imprima otra vez.
    const ResultadoMovil re = api2.atender(peticion("POST", "/api/reimprimir", "{\"tipo\":\"deposito\",\"id\":" + std::to_string(dep.depositoId) + "}", ficha));
    CHECK(re.reimpresion);
    CHECK_EQ(re.depositoId, dep.depositoId);

    // En SOLO CONSULTA solo se puede mirar.
    api2.soloConsulta(true, "otra computadora tiene los datos");
    CHECK_EQ(api2.atender(peticion("POST", "/api/comprobante", base + "[{\"tipo\":1,\"bruto\":10}]}", ficha)).estado, 409);
    CHECK_EQ(api2.atender(peticion("GET", "/api/estado", "", ficha)).estado, 200);
    api2.soloConsulta(false);
    // La bitácora anota lo hecho desde el teléfono.
    bool ingreso = false;
    for (const auto& b : repo.bitacora(hoy, hoy))
        if (b.accion.find("teléfono") != std::string::npos) ingreso = true;
    CHECK(ingreso);
    // Salir y sesiones vencidas.
    api2.vencerSesiones();
    CHECK_EQ(api2.atender(peticion("GET", "/api/estado", "", ficha)).estado, 401);
    // El usuario del programa vuelve a ser el de la computadora.
    CHECK_EQ(repo.usuarioActual(), std::string("admin"));
}

#ifndef _WIN32
// "pruebas --servidor-movil <puerto> <index.html>": servidor de prueba con datos de ejemplo para
// revisar la página del teléfono en un navegador (las impresiones solo se anotan en la consola).
static int servidorMovilDePrueba(int puerto, const std::string& html) {
    db::Conexion con;
    const char* base = std::getenv("TMPDIR");
    const std::string ruta = std::string(base ? base : "/tmp") + "/servidor_movil.db";
    std::remove(ruta.c_str());
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    db::crearEsquema(con, db::Dialecto::SQLite);
    Repositorio repo(con, db::Dialecto::SQLite);
    repo.usarIteracionesHash(1000);
    repo.asegurarUsuarioMaestro(std::vector<uint8_t>(16, 7));
    repo.usarUsuario("admin");
    const Fecha hoy = Fecha::hoy();
    PreciosDia pr;
    pr.fecha = hoy;
    pr.precioLibra[CAFE_UVA] = 10.5;
    pr.precioLibra[CAFE_HUMEDO] = 31.5;
    pr.precioLibra[CAFE_SECO] = 62;
    repo.guardarPrecios(pr);
    repo.registrarMovimientoManual(hoy, TipoMovimiento::Ingreso, 10000000, "Fondo", CAJA_CAFE);
    repo.obtenerORegistrarCliente("0801-1980-33333", "Juan Antonio Pérez Hernández", "9999-0000", CLIENTE_PRODUCTOR);
    repo.obtenerORegistrarCliente("0801-1981-44444", "María López", "", CLIENTE_PRODUCTOR);
    repo.obtenerORegistrarCliente("1201-1975-00321", "José Pérez Mejía", "", CLIENTE_PRODUCTOR);
    ApiMovil api(repo);
    std::mutex m;
    ServidorWeb srv;
    std::string error;
    if (!srv.iniciar(puerto, [&](const PeticionWeb& p) {
            RespuestaWeb r;
            if (p.ruta == "/" || p.ruta == "/index.html") {
                std::ifstream f(html, std::ios::binary);
                std::stringstream ss;
                ss << f.rdbuf();
                r.tipo = "text/html; charset=utf-8";
                r.cuerpo = ss.str();
                return r;
            }
            std::lock_guard<std::mutex> l(m);
            ResultadoMovil res = api.atender(p);
            if (res.facturaId || res.depositoId) {
                res.cuerpo["impreso"] = true;
                res.cuerpo["impresora"] = "Impresora de prueba";
                std::cout << "IMPRIMIR " << (res.facturaId ? "comprobante " : "deposito ")
                          << (res.facturaId ? res.facturaId : res.depositoId) << " | " << res.aviso << std::endl;
            }
            r.estado = res.estado;
            r.cuerpo = res.cuerpo.serializar();
            return r;
        }, error)) {
        std::cout << error << "\n";
        return 1;
    }
    std::cout << "Servidor en http://127.0.0.1:" << puerto << "/" << std::endl;
    for (;;) std::this_thread::sleep_for(std::chrono::seconds(60));
}
#endif

static int ejecutarPruebasBD() {
    db::Conexion con;
#ifdef _WIN32
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    std::wstring ruta = std::wstring(tmp) + L"pruebas_beneficio.accdb";
    DeleteFileW(ruta.c_str());
    const std::string error = db::crearArchivoAccess(ruta);
    if (!error.empty()) {
        std::cout << "No se pudo crear la base de datos de Access: " << error << "\n";
        return 1;
    }
    std::string rutaUtf8 = db::desdeUtf16(std::u16string(reinterpret_cast<const char16_t*>(ruta.c_str())));
    con.abrir(db::cadenaConexionAccess(rutaUtf8));
    pruebasRepositorio(con, db::Dialecto::Access);
    con.cerrar();
    DeleteFileW(ruta.c_str());
    // Depósitos en una base nueva.
    const std::string error2 = db::crearArchivoAccess(ruta);
    if (!error2.empty()) {
        std::cout << "No se pudo crear la base de datos de Access: " << error2 << "\n";
        return 1;
    }
    con.abrir(db::cadenaConexionAccess(rutaUtf8));
    pruebasDepositos(con, db::Dialecto::Access);
    con.cerrar();
    DeleteFileW(ruta.c_str());
    // Un día completo en una base nueva.
    if (!db::crearArchivoAccess(ruta).empty()) return 1;
    con.abrir(db::cadenaConexionAccess(rutaUtf8));
    pruebasDiaCompleto(con, db::Dialecto::Access);
    con.cerrar();
    DeleteFileW(ruta.c_str());
    // Dos cajas y trabajadores en una base nueva.
    if (!db::crearArchivoAccess(ruta).empty()) return 1;
    con.abrir(db::cadenaConexionAccess(rutaUtf8));
    pruebasCajasYTrabajadores(con, db::Dialecto::Access);
    con.cerrar();
    DeleteFileW(ruta.c_str());
    if (!db::crearArchivoAccess(ruta).empty()) return 1;
    con.abrir(db::cadenaConexionAccess(rutaUtf8));
    pruebasMigracionCajas(con, db::Dialecto::Access);
    con.cerrar();
    DeleteFileW(ruta.c_str());
    if (!db::crearArchivoAccess(ruta).empty()) return 1;
    con.abrir(db::cadenaConexionAccess(rutaUtf8));
    pruebasMovil(con, db::Dialecto::Access);
    con.cerrar();
    DeleteFileW(ruta.c_str());
#else
    const char* base = std::getenv("TMPDIR");
    std::string ruta = std::string(base ? base : "/tmp") + "/pruebas_beneficio.db";
    std::remove(ruta.c_str());
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    pruebasRepositorio(con, db::Dialecto::SQLite);
    con.cerrar();
    std::remove(ruta.c_str());
    // Depósitos en una base nueva.
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    pruebasDepositos(con, db::Dialecto::SQLite);
    con.cerrar();
    std::remove(ruta.c_str());
    // Un día completo en una base nueva.
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    pruebasDiaCompleto(con, db::Dialecto::SQLite);
    con.cerrar();
    std::remove(ruta.c_str());
    // Dos cajas y trabajadores en una base nueva.
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    pruebasCajasYTrabajadores(con, db::Dialecto::SQLite);
    con.cerrar();
    std::remove(ruta.c_str());
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    pruebasMigracionCajas(con, db::Dialecto::SQLite);
    con.cerrar();
    std::remove(ruta.c_str());
    con.abrir("Driver=SQLite3;Database=" + ruta + ";");
    pruebasMovil(con, db::Dialecto::SQLite);
    con.cerrar();
    std::remove(ruta.c_str());
#endif
    return 0;
}

// ---------------------------------------------------------------- Vista de los reportes de Excel
// "pruebas --documento <compras|ventas|cierre|deudas|cuenta|caja|general>" escribe en JSON lo que se
// pondría en la plantilla (celdas con nombre y tablas), con datos de ejemplo. Lo usa
// tools/vista_reporte.py para llenar la plantilla y ver cómo queda impreso.
std::string valorJson(const Valor& v) {
    if (std::holds_alternative<std::string>(v)) return jsonTexto(std::get<std::string>(v));
    if (std::holds_alternative<double>(v)) {
        char b[64];
        std::snprintf(b, sizeof b, "%.6f", std::get<double>(v));
        return b;
    }
    if (std::holds_alternative<Fecha>(v)) return "{\"fecha\":" + jsonTexto(std::get<Fecha>(v).iso()) + "}";
    return "null";
}

std::string documentoJson(const Documento& d) {
    std::string j = "{\"plantilla\":" + jsonTexto(d.plantilla) + ",\"celdas\":{";
    for (size_t i = 0; i < d.celdas.size(); ++i)
        j += (i ? "," : "") + jsonTexto(d.celdas[i].first) + ":" + valorJson(d.celdas[i].second);
    j += "},\"tablas\":[";
    for (size_t t = 0; t < d.tablas.size(); ++t) {
        const auto& tb = d.tablas[t];
        j += std::string(t ? "," : "") + "{\"nombre\":" + jsonTexto(tb.nombre) + ",\"formatos\":[";
        for (size_t i = 0; i < tb.formatos.size(); ++i) j += (i ? "," : "") + jsonTexto(tb.formatos[i]);
        j += "],\"filas\":[";
        for (size_t f = 0; f < tb.filas.size(); ++f) {
            j += f ? ",[" : "[";
            for (size_t c = 0; c < tb.filas[f].size(); ++c) j += (c ? "," : "") + valorJson(tb.filas[f][c]);
            j += "]";
        }
        j += "]}";
    }
    return j + "]}";
}

int vistaDocumento(const std::string& tipo) {
    Empresa e;
    e.rtn = "08019002267079";
    e.direccion = "Marcala, La Paz";
    e.telefono = "2764-0000";
    const Fecha hoy(2026, 11, 25), desde(2026, 11, 1);
    struct Prod {
        const char* nombre;
        const char* dni;
    };
    const Prod prods[] = {{"Juan Antonio Pérez Hernández", "0801-1990-12345"},
                          {"María Elena Rodríguez", "1201-1985-00321"},
                          {"José Luis Martínez Cruz", "1208-1979-04567"},
                          {"Ana Lucía Domínguez", "1201-1992-07788"},
                          {"Carlos Humberto Mejía", "1211-1970-01234"}};
    // Compras de ejemplo.
    std::vector<Factura> facturas;
    std::vector<FilaCompra> filas;
    for (int i = 0; i < 10; ++i) {
        Factura f;
        f.id = i + 1;
        f.numero = 101 + i / 2;
        f.fecha = Fecha(2026, 11, 3 + i * 2);
        const Prod& p = prods[i % 5];
        f.clienteNombre = p.nombre;
        f.clienteDni = p.dni;
        const int tipo = i % 3 == 0 ? CAFE_UVA : (i % 3 == 1 ? CAFE_HUMEDO : CAFE_SECO);
        LineaFactura l;
        l.tipoCafe = tipo;
        l.sacos = 2 + i % 4;
        l.tara = l.sacos;
        l.libras = tipo == CAFE_UVA ? 850 + 37 * i : 210 + 13.5 * i;
        l.precioLibra = tipo == CAFE_UVA ? 8.5 : (tipo == CAFE_HUMEDO ? 32 : 46);
        f.lineas.push_back(l);
        f.pagado = 0;
        recalcularFactura(f);
        f.pagado = i % 4 == 3 ? f.total / 2 : f.total;
        recalcularFactura(f);
        facturas.push_back(f);
        FilaCompra fc;
        fc.numero = f.numero;
        fc.categoria = categoriaDe(tipo);
        fc.fecha = f.fecha;
        fc.clienteNombre = p.nombre;
        fc.clienteDni = p.dni;
        fc.linea = f.lineas[0];
        filas.push_back(fc);
    }
    std::vector<Deuda> deudas;
    for (int i = 0; i < 6; ++i) {
        Deuda d;
        d.id = i + 1;
        d.clienteNombre = prods[i % 5].nombre;
        d.clienteDni = prods[i % 5].dni;
        d.tipo = i % 2 ? TipoDeuda::PorCobrar : TipoDeuda::PorPagar;
        d.origen = i % 2 ? "Préstamo" : "Compra";
        d.concepto = i % 2 ? "Préstamo para abono de la finca" : "Saldo del comprobante P-00010" + std::to_string(i);
        d.fecha = Fecha(2026, 11, 2 + i * 3);
        d.vencimiento = Fecha(2026, 11, 20 + i * 2);
        d.monto = (i + 2) * 250000;
        d.saldo = d.monto - (i % 3) * 100000;
        d.categoria = i % 3 == 0 ? CATEGORIA_UVA : CATEGORIA_PERGAMINO;
        deudas.push_back(d);
    }
    Documento doc;
    if (tipo == "compras") {
        doc = docReporteCompras(e, desde, hoy, facturas, filas);
    } else if (tipo == "general") {
        doc = docReporteGeneral(e, Fecha(2026, 10, 1), hoy, resumirPorDia(filas));
    } else if (tipo == "deudas") {
        doc = docDeudasPendientes(e, deudas, hoy);
    } else if (tipo == "cuenta") {
        Cliente c;
        c.nombre = prods[0].nombre;
        c.dni = prods[0].dni;
        c.telefono = "9999-0000";
        std::vector<Deuda> suyas = {deudas[0], deudas[5]};
        Abono a;
        a.fecha = Fecha(2026, 11, 15);
        a.monto = 100000;
        a.nota = "Abono en efectivo";
        doc = docEstadoCuenta(e, c, suyas, {{}, {a}}, hoy);
    } else if (tipo == "ventas") {
        std::vector<Venta> ventas;
        for (int i = 0; i < 4; ++i) {
            Venta v;
            v.numero = i + 1;
            v.fecha = Fecha(2026, 11, 5 + i * 5);
            v.clienteNombre = i % 2 ? "Exportadora del Occidente S.A." : "Café de Marcala S. de R.L.";
            v.clienteDni = "08019002200001";
            v.tipoCafe = CAFE_SECO;
            v.libras = 5000 + 1500 * i;
            v.precioLibra = 52;
            v.total = calcularSubtotal(v.libras, v.precioLibra);
            v.recibido = i == 3 ? v.total / 2 : v.total;
            v.saldo = v.total - v.recibido;
            ventas.push_back(v);
        }
        doc = docReporteVentas(e, desde, hoy, ventas);
    } else if (tipo == "cierre") {
        ResumenCaja r;
        r.fecha = hoy;
        r.apertura = 5000000;
        r.saldoAnterior = 5000000;
        r.saldoInicial = 5000000;
        std::vector<MovimientoCaja> movs;
        const char* conceptos[] = {"Pago de café a Juan Antonio Pérez Hernández", "Pago de café a María Elena Rodríguez",
                                   "Abono de José Luis Martínez Cruz", "Retiro del banco", "Compra de sacos"};
        for (int i = 0; i < 5; ++i) {
            MovimientoCaja m;
            m.fecha = hoy;
            char hora[8];
            std::snprintf(hora, sizeof hora, "%02d:15", 8 + i);
            m.hora = hora;
            m.tipo = (i == 2 || i == 3) ? TipoMovimiento::Ingreso : TipoMovimiento::Egreso;
            m.origen = i < 2 ? "COMPRA" : (i == 2 ? "ABONO" : "MANUAL");
            m.concepto = conceptos[i];
            m.referencia = i < 2 ? "Comprobante P-00010" + std::to_string(i + 1) : "";
            m.monto = (i + 1) * 375000;
            m.usuario = "admin";
            m.categoria = i < 3 ? CATEGORIA_PERGAMINO : 0;
            movs.push_back(m);
            (m.tipo == TipoMovimiento::Ingreso ? r.ingresos : r.egresos) += m.monto;
            (m.tipo == TipoMovimiento::Ingreso ? r.ingresosCuenta : r.egresosCuenta)[m.categoria] += m.monto;
        }
        r.esperado = r.saldoInicial + r.ingresos - r.egresos;
        doc = docCierreCaja(e, r, movs);
    } else if (tipo == "caja") {
        std::vector<CierreCaja> cierres;
        Centavos saldo = 5000000;
        for (int i = 0; i < 6; ++i) {
            CierreCaja c;
            c.fecha = Fecha(2026, 11, 18 + i);
            c.hora = "17:30";
            c.saldoInicial = saldo;
            c.ingresos = 1500000 + i * 120000;
            c.egresos = 1300000 + i * 90000;
            c.saldoEsperado = c.saldoInicial + c.ingresos - c.egresos;
            c.efectivoContado = c.saldoEsperado - (i == 2 ? 5000 : 0);
            c.diferencia = c.efectivoContado - c.saldoEsperado;
            saldo = c.efectivoContado;
            cierres.push_back(c);
        }
        doc = docReporteCaja(e, Fecha(2026, 11, 18), hoy, cierres);
    } else {
        std::cerr << "Tipo desconocido\n";
        return 1;
    }
    std::cout << documentoJson(doc);
    return 0;
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    if (argc > 2 && std::strcmp(argv[1], "--documento") == 0) return vistaDocumento(argv[2]);
#ifndef _WIN32
    if (argc > 3 && std::strcmp(argv[1], "--servidor-movil") == 0) return servidorMovilDePrueba(std::atoi(argv[2]), argv[3]);
#endif
    if (argc > 1 && std::strcmp(argv[1], "--venta") == 0) {
        // Recibo de venta de ejemplo: pruebas --venta | python tools/vista_comprobante.py salida.png
        Empresa e;
        e.rtn = "08019002267079";
        e.direccion = "Marcala, La Paz";
        e.telefono = "2764-0000";
        Venta v;
        v.numero = 15;
        v.fecha = Fecha(2026, 12, 5);
        v.tipoCafe = CAFE_SECO;
        v.libras = 4500;
        v.precioLibra = 68.5;
        v.total = 30825000;
        v.recibido = v.total;
        v.observaciones = "Entregado en camión placa HAB-1234";
        Cliente c;  // venta sin comprador: datos en blanco
        std::cout << lienzoJson(lienzoVenta(e, v, c));
        return 0;
    }
    if (argc > 1 && (std::strcmp(argv[1], "--pago") == 0 || std::strcmp(argv[1], "--anticipo") == 0)) {
        // Comprobantes de trabajador: pruebas --pago | python tools/vista_comprobante.py salida.png
        Empresa e;
        e.rtn = "08019002267079";
        e.direccion = "Marcala, La Paz";
        Trabajador t;
        t.nombre = "Pedro López Martínez";
        t.identidad = "0801-1990-44444";
        t.cargo = "Patio";
        AnticipoTrabajador a;
        a.numero = 3;
        a.fecha = Fecha(2026, 12, 2);
        a.hora = "09:15:00";
        a.monto = 50000;
        a.trabajadorNombre = t.nombre;
        a.observaciones = "Para medicinas";
        if (std::strcmp(argv[1], "--anticipo") == 0) {
            std::cout << lienzoJson(lienzoAnticipoTrabajador(e, a, t));
            return 0;
        }
        PagoTrabajador p;
        p.numero = 12;
        p.fecha = Fecha(2026, 12, 6);
        p.hora = "17:40:00";
        p.trabajadorNombre = t.nombre;
        p.trabajadorIdentidad = t.identidad;
        p.trabajadorCargo = t.cargo;
        p.modalidad = PAGO_POR_DIA;
        p.desde = Fecha(2026, 12, 1);
        p.hasta = Fecha(2026, 12, 6);
        p.cantidad = 5.5;
        p.tarifa = 35000;
        p.bruto = calcularPagoTrabajador(p.cantidad, p.tarifa);
        p.anticipos = a.monto;
        p.neto = p.bruto - p.anticipos;
        std::cout << lienzoJson(lienzoPagoTrabajador(e, p, {a}));
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--deposito") == 0) {
        // Constancia de depósito de ejemplo: pruebas --deposito | python tools/vista_comprobante.py salida.png
        Empresa e;
        e.rtn = "08019002267079";
        e.direccion = "Marcala, La Paz";
        e.telefono = "2764-0000";
        Deposito d;
        d.numero = 7;
        d.fecha = Fecha(2026, 11, 20);
        d.tipoCafe = CAFE_SECO;
        d.libras = 2990;
        d.sacos = 10;
        d.tara = 10;
        d.librasVendidas = 1000;
        d.observaciones = "Bodega 2, al fondo";
        LiquidacionDeposito v;
        v.fecha = Fecha(2026, 12, 2);
        v.facturaNumero = "P-000131";
        v.libras = 1000;
        v.total = 6200000;
        Cliente c;
        c.nombre = "Juan Antonio Pérez Hernández";
        c.dni = "0801-1990-12345";
        c.telefono = "9999-0000";
        std::cout << lienzoJson(lienzoDeposito(e, d, c, {v}));
        return 0;
    }
    if (argc > 2 && std::strcmp(argv[1], "--lienzo") == 0) {
        // Comprobante de ejemplo para revisar el dibujo: pruebas --lienzo <marca 0|1|2>
        Empresa e;
        e.rtn = "08019002267079";
        e.direccion = "Marcala, La Paz";
        e.telefono = "2764-0000";
        Factura f;
        f.numero = 123;
        f.fecha = Fecha(2026, 11, 25);
        f.hora = "10:42:00";
        f.usuario = "admin";
        if (argc > 3 && std::strcmp(argv[3], "uva") == 0) {
            f.lineas.push_back({CAFE_UVA, 1250, 180, 8.5, 0, 25, 25});
        } else {
            f.lineas.push_back({CAFE_SECO, 495, 0, 60.0, 0, 5, 5, 45});
            f.lineas.push_back({CAFE_HUMEDO, 300, 40, 30.0, 0, 6, 6, 52});
        }
        f.pagado = 500000;
        f.vencimientoSaldo = Fecha(2026, 11, 30);
        f.observaciones = "Primera entrega de la cosecha";
        recalcularFactura(f);
        Cliente c;
        c.nombre = "Juan Antonio Pérez Hernández";
        c.dni = "0801-1990-12345";
        c.telefono = "9999-0000";
        std::cout << lienzoJson(lienzoComprobante(e, f, c, std::atoi(argv[2])));
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--informe") == 0) {
        Empresa e;
        ResumenDia hoy, mes, cos;
        hoy.libras[CAFE_UVA] = 3250;
        hoy.libras[CAFE_HUMEDO] = 820;
        hoy.libras[CAFE_SECO] = 1475.5;
        hoy.comprobantesUva = 6;
        hoy.comprobantesPergamino = 4;
        mes = hoy;
        cos = hoy;
        for (int t = 1; t <= 3; ++t) {
            mes.libras[t] *= 18;
            cos.libras[t] *= 41;
        }
        std::cout << lienzoJson(lienzoInformeDia(e, Fecha(2026, 11, 25), hoy, mes, cos, Fecha(2026, 10, 1)));
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--inventario") == 0) {
        Empresa e;
        Inventario inv;
        inv.comprado[CAFE_UVA] = 133250;
        inv.comprado[CAFE_HUMEDO] = 33620;
        inv.comprado[CAFE_SECO] = 60495;
        inv.vendido[CAFE_SECO] = 45000;
        inv.enDeposito[CAFE_SECO] = 2350;
        inv.enDeposito[CAFE_UVA] = 4000;
        std::cout << lienzoJson(lienzoInventario(e, Fecha(2026, 11, 27), inv));
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--nombres") == 0) {
        for (const auto& p : nombresPorPlantilla()) {
            std::cout << p.first;
            for (const auto& n : p.second) std::cout << " " << n;
            std::cout << "\n";
        }
        return 0;
    }
    pruebasFecha();
    pruebasDinero();
    pruebasUnidades();
    pruebasIdentificacion();
    pruebasNumeroLetras();
    pruebasTextoYModelos();
    pruebasSeguridad();
    pruebasSincronizacion();
    pruebasPanel();
    pruebasServidorWeb();
    try {
        if (ejecutarPruebasBD() != 0) return 1;
    } catch (const std::exception& e) {
        std::cout << "EXCEPCIÓN: " << e.what() << "\n";
        return 1;
    }
    std::cout << (g_fallos == 0 ? "OK" : "HAY FALLAS") << ": " << (g_total - g_fallos) << " de " << g_total
              << " comprobaciones correctas.\n";
    return g_fallos == 0 ? 0 : 1;
}
