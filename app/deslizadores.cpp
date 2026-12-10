#include "deslizadores.h"
#include <commctrl.h>
#include <cmath>
#include "voz.h"

using ol::decir;
namespace {
struct Est { std::vector<Desl>* d; std::vector<Casilla>* c; std::function<void(int, double)> ch; std::function<void(int, bool)> cc; std::vector<HWND> tb, cb; bool fin = false; };
Est* E = nullptr;
int a_pos(const Desl& s, double v) { return (int)std::lround((v - s.min) / s.paso); }
double a_val(const Desl& s, int p) { return std::min(s.max, std::max(s.min, s.min + p * s.paso)); }
std::wstring texto(const Desl& s, double v) { return s.texto ? s.texto(v) : std::to_wstring(v); }
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_HSCROLL: {
        HWND q = (HWND)lp; for (size_t i = 0; E && i < E->tb.size(); i++) if (E->tb[i] == q) {
            auto& s = (*E->d)[i]; int p = (int)SendMessageW(q, TBM_GETPOS, 0, 0); double v = a_val(s, p); s.valor = v;
            if (E->ch) E->ch((int)i, v);
            decir(s.nombre + L", " + texto(s, v)); }
        return 0; }
    case WM_COMMAND:
        if (LOWORD(wp) == IDCANCEL || LOWORD(wp) == IDOK) { if (E) E->fin = true; return 0; }
        if (HIWORD(wp) == BN_CLICKED && E) for (size_t i = 0; i < E->cb.size(); i++) if (E->cb[i] == (HWND)lp) {
            bool on = SendMessageW(E->cb[i], BM_GETCHECK, 0, 0) == BST_CHECKED; (*E->c)[i].marcada = on; if (E->cc) E->cc((int)i, on);
            decir((*E->c)[i].nombre + (on ? L", marcada." : L", desmarcada.")); }
        return 0;
    case WM_CLOSE: if (E) E->fin = true; return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}
}
void ventana_deslizadores(HWND dueno, const wchar_t* titulo, std::vector<Desl>& d, std::vector<Casilla>& casillas,
                          std::function<void(int, double)> alcambiar, std::function<void(int, bool)> alcasilla) {
    INITCOMMONCONTROLSEX ic{sizeof ic, ICC_BAR_CLASSES}; InitCommonControlsEx(&ic);
    static bool reg = false; HINSTANCE hi = GetModuleHandleW(nullptr);
    if (!reg) { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = L"OLDesl"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc); reg = true; }
    Est st{&d, &casillas, alcambiar, alcasilla}; E = &st;
    int fila = 26, alto = 20 + (int)(casillas.size() + d.size()) * fila * 2 + 60;
    HWND w = CreateWindowExW(WS_EX_DLGMODALFRAME, L"OLDesl", titulo, WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 520, alto, dueno, nullptr, hi, nullptr);
    int y = 10;
    for (size_t i = 0; i < casillas.size(); i++) {
        HWND b = CreateWindowExW(0, L"BUTTON", casillas[i].nombre.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 10, y, 480, 22, w, (HMENU)(UINT_PTR)(500 + i), hi, nullptr);
        SendMessageW(b, BM_SETCHECK, casillas[i].marcada ? BST_CHECKED : BST_UNCHECKED, 0); st.cb.push_back(b); y += fila;
    }
    for (size_t i = 0; i < d.size(); i++) {
        HWND l = CreateWindowExW(0, L"STATIC", (d[i].nombre + L": " + texto(d[i], d[i].valor)).c_str(), WS_CHILD | WS_VISIBLE, 10, y, 480, 20, w, nullptr, hi, nullptr); (void)l; y += 20;
        HWND t = CreateWindowExW(0, TRACKBAR_CLASSW, d[i].nombre.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS, 10, y, 480, 28, w, (HMENU)(UINT_PTR)(600 + i), hi, nullptr);
        int n = a_pos(d[i], d[i].max); SendMessageW(t, TBM_SETRANGE, TRUE, MAKELONG(0, n)); SendMessageW(t, TBM_SETLINESIZE, 0, 1); SendMessageW(t, TBM_SETPAGESIZE, 0, std::max(1, n / 10));
        SendMessageW(t, TBM_SETPOS, TRUE, a_pos(d[i], d[i].valor)); st.tb.push_back(t); y += fila + 6;
    }
    CreateWindowExW(0, L"BUTTON", L"Cerrar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 10, y + 6, 120, 28, w, (HMENU)IDOK, hi, nullptr);
    RECT r; GetWindowRect(dueno, &r); SetWindowPos(w, nullptr, r.left + 40, r.top + 40, 520, y + 90, SWP_NOZORDER);
    EnableWindow(dueno, FALSE); ShowWindow(w, SW_SHOW); SetFocus(!st.cb.empty() ? st.cb[0] : (!st.tb.empty() ? st.tb[0] : w));
    decir(std::wstring(titulo) + L". Tab pasa entre deslizadores. Flechas cambian un paso, Re Pág y Av Pág cambian mucho, Inicio y Fin van a los extremos. Escape cierra.");
    MSG ms;
    while (!st.fin && GetMessageW(&ms, nullptr, 0, 0)) {
        if (ms.message == WM_KEYDOWN && ms.wParam == VK_ESCAPE) { st.fin = true; break; }
        if (IsDialogMessageW(w, &ms)) continue;
        TranslateMessage(&ms); DispatchMessageW(&ms);
    }
    EnableWindow(dueno, TRUE); DestroyWindow(w); SetForegroundWindow(dueno); E = nullptr;
}
