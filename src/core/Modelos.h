#pragma once
// Estructuras de datos del negocio (beneficio de café).
#include <optional>
#include <string>
#include <vector>

#include "core/Dinero.h"
#include "core/Fecha.h"

namespace bu {

// ---------------------------------------------------------------- Café
enum TipoCafe { CAFE_UVA = 1, CAFE_HUMEDO = 2, CAFE_SECO = 3 };
constexpr int NUM_TIPOS_CAFE = 3;
const char* nombreTipoCafe(int tipo);  // "Uva", "Pergamino húmedo", "Pergamino seco"

// Las facturas de uva y de pergamino van aparte, cada una con su numeración (U-000001, P-000001).
enum CategoriaCafe { CATEGORIA_UVA = 1, CATEGORIA_PERGAMINO = 2 };
int categoriaDe(int tipoCafe);
const char* nombreCategoria(int categoria);  // "UVA" o "PERGAMINO"
std::string numeroFactura(int categoria, long numero);  // "U-000123" / "P-000123"

// Máximo de líneas en un comprobante de compra (cabe en la plantilla de Excel).
constexpr int MAX_LINEAS_FACTURA = 10;

// ---------------------------------------------------------------- Clientes
enum TipoCliente { CLIENTE_PRODUCTOR = 0, CLIENTE_COMPRADOR = 1, CLIENTE_AMBOS = 2 };
const char* nombreTipoCliente(int tipo);

struct Cliente {
    long id = 0;
    std::string nombre;
    std::string dni;  // DNI (13 dígitos) o RTN (14), con guiones
    std::string telefono;
    std::string direccion;
    int tipo = CLIENTE_PRODUCTOR;
    bool activo = true;
    std::string rtn;     // opcional, 14 dígitos
    std::string carnet;  // carnet de productor del IHCAFE (opcional)
};

// ---------------------------------------------------------------- Precios
struct PreciosDia {
    Fecha fecha;
    // Índice = tipo de café (1..3). 0 = sin precio.
    double precioLibra[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    bool tiene(int tipo) const { return precioLibra[tipo] > 0; }
    bool vacio() const { return !tiene(1) && !tiene(2) && !tiene(3); }
};

// ---------------------------------------------------------------- Compras
struct LineaFactura {
    int tipoCafe = CAFE_SECO;
    double libras = 0;       // peso NETO en libras (bruto - tara): base del pago
    double galones = 0;      // dato informativo
    double precioLibra = 0;  // Lempiras por libra
    Centavos subtotal = 0;
    int sacos = 0;           // sacos entregados
    double tara = 0;         // libras que se restan por los sacos (sacos x peso del saco, o a mano)
    double descuento = 0;    // % que se descuenta del peso neto (solo pergamino húmedo y seco)
    double quintales() const { return aQuintales(libras); }
    double bruto() const { return libras + tara; }
    // Libras que se pagan: peso neto menos el descuento. Es la base del pago.
    // En el pergamino se redondea a libra entera = quintales con 2 decimales (2.7225 qq -> 2.72 qq).
    double librasPagadas() const;
    double librasDescontadas() const { return redondear(libras - librasPagadas(), 2); }
};
// Descuento por defecto sobre el peso neto, en %. Se cambian en Configuración.
constexpr double DESCUENTO_HUMEDO_PREDETERMINADO = 52.0;
constexpr double DESCUENTO_SECO_PREDETERMINADO = 45.0;
// ---- Unidad de cada café: el pergamino se maneja en QUINTALES (peso y precio por quintal) y la uva
// en LIBRAS. Por dentro todo se guarda en libras y precio por libra; esto es solo para escribir y mostrar.
inline bool usaQuintales(int tipoCafe) { return tipoCafe == CAFE_HUMEDO || tipoCafe == CAFE_SECO; }
inline Unidad unidadDe(int tipoCafe) { return usaQuintales(tipoCafe) ? Unidad::Quintales : Unidad::Libras; }
inline const char* abrevUnidad(int tipoCafe) { return usaQuintales(tipoCafe) ? "qq" : "lb"; }
inline const char* nombreUnidad(int tipoCafe) { return usaQuintales(tipoCafe) ? "quintal" : "libra"; }
inline double pesoEnUnidad(int tipoCafe, double libras) { return usaQuintales(tipoCafe) ? aQuintales(libras) : libras; }
inline double precioEnUnidad(int tipoCafe, double precioLibra) {
    return usaQuintales(tipoCafe) ? precioLibra * LIBRAS_POR_QUINTAL : precioLibra;
}
inline double precioPorLibra(int tipoCafe, double precioUnidad) {
    return usaQuintales(tipoCafe) ? precioUnidad / LIBRAS_POR_QUINTAL : precioUnidad;
}
// Número del peso en la unidad del café: "2.7225" qq (2 a 4 decimales) o "272.25" lb.
std::string numeroPeso(int tipoCafe, double libras);
// "2.7225 qq" o "272.25 lb".
std::string textoPeso(int tipoCafe, double libras);
// La báscula pesa en libras: el peso bruto, la tara y el neto se escriben y se muestran SIEMPRE en libras
// (también en el pergamino). Solo lo que se paga y el precio del pergamino van en quintales.
inline std::string numeroLibras(double libras) { return numeroPeso(CAFE_UVA, libras); }
inline std::string textoLibras(double libras) { return textoPeso(CAFE_UVA, libras); }
// "4,500.00 lb (45.00 qq)" en el pergamino; "4,500.00 lb" en la uva.
inline std::string textoLibrasYQuintales(int tipoCafe, double libras) {
    return usaQuintales(tipoCafe) ? textoLibras(libras) + " (" + textoPeso(tipoCafe, libras) + ")" : textoLibras(libras);
}
// Precio: 2 decimales, o hasta 4 si hacen falta ("45.1237").
std::string numeroPrecio(double precio);
// "L 4,500.00 / qq" o "L 8.50 / lb".
std::string textoPrecio(int tipoCafe, double precioLibra);

// "45 %", "52.5 %": porcentaje sin ceros de más.
std::string formatoPorcentaje(double p);
// ¿A este tipo de café se le aplica descuento? (solo al pergamino).
inline bool llevaDescuento(int tipoCafe) { return tipoCafe == CAFE_HUMEDO || tipoCafe == CAFE_SECO; }
// Peso de un saco vacío (tara) por defecto, en libras. Se cambia en Configuración.
constexpr double PESO_SACO_PREDETERMINADO = 1.0;

struct Factura {  // Comprobante de compra de café
    long id = 0;
    long numero = 0;
    int categoria = CATEGORIA_PERGAMINO;  // uva o pergamino (se calcula de las líneas)
    Fecha fecha;
    std::string hora;
    long clienteId = 0;
    std::string clienteNombre;
    std::string clienteDni;
    std::vector<LineaFactura> lineas;
    std::string numeroTexto() const { return numeroFactura(categoria, numero); }
    Centavos total = 0;
    Centavos pagado = 0;  // lo que se pagó en efectivo al momento
    Centavos saldo = 0;   // lo que el beneficio queda debiendo
    std::optional<Fecha> vencimientoSaldo;
    std::string observaciones;
    bool anulada = false;
    double totalLibras = 0;  // usado en listados
    std::string usuario;     // quién lo registró
    // Factura anterior (de papel) pasada al programa: el pago no sale de la caja de hoy, ni vuelve a
    // ella si se anula. El saldo sí queda en Deudas.
    bool sinCaja = false;
};

// Calcula subtotales, total y saldo.
void recalcularFactura(Factura& f);
// Devuelve un mensaje de error o vacío si la factura es válida.
std::string validarFactura(const Factura& f);

// Fila plana para el reporte de compras (una por línea de comprobante).
struct FilaCompra {
    long numero = 0;
    int categoria = CATEGORIA_PERGAMINO;
    Fecha fecha;
    std::string clienteNombre;
    std::string clienteDni;
    LineaFactura linea;
};

// Libras compradas en un día (o un período), por tipo de café.
struct ResumenDia {
    Fecha fecha;
    double libras[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    Centavos monto[NUM_TIPOS_CAFE + 1] = {0, 0, 0, 0};
    int comprobantesUva = 0;
    int comprobantesPergamino = 0;
    double librasPergamino() const { return libras[CAFE_HUMEDO] + libras[CAFE_SECO]; }
};
// Agrupa las líneas de compra por día (en orden de fecha).
std::vector<ResumenDia> resumirPorDia(const std::vector<FilaCompra>& filas);
ResumenDia sumarResumenes(const std::vector<ResumenDia>& dias);
// Inicio de la cosecha cafetalera (1 de octubre) que contiene la fecha.
Fecha inicioCosecha(const Fecha& f);

// ---------------------------------------------------------------- Depósitos
// Café que el productor deja guardado en el beneficio, sin venderlo, esperando un mejor precio.
// No se paga ni mueve la caja. Cuando el productor decide vender (todo o una parte) se hace una
// factura normal (U- o P-) con el precio de ese día.
struct Deposito {
    long id = 0;
    long numero = 0;
    Fecha fecha;
    std::string hora;
    long clienteId = 0;
    std::string clienteNombre;
    std::string clienteDni;
    int tipoCafe = CAFE_SECO;
    double libras = 0;  // peso NETO guardado (bruto - tara)
    int sacos = 0;
    double tara = 0;
    std::string observaciones;
    bool anulado = false;
    std::string usuario;
    double librasVendidas = 0;  // en facturas no anuladas

