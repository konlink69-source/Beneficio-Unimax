#pragma once
// Todas las operaciones del negocio sobre la base de datos.
// Cada operación que mueve dinero registra automáticamente el movimiento de caja
// y las deudas que correspondan, dentro de una transacción.
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/Modelos.h"
#include "core/Panel.h"
#include "core/Seguridad.h"
#include "db/Esquema.h"
#include "db/Odbc.h"

namespace bu {

// Error de validación del negocio (mensaje listo para mostrar al usuario).
class ErrorNegocio : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// La salida dejaría la caja en negativo. Se puede hacer igual con autorización del administrador
// (ver Repositorio::PermitirNegativo).
class SaldoInsuficiente : public ErrorNegocio {
public:
    using ErrorNegocio::ErrorNegocio;
};

struct FiltroDeudas {
    int tipo = 0;  // 0 = todas, 1 = por pagar, 2 = por cobrar
    bool soloPendientes = true;
    long clienteId = 0;
    int categoria = 0;  // 0 = las dos cuentas, 1 = uva, 2 = pergamino
};

enum class ResultadoEliminar { Eliminado, Desactivado };

class Repositorio {
public:
    Repositorio(db::Conexion& c, db::Dialecto d) : c_(c), d_(d) {}

    // Usuario que queda registrado en cada operación (el que inició sesión).
    void usarUsuario(const std::string& usuario) { usuario_ = usuario; }
    const std::string& usuarioActual() const { return usuario_; }
    // Computadora que queda registrada en la bitácora.
    void usarEquipo(const std::string& equipo) { equipo_ = equipo; }

    // ------------------------------------------------ Bitácora
    // Anota una acción. Nunca falla: si no se puede escribir (por ejemplo, en SOLO CONSULTA), no pasa nada.
    void anotar(const std::string& tipo, const std::string& accion, const std::string& detalle = std::string());
    // Igual, pero a nombre de otro usuario (por ejemplo, un intento de ingreso fallido).
    void anotarComo(const std::string& usuario, const std::string& tipo, const std::string& accion,
                    const std::string& detalle = std::string());
    // Más recientes primero. usuario/tipo vacíos = todos.
    std::vector<EntradaBitacora> bitacora(const Fecha& desde, const Fecha& hasta, const std::string& usuario = std::string(),
                                          const std::string& tipo = std::string());
    // Usuarios que aparecen en la bitácora (para el filtro).
    std::vector<std::string> usuariosEnBitacora();

    // Para las pruebas: menos iteraciones del cifrado de contraseñas.
    void usarIteracionesHash(uint32_t n) { iteraciones_ = n; }

    // ------------------------------------------------ Usuarios
    // Si no hay usuarios, crea el usuario maestro "admin" con la contraseña inicial.
    void asegurarUsuarioMaestro(const std::vector<uint8_t>& sal);
    std::vector<Usuario> usuarios();
    std::optional<Usuario> usuarioPorId(long id);
    // Devuelve el usuario si el nombre y la contraseña son correctos (y está activo).
    std::optional<Usuario> autenticar(const std::string& usuario, const std::string& contrasena);
    long crearUsuario(Usuario& u, const std::string& contrasena, const std::vector<uint8_t>& sal);
    void guardarUsuario(const Usuario& u);  // nombre, rol y si está activo
    void cambiarContrasena(long id, const std::string& nueva, const std::vector<uint8_t>& sal, bool debeCambiar = false);
    // Código para recuperar el acceso si se olvida la contraseña del administrador.
    void guardarCodigoRecuperacion(const std::string& codigo, const std::vector<uint8_t>& sal);
    bool verificarCodigoRecuperacion(const std::string& codigo);

    // ------------------------------------------------ Configuración
    std::string config(const std::string& clave, const std::string& porDefecto = std::string());
    long configEntero(const std::string& clave, long porDefecto);
    void setConfig(const std::string& clave, const std::string& valor);
    Empresa empresa();

    // ------------------------------------------------ Clientes
    std::vector<Cliente> clientes(bool incluirInactivos = false);
    std::optional<Cliente> clientePorId(long id);
    std::optional<Cliente> clientePorDni(const std::string& dni);  // acepta con o sin guiones
    long guardarCliente(Cliente& c);  // inserta o actualiza; valida DNI/RTN
    ResultadoEliminar eliminarCliente(long id);
    // Busca por DNI; si no existe lo registra con el nombre dado.
    Cliente obtenerORegistrarCliente(const std::string& dni, const std::string& nombre,
                                     const std::string& telefono, int tipo);

    // Descuento (%) por defecto sobre el peso neto: 52 % húmedo y 45 % seco (Configuración); 0 para la uva.
    double descuentoPredeterminado(int tipoCafe);

