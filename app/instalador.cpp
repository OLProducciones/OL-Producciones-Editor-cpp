// Instalador de ol producciones editor de audio. Un solo archivo: muestra la LICENCIA, copia el programa a la
// carpeta del usuario, deja los créditos al lado y crea el acceso directo del menú Inicio.
// Con --desinstalar quita el programa (los proyectos del usuario no se tocan nunca).
#include "voz.h"
#include "../core/paquete.h"
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
static const wchar_t* TITULO = L"Instalador de ol producciones editor de audio";
static const wchar_t* NOMBRE_EXE = L"ol producciones editor de audio.exe";
enum { ID_LICENCIA = 201, ID_INSTALAR = 202, ID_SALIR = 203, ID_DESINSTALAR = 204 };
static HWND g_win, g_lic, g_instalar, g_salir, g_desinstalar_btn;
static std::vector<uint8_t> g_programa;
static bool g_desinstalar = false;

static std::string u8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
static std::wstring ancho(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}
static std::wstring carpeta_local() {
    wchar_t b[MAX_PATH * 2]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH * 2);
    return (n == 0 || n >= MAX_PATH * 2) ? L"." : std::wstring(b, n);
}
static std::wstring ruta_destino() { return fs::path(ancho(ol::carpeta_destino(u8(carpeta_local())))).wstring(); }

static bool leer_propio(std::vector<uint8_t>& datos) {
    wchar_t b[MAX_PATH * 2]; DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH * 2); if (!n) return false;
    FILE* f = _wfopen(b, L"rb"); if (!f) return false;
    uint8_t buf[65536]; size_t k; datos.clear();
    while ((k = fread(buf, 1, sizeof buf, f)) > 0) datos.insert(datos.end(), buf, buf + k);
    fclose(f); return !datos.empty();
}

static bool crear_acceso(const std::wstring& exe, const std::wstring& lnk) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl))) return false;
    sl->SetPath(exe.c_str());
    sl->SetDescription(L"Editor de audio de OL Producciones");
    wchar_t carpeta[MAX_PATH]; wcscpy_s(carpeta, exe.c_str()); if (wchar_t* p = wcsrchr(carpeta, L'\\')) *p = 0;
    sl->SetWorkingDirectory(carpeta);
    IPersistFile* pf = nullptr; bool ok = false;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf))) {
        ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE)); pf->Release();
    }
    sl->Release(); return ok;
}
static std::wstring ruta_acceso() {
    wchar_t b[MAX_PATH * 2]; std::wstring s;
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, b))) s = b;
    if (s.empty()) return L"";
    return s + L"\\ol producciones editor de audio.lnk";
}