    std::string numeroTexto() const;  // "D-000001"
    double bruto() const { return libras + tara; }
    double librasPendientes() const;
    bool pendiente() const { return !anulado && librasPendientes() > 0; }
};

// Una venta (liquidación) de café en depósito: la factura que se hizo y cuántas libras salieron.
struct LiquidacionDeposito {
    long id = 0;
    long depositoId = 0;
    long facturaId = 0;
    std::string facturaNumero;  // "P-000123"
    Fecha fecha;
    double libras = 0;
    double precioLibra = 0;
    Centavos total = 0;
    bool anulada = false;  // la factura se anuló: las libras volvieron al depósito
};

// ---------------------------------------------------------------- Ventas
struct Venta {
    long id = 0;
    long numero = 0;
    Fecha fecha;
    long clienteId = 0;
    std::string clienteNombre;
    std::string clienteDni;
    int tipoCafe = CAFE_SECO;
    double libras = 0;
    double precioLibra = 0;
    Centavos total = 0;
    Centavos recibido = 0;  // efectivo recibido al momento
    Centavos saldo = 0;     // lo que el comprador queda debiendo
    std::optional<Fecha> vencimientoSaldo;
    std::string observaciones;
    bool anulada = false;
};

// ---------------------------------------------------------------- Deudas
enum class TipoDeuda {
    PorPagar = 1,  // El beneficio le debe al cliente/productor
    PorCobrar = 2  // El cliente/productor le debe al beneficio
};
const char* nombreTipoDeuda(TipoDeuda t);       // texto corto para listas
const char* descripcionTipoDeuda(TipoDeuda t);  // texto largo

struct Deuda {
    long id = 0;
    long clienteId = 0;
    std::string clienteNombre;
    std::string clienteDni;
    TipoDeuda tipo = TipoDeuda::PorCobrar;
    std::string origen;  // Compra, Venta, Préstamo, Adelanto, Deuda anterior, Otro
    long facturaId = 0;
    long ventaId = 0;
    Fecha fecha;
    std::optional<Fecha> vencimiento;
    Centavos monto = 0;
    Centavos saldo = 0;
    std::string concepto;
    bool afectoCaja = false;
    bool anulada = false;
    int categoria = CATEGORIA_PERGAMINO;  // cuenta: uva o pergamino