    // ------------------------------------------------ Precios del día
    void guardarPrecios(const PreciosDia& p);
    PreciosDia preciosDelDia(const Fecha& f);
    // Los precios más recientes con fecha igual o anterior a "f" (vacío si no hay).
    PreciosDia ultimosPrecios(const Fecha& f);
    std::vector<PreciosDia> historialPrecios(const Fecha& desde, const Fecha& hasta);

    // ------------------------------------------------ Compras (comprobantes)
    long siguienteNumeroFactura(int categoria);
    // Primer número de factura de cada cuenta (uva U- o pergamino P-), de Configuración.
    long numeroInicialFactura(int categoria);
    long registrarFactura(Factura& f);
    std::optional<Factura> facturaPorId(long id);
    std::vector<Factura> facturas(const Fecha& desde, const Fecha& hasta);
    std::vector<FilaCompra> detalleCompras(const Fecha& desde, const Fecha& hasta);
    // Café en bodega hasta la fecha: compras menos ventas (sin anuladas).
    Inventario inventario(const Fecha& hasta);
    void anularFactura(long id, const std::string& motivo, const Fecha& hoy);
    // Borra el comprobante por completo (con su pago en caja, su deuda y su venta de depósito).
    // Solo si la caja de esos días sigue abierta y su saldo no tiene abonos.
    void eliminarFactura(long id, const std::string& motivo);
    // Comprobante que generó un movimiento de caja (pago o anulación), si lo hay.
    std::optional<long> facturaDeMovimiento(long movimientoId);

    // ------------------------------------------------ Depósitos (café guardado del productor)
    long siguienteNumeroDeposito();
    long registrarDeposito(Deposito& d);  // no mueve la caja
    std::optional<Deposito> depositoPorId(long id);
    // Más recientes primero. "soloPendientes" = con café sin vender. clienteId = 0: todos los clientes.
    std::vector<Deposito> depositos(bool soloPendientes, long clienteId = 0);
    std::vector<LiquidacionDeposito> liquidaciones(long depositoId);
    // Vende "libras" del depósito al precio dado: hace una factura normal (U- o P-) que paga "pagado"
    // en efectivo y deja el resto como deuda. Devuelve el Id de la factura.
    // "descuento" (%) sobre el peso, solo pergamino; si no se da, el de Configuración.
    long liquidarDeposito(long depositoId, const Fecha& fecha, double libras, double precioLibra, Centavos pagado,
                          const std::optional<Fecha>& vencimiento, const std::string& observaciones,
                          std::optional<double> descuento = std::nullopt);
    // Solo si no tiene ventas activas.
    void anularDeposito(long id, const std::string& motivo, const Fecha& hoy);

    // ------------------------------------------------ Ventas
    long siguienteNumeroVenta();
    long registrarVenta(Venta& v);
    std::vector<Venta> ventas(const Fecha& desde, const Fecha& hasta);
    void anularVenta(long id, const std::string& motivo, const Fecha& hoy);

    // ------------------------------------------------ Deudas
    long registrarDeuda(Deuda& d, bool afectaCaja);
    std::vector<Deuda> deudas(const FiltroDeudas& filtro);
    std::optional<Deuda> deudaPorId(long id);
    long registrarAbono(long deudaId, const Fecha& fecha, Centavos monto, const std::string& nota);
    std::vector<Abono> abonos(long deudaId);
    void anularAbono(long abonoId, const Fecha& hoy);
    void anularDeuda(long deudaId, const Fecha& hoy);
    ResumenDeudas resumenDeudas(long clienteId = 0, int categoria = 0);
    std::map<long, ResumenDeudas> resumenDeudasPorCliente();

    // ------------------------------------------------ Trabajadores (todo sale de la caja de operaciones)
    std::vector<Trabajador> trabajadores(bool incluirInactivos = false);
    std::optional<Trabajador> trabajadorPorId(long id);
    long guardarTrabajador(Trabajador& t);  // inserta o actualiza
    void activarTrabajador(long id, bool activo);
    // Anticipo: salida de la caja de operaciones que queda pendiente de descontar.
    long registrarAnticipo(AnticipoTrabajador& a);
    // trabajadorId 0 = todos. Más recientes primero.
    std::vector<AnticipoTrabajador> anticipos(long trabajadorId, bool soloPendientes);
    std::vector<AnticipoTrabajador> anticiposEntre(const Fecha& desde, const Fecha& hasta, long trabajadorId = 0);
    std::vector<AnticipoTrabajador> anticiposDePago(long pagoId);
    std::optional<AnticipoTrabajador> anticipoPorId(long id);
    // Solo si todavía no se descontó en un pago. Devuelve el dinero a la caja.
    void anularAnticipo(long id, const std::string& motivo, const Fecha& hoy);
    // Calcula bruto, anticipos y neto; guarda copia de la tarifa; descuenta los anticipos dados (completos).
    // Si p.tarifa es 0 se usa la del trabajador.
    long registrarPagoTrabajador(PagoTrabajador& p, const std::vector<long>& anticipoIds);
    std::optional<PagoTrabajador> pagoTrabajadorPorId(long id);
    std::vector<PagoTrabajador> pagosTrabajadores(const Fecha& desde, const Fecha& hasta, long trabajadorId = 0);
    // Devuelve el dinero a la caja y deja otra vez pendientes los anticipos que se habían descontado.
    void anularPagoTrabajador(long id, const std::string& motivo, const Fecha& hoy);
    ResumenTrabajador resumenTrabajador(long trabajadorId);  // 0 = todos