static void instalar() {
    if (g_programa.empty()) { ol::decir(L"No pude leer el programa que trae el instalador. Bajalo de nuevo."); return; }
    std::wstring carpeta = ruta_destino(), exe = carpeta + L"\\" + NOMBRE_EXE;
    std::error_code ec; fs::create_directories(fs::path(carpeta), ec);
    FILE* f = _wfopen(exe.c_str(), L"wb");
    if (!f) { ol::decir(L"No pude escribir en la carpeta del usuario. Probá de nuevo con otra cuenta o bajá el programa suelto."); return; }
    size_t escrito = fwrite(g_programa.data(), 1, g_programa.size(), f); fclose(f);
    if (escrito != g_programa.size()) { ol::decir(L"La copia quedó incompleta. Probá de nuevo."); return; }
    auto escribir_texto = [&](const std::wstring& ruta, const std::string& txt) {
        FILE* g = _wfopen(ruta.c_str(), L"wb"); if (g) { fwrite(txt.data(), 1, txt.size(), g); fclose(g); }
    };
    escribir_texto(carpeta + L"\\LICENCIA.txt", ol::licencia_texto());
    escribir_texto(carpeta + L"\\CREDITOS.txt", ol::creditos_texto());
    std::wstring lnk = ruta_acceso();
    bool acceso = !lnk.empty() && crear_acceso(exe, lnk);
    ol::decir(L"Listo. El editor quedó instalado. Lo abro.");
    ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, carpeta.c_str(), SW_SHOWNORMAL);
    PostMessageW(g_win, WM_CLOSE, 0, 0);
    (void)acceso;
}
static void desinstalar() {
    std::wstring carpeta = ruta_destino(), lnk = ruta_acceso();
    if (!lnk.empty()) DeleteFileW(lnk.c_str());
    std::error_code ec; fs::remove_all(fs::path(carpeta), ec);
    ol::decir(ec ? L"No pude borrar del todo el programa. Cerrá el editor y probá otra vez." : L"Listo. Saqué el editor. Tus proyectos y tus audios no se tocaron.");
    PostMessageW(g_win, WM_CLOSE, 0, 0);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        std::wstring lic = ancho(ol::licencia_texto());
        g_lic = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", lic.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY,
                                10, 10, 100, 100, h, (HMENU)ID_LICENCIA, nullptr, nullptr);
        g_instalar = CreateWindowW(L"BUTTON", L"&Instalar", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 10, 10, h, (HMENU)ID_INSTALAR, nullptr, nullptr);
        g_desinstalar_btn = CreateWindowW(L"BUTTON", L"&Desinstalar", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, h, (HMENU)ID_DESINSTALAR, nullptr, nullptr);
        g_salir = CreateWindowW(L"BUTTON", L"&Salir", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, h, (HMENU)ID_SALIR, nullptr, nullptr);
        if (g_desinstalar_btn) ShowWindow(g_desinstalar_btn, SW_HIDE);
        SetFocus(g_lic);
        ol::decir(L"Instalador de ol producciones editor de audio, versión " + ancho(OL_VERSION) + L", creado por Osvaldo Luis Ortiz Martínez. La licencia está en la ventana; Tab para leerla o pasar a los botones. Alt I instala.");
        return 0;
    }
    case WM_SIZE: {
        int w = LOWORD(lp), hh = HIWORD(lp), bh = 30, m2 = 10;
        MoveWindow(g_lic, m2, m2, w - 2 * m2, hh - 3 * m2 - bh, TRUE);
        int x = m2;
        for (HWND b : {g_instalar, g_desinstalar_btn, g_salir}) if (b && IsWindowVisible(b)) { MoveWindow(b, x, hh - m2 - bh, 150, bh, TRUE); x += 160; }
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_INSTALAR: if (HIWORD(wp) == BN_CLICKED) instalar(); return 0;
        case ID_DESINSTALAR: if (HIWORD(wp) == BN_CLICKED) desinstalar(); return 0;
        case ID_SALIR: if (HIWORD(wp) == BN_CLICKED) DestroyWindow(h); return 0;
        }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int sw) {
    ol::voz_iniciar();
    g_desinstalar = cmd && wcsstr(cmd, L"--desinstalar") != nullptr;
    std::vector<uint8_t> datos;
    size_t ini = 0, largo = 0; std::string err;
    if (!leer_propio(datos) || !ol::paquete_separar(datos, ini, largo, err)) {
        MessageBoxW(nullptr, L"Este archivo no es el instalador del editor, o está incompleto. Bajalo de nuevo.", TITULO, MB_ICONERROR | MB_OK);
        return 1;
    }
    g_programa.assign(datos.begin() + ini, datos.begin() + ini + largo);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = L"OLInstalador"; wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
    g_win = CreateWindowExW(0, L"OLInstalador", TITULO, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 760, 560, nullptr, nullptr, hi, nullptr);
    if (!g_win) return 1;
    ShowWindow(g_win, sw); SendMessageW(g_win, WM_SIZE, 0, 0);
    if (g_desinstalar) { ShowWindow(g_desinstalar_btn, SW_SHOW); SetFocus(g_desinstalar_btn); }
    MSG ms;
    while (GetMessageW(&ms, nullptr, 0, 0)) { if (IsDialogMessageW(g_win, &ms)) continue; TranslateMessage(&ms); DispatchMessageW(&ms); }
    ol::voz_cerrar();
    return 0;
}
