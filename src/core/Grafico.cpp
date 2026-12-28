#include "core/Grafico.h"

#include <algorithm>
#include <cstdio>

#include "core/NumeroLetras.h"
#include "core/Texto.h"

namespace bu {

namespace {

constexpr uint32_t CAFE = 0x4A1E1B;
constexpr uint32_t NEGRO = 0x1B1B1B;
constexpr uint32_t GRIS = 0x666666;
constexpr uint32_t GRIS_CLARO = 0x9A9A9A;
constexpr uint32_t CREMA = 0xF5EBDD;
constexpr uint32_t ROJO = 0xC00000;
constexpr uint32_t BLANCO = 0xFFFFFF;
constexpr uint32_t UVA = 0x9B1B30;        // rojo cereza
constexpr uint32_t PERGAMINO = 0x8A5A3C;  // café claro

double altoTexto(double puntos) { return puntos * 100.0 / 72.0 * 1.35; }

std::string precio(double p) {
    if (redondear(p, 2) == redondear(p, 4)) return formatoDecimal(p, 2);
    std::string s = formatoDecimal(p, 4);
    while (!s.empty() && s.back() == '0') s.pop_back();
    return s;
}


}  // namespace

// ================================================================ Lienzo
void Lienzo::texto(double x, double y, double ancho, const std::string& t, double puntos, bool negrita, uint32_t color,
                   int alineacion) {
    ElementoGrafico e;
    e.tipo = TipoElemento::Texto;
    e.x = x;
    e.y = y;
    e.ancho = ancho;
    e.alto = altoTexto(puntos);
    e.texto = t;
    e.puntos = puntos;
    e.negrita = negrita;
    e.color = color;
    e.alineacion = alineacion;
    elementos.push_back(e);
}

void Lienzo::parrafo(double x, double y, double ancho, double alto, const std::string& t, double puntos, uint32_t color) {
    texto(x, y, ancho, t, puntos, false, color);
    elementos.back().alto = alto;
    elementos.back().variasLineas = true;
}

void Lienzo::linea(double x1, double y1, double x2, double y2, uint32_t color, double grosor) {
    ElementoGrafico e;
    e.tipo = TipoElemento::Linea;
    e.x = x1;
    e.y = y1;
    e.ancho = x2 - x1;
    e.alto = y2 - y1;
    e.color = color;
    e.grosor = grosor;
    elementos.push_back(e);
}

void Lienzo::rectangulo(double x, double y, double ancho, double alto, uint32_t relleno, uint32_t borde, double grosor) {
    ElementoGrafico e;
    e.tipo = TipoElemento::Rectangulo;
    e.x = x;
    e.y = y;
    e.ancho = ancho;
    e.alto = alto;
    e.relleno = relleno;
    e.color = borde;
    e.grosor = grosor;
    elementos.push_back(e);
}

void Lienzo::imagen(double x, double y, double ancho, double alto, const std::string& nombre) {
    ElementoGrafico e;
    e.tipo = TipoElemento::Imagen;
    e.x = x;
    e.y = y;
    e.ancho = ancho;
    e.alto = alto;
    e.imagen = nombre;
    elementos.push_back(e);
}

// ================================================================ Comprobante de compra
Lienzo lienzoComprobante(const Empresa& e, const Factura& f, const Cliente& c, int marcaAgua) {
    Lienzo l;
    const double izq = 50, der = 800;

    // Marca de agua primero, para que todo lo demás quede encima.
    if (marcaAgua == MARCA_DIAGONAL) l.imagen(115, 330, 620, 620, "marca1");
    if (marcaAgua == MARCA_SELLO) l.imagen(175, 360, 500, 500, "marca2");

    // Encabezado: logo grande al centro y datos de la empresa.
    l.imagen(245, 28, 360, 138, "logo");
    double y = 172;
    if (normalizarBusqueda(e.nombre).find("unimax") == std::string::npos) {
        l.texto(izq, y, der - izq, e.nombre, 14, true, CAFE, ALINEAR_CENTRO);
        y += 26;
    }
    if (!e.lineaDatos().empty()) l.texto(izq, y, der - izq, e.lineaDatos(), 9, false, GRIS, ALINEAR_CENTRO);

    // Título, número y fecha.
    y = 222;
    l.linea(izq, y - 8, der, y - 8, CAFE, 3);
    l.texto(izq, y, 470, "COMPROBANTE DE COMPRA DE CAFÉ", 15, true, NEGRO);
    // Tipo de café bien visible: franja de color con "CAFÉ UVA" o "CAFÉ PERGAMINO".
    const bool uva = f.categoria == CATEGORIA_UVA;
    l.rectangulo(izq, y + 28, 330, 36, uva ? UVA : PERGAMINO);
    l.texto(izq, y + 33, 330, uva ? "CAFÉ UVA" : "CAFÉ PERGAMINO", 18, true, BLANCO, ALINEAR_CENTRO);
    l.texto(540, y, 100, "No.", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y - 4, der - 645, f.numeroTexto(), 18, true, ROJO, ALINEAR_DERECHA);
    l.texto(540, y + 30, 100, "Fecha:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y + 30, der - 645, f.fecha.texto(), 11, false, NEGRO, ALINEAR_DERECHA);
    if (f.anulada) l.texto(390, y + 30, 150, "ANULADO", 20, true, ROJO, ALINEAR_CENTRO);

    // Cliente.
    y = 298;
    l.texto(izq, y, 150, "Productor / cliente:", 10.5, true, CAFE);
    l.texto(205, y - 2, der - 205, c.nombre, 12);
    l.linea(205, y + 22, der, y + 22, GRIS_CLARO);
    y += 34;
    l.texto(izq, y, 150, "DNI / RTN:", 10.5, true, CAFE);
    l.texto(205, y - 2, 220, c.dni, 12);
    l.linea(205, y + 22, 430, y + 22, GRIS_CLARO);
    l.texto(445, y, 80, "Teléfono:", 10.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(535, y - 2, der - 535, c.telefono, 12);
    l.linea(535, y + 22, der, y + 22, GRIS_CLARO);
    y += 34;
    l.texto(izq, y, 150, "RTN:", 10.5, true, CAFE);
    l.texto(205, y - 2, 220, c.rtn, 12);
    l.linea(205, y + 22, 430, y + 22, GRIS_CLARO);
    l.texto(435, y, 90, "Carnet IHCAFE:", 10.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(535, y - 2, der - 535, c.carnet, 12);
    l.linea(535, y + 22, der, y + 22, GRIS_CLARO);

    // Tabla de café pesado: sacos, peso bruto, tara, peso neto y descuento del pergamino
    // (el pago es sobre las libras a pagar = peso neto menos el descuento).
    double finTabla = 0;
    {
        const double col[] = {izq, 182, 222, 296, 346, 420, 482, 564, 648, der};
        // Pesos de la báscula (bruto, tara, neto) en libras. Lo que se paga y el precio: pergamino en
        // quintales, uva en libras (una factura no mezcla uva con pergamino).
        const int tipoU = f.categoria == CATEGORIA_UVA ? CAFE_UVA : CAFE_SECO;
        const bool qq = usaQuintales(tipoU);
        const std::string u = abrevUnidad(tipoU);
        const std::string titulos[] = {"Tipo de café", "Sacos",          "Bruto lb",     "Tara lb", "Neto lb",
                                       "Desc.",        "A pagar " + u, "Precio/" + u, "Subtotal"};
        constexpr int COLUMNAS = 9;
        y = 418;
        const double altoEnc = 30, altoFila = 26;
        l.rectangulo(izq, y, der - izq, altoEnc, CAFE);
        for (int i = 0; i < COLUMNAS; ++i)
            l.texto(col[i], y + 7, col[i + 1] - col[i], titulos[i], 9, true, BLANCO, ALINEAR_CENTRO);
        const double fila = y + altoEnc;
        const int filas = std::max<int>(6, static_cast<int>(f.lineas.size()));
        double neto = 0, tara = 0, pagadas = 0;
        bool hayDescuento = false;
        int sacos = 0;
        auto derecha = [&](int c, double yy, const std::string& t, double tam, bool negrita) {
            l.texto(col[c], yy, col[c + 1] - col[c] - 6, t, tam, negrita, NEGRO, ALINEAR_DERECHA);
        };
        for (int i = 0; i < filas; ++i) {
            const double yf = fila + i * altoFila;
            if (i < static_cast<int>(f.lineas.size())) {
                const LineaFactura& ln = f.lineas[static_cast<size_t>(i)];
                neto += ln.libras;
                tara += ln.tara;
                pagadas += ln.librasPagadas();
                if (ln.descuento > 0) hayDescuento = true;
                sacos += ln.sacos;
                l.texto(col[0] + 6, yf + 6, col[1] - col[0] - 8, nombreTipoCafe(ln.tipoCafe), 9.5);
                if (ln.sacos > 0) derecha(1, yf + 6, std::to_string(ln.sacos), 9.5, false);
                derecha(2, yf + 6, numeroLibras(ln.bruto()), 9.5, false);
                derecha(3, yf + 6, numeroLibras(ln.tara), 9.5, false);
                derecha(4, yf + 6, numeroLibras(ln.libras), 9.5, true);
                derecha(5, yf + 6, ln.descuento > 0 ? formatoPorcentaje(ln.descuento) : "—", 9.5, false);
                derecha(6, yf + 6, numeroPeso(tipoU, ln.librasPagadas()), 9.5, true);
                derecha(7, yf + 6, "L " + precio(precioEnUnidad(tipoU, ln.precioLibra)), 9.5, false);
                derecha(8, yf + 6, formatoLempiras(ln.subtotal), 9.5, false);
            }
            l.linea(izq, yf + altoFila, der, yf + altoFila, GRIS_CLARO);
        }
        const double finFilas = fila + filas * altoFila;
        l.rectangulo(izq, finFilas, der - izq, 30, CREMA);
        l.texto(col[0] + 6, finFilas + 8, col[1] - col[0] - 8, "TOTALES", 9.5, true, NEGRO);
        if (sacos > 0) derecha(1, finFilas + 8, std::to_string(sacos), 9.5, true);
        derecha(2, finFilas + 8, numeroLibras(neto + tara), 9.5, true);
        derecha(3, finFilas + 8, numeroLibras(tara), 9.5, true);
        derecha(4, finFilas + 8, numeroLibras(neto), 9.5, true);
        derecha(6, finFilas + 8, numeroPeso(tipoU, pagadas), 9.5, true);
        l.texto(col[7], finFilas + 8, col[8] - col[7] - 6, "TOTAL:", 10, true, CAFE, ALINEAR_DERECHA);
        l.texto(col[8], finFilas + 6, col[9] - col[8] - 6, formatoLempiras(f.total), 11.5, true, NEGRO, ALINEAR_DERECHA);
        finTabla = finFilas + 30;
        l.rectangulo(izq, y, der - izq, finTabla - y, SIN_COLOR, GRIS, 1.2);
        for (int i = 1; i < COLUMNAS; ++i) l.linea(col[i], y, col[i], finTabla, GRIS_CLARO);
        l.texto(izq, finTabla + 4, der - izq,
                std::string(qq ? "Peso en libras; se paga por quintal (1 qq = 100 lb)." : "Peso en libras.") +
                    " Neto = peso bruto - tara (sacos)." +
                    (hayDescuento ? std::string(" A pagar = neto - descuento.") : std::string(" Se paga el peso neto.")),
                8.5, false, GRIS, ALINEAR_DERECHA);
        finTabla += 12;
    }

    // Totales en letras y pagos.
    y = finTabla + 24;
    l.texto(izq, y, 300, "Total en letras:", 10, true, CAFE);
    l.parrafo(izq, y + 22, 400, 60, montoEnLetras(f.total), 10.5);
    const double et = 470, ancho = 175;
    l.texto(et, y, ancho, "Pagado en efectivo:", 10, true, CAFE, ALINEAR_DERECHA);
    l.texto(et + ancho, y, der - et - ancho, formatoLempiras(f.pagado), 11, false, NEGRO, ALINEAR_DERECHA);
    l.texto(et, y + 26, ancho, "Saldo pendiente:", 10, true, CAFE, ALINEAR_DERECHA);
    l.texto(et + ancho, y + 25, der - et - ancho, formatoLempiras(f.saldo), 11.5, true, f.saldo > 0 ? ROJO : NEGRO,
            ALINEAR_DERECHA);
    l.texto(et, y + 52, ancho, "Fecha de pago del saldo:", 10, true, CAFE, ALINEAR_DERECHA);
    l.texto(et + ancho, y + 52, der - et - ancho,
            f.saldo > 0 ? (f.vencimientoSaldo ? f.vencimientoSaldo->texto() : std::string("Sin fecha")) : "—", 11, false,
            NEGRO, ALINEAR_DERECHA);

    // Observaciones.
    y += 96;
    l.texto(izq, y, 120, "Observaciones:", 10, true, CAFE);
    l.parrafo(175, y, der - 175, 40, f.observaciones, 10.5);
    l.linea(175, y + 22, der, y + 22, GRIS_CLARO);

    // Firmas.
    y = 930;
    l.linea(70, y, 330, y, NEGRO);
    l.linea(520, y, 780, y, NEGRO);
    l.texto(70, y + 6, 260, "Firma del productor", 10, false, NEGRO, ALINEAR_CENTRO);
    l.texto(520, y + 6, 260, "Entregado por (beneficio)", 10, false, NEGRO, ALINEAR_CENTRO);

    return l;
}

// ================================================================ Constancia de depósito
Lienzo lienzoDeposito(const Empresa& e, const Deposito& d, const Cliente& c, const std::vector<LiquidacionDeposito>& ventas) {
    Lienzo l;
    const double izq = 50, der = 800;
    l.imagen(175, 360, 500, 500, "marca2");
    l.imagen(245, 28, 360, 138, "logo");
    double y = 172;
    if (normalizarBusqueda(e.nombre).find("unimax") == std::string::npos) {
        l.texto(izq, y, der - izq, e.nombre, 14, true, CAFE, ALINEAR_CENTRO);
        y += 26;
    }
    if (!e.lineaDatos().empty()) l.texto(izq, y, der - izq, e.lineaDatos(), 9, false, GRIS, ALINEAR_CENTRO);

    y = 222;
    l.linea(izq, y - 8, der, y - 8, CAFE, 3);
    l.texto(izq, y, 470, "CONSTANCIA DE DEPÓSITO DE CAFÉ", 15, true, NEGRO);
    const bool uva = categoriaDe(d.tipoCafe) == CATEGORIA_UVA;
    l.rectangulo(izq, y + 28, 330, 36, uva ? UVA : PERGAMINO);
    l.texto(izq, y + 33, 330, std::string("EN DEPÓSITO: ") + nombreTipoCafe(d.tipoCafe), 15, true, BLANCO, ALINEAR_CENTRO);
    l.texto(540, y, 100, "No.", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y - 4, der - 645, d.numeroTexto(), 18, true, ROJO, ALINEAR_DERECHA);
    l.texto(540, y + 30, 100, "Fecha:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y + 30, der - 645, d.fecha.texto(), 11, false, NEGRO, ALINEAR_DERECHA);
    if (d.anulado) l.texto(390, y + 30, 150, "ANULADO", 20, true, ROJO, ALINEAR_CENTRO);

    y = 298;
    l.texto(izq, y, 150, "Productor:", 10.5, true, CAFE);
    l.texto(205, y - 2, der - 205, c.nombre, 12);
    l.linea(205, y + 22, der, y + 22, GRIS_CLARO);
    y += 34;
    l.texto(izq, y, 150, "DNI / RTN:", 10.5, true, CAFE);
    l.texto(205, y - 2, 220, c.dni, 12);
    l.linea(205, y + 22, 430, y + 22, GRIS_CLARO);
    l.texto(445, y, 80, "Teléfono:", 10.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(535, y - 2, der - 535, c.telefono, 12);
    l.linea(535, y + 22, der, y + 22, GRIS_CLARO);

    // Café recibido (una fila).
    y = 390;
    // Pesos de la báscula: siempre en libras.
    const double col[] = {izq, 240, 330, 480, 600, der};
    const std::string titulos[] = {"Tipo de café", "Sacos", "Peso bruto (lb)", "Tara (lb)", "Peso neto (lb)"};
    l.rectangulo(izq, y, der - izq, 30, CAFE);
    for (int i = 0; i < 5; ++i) l.texto(col[i], y + 7, col[i + 1] - col[i], titulos[i], 9.5, true, BLANCO, ALINEAR_CENTRO);
    const double yf = y + 30;
    auto derecha = [&](int i, const std::string& t, bool negrita) {
        l.texto(col[i], yf + 8, col[i + 1] - col[i] - 8, t, 11, negrita, NEGRO, ALINEAR_DERECHA);
    };
    l.texto(col[0] + 8, yf + 8, col[1] - col[0] - 10, nombreTipoCafe(d.tipoCafe), 11);
    derecha(1, d.sacos > 0 ? std::to_string(d.sacos) : "", false);
    derecha(2, numeroLibras(d.bruto()), false);
    derecha(3, numeroLibras(d.tara), false);
    derecha(4, numeroLibras(d.libras), true);
    l.rectangulo(izq, y, der - izq, 64, SIN_COLOR, GRIS, 1.2);
    for (int i = 1; i < 5; ++i) l.linea(col[i], y, col[i], y + 64, GRIS_CLARO);

    y += 84;
    l.parrafo(izq, y, der - izq, 60,
              "El café queda guardado en el beneficio a nombre del productor y TODAVÍA NO SE HA PAGADO. Cuando el "
              "productor decida venderlo (todo o una parte) se le pagará con el precio del día de la venta y se le "
              "entregará su comprobante de compra.",
              10.5);
    y += 66;

    // Ventas de este depósito (si ya vendió una parte).
    bool hayVentas = false;
    for (const auto& v : ventas) hayVentas = hayVentas || !v.anulada;
    if (hayVentas) {
        l.texto(izq, y, 400, "Café ya vendido de este depósito", 11, true, CAFE);
        y += 24;
        for (const auto& v : ventas) {
            if (v.anulada) continue;
            l.texto(izq + 10, y, 700, v.fecha.texto() + "   Comprobante " + v.facturaNumero + "   " +
                                          textoPeso(d.tipoCafe, v.libras) + "   " + formatoLempiras(v.total), 10);
            y += 20;
            if (y > 820) break;
        }
        y += 6;
    }
    if (!d.anulado) {
        l.rectangulo(izq, y, der - izq, 34, CREMA);
        l.texto(izq + 10, y + 8, 300, "Queda en depósito:", 11.5, true, CAFE);
        l.texto(330, y + 7, der - 340,
                textoPeso(d.tipoCafe, d.librasPendientes()),
                12.5, true, NEGRO, ALINEAR_DERECHA);
        y += 50;
    }
    if (!d.observaciones.empty()) {
        l.texto(izq, y, 120, "Observaciones:", 10, true, CAFE);
        l.parrafo(175, y, der - 175, 40, d.observaciones, 10.5);
    }

    y = 930;
    l.linea(70, y, 330, y, NEGRO);
    l.linea(520, y, 780, y, NEGRO);
    l.texto(70, y + 6, 260, "Firma del productor", 10, false, NEGRO, ALINEAR_CENTRO);
    l.texto(520, y + 6, 260, "Recibido por (beneficio)", 10, false, NEGRO, ALINEAR_CENTRO);
    return l;
}

// ================================================================ Recibo de venta
Lienzo lienzoVenta(const Empresa& e, const Venta& v, const Cliente& c) {
    Lienzo l;
    const double izq = 50, der = 800;
    l.imagen(175, 360, 500, 500, "marca2");
    l.imagen(245, 28, 360, 138, "logo");
    double y = 172;
    if (normalizarBusqueda(e.nombre).find("unimax") == std::string::npos) {
        l.texto(izq, y, der - izq, e.nombre, 14, true, CAFE, ALINEAR_CENTRO);
        y += 26;
    }
    if (!e.lineaDatos().empty()) l.texto(izq, y, der - izq, e.lineaDatos(), 9, false, GRIS, ALINEAR_CENTRO);

    y = 222;
    l.linea(izq, y - 8, der, y - 8, CAFE, 3);
    l.texto(izq, y, 470, "RECIBO DE VENTA DE CAFÉ", 15, true, NEGRO);
    const bool uva = categoriaDe(v.tipoCafe) == CATEGORIA_UVA;
    l.rectangulo(izq, y + 28, 330, 36, uva ? UVA : PERGAMINO);
    l.texto(izq, y + 33, 330, std::string("VENDIDO: ") + nombreTipoCafe(v.tipoCafe), 15, true, BLANCO, ALINEAR_CENTRO);
    l.texto(540, y, 100, "Venta No.", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y - 4, der - 645, std::to_string(v.numero), 18, true, ROJO, ALINEAR_DERECHA);
    l.texto(540, y + 30, 100, "Fecha:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y + 30, der - 645, v.fecha.texto(), 11, false, NEGRO, ALINEAR_DERECHA);
    if (v.anulada) l.texto(390, y + 30, 150, "ANULADA", 20, true, ROJO, ALINEAR_CENTRO);

    y = 298;
    l.texto(izq, y, 150, "Comprador:", 10.5, true, CAFE);
    l.texto(205, y - 2, der - 205, c.nombre, 12);
    l.linea(205, y + 22, der, y + 22, GRIS_CLARO);
    y += 34;
    l.texto(izq, y, 150, "DNI / RTN:", 10.5, true, CAFE);
    l.texto(205, y - 2, 220, c.dni, 12);
    l.linea(205, y + 22, 430, y + 22, GRIS_CLARO);
    l.texto(445, y, 80, "Teléfono:", 10.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(535, y - 2, der - 535, c.telefono, 12);
    l.linea(535, y + 22, der, y + 22, GRIS_CLARO);

    // Café vendido (una fila).
    y = 390;
    // Peso en libras; el pergamino además en quintales, que es como lleva el precio.
    const bool qq = usaQuintales(v.tipoCafe);
    const int ncol = qq ? 5 : 4;
    const std::vector<double> col = qq ? std::vector<double>{izq, 250, 380, 490, 620, der}
                                       : std::vector<double>{izq, 300, 460, 620, der};
    const std::vector<std::string> titulos =
        qq ? std::vector<std::string>{"Tipo de café", "Peso (lb)", "Quintales", "Precio por quintal", "Total"}
           : std::vector<std::string>{"Tipo de café", "Peso (lb)", "Precio por libra", "Total"};
    l.rectangulo(izq, y, der - izq, 30, CAFE);
    for (int i = 0; i < ncol; ++i)
        l.texto(col[i], y + 7, col[i + 1] - col[i], titulos[static_cast<size_t>(i)], 9.5, true, BLANCO, ALINEAR_CENTRO);
    const double yf = y + 30;
    auto derecha = [&](int i, const std::string& t, bool negrita) {
        l.texto(col[i], yf + 8, col[i + 1] - col[i] - 8, t, 11, negrita, NEGRO, ALINEAR_DERECHA);
    };
    l.texto(col[0] + 8, yf + 8, col[1] - col[0] - 10, nombreTipoCafe(v.tipoCafe), 11);
    int k = 1;
    derecha(k++, numeroLibras(v.libras), false);
    if (qq) derecha(k++, numeroPeso(v.tipoCafe, v.libras), false);
    derecha(k++, "L " + precio(precioEnUnidad(v.tipoCafe, v.precioLibra)), false);
    derecha(k, formatoLempiras(v.total), true);
    l.rectangulo(izq, y, der - izq, 64, SIN_COLOR, GRIS, 1.2);
    for (int i = 1; i < ncol; ++i) l.linea(col[i], y, col[i], y + 64, GRIS_CLARO);

    // Total en letras y pago.
    y += 84;
    l.texto(izq, y, 300, "Total en letras:", 10, true, CAFE);
    l.parrafo(izq, y + 22, 400, 60, montoEnLetras(v.total), 10.5);
    const double xe = 480, xv = 640;
    l.texto(xe, y, xv - xe, "Total:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(xv, y, der - xv, formatoLempiras(v.total), 12, true, NEGRO, ALINEAR_DERECHA);
    // Las ventas de ahora no dejan saldo; solo las de antes (con crédito) muestran lo que quedó debiendo.
    if (v.saldo > 0) {
        l.texto(xe, y + 26, xv - xe, "Recibido:", 11, true, CAFE, ALINEAR_DERECHA);
        l.texto(xv, y + 26, der - xv, formatoLempiras(v.recibido), 12, false, NEGRO, ALINEAR_DERECHA);
        l.rectangulo(xe, y + 52, der - xe, 34, CREMA);
        l.texto(xe + 8, y + 60, xv - xe - 8, "Queda debiendo:", 11, true, CAFE, ALINEAR_DERECHA);
        l.texto(xv, y + 59, der - xv - 8, formatoLempiras(v.saldo), 12.5, true, ROJO, ALINEAR_DERECHA);
    }
    y += v.saldo > 0 ? 100 : 72;
    if (v.saldo > 0 && v.vencimientoSaldo) {
        l.texto(izq, y, der - izq, "El comprador pagará el saldo a más tardar el " + v.vencimientoSaldo->texto() + ".", 10.5,
                false, NEGRO);
        y += 26;
    }
    if (!v.observaciones.empty()) {
        l.texto(izq, y, 120, "Observaciones:", 10, true, CAFE);
        l.parrafo(175, y, der - 175, 40, v.observaciones, 10.5);
    }

    y = 930;
    l.linea(70, y, 330, y, NEGRO);
    l.linea(520, y, 780, y, NEGRO);
    l.texto(70, y + 6, 260, "Recibido por (comprador)", 10, false, NEGRO, ALINEAR_CENTRO);
    l.texto(520, y + 6, 260, "Entregado por (beneficio)", 10, false, NEGRO, ALINEAR_CENTRO);
    return l;
}

// ================================================================ Pagos y anticipos a trabajadores
namespace {
// Encabezado común: logo, empresa, título, número, fecha y estado. Devuelve la altura donde seguir.
double encabezadoTrabajo(Lienzo& l, const Empresa& e, const std::string& titulo, const std::string& etiqueta,
                         const std::string& numero, const Fecha& fecha, const std::string& hora, bool anulado) {
    const double izq = 50, der = 800;
    l.imagen(175, 360, 500, 500, "marca2");
    l.imagen(245, 28, 360, 138, "logo");
    double y = 172;
    if (normalizarBusqueda(e.nombre).find("unimax") == std::string::npos) {
        l.texto(izq, y, der - izq, e.nombre, 14, true, CAFE, ALINEAR_CENTRO);
        y += 26;
    }
    if (!e.lineaDatos().empty()) l.texto(izq, y, der - izq, e.lineaDatos(), 9, false, GRIS, ALINEAR_CENTRO);
    y = 222;
    l.linea(izq, y - 8, der, y - 8, CAFE, 3);
    l.texto(izq, y, 470, titulo, 15, true, NEGRO);
    l.rectangulo(izq, y + 28, 330, 30, CAFE);
    l.texto(izq, y + 32, 330, etiqueta, 12.5, true, BLANCO, ALINEAR_CENTRO);
    l.texto(520, y, 120, "No.", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y - 4, der - 645, numero, 16, true, ROJO, ALINEAR_DERECHA);
    l.texto(520, y + 30, 120, "Fecha:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(645, y + 30, der - 645, fecha.texto() + (hora.size() >= 5 ? "  " + hora.substr(0, 5) : std::string()), 11,
            false, NEGRO, ALINEAR_DERECHA);
    if (anulado) l.texto(390, y + 30, 150, "ANULADO", 20, true, ROJO, ALINEAR_CENTRO);
    return 298;
}

double datosTrabajador(Lienzo& l, double y, const std::string& nombre, const std::string& identidad,
                       const std::string& cargo) {
    const double izq = 50, der = 800;
    l.texto(izq, y, 150, "Trabajador:", 10.5, true, CAFE);
    l.texto(205, y - 2, der - 205, nombre, 12);
    l.linea(205, y + 22, der, y + 22, GRIS_CLARO);
    y += 34;
    l.texto(izq, y, 150, "Identidad:", 10.5, true, CAFE);
    l.texto(205, y - 2, 220, identidad, 12);
    l.linea(205, y + 22, 430, y + 22, GRIS_CLARO);
    l.texto(445, y, 80, "Cargo:", 10.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(535, y - 2, der - 535, cargo, 12);
    l.linea(535, y + 22, der, y + 22, GRIS_CLARO);
    return y + 52;
}

void firmasTrabajo(Lienzo& l) {
    const double y = 930;
    l.linea(70, y, 330, y, NEGRO);
    l.linea(520, y, 780, y, NEGRO);
    l.texto(70, y + 6, 260, "Recibí conforme (trabajador)", 10, false, NEGRO, ALINEAR_CENTRO);
    l.texto(520, y + 6, 260, "Entregado por (beneficio)", 10, false, NEGRO, ALINEAR_CENTRO);
}
}  // namespace

Lienzo lienzoPagoTrabajador(const Empresa& e, const PagoTrabajador& p, const std::vector<AnticipoTrabajador>& descontados) {
    Lienzo l;
    const double izq = 50, der = 800;
    double y = encabezadoTrabajo(l, e, "COMPROBANTE DE PAGO A TRABAJADOR",
                                 std::string("PAGO ") + (p.modalidad == PAGO_POR_HORA ? "POR HORA" : "POR DÍA"),
                                 numeroPagoTrabajador(p.numero), p.fecha, p.hora, p.anulado);
    y = datosTrabajador(l, y, p.trabajadorNombre, p.trabajadorIdentidad, p.trabajadorCargo);

    // Cálculo: cantidad x tarifa.
    const std::vector<double> col = {izq, 330, 480, 640, der};
    const char* titulos[] = {"Período trabajado", p.modalidad == PAGO_POR_HORA ? "Horas" : "Días",
                             p.modalidad == PAGO_POR_HORA ? "Tarifa por hora" : "Tarifa por día", "Ganado"};
    l.rectangulo(izq, y, der - izq, 30, CAFE);
    for (int i = 0; i < 4; ++i) l.texto(col[i], y + 7, col[i + 1] - col[i], titulos[i], 9.5, true, BLANCO, ALINEAR_CENTRO);
    const double yf = y + 30;
    std::string periodo = "—";
    if (p.desde && p.hasta)
        periodo = p.desde->texto() + " al " + p.hasta->texto();
    else if (p.desde)
        periodo = "Desde el " + p.desde->texto();
    l.texto(col[0] + 8, yf + 8, col[1] - col[0] - 10, periodo, 11);
    l.texto(col[1], yf + 8, col[2] - col[1] - 8, formatoDecimal(p.cantidad, 2), 11, false, NEGRO, ALINEAR_DERECHA);
    l.texto(col[2], yf + 8, col[3] - col[2] - 8, formatoLempiras(p.tarifa), 11, false, NEGRO, ALINEAR_DERECHA);
    l.texto(col[3], yf + 8, col[4] - col[3] - 8, formatoLempiras(p.bruto), 11, true, NEGRO, ALINEAR_DERECHA);
    l.rectangulo(izq, y, der - izq, 64, SIN_COLOR, GRIS, 1.2);
    for (int i = 1; i < 4; ++i) l.linea(col[i], y, col[i], y + 64, GRIS_CLARO);
    y += 84;

    // Anticipos descontados (cada uno completo).
    if (!descontados.empty()) {
        l.texto(izq, y, 400, "Anticipos descontados en este pago:", 10.5, true, CAFE);
        y += 24;
        for (const auto& a : descontados) {
            l.texto(izq + 16, y, 420, numeroAnticipoTrabajador(a.numero) + " del " + a.fecha.texto() +
                                          (a.observaciones.empty() ? std::string() : " (" + a.observaciones + ")"),
                    10.5);
            l.texto(480, y, 150, formatoLempiras(a.monto), 10.5, false, NEGRO, ALINEAR_DERECHA);
            y += 22;
        }
        y += 8;
    }

    const double xe = 440, xv = 640;
    l.texto(xe, y, xv - xe, "Ganado:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(xv, y, der - xv, formatoLempiras(p.bruto), 12, false, NEGRO, ALINEAR_DERECHA);
    l.texto(xe, y + 26, xv - xe, "Menos anticipos:", 11, true, CAFE, ALINEAR_DERECHA);
    l.texto(xv, y + 26, der - xv, formatoLempiras(p.anticipos), 12, false, NEGRO, ALINEAR_DERECHA);
    l.rectangulo(xe, y + 52, der - xe, 34, CREMA);
    l.texto(xe + 8, y + 60, xv - xe - 8, "Entregado:", 11.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(xv, y + 59, der - xv - 8, formatoLempiras(p.neto), 13, true, NEGRO, ALINEAR_DERECHA);
    l.texto(izq, y, 360, "Entregado en letras:", 10, true, CAFE);
    l.parrafo(izq, y + 22, 370, 60, montoEnLetras(p.neto), 10.5);
    y += 104;
    l.texto(izq, y, der - izq, "Pagado de la caja de operaciones y administración.", 9.5, false, GRIS);
    y += 24;
    if (!p.observaciones.empty()) {
        l.texto(izq, y, 120, "Observaciones:", 10, true, CAFE);
        l.parrafo(175, y, der - 175, 40, p.observaciones, 10.5);
        y += 44;
    }
    if (p.anulado && !p.motivoAnulacion.empty())
        l.texto(izq, y, der - izq, "Motivo de la anulación: " + p.motivoAnulacion, 10.5, true, ROJO);
    firmasTrabajo(l);
    return l;
}

Lienzo lienzoAnticipoTrabajador(const Empresa& e, const AnticipoTrabajador& a, const Trabajador& t) {
    Lienzo l;
    const double izq = 50, der = 800;
    double y = encabezadoTrabajo(l, e, "COMPROBANTE DE ANTICIPO", "ANTICIPO DE SALARIO", numeroAnticipoTrabajador(a.numero),
                                 a.fecha, a.hora, a.anulado);
    y = datosTrabajador(l, y, a.trabajadorNombre.empty() ? t.nombre : a.trabajadorNombre, t.identidad, t.cargo);
    const double xe = 440, xv = 640;
    l.rectangulo(xe, y, der - xe, 34, CREMA);
    l.texto(xe + 8, y + 8, xv - xe - 8, "Monto entregado:", 11.5, true, CAFE, ALINEAR_DERECHA);
    l.texto(xv, y + 7, der - xv - 8, formatoLempiras(a.monto), 13, true, NEGRO, ALINEAR_DERECHA);
    l.texto(izq, y, 360, "En letras:", 10, true, CAFE);
    l.parrafo(izq, y + 22, 370, 60, montoEnLetras(a.monto), 10.5);
    y += 90;
    std::string estado = a.anulado ? "Anulado." : a.pagoId ? "Ya se descontó en el pago " + numeroPagoTrabajador(a.pagoNumero) + "."
                                                           : "Se descontará completo en un próximo pago.";
    l.texto(izq, y, der - izq, estado, 10.5, true, a.anulado ? ROJO : NEGRO);
    y += 26;
    l.texto(izq, y, der - izq, "Entregado de la caja de operaciones y administración.", 9.5, false, GRIS);
    y += 26;
    if (!a.observaciones.empty()) {
        l.texto(izq, y, 120, "Observaciones:", 10, true, CAFE);
        l.parrafo(175, y, der - 175, 40, a.observaciones, 10.5);
        y += 44;
    }
    if (a.anulado && !a.motivoAnulacion.empty())
        l.texto(izq, y, der - izq, "Motivo de la anulación: " + a.motivoAnulacion, 10.5, true, ROJO);
    firmasTrabajo(l);
    return l;
}

// ================================================================ Informe del día
// Peso en una celda de tabla: las libras y, en el pergamino, los quintales debajo en pequeño.
static void pesoEnCelda(Lienzo& l, double x, double y, double ancho, int tipo, double libras, bool negrita,
                        uint32_t color) {
    l.texto(x, y + 5, ancho, textoLibras(libras), 10.5, negrita, color, ALINEAR_DERECHA);
    if (usaQuintales(tipo)) l.texto(x, y + 23, ancho, textoPeso(tipo, libras), 8.5, false, GRIS, ALINEAR_DERECHA);
}

Lienzo lienzoInformeDia(const Empresa& e, const Fecha& dia, const ResumenDia& hoy, const ResumenDia& mes,
                        const ResumenDia& cosecha, const Fecha& desdeCosecha) {
    Lienzo l;
    const double izq = 50, der = 800;
    l.imagen(275, 28, 300, 115, "logo");
    if (!e.lineaDatos().empty()) l.texto(izq, 148, der - izq, e.lineaDatos(), 9, false, GRIS, ALINEAR_CENTRO);
    l.linea(izq, 178, der, 178, CAFE, 3);
    l.texto(izq, 190, der - izq, "INFORME DEL DÍA", 20, true, NEGRO, ALINEAR_CENTRO);
    l.texto(izq, 226, der - izq, dia.texto(), 13, false, CAFE, ALINEAR_CENTRO);

    // Dos recuadros grandes: lo comprado hoy de uva y de pergamino.
    // En libras; el pergamino además en quintales.
    auto recuadro = [&](double x, const char* titulo, uint32_t color, int tipo, double libras, int comprobantes) {
        l.rectangulo(x, 268, 360, 150, color);
        l.texto(x, 280, 360, titulo, 15, true, BLANCO, ALINEAR_CENTRO);
        l.texto(x, 312, 360, textoLibras(libras), 28, true, BLANCO, ALINEAR_CENTRO);
        if (usaQuintales(tipo)) l.texto(x, 356, 360, "= " + textoPeso(tipo, libras), 12, true, BLANCO, ALINEAR_CENTRO);
        l.texto(x, 386, 360, std::to_string(comprobantes) + (comprobantes == 1 ? " factura" : " facturas"), 11, false,
                BLANCO, ALINEAR_CENTRO);
    };
    recuadro(izq, "UVA HOY", UVA, CAFE_UVA, hoy.libras[CAFE_UVA], hoy.comprobantesUva);
    recuadro(440, "PERGAMINO HOY", PERGAMINO, CAFE_SECO, hoy.librasPergamino(), hoy.comprobantesPergamino);

    // Tabla: hoy, mes y cosecha, cada tipo por separado.
    double y = 450;
    const double col[] = {izq, 250, 430, 610, der};
    l.texto(izq, y, der - izq, "Comprado por tipo de café (en libras; el pergamino también en quintales)", 12, true, CAFE);
    y += 28;
    l.rectangulo(izq, y, der - izq, 26, CAFE);
    l.texto(col[0] + 8, y + 5, col[1] - col[0], "Tipo de café", 9.5, true, BLANCO);
    const std::string periodos[] = {"Hoy", "Este mes", "Cosecha (desde " + desdeCosecha.texto() + ")"};
    for (int p = 0; p < 3; ++p)
        l.texto(col[1 + p], y + 5, col[2 + p] - col[1 + p], periodos[p], 9.5, true, BLANCO, ALINEAR_CENTRO);
    y += 26;
    const ResumenDia* datos[] = {&hoy, &mes, &cosecha};
    struct Fila {
        const char* nombre;
        int tipo;  // 0 = total pergamino
        bool negrita;
    };
    const Fila filas[] = {{"Uva", CAFE_UVA, true}, {"Pergamino húmedo", CAFE_HUMEDO, false},
                          {"Pergamino seco", CAFE_SECO, false}, {"Total pergamino", 0, true}};
    const double inicioTabla = y - 26;
    for (const auto& f : filas) {
        const int tipoU = f.tipo ? f.tipo : CAFE_SECO;
        const bool qq = usaQuintales(tipoU);
        l.texto(col[0] + 8, y + (qq ? 11 : 6), col[1] - col[0], f.nombre, 10.5, f.negrita, f.tipo == CAFE_UVA ? UVA : NEGRO);
        for (int p = 0; p < 3; ++p) {
            const double lb = f.tipo ? datos[p]->libras[f.tipo] : datos[p]->librasPergamino();
            pesoEnCelda(l, col[1 + p], y, col[2 + p] - col[1 + p] - 10, tipoU, lb, f.negrita, NEGRO);
        }
        y += qq ? 42 : 30;
        l.linea(izq, y, der, y, GRIS_CLARO);
    }
    l.rectangulo(izq, inicioTabla, der - izq, y - inicioTabla, SIN_COLOR, GRIS, 1.2);
    for (int i = 1; i < 4; ++i) l.linea(col[i], inicioTabla, col[i], y, GRIS);
    y += 20;
    l.texto(izq, y, der - izq,
            "Facturas del mes: " + std::to_string(mes.comprobantesUva) + " de uva y " +
                std::to_string(mes.comprobantesPergamino) + " de pergamino.   Cosecha: " +
                std::to_string(cosecha.comprobantesUva) + " de uva y " + std::to_string(cosecha.comprobantesPergamino) +
                " de pergamino.",
            10, false, GRIS);
    l.texto(izq, y + 22, der - izq, "No incluye facturas anuladas. 1 quintal = 100 libras.", 9, false, GRIS);
    l.linea(70, 960, 330, 960, NEGRO);
    l.texto(70, 966, 260, "Revisado por", 10, false, NEGRO, ALINEAR_CENTRO);
    return l;
}

Lienzo lienzoInventario(const Empresa& e, const Fecha& hasta, const Inventario& inv) {
    Lienzo l;
    const double izq = 50, der = 800;
    l.imagen(275, 28, 300, 115, "logo");
    if (!e.lineaDatos().empty()) l.texto(izq, 148, der - izq, e.lineaDatos(), 9, false, GRIS, ALINEAR_CENTRO);
    l.linea(izq, 178, der, 178, CAFE, 3);
    l.texto(izq, 190, der - izq, "CAFÉ EN BODEGA", 20, true, NEGRO, ALINEAR_CENTRO);
    l.texto(izq, 226, der - izq, "Al " + hasta.texto(), 13, false, CAFE, ALINEAR_CENTRO);

    // Recuadros: uva y pergamino en bodega.
    // En libras; el pergamino además en quintales.
    auto recuadro = [&](double x, const char* titulo, uint32_t color, int tipo, double libras) {
        l.rectangulo(x, 268, 360, 130, color);
        l.texto(x, 280, 360, titulo, 15, true, BLANCO, ALINEAR_CENTRO);
        l.texto(x, 314, 360, textoLibras(libras), 28, true, BLANCO, ALINEAR_CENTRO);
        if (usaQuintales(tipo)) l.texto(x, 360, 360, "= " + textoPeso(tipo, libras), 12, true, BLANCO, ALINEAR_CENTRO);
    };
    recuadro(izq, "UVA EN BODEGA", UVA, CAFE_UVA, inv.existencia(CAFE_UVA));
    recuadro(440, "PERGAMINO EN BODEGA", PERGAMINO, CAFE_SECO, inv.existencia(CAFE_HUMEDO) + inv.existencia(CAFE_SECO));

    double y = 430;
    const double col[] = {izq, 250, 430, 610, der};
    l.rectangulo(izq, y, der - izq, 26, CAFE);
    l.texto(col[0] + 8, y + 5, col[1] - col[0], "Tipo de café", 9.5, true, BLANCO);
    const char* grupos[] = {"Comprado", "Vendido", "En bodega"};
    for (int p = 0; p < 3; ++p) l.texto(col[1 + p], y + 5, col[2 + p] - col[1 + p], grupos[p], 9.5, true, BLANCO, ALINEAR_CENTRO);
    y += 26;
    const double inicioTabla = y - 26;
    struct Fila {
        const char* nombre;
        int tipo;  // 0 = total
    };
    const Fila filas[] = {{"Uva", CAFE_UVA}, {"Pergamino húmedo", CAFE_HUMEDO}, {"Pergamino seco", CAFE_SECO},
                          {"Total pergamino", 0}};
    for (const auto& f : filas) {
        double v[3] = {0, 0, 0};
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) {
            if (f.tipo ? t != f.tipo : !usaQuintales(t)) continue;
            v[0] += inv.comprado[t];
            v[1] += inv.vendido[t];
            v[2] += inv.existencia(t);
        }
        const bool negrita = f.tipo == 0;
        const int tipoU = f.tipo ? f.tipo : CAFE_SECO;
        const bool qq = usaQuintales(tipoU);
        l.texto(col[0] + 8, y + (qq ? 11 : 6), col[1] - col[0], f.nombre, 10.5, negrita, f.tipo == CAFE_UVA ? UVA : NEGRO);
        for (int p = 0; p < 3; ++p) {
            const uint32_t color = (p == 2 && v[2] < -0.005) ? 0xC00000 : NEGRO;
            pesoEnCelda(l, col[1 + p], y, col[2 + p] - col[1 + p] - 10, tipoU, v[p], negrita || p == 2, color);
        }
        y += qq ? 42 : 30;
        l.linea(izq, y, der, y, GRIS_CLARO);
    }
    l.rectangulo(izq, inicioTabla, der - izq, y - inicioTabla, SIN_COLOR, GRIS, 1.2);
    for (int i = 1; i < 4; ++i) l.linea(col[i], inicioTabla, col[i], y, GRIS);
    y += 20;
    // Café de productores guardado (depósitos): está en la bodega pero todavía no es del beneficio.
    if (inv.totalDeposito() > 0.005) {
        l.texto(izq, y, der - izq, "Además hay café de productores EN DEPÓSITO (guardado, todavía no es del beneficio):",
                11, true, CAFE);
        y += 26;
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) {
            if (inv.enDeposito[t] <= 0.005) continue;
            l.texto(izq + 10, y, 300, nombreTipoCafe(t), 10.5, false, t == CAFE_UVA ? UVA : NEGRO);
            l.texto(450, y, der - 450, textoLibrasYQuintales(t, inv.enDeposito[t]), 10.5, true, NEGRO, ALINEAR_DERECHA);
            y += 22;
        }
        l.linea(izq, y, der, y, GRIS_CLARO);
        y += 6;
        l.texto(izq + 10, y, 300, "Total en bodega (del beneficio + en depósito)", 10.5, true, NEGRO);
        const double uva = inv.existencia(CAFE_UVA) + inv.enDeposito[CAFE_UVA];
        const double perg = inv.total() + inv.totalDeposito() - uva;
        l.texto(400, y, der - 400, "Uva " + textoLibras(uva) + "   ·   Pergamino " + textoLibrasYQuintales(CAFE_SECO, perg),
                10.5, true, NEGRO, ALINEAR_DERECHA);
        y += 34;
    }
    l.texto(izq, y, der - izq,
            "Según las compras y ventas registradas (sin anuladas). No incluye mermas, secado ni el paso de uva a pergamino.",
            9.5, false, GRIS);
    l.texto(izq, y + 20, der - izq, "Si en bodega sale negativo (en rojo), se vendió más de lo que se registró como compra.",
            9.5, false, GRIS);
    l.linea(70, 960, 330, 960, NEGRO);
    l.texto(70, 966, 260, "Revisado por", 10, false, NEGRO, ALINEAR_CENTRO);
    return l;
}

// ================================================================ JSON (para revisar)
namespace {
std::string json(const std::string& s) {
    std::string r = "\"";
    for (char ch : s) {
        switch (ch) {
            case '"': r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n"; break;
            case '\r': break;
            case '\t': r += "\\t"; break;
            default: r += ch;
        }
    }
    return r + "\"";
}
std::string num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", v);
    return buf;
}
}  // namespace

std::string lienzoJson(const Lienzo& l) {
    std::string r = "{\"ancho\":" + num(l.ancho) + ",\"alto\":" + num(l.alto) + ",\"elementos\":[\n";
    for (size_t i = 0; i < l.elementos.size(); ++i) {
        const auto& e = l.elementos[i];
        const char* tipo = e.tipo == TipoElemento::Texto ? "texto"
                           : e.tipo == TipoElemento::Linea ? "linea"
                           : e.tipo == TipoElemento::Rectangulo ? "rectangulo"
                                                                : "imagen";
        r += "{\"tipo\":\"" + std::string(tipo) + "\",\"x\":" + num(e.x) + ",\"y\":" + num(e.y) + ",\"ancho\":" +
             num(e.ancho) + ",\"alto\":" + num(e.alto) + ",\"texto\":" + json(e.texto) + ",\"puntos\":" + num(e.puntos) +
             ",\"negrita\":" + (e.negrita ? "true" : "false") + ",\"alineacion\":" + std::to_string(e.alineacion) +
             ",\"variasLineas\":" + (e.variasLineas ? "true" : "false") + ",\"color\":" + std::to_string(e.color) +
             ",\"relleno\":" + std::to_string(e.relleno) + ",\"grosor\":" + num(e.grosor) + ",\"imagen\":" +
             json(e.imagen) + "}";
        r += i + 1 < l.elementos.size() ? ",\n" : "\n";
    }
    return r + "]}\n";
}

}  // namespace bu