    // ------------------------------------------------ Cajas
    // Dos cajas independientes (CAJA_CAFE y CAJA_OPERACIONES), cada una con su saldo, apertura, cierre e
    // historial. Si no se dice cuál, es la caja de compra de café.
    bool cajaBloqueada(const Fecha& f, int caja = CAJA_CAFE);  // hay cierre en esa fecha o posterior
    Centavos saldoInicial(const Fecha& f, int caja = CAJA_CAFE);
    std::vector<MovimientoCaja> movimientos(const Fecha& f, int caja = CAJA_CAFE);
    std::vector<MovimientoCaja> movimientosEntre(const Fecha& desde, const Fecha& hasta, int caja);
    ResumenCaja resumenCaja(const Fecha& f, int caja = CAJA_CAFE);
    // Dinero con que abre la caja ese día (lo escribe la cajera; se compara con lo que quedó ayer).
    void registrarApertura(const Fecha& f, Centavos monto, int caja = CAJA_CAFE);
    std::optional<Centavos> apertura(const Fecha& f, int caja = CAJA_CAFE);
    std::optional<CierreCaja> cierre(const Fecha& f, int caja = CAJA_CAFE);
    std::vector<CierreCaja> cierres(const Fecha& desde, const Fecha& hasta, int caja = CAJA_CAFE);
    void cerrarCaja(const Fecha& f, Centavos efectivoContado, const std::string& notas, int caja = CAJA_CAFE);
    void reabrirCaja(const Fecha& f, int caja = CAJA_CAFE);
    long registrarMovimientoManual(const Fecha& f, TipoMovimiento tipo, Centavos monto, const std::string& concepto,
                                   int caja = CAJA_CAFE);
    void eliminarMovimientoManual(long id);
    // Pasa dinero de una caja a la otra: salida en la de origen y entrada en la otra, con el mismo número.
    long traspasarEntreCajas(int origen, const Fecha& f, Centavos monto, const std::string& concepto);
    // Devuelve el dinero de un traspaso (deja las dos anulaciones a la vista).
    void anularTraspaso(long movimientoId, const Fecha& hoy);
    // Mientras exista, las salidas pueden dejar una caja en negativo (lo autorizó el administrador).
    class PermitirNegativo {
    public:
        explicit PermitirNegativo(Repositorio& r) : r_(r) { r_.permitirNegativo_ = true; }
        ~PermitirNegativo() { r_.permitirNegativo_ = false; }
        PermitirNegativo(const PermitirNegativo&) = delete;
        PermitirNegativo& operator=(const PermitirNegativo&) = delete;

    private:
        Repositorio& r_;
    };
    // Modo práctica: deja la base sin movimientos (sin clientes, facturas, caja, deudas, depósitos,
    // precios ni bitácora). Se conservan los usuarios y la configuración. Solo para la copia de práctica.
    void vaciarParaPractica();
    // Primer día anterior a "hoy" con movimientos y sin cierre.
    std::optional<Fecha> diaSinCerrar(const Fecha& hoy, int caja = CAJA_CAFE);

    // ------------------------------------------------ Recordatorio diario
    Recordatorio recordatorio(const Fecha& hoy);

private:
    long ultimoId();
    std::optional<Fecha> ultimoCierre(const std::optional<Fecha>& antesDe, int caja);
    void exigirCajaAbierta(int caja, const Fecha& f, const std::string& accion);
    // Lanza SaldoInsuficiente si la salida deja la caja en negativo (salvo que se haya autorizado).
    void exigirSaldo(int caja, const Fecha& f, Centavos salida, const std::string& accion);
    long insertarMovimiento(int caja, int categoria, const Fecha& f, TipoMovimiento t, const std::string& origen,
                            const std::string& concepto, const std::string& referencia, Centavos monto);
    long idSinComprador();
    long insertarDeuda(const Deuda& d);
    void insertarFactura(Factura& f, const Cliente& cliente);
    int abonosActivos(long deudaId);
    std::optional<Deuda> deudaDeComprobante(const char* columna, long id);
    std::pair<Centavos, Centavos> sumarMovimientos(int caja, const std::string& condicion, const std::vector<Fecha>& fechas);

    int administradoresActivos(long excepto);

    db::Conexion& c_;
    db::Dialecto d_;
    std::string usuario_;
    std::string equipo_;
    uint32_t iteraciones_ = ITERACIONES_HASH;
    bool permitirNegativo_ = false;
};

}  // namespace bu