    bool pendiente() const { return !anulada && saldo > 0; }
    // Caja que mueve: la del saldo de un comprobante o de una venta (de antes) es la de compra de café;
    // la de un préstamo, adelanto u otra deuda escrita a mano es la de operaciones.
    int caja() const;
};

// Estado legible: "Vencida hace 3 días", "Vence hoy", "Pagada", ...
std::string estadoDeuda(const Deuda& d, const Fecha& hoy);
// -1 = vencida, 0 = vence hoy, 1 = por vencer (dentro de "dias"), 2 = otra
int urgenciaDeuda(const Deuda& d, const Fecha& hoy, int dias);

struct Abono {
    long id = 0;
    long deudaId = 0;
    Fecha fecha;
    std::string hora;
    Centavos monto = 0;
    std::string nota;
    bool anulado = false;
};

struct ResumenDeudas {
    Centavos porPagar = 0;   // el beneficio debe
    Centavos porCobrar = 0;  // le deben al beneficio
    int cantPorPagar = 0;
    int cantPorCobrar = 0;
};

// ---------------------------------------------------------------- Trabajadores
// Se les paga por día o por hora desde la caja de operaciones. Un anticipo es dinero que se les da antes
// y se descuenta (completo) en un pago posterior.
enum ModalidadPago { PAGO_POR_DIA = 1, PAGO_POR_HORA = 2 };
const char* nombreModalidad(int modalidad);   // "Por día", "Por hora"
const char* unidadModalidad(int modalidad, double cantidad);  // "día"/"días", "hora"/"horas"

struct Trabajador {
    long id = 0;
    std::string nombre;
    std::string identidad;
    std::string telefono;
    std::string cargo;
    Centavos tarifaDia = 0;
    Centavos tarifaHora = 0;
    bool activo = true;
    Fecha fechaRegistro;
    Centavos tarifa(int modalidad) const { return modalidad == PAGO_POR_HORA ? tarifaHora : tarifaDia; }
};

struct AnticipoTrabajador {
    long id = 0;
    long numero = 0;
    long trabajadorId = 0;
    std::string trabajadorNombre;
    Fecha fecha;
    std::string hora;
    Centavos monto = 0;
    std::string observaciones;
    long pagoId = 0;          // pago en que se descontó (0 = pendiente)
    long pagoNumero = 0;
    bool anulado = false;
    std::string motivoAnulacion;
    std::string usuario;
    bool pendiente() const { return !anulado && pagoId == 0; }
};

struct PagoTrabajador {
    long id = 0;
    long numero = 0;
    long trabajadorId = 0;
    std::string trabajadorNombre;
    std::string trabajadorIdentidad;
    std::string trabajadorCargo;
    Fecha fecha;
    std::string hora;
    int modalidad = PAGO_POR_DIA;
    std::optional<Fecha> desde;  // período trabajado (opcional)
    std::optional<Fecha> hasta;
    double cantidad = 0;      // días u horas (acepta decimales)
    Centavos tarifa = 0;      // copia de la tarifa usada en este pago
    Centavos bruto = 0;       // cantidad x tarifa
    Centavos anticipos = 0;   // anticipos descontados
    Centavos neto = 0;        // lo que se entrega: bruto - anticipos
    std::string observaciones;
    bool anulado = false;
    std::string motivoAnulacion;
    std::string usuario;
};

// "PT-000012" (pago) y "AT-000003" (anticipo).
std::string numeroPagoTrabajador(long numero);
std::string numeroAnticipoTrabajador(long numero);
// Cantidad x tarifa, redondeado al centavo.
Centavos calcularPagoTrabajador(double cantidad, Centavos tarifa);

struct ResumenTrabajador {
    int pagos = 0;
    Centavos bruto = 0;                  // ganado (pagos sin anular)
    Centavos pagado = 0;                 // entregado en los pagos (neto)
    Centavos anticiposEntregados = 0;    // anticipos sin anular
    Centavos anticiposDescontados = 0;   // ya descontados en un pago
    Centavos anticiposPendientes = 0;    // por descontar
};

// ---------------------------------------------------------------- Caja
// Dos cajas independientes, cada una con su saldo, apertura, cierre e historial:
//  1. Compra de café: pagos de comprobantes de compra y el dinero que se mete para comprar café.
//  2. Operaciones y administración: préstamos y adelantos a clientes, sus abonos y los pagos a trabajadores.
// Solo un traspaso (autorizado) pasa dinero de una a otra.
enum CajaDinero { CAJA_CAFE = 1, CAJA_OPERACIONES = 2 };
constexpr int NUM_CAJAS = 2;
const char* nombreCaja(int caja);       // "Caja de compra de café", "Caja de operaciones y administración"
const char* nombreCortoCaja(int caja);  // "Compra de café", "Operaciones"
inline int otraCaja(int caja) { return caja == CAJA_CAFE ? CAJA_OPERACIONES : CAJA_CAFE; }

enum class TipoMovimiento { Ingreso = 1, Egreso = 2 };

struct MovimientoCaja {
    long id = 0;
    Fecha fecha;
    std::string hora;
    TipoMovimiento tipo = TipoMovimiento::Ingreso;
    std::string origen;  // COMPRA, VENTA, ABONO, PRESTAMO, ANULACION, MANUAL
    std::string concepto;
    std::string referencia;
    Centavos monto = 0;
    std::string usuario;  // quién lo registró
    int categoria = 0;    // 0 = general, 1 = uva, 2 = pergamino
    int caja = CAJA_CAFE;
};
// "Uva", "Pergamino" o "General" (movimientos de caja sin cuenta).
const char* nombreCuenta(int categoria);
std::string nombreOrigenMovimiento(const std::string& origen);

struct CierreCaja {
    Fecha fecha;
    std::string hora;
    Centavos saldoInicial = 0;
    Centavos ingresos = 0;
    Centavos egresos = 0;
    Centavos saldoEsperado = 0;
    Centavos efectivoContado = 0;
    Centavos diferencia = 0;
    std::string notas;
    int caja = CAJA_CAFE;
    // Cierre de antes de separar las cajas: el dinero contado era de las dos juntas.
    bool combinado = false;
};

struct ResumenCaja {
    Fecha fecha;
    int caja = CAJA_CAFE;
    // Apertura escrita por la cajera (si la registró) y lo que quedó del día anterior, para compararlos.
    std::optional<Centavos> apertura;
    Centavos saldoAnterior = 0;
    // Entradas y salidas por cuenta: 0 = general, 1 = uva, 2 = pergamino.
    Centavos ingresosCuenta[3] = {0, 0, 0};
    Centavos egresosCuenta[3] = {0, 0, 0};
    Centavos saldoInicial = 0;  // restante del día anterior
    Centavos ingresos = 0;
    Centavos egresos = 0;
    Centavos esperado = 0;      // saldoInicial + ingresos - egresos
    bool bloqueada = false;     // hay un cierre en esta fecha o posterior
    std::optional<CierreCaja> cierre;
    std::optional<Fecha> cierreAnterior;  // vacío = primer día de uso
};

// ---------------------------------------------------------------- Recordatorio
struct Recordatorio {
    Fecha hoy;
    int diasAnticipacion = 3;
    std::vector<Deuda> vencidas;
    std::vector<Deuda> venceHoy;
    std::vector<Deuda> proximas;
    int pendientesSinFecha = 0;
    ResumenDeudas totales;
    bool faltaPrecioHoy = false;
    std::optional<Fecha> diaSinCerrar;             // caja de compra de café
    std::optional<Fecha> diaSinCerrarOperaciones;  // caja de operaciones

