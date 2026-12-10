// Cuadro sencillo para pedir un texto (nombre de pista...). Enter acepta, Escape cancela. Todo se dice por voz.
#include "deslizadores.h"
#include "voz.h"
using ol::decir;
namespace {
struct Est { bool fin = false, ok = false; HWND ed = nullptr; };
Est* E = nullptr;
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_COMMAND && E) { if (LOWORD(wp) == IDOK) { E->ok = true; E->fin = true; } else if (LOWORD(wp) == IDCANCEL) E->fin = true; return 0; }
    if (m == WM_CLOSE && E) { E->fin = true; return 0; }
    return DefWindowProcW(h, m, wp, lp);
}
}
bool pedir_texto(HWND dueno, const wchar_t* titulo, const wchar_t* etiqueta, std::wstring& valor) {
    static bool reg = false; HINSTANCE hi = GetModuleHandleW(nullptr);
    if (!reg) { WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = L"OLTexto"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc); reg = true; }
    Est st; E = &st;
    HWND w = CreateWindowExW(WS_EX_DLGMODALFRAME, L"OLTexto", titulo, WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 460, 170, dueno, nullptr, hi, nullptr);
    CreateWindowExW(0, L"STATIC", etiqueta, WS_CHILD | WS_VISIBLE, 10, 10, 430, 20, w, nullptr, hi, nullptr);
    st.ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", valor.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 10, 34, 430, 26, w, (HMENU)300, hi, nullptr);
    CreateWindowExW(0, L"BUTTON", L"Aceptar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 10, 76, 110, 28, w, (HMENU)IDOK, hi, nullptr);
    CreateWindowExW(0, L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 130, 76, 110, 28, w, (HMENU)IDCANCEL, hi, nullptr);
    RECT r; GetWindowRect(dueno, &r); SetWindowPos(w, nullptr, r.left + 60, r.top + 60, 460, 170, SWP_NOZORDER);
    EnableWindow(dueno, FALSE); ShowWindow(w, SW_SHOW); SetFocus(st.ed); SendMessageW(st.ed, EM_SETSEL, 0, -1);
    decir(std::wstring(titulo) + L". " + etiqueta + L" Escribe y pulsa Intro. Escape cancela.");
    MSG ms;
    while (!st.fin && GetMessageW(&ms, nullptr, 0, 0)) {
        if (ms.message == WM_KEYDOWN && ms.wParam == VK_ESCAPE) { st.fin = true; break; }
        if (IsDialogMessageW(w, &ms)) continue;
        TranslateMessage(&ms); DispatchMessageW(&ms);
    }
    if (st.ok) { wchar_t b[512]; GetWindowTextW(st.ed, b, 512); valor = b; }
    EnableWindow(dueno, TRUE); DestroyWindow(w); SetForegroundWindow(dueno); E = nullptr;
    return st.ok;
}

// Ventana con una lista: flechas, Inicio y Fin eligen; cada tecla especial la atiende "tecla". Escape cierra.
// tecla(vk, control, alt, indice) devuelve true si la atendio; despues se redibuja la lista con "items".
void ventana_lista(HWND dueno, const wchar_t* titulo, const wchar_t* aviso, std::function<std::vector<std::wstring>()> items,
                   std::function<bool(int, bool, bool, int)> tecla, int& sel) {
    static bool reg = false; HINSTANCE hi = GetModuleHandleW(nullptr);
    if (!reg) { WNDCLASSW wc{}; wc.lpfnWndProc = [](HWND h, UINT m, WPARAM a, LPARAM b) -> LRESULT { if (m == WM_CLOSE) { PostMessageW(h, WM_APP, 0, 0); return 0; } return DefWindowProcW(h, m, a, b); };
        wc.hInstance = hi; wc.lpszClassName = L"OLLista"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc); reg = true; }
    HWND w = CreateWindowExW(WS_EX_DLGMODALFRAME, L"OLLista", titulo, WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, 560, 320, dueno, nullptr, hi, nullptr);
    HWND lb = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", titulo, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY, 10, 10, 530, 260, w, nullptr, hi, nullptr);
    auto llenar = [&]() { SendMessageW(lb, LB_RESETCONTENT, 0, 0); for (auto& s : items()) SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)s.c_str());
        int n = (int)SendMessageW(lb, LB_GETCOUNT, 0, 0); if (n > 0) SendMessageW(lb, LB_SETCURSEL, std::max(0, std::min(sel, n - 1)), 0); };
    llenar();
    RECT r; GetWindowRect(dueno, &r); SetWindowPos(w, nullptr, r.left + 40, r.top + 40, 560, 320, SWP_NOZORDER);
    EnableWindow(dueno, FALSE); ShowWindow(w, SW_SHOW); SetFocus(lb);
    decir(aviso);
    MSG ms; bool fin = false;
    while (!fin && GetMessageW(&ms, nullptr, 0, 0)) {
        if (ms.message == WM_APP && ms.hwnd == w) break;
        if (ms.message == WM_KEYDOWN && ms.hwnd == lb) {
            int vk = (int)ms.wParam; bool c = GetKeyState(VK_CONTROL) & 0x8000, a = GetKeyState(VK_MENU) & 0x8000;
            if (vk == VK_ESCAPE) break;
            sel = (int)SendMessageW(lb, LB_GETCURSEL, 0, 0);
            if (tecla(vk, c, a, sel)) { llenar(); continue; }
        }
        if (ms.message == WM_SYSKEYDOWN && ms.hwnd == lb) {
            sel = (int)SendMessageW(lb, LB_GETCURSEL, 0, 0);
            if (tecla((int)ms.wParam, GetKeyState(VK_CONTROL) & 0x8000, true, sel)) { llenar(); continue; }
        }
        TranslateMessage(&ms); DispatchMessageW(&ms);
    }
    sel = (int)SendMessageW(lb, LB_GETCURSEL, 0, 0);
    EnableWindow(dueno, TRUE); DestroyWindow(w); SetForegroundWindow(dueno);
}
