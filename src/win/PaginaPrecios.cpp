// Pestaña "Precio del día": uva por libra, pergamino (húmedo y seco) por quintal.
#include "win/App.h"
#include "win/Paginas.h"
#include "win/resource.h"

namespace bu::win {

namespace {

// Uva por libra; pergamino húmedo y seco por quintal.
const int ID_PRECIO[NUM_TIPOS_CAFE + 1] = {0, IDC_P_LB1, IDC_P_QQ2, IDC_P_QQ3};

class PaginaPrecios : public Pagina {
public:
    const wchar_t* titulo() const override { return L"Precio del día"; }

    void alIniciar() override {
        controlEstirable_ = IDC_P_LISTA;
        configurarFecha(h_, IDC_P_FECHA);
        ponerFecha(h_, IDC_P_FECHA, Fecha::hoy());
        lvConfigurar(h_, IDC_P_LISTA,
                     {{L"Fecha", 70},
                      {L"Uva (L por libra)", 110, true},
                      {L"P. húmedo (L por quintal)", 140, true},
                      {L"P. seco (L por quintal)", 140, true}});
        ponerFuente(h_, IDC_P_ESTADO, fuenteNegrita());
    }

    void alMostrar() override { cargar(); }

    bool alComando(int id, int /*codigo*/) override {
        if (id == IDC_P_GUARDAR) {
            guardar();
            return true;
        }
        return false;
    }

    bool alNotificar(NMHDR* nm, LRESULT& r) override {
        if (nm->idFrom == IDC_P_FECHA && nm->code == DTN_DATETIMECHANGE) {
            cargar();
            r = 0;
            return true;
        }
        return false;
    }

    void alAceptar() override { guardar(); }

private:
    void ponerPrecios(const PreciosDia& p) {
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t)
            ponerTexto(h_, ID_PRECIO[t], p.tiene(t) ? numeroPrecio(precioEnUnidad(t, p.precioLibra[t])) : std::string());
    }

    void cargar() {
        const Fecha f = leerFecha(h_, IDC_P_FECHA);
        const PreciosDia p = repo().preciosDelDia(f);
        if (!p.vacio()) {
            ponerPrecios(p);
            ponerTexto(h_, IDC_P_ESTADO, "Precios guardados para esta fecha.");
            colorTexto(IDC_P_ESTADO, COLOR_VERDE);
        } else {
            const PreciosDia u = repo().ultimosPrecios(f);
            ponerPrecios(u);
            if (u.vacio())
                ponerTexto(h_, IDC_P_ESTADO, "Sin precios. Escríbalos y presione Guardar.");
            else
                ponerTexto(h_, IDC_P_ESTADO, "Sin guardar. Se muestran los del " + u.fecha.texto() + ".");
            colorTexto(IDC_P_ESTADO, COLOR_ROJO);
        }
        lvLimpiar(h_, IDC_P_LISTA);
        const Fecha hasta = f > Fecha::hoy() ? f : Fecha::hoy();
        for (const auto& h : repo().historialPrecios(hasta.sumarDias(-90), hasta)) {
            std::vector<std::string> celdas = {h.fecha.texto()};
            for (int t = 1; t <= NUM_TIPOS_CAFE; ++t)
                celdas.push_back(h.tiene(t) ? numeroPrecio(precioEnUnidad(t, h.precioLibra[t])) : std::string("—"));
            lvAgregar(h_, IDC_P_LISTA, celdas, 0);
        }
    }

    void guardar() {
        PreciosDia p;
        p.fecha = leerFecha(h_, IDC_P_FECHA);
        for (int t = 1; t <= NUM_TIPOS_CAFE; ++t) {
            if (vacio(h_, ID_PRECIO[t])) continue;
            const auto v = leerDecimal(h_, ID_PRECIO[t]);
            if (!v || *v < 0) {
                mostrarAviso(h_, std::string("El precio de ") + nombreTipoCafe(t) + " no es válido.");
                enfocar(h_, ID_PRECIO[t]);
                return;
            }
            p.precioLibra[t] = redondear(precioPorLibra(t, *v), 4);  // se guarda siempre por libra
        }
        if (intentar(h_, [&] { repo().guardarPrecios(p); })) {
            cargar();
            mostrarInfo(h_, "Precios del " + p.fecha.texto() + " guardados.");
        }
    }
};

}  // namespace

std::unique_ptr<Pagina> crearPaginaPrecios() { return std::make_unique<PaginaPrecios>(); }

}  // namespace bu::win