    bool hayDeudasUrgentes() const { return !vencidas.empty() || !venceHoy.empty() || !proximas.empty(); }
    bool hayAlgo() const {
        return hayDeudasUrgentes() || faltaPrecioHoy || diaSinCerrar.has_value() || diaSinCerrarOperaciones.has_value();
    }
    std::string resumenCorto() const;
};

// ---------------------------------------------------------------- Usuarios
enum RolUsuario { ROL_ADMINISTRADOR = 1, ROL_OPERADOR = 2 };
const char* nombreRol(int rol);

// Una línea de la bitácora: quién hizo qué, cuándo y en qué computadora.
struct EntradaBitacora {
    long id = 0;
    Fecha fecha;
    std::string hora;     // HH:MM:SS
    std::string usuario;  // usuario con que se ingresó ("" = el programa)
    std::string equipo;   // nombre de la computadora
    std::string tipo;     // Compra, Venta, Caja, Impresión...
    std::string accion;   // frase corta: "Registró el comprobante U-000012"
    std::string detalle;  // datos para quien quiera ver más
};

struct Usuario {
    long id = 0;
    std::string usuario;  // nombre para ingresar (sin espacios)
    std::string nombre;   // nombre completo
    int rol = ROL_OPERADOR;
    bool activo = true;
    bool debeCambiar = false;  // debe cambiar la contraseña al ingresar
    bool esAdministrador() const { return rol == ROL_ADMINISTRADOR; }
};

// Marca de agua de la aplicación y los documentos.
enum MarcaAgua { MARCA_NINGUNA = 0, MARCA_DIAGONAL = 1, MARCA_SELLO = 2 };
const char* nombreMarcaAgua(int marca);

// ---------------------------------------------------------------- Empresa
struct Empresa {
    std::string nombre = "Beneficio Unimax";
    std::string rtn;
    std::string direccion;
    std::string telefono;
    std::string lineaDatos() const;  // "RTN ... · dirección · Tel. ..."
};

}  // namespace bu
