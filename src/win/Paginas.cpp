#include "win/Paginas.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "win/App.h"
#include "win/Tema.h"

namespace bu::win {

HWND Pagina::crear(HWND padre, int plantilla) {
    // La plantilla se usa con el tamaño de letra elegido para la pantalla (todo crece con la letra).
    const std::vector<BYTE> t = plantillaDialogo(plantilla, tamanoLetra());
    if (t.empty()) return nullptr;
    return CreateDialogIndirectParamW(App::instancia().hInst, reinterpret_cast<LPCDLGTEMPLATEW>(t.data()), padre,
                                      proc, reinterpret_cast<LPARAM>(this));
}

void Pagina::aplicarMarcaAgua(int marca) {
    // El logo del beneficio, tenue, de fondo en toda la pestaña (también detrás de las tablas).
    tema::usarLogo(h_, marca != 0);
    if (h_) tema::refrescar(h_);
}

void Pagina::colorTexto(int id, COLORREF color) {
    coloresTexto_[id] = color;
    InvalidateRect(GetDlgItem(h_, id), nullptr, TRUE);
}

namespace {
HFONT letraEscalada(LOGFONTW lf, double escala) {
    // Las letras se crean una vez por tamaño y se reutilizan.
    static std::vector<std::pair<std::wstring, HFONT>> cache;
    lf.lfHeight = static_cast<LONG>(lf.lfHeight * escala + (lf.lfHeight < 0 ? -0.5 : 0.5));
    if (lf.lfHeight == 0) lf.lfHeight = -1;
    const std::wstring clave = std::wstring(lf.lfFaceName) + L"|" + std::to_wstring(lf.lfHeight) + L"|" +
                               std::to_wstring(lf.lfWeight) + L"|" + std::to_wstring(lf.lfItalic);
    for (const auto& c : cache)
        if (c.first == clave) return c.second;
    HFONT f = CreateFontIndirectW(&lf);
    cache.push_back({clave, f});
    return f;
}

}  // namespace

void Pagina::guardarDiseno() {
    RECT rc;
    GetClientRect(h_, &rc);
    tamanoDiseno_ = {rc.right, rc.bottom};
    originales_.clear();
    for (HWND c = GetWindow(h_, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        Original o{};
        o.control = c;
        GetWindowRect(c, &o.rect);
        MapWindowPoints(nullptr, h_, reinterpret_cast<POINT*>(&o.rect), 2);
        wchar_t clase[32] = {0};
        GetClassNameW(c, clase, 31);
        o.combo = _wcsicmp(clase, L"ComboBox") == 0;
        o.tabla = _wcsicmp(clase, WC_LISTVIEWW) == 0;
        o.marco = _wcsicmp(clase, L"Button") == 0 && (GetWindowLongW(c, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX;
        HFONT f = reinterpret_cast<HFONT>(SendMessageW(c, WM_GETFONT, 0, 0));
        o.tieneLetra = f && GetObjectW(f, sizeof o.letra, &o.letra) > 0;
        // Botones en negrita para que se vean mejor.
        if (o.tieneLetra && _wcsicmp(clase, L"Button") == 0) {
            const LONG estilo = GetWindowLongW(c, GWL_STYLE) & BS_TYPEMASK;
            if (estilo == BS_PUSHBUTTON || estilo == BS_DEFPUSHBUTTON) {
                o.letra.lfWeight = FW_BOLD;
                SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(letraEscalada(o.letra, 1.0)), TRUE);
            }
        }
        originales_.push_back(o);
    }
}

void Pagina::escalar(int ancho, int alto) {
    if (tamanoDiseno_.cx <= 0 || tamanoDiseno_.cy <= 0 || originales_.empty()) return;
    // Cada dirección se ajusta por separado para llenar la ventana; las letras crecen con la menor.
    double ex = static_cast<double>(ancho) / tamanoDiseno_.cx;
    double ey = static_cast<double>(alto) / tamanoDiseno_.cy;
    double e = std::max(0.85, std::min(std::min(ex, ey), 2.2));
    ex = std::max(0.85, std::min(ex, e * 1.9));
    ey = std::max(0.85, std::min(ey, e * 1.6));
    if (std::abs(ex - escalaX_) < 0.005 && std::abs(ey - escalaY_) < 0.005 && std::abs(e - escalaActual_) < 0.005) return;
    HDWP posiciones = BeginDeferWindowPos(static_cast<int>(originales_.size()));
    for (const auto& o : originales_) {
        const int x = static_cast<int>(o.rect.left * ex) - desplazamiento_.x;
        const int y = static_cast<int>(o.rect.top * ey) - desplazamiento_.y;
        const int w = static_cast<int>((o.rect.right - o.rect.left) * ex);
        // Tablas y marcos crecen con el alto de la ventana; los campos y botones, con la letra.
        const int altoOriginal = o.rect.bottom - o.rect.top;
        const bool crece = o.tabla || o.marco || altoOriginal > 60;
        int h = static_cast<int>(altoOriginal * (crece ? ey : e));
        if (o.combo) h += static_cast<int>(200 * e);  // alto de la lista desplegable
        if (posiciones)
            posiciones = DeferWindowPos(posiciones, o.control, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        if (o.tieneLetra) SendMessageW(o.control, WM_SETFONT, reinterpret_cast<WPARAM>(letraEscalada(o.letra, e)), FALSE);
    }
    if (posiciones) EndDeferWindowPos(posiciones);
    escalaActual_ = e;
    escalaX_ = ex;
    escalaY_ = ey;
    InvalidateRect(h_, nullptr, TRUE);
}

namespace {
// Lo más chico que se achica una pestaña; si la ventana es menor, se desplaza con las barras.
constexpr double ESCALA_MINIMA = 0.85;
}  // namespace

void Pagina::ajustarTamano(int ancho, int alto) {
    cliente_ = {ancho, alto};
    if (originales_.empty() || tamanoDiseno_.cx <= 0 || tamanoDiseno_.cy <= 0) {
        // Pestaña sin controles (dibujada a mano, como Inicio): no se desplaza.
        escalar(ancho, alto);
        alRedimensionar(ancho, alto);
        tema::refrescar(h_);
        return;
    }
    // El contenido nunca es más chico que el mínimo; lo que no cabe se ve con las barras.
    contenido_.cx = std::max(ancho, static_cast<int>(std::ceil(tamanoDiseno_.cx * ESCALA_MINIMA)));
    contenido_.cy = std::max(alto, static_cast<int>(std::ceil(tamanoDiseno_.cy * ESCALA_MINIMA)));
    ++ajustando_;
    // Primero se corrige el desplazamiento (si la ventana creció), luego se acomoda todo.
    const int x = std::clamp(static_cast<int>(desplazamiento_.x), 0, static_cast<int>(contenido_.cx - ancho));
    const int y = std::clamp(static_cast<int>(desplazamiento_.y), 0, static_cast<int>(contenido_.cy - alto));
    if (x != desplazamiento_.x || y != desplazamiento_.y) desplazarA(x, y);
    escalar(contenido_.cx, contenido_.cy);
    alRedimensionar(contenido_.cx, contenido_.cy);
    for (const auto& o : originales_)
        if (o.tabla) ajustarColumnas(o.control);
    // Las barras se muestran solas si el contenido es mayor que la ventana (puede llegar otro WM_SIZE).
    if (ajustando_ < 4) {
        // Mostrar u ocultar una barra cambia el área visible y llega otro WM_SIZE (que ya deja todo
        // acomodado): en ese caso aquí no se hace nada más.
        for (const int barra : {SB_HORZ, SB_VERT}) {
            if (cliente_.cx != ancho || cliente_.cy != alto) break;
            SCROLLINFO si{};
            si.cbSize = sizeof si;
            si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
            si.nMax = (barra == SB_HORZ ? contenido_.cx : contenido_.cy) - 1;
            si.nPage = static_cast<UINT>(barra == SB_HORZ ? cliente_.cx : cliente_.cy);
            si.nPos = barra == SB_HORZ ? desplazamiento_.x : desplazamiento_.y;
            SetScrollInfo(h_, barra, &si, TRUE);
        }
    }
    --ajustando_;
    tema::refrescar(h_);
}

void Pagina::desplazarA(int x, int y) {
    x = std::clamp(x, 0, std::max(0, static_cast<int>(contenido_.cx - cliente_.cx)));
    y = std::clamp(y, 0, std::max(0, static_cast<int>(contenido_.cy - cliente_.cy)));
    const int dx = static_cast<int>(desplazamiento_.x) - x, dy = static_cast<int>(desplazamiento_.y) - y;
    if (!dx && !dy) return;
    desplazamiento_ = {x, y};
    // Se mueven todos los controles a la vez (sin parpadeo).
    int n = 0;
    for (HWND c = GetWindow(h_, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) ++n;
    HDWP pos = BeginDeferWindowPos(n);
    for (HWND c = GetWindow(h_, GW_CHILD); c && pos; c = GetWindow(c, GW_HWNDNEXT)) {
        RECT r;
        GetWindowRect(c, &r);
        MapWindowPoints(nullptr, h_, reinterpret_cast<POINT*>(&r), 2);
        pos = DeferWindowPos(pos, c, nullptr, r.left + dx, r.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (pos) EndDeferWindowPos(pos);
    SetScrollPos(h_, SB_HORZ, x, TRUE);
    SetScrollPos(h_, SB_VERT, y, TRUE);
    if (!ajustando_) tema::refrescar(h_);  // fondo y tarjetas en su nuevo lugar
}

void Pagina::desplazarCon(int barra, int accion) {
    SCROLLINFO si{};
    si.cbSize = sizeof si;
    si.fMask = SIF_ALL;
    GetScrollInfo(h_, barra, &si);
    const int linea = std::max(16, static_cast<int>(si.nPage) / 12);
    int p = si.nPos;
    switch (accion) {
        case SB_LINEUP: p -= linea; break;
        case SB_LINEDOWN: p += linea; break;
        case SB_PAGEUP: p -= static_cast<int>(si.nPage); break;
        case SB_PAGEDOWN: p += static_cast<int>(si.nPage); break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: p = si.nTrackPos; break;
        case SB_TOP: p = 0; break;
        case SB_BOTTOM: p = si.nMax; break;
        default: return;
    }
    if (barra == SB_HORZ)
        desplazarA(p, desplazamiento_.y);
    else
        desplazarA(desplazamiento_.x, p);
}

// Al pasar con Tab a un campo que está fuera de la vista, se desplaza para mostrarlo.
void Pagina::asegurarVisible(HWND control) {
    if (!control || GetParent(control) != h_) return;
    if (contenido_.cx <= cliente_.cx && contenido_.cy <= cliente_.cy) return;
    RECT r;
    GetWindowRect(control, &r);
    MapWindowPoints(nullptr, h_, reinterpret_cast<POINT*>(&r), 2);
    const int m = 8;
    int x = desplazamiento_.x, y = desplazamiento_.y;
    if (r.right + m > cliente_.cx) x += r.right + m - cliente_.cx;
    if (r.left - m < 0) x += r.left - m;
    if (r.bottom + m > cliente_.cy) y += r.bottom + m - cliente_.cy;
    if (r.top - m < 0) y += r.top - m;
    desplazarA(x, y);
}

// Reparte el ancho de la tabla entre sus columnas (en la misma proporción), para que todas se vean
// sin barra horizontal: así los montos, que van al final, nunca quedan escondidos.
void Pagina::ajustarColumnas(HWND tabla) {
    HWND encabezado = ListView_GetHeader(tabla);
    const int n = encabezado ? Header_GetItemCount(encabezado) : 0;
    if (n <= 0) return;
    RECT r;
    GetClientRect(tabla, &r);
    // Se deja el espacio de la barra vertical aunque no se vea (aparece al llenarse la tabla).
    const int disponible = static_cast<int>(r.right) - ((GetWindowLongW(tabla, GWL_STYLE) & WS_VSCROLL)
                                                            ? 0
                                                            : GetSystemMetrics(SM_CXVSCROLL)) - 2;
    if (disponible < n * 20) return;
    std::vector<int> anchos(static_cast<size_t>(n));
    double total = 0;
    for (int i = 0; i < n; ++i) total += anchos[static_cast<size_t>(i)] = std::max(1, ListView_GetColumnWidth(tabla, i));
    if (std::abs(total - disponible) < 2) return;
    int usado = 0;
    for (int i = 0; i < n; ++i) {
        const int w = i == n - 1 ? disponible - usado
                                 : std::max(24, static_cast<int>(anchos[static_cast<size_t>(i)] * disponible / total));
        ListView_SetColumnWidth(tabla, i, std::max(24, w));
        usado += w;
    }
}

void Pagina::alRedimensionar(int ancho, int alto) {
    if (controlEstirable_) estirar(controlEstirable_, ancho, alto, true, true);
}

void Pagina::estirar(int id, int ancho, int alto, bool horizontal, bool vertical) {
    HWND c = GetDlgItem(h_, id);
    if (!c) return;
    RECT r;
    GetWindowRect(c, &r);
    MapWindowPoints(nullptr, h_, reinterpret_cast<POINT*>(&r), 2);
    // Posición dentro del contenido (sin el desplazamiento de las barras).
    const int izquierda = static_cast<int>(r.left + desplazamiento_.x);
    const int arriba = static_cast<int>(r.top + desplazamiento_.y);
    // Se deja a la derecha y abajo el mismo margen que tiene en el diseño (no el de la izquierda: una
    // tabla que empieza a la mitad de la pestaña quedaba con la mitad del ancho).
    int margenDerecho = izquierda, margenAbajo = izquierda;
    for (const auto& o : originales_) {
        if (o.control != c) continue;
        margenDerecho = static_cast<int>((tamanoDiseno_.cx - o.rect.right) * escalaX_);
        margenAbajo = static_cast<int>((tamanoDiseno_.cy - o.rect.bottom) * escalaY_);
        break;
    }
    const int w = horizontal ? std::max(120, ancho - izquierda - margenDerecho) : static_cast<int>(r.right - r.left);
    const int h = vertical ? std::max(80, alto - arriba - margenAbajo) : static_cast<int>(r.bottom - r.top);
    SetWindowPos(c, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

INT_PTR CALLBACK Pagina::proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<Pagina*>(GetWindowLongPtrW(h, DWLP_USER));
    switch (msg) {
        case WM_INITDIALOG:
            self = reinterpret_cast<Pagina*>(lp);
            SetWindowLongPtrW(h, DWLP_USER, lp);
            self->h_ = h;
            intentar(h, [&] { self->alIniciar(); });
            limitarCampos(h);
            self->guardarDiseno();
            tema::usarLogo(h, App::instancia().marcaAgua() != 0);
            tema::preparar(h);
            return FALSE;
        case WM_ERASEBKGND:
            if (tema::pintarFondo(h, reinterpret_cast<HDC>(wp))) {
                SetWindowLongPtrW(h, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }
            return FALSE;
        case WM_PAINT: {
            if (!self) return FALSE;
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT r;
            GetClientRect(h, &r);
            // Doble búfer: el dibujo propio se hace en memoria y se copia de una vez.
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, std::max(1L, r.right), std::max(1L, r.bottom));
            HGDIOBJ anterior = SelectObject(mem, bmp);
            FillRect(mem, &r, tema::pincel(tema::fondoDe(h)));
            bool dibujo = false;
            intentar(h, [&] { dibujo = self->alPintar(mem, r); });
            if (dibujo) BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, anterior);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(h, &ps);
            return TRUE;
        }
        case WM_MOUSEMOVE:
        case WM_MOUSELEAVE:
        case WM_LBUTTONUP:
            if (self) {
                bool atendido = false;
                intentar(h, [&] {
                    atendido = self->alRaton(msg, static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
                });
                return atendido ? TRUE : FALSE;
            }
            return FALSE;
        case WM_SETCURSOR:
            if (self && reinterpret_cast<HWND>(wp) == h && LOWORD(lp) == HTCLIENT) {
                POINT p;
                GetCursorPos(&p);
                ScreenToClient(h, &p);
                if (self->alRaton(WM_SETCURSOR, p.x, p.y)) {
                    SetWindowLongPtrW(h, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
            }
            return FALSE;
        case WM_DRAWITEM:
            return tema::dibujarBoton(reinterpret_cast<const DRAWITEMSTRUCT*>(lp)) ? TRUE : FALSE;
        case WM_COMMAND: {
            if (!self) return FALSE;
            const int id = LOWORD(wp);
            if ((HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == CBN_SETFOCUS) &&
                reinterpret_cast<HWND>(lp) == GetFocus())
                self->asegurarVisible(reinterpret_cast<HWND>(lp));
            if (id == IDOK) {
                intentar(h, [&] { self->alAceptar(); });
                return TRUE;
            }
            if (id == IDCANCEL) return TRUE;  // Esc no cierra la pestaña
            bool atendido = false;
            intentar(h, [&] { atendido = self->alComando(id, HIWORD(wp)); });
            return atendido ? TRUE : FALSE;
        }
        case WM_NOTIFY: {
            if (!self) return FALSE;
            if (reinterpret_cast<NMHDR*>(lp)->code == NM_SETFOCUS)
                self->asegurarVisible(reinterpret_cast<NMHDR*>(lp)->hwndFrom);
            if (reinterpret_cast<NMHDR*>(lp)->code == DTN_DATETIMECHANGE)
                actualizarFormatoFecha(reinterpret_cast<NMHDR*>(lp)->hwndFrom);
            LRESULT r = 0;
            bool atendido = false;
            intentar(h, [&] { atendido = self->alNotificar(reinterpret_cast<NMHDR*>(lp), r); });
            if (atendido) {
                SetWindowLongPtrW(h, DWLP_MSGRESULT, r);
                return TRUE;
            }
            return FALSE;
        }
        case WM_SIZE:
            if (self) self->ajustarTamano(LOWORD(lp), HIWORD(lp));  // también refresca fondo y tarjetas
            return TRUE;
        case WM_HSCROLL:
        case WM_VSCROLL:
            if (!self || lp) return FALSE;  // lp != 0: viene de un control (no de las barras de la pestaña)
            self->desplazarCon(msg == WM_HSCROLL ? SB_HORZ : SB_VERT, LOWORD(wp));
            return TRUE;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL: {
            if (!self) return FALSE;
            // Rueda: arriba/abajo (con Mayús o la rueda horizontal: a los lados).
            const bool horizontal = msg == WM_MOUSEHWHEEL || (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT);
            const bool cabe = horizontal ? self->contenido_.cx <= self->cliente_.cx : self->contenido_.cy <= self->cliente_.cy;
            if (cabe) return FALSE;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (msg == WM_MOUSEHWHEEL) delta = -delta;
            const int paso = -delta * 60 / WHEEL_DELTA;
            if (horizontal)
                self->desplazarA(self->desplazamiento_.x + paso, self->desplazamiento_.y);
            else
                self->desplazarA(self->desplazamiento_.x, self->desplazamiento_.y + paso);
            SetWindowLongPtrW(h, DWLP_MSGRESULT, 0);
            return TRUE;
        }
        case WM_CTLCOLORDLG:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            if (!self) return FALSE;
            const auto it = self->coloresTexto_.find(GetDlgCtrlID(reinterpret_cast<HWND>(lp)));
            const COLORREF color = it == self->coloresTexto_.end() ? tema::TEXTO : it->second;
            return tema::colorControl(h, msg, reinterpret_cast<HDC>(wp), reinterpret_cast<HWND>(lp), color);
        }
        default:
            return FALSE;
    }
}

}  // namespace bu::win
