#include "win/Notificacion.h"

#include <algorithm>

#include "win/App.h"
#include "win/Tema.h"

namespace bu::win {

namespace {

const wchar_t* const CLASE = L"BeneficioUnimaxNotificacion";

int px(int v) {
    static const int ppp = [] {
        HDC dc = GetDC(nullptr);
        const int d = GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(nullptr, dc);
        return d;
    }();
    return MulDiv(v, ppp, 96);
}

struct Estado {
    HWND ventana = nullptr;
    HWND principal = nullptr;
    int version = 0;
    std::string novedades;
    RECT botonActualizar{}, botonLuego{}, botonCerrar{};
    int encima = 0;  // 1 = Actualizar, 2 = Más tarde, 3 = cerrar
};
Estado e;

int ancho() { return px(380); }
int alto() { return px(132); }

bool dentro(const RECT& r, POINT p) { return PtInRect(&r, p) != FALSE; }

int zonaEn(POINT p) {
    if (dentro(e.botonActualizar, p)) return 1;
    if (dentro(e.botonLuego, p)) return 2;
    if (dentro(e.botonCerrar, p)) return 3;
    return 0;
}

void pintar(HWND h, HDC dc) {
    RECT r;
    GetClientRect(h, &r);
    HBRUSH fondo = tema::pincel(tema::TARJETA);
    FillRect(dc, &r, fondo);
    // Borde y franja café a la izquierda.
    tema::rectRedondeado(dc, {0, 0, r.right, r.bottom}, 0, tema::TARJETA, tema::BORDE);
    RECT franja{0, 0, px(5), r.bottom};
    FillRect(dc, &franja, tema::pincel(tema::CAFE));

    const int pad = px(16);
    const int xIcono = px(5) + pad;
    // Círculo con el ícono de descarga.
    const int radio = px(18);
    tema::circulo(dc, xIcono + radio, pad + radio, radio, tema::CREMA);
    if (HFONT fi = tema::fuenteIconos(px(18))) {
        RECT ri{xIcono, pad, xIcono + 2 * radio, pad + 2 * radio};
        tema::texto(dc, "\xEE\xA2\x96", ri, fi, tema::CAFE, DT_CENTER | DT_VCENTER | DT_SINGLELINE);  // U+E896
    }

    const int xTexto = xIcono + 2 * radio + px(12);
    HFONT titulo = fuente(tamanoLetra() + 1.0, true);
    HFONT normal = fuente(tamanoLetra(), false);
    const int altoTitulo = tema::altoTexto(dc, titulo);
    const int altoNormal = tema::altoTexto(dc, normal);
    tema::texto(dc, "Hay una actualización disponible", {xTexto, pad - px(2), r.right - px(40), pad - px(2) + altoTitulo},
                titulo, tema::TEXTO, DT_LEFT | DT_END_ELLIPSIS);
    const std::string linea = "Versión " + std::to_string(e.version) +
                              (e.novedades.empty() ? std::string() : ": " + e.novedades);
    tema::texto(dc, linea, {xTexto, pad - px(2) + altoTitulo + px(2), r.right - pad, pad + altoTitulo + altoNormal + px(2)},
                normal, tema::TEXTO_SUAVE, DT_LEFT | DT_END_ELLIPSIS);

    // Cerrar (X) arriba a la derecha.
    e.botonCerrar = {r.right - px(36), px(8), r.right - px(8), px(36)};
    if (e.encima == 3) tema::rectRedondeado(dc, e.botonCerrar, px(4), tema::SELECCION, tema::SELECCION);
    if (HFONT fi = tema::fuenteIconos(px(10)))
        tema::texto(dc, "\xEE\xA2\xBB", e.botonCerrar, fi, tema::TEXTO_SUAVE, DT_CENTER | DT_VCENTER | DT_SINGLELINE);  // U+E8BB
    else
        tema::texto(dc, "x", e.botonCerrar, normal, tema::TEXTO_SUAVE, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Botones abajo a la derecha.
    HFONT fb = fuente(tamanoLetra(), true);
    const int altoBoton = std::max(px(32), altoNormal + px(12));
    const int yb = r.bottom - pad - altoBoton;
    const int anchoAct = tema::anchoTexto(dc, fb, "Actualizar ahora") + px(28);
    const int anchoLuego = tema::anchoTexto(dc, normal, "Más tarde") + px(24);
    e.botonActualizar = {r.right - pad - anchoAct, yb, r.right - pad, yb + altoBoton};
    e.botonLuego = {e.botonActualizar.left - px(8) - anchoLuego, yb, e.botonActualizar.left - px(8), yb + altoBoton};
    tema::rectRedondeado(dc, e.botonActualizar, px(6), e.encima == 1 ? tema::CAFE_HOVER : tema::CAFE,
                         e.encima == 1 ? tema::CAFE_HOVER : tema::CAFE);
    tema::texto(dc, "Actualizar ahora", e.botonActualizar, fb, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    tema::rectRedondeado(dc, e.botonLuego, px(6), e.encima == 2 ? tema::SELECCION : tema::TARJETA, tema::BORDE);
    tema::texto(dc, "Más tarde", e.botonLuego, normal, tema::TEXTO, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void pulsar(int zona) {
    if (zona == 0) return;
    if (zona == 1) {
        // Con otra ventana abierta (un diálogo) se espera a que la cierren.
        if (!IsWindowEnabled(e.principal)) {
            MessageBeep(MB_ICONWARNING);
            return;
        }
        HWND principal = e.principal;
        cerrarNotificacion();
        PostMessageW(principal, WM_APP_ACTUALIZAR_AHORA, 0, 0);
        return;
    }
    cerrarNotificacion();
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT r;
            GetClientRect(h, &r);
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, std::max(1L, r.right), std::max(1L, r.bottom));
            HGDIOBJ antes = SelectObject(mem, bmp);
            pintar(h, mem);
            BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, antes);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE: {
            const int z = zonaEn({static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))});
            if (z != e.encima) {
                e.encima = z;
                InvalidateRect(h, nullptr, FALSE);
                TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
                TrackMouseEvent(&t);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            e.encima = 0;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, e.encima ? MAKEINTRESOURCEW(32649) /*IDC_HAND*/ : MAKEINTRESOURCEW(32512)));
            return TRUE;
        case WM_LBUTTONUP:
            pulsar(zonaEn({static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))}));
            return 0;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;  // no le quita el foco a lo que se está escribiendo
        case WM_DESTROY:
            if (e.ventana == h) e.ventana = nullptr;
            return 0;
        default:
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

}  // namespace

void ubicarNotificacion() {
    if (!e.ventana || !e.principal) return;
    RECT c;
    GetClientRect(e.principal, &c);
    POINT abajo{c.right, c.bottom};
    ClientToScreen(e.principal, &abajo);
    const int margen = px(20);
    SetWindowPos(e.ventana, nullptr, abajo.x - ancho() - margen, abajo.y - alto() - margen, ancho(), alto(),
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

void mostrarNotificacionActualizacion(HWND principal, int version, const std::string& novedades) {
    static bool registrada = false;
    if (!registrada) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof wc;
        wc.style = CS_DROPSHADOW;
        wc.lpfnWndProc = proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.lpszClassName = CLASE;
        RegisterClassExW(&wc);
        registrada = true;
    }
    e.principal = principal;
    e.version = version;
    // Solo la primera línea de las novedades (el título del cambio).
    e.novedades = novedades.substr(0, novedades.find_first_of("\r\n"));
    e.encima = 0;
    if (!e.ventana) {
        // Ventana "propia" de la principal: se queda encima de ella, se esconde si se minimiza.
        e.ventana = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, CLASE, L"Actualización disponible", WS_POPUP,
                                    0, 0, ancho(), alto(), principal, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!e.ventana) return;
    }
    ubicarNotificacion();
    InvalidateRect(e.ventana, nullptr, FALSE);
    if (!IsWindowVisible(e.ventana)) {
        if (!AnimateWindow(e.ventana, 250, AW_BLEND)) ShowWindow(e.ventana, SW_SHOWNOACTIVATE);
    }
    MessageBeep(MB_ICONASTERISK);
}

void cerrarNotificacion() {
    if (e.ventana) DestroyWindow(e.ventana);
    e.ventana = nullptr;
}

}  // namespace bu::win
