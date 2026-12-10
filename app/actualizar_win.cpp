#include "actualizar_win.h"
#include "../core/core.h"
#include <winhttp.h>
#include <thread>
#include <atomic>
#include <random>
#include <vector>
#include <cstdio>
#include <filesystem>

static HWND g_v; static std::function<bool()> g_ocupado; static std::function<void(const std::wstring&)> g_decir;
static std::atomic<bool> g_buscando{false}; static bool g_manual = false, g_actualizado = false;
static std::wstring g_pendiente, g_pend_tag;   // archivo ya bajado que espera a que el usuario deje de trabajar
struct Res { int tipo; std::wstring a, b; };   // 0 al día, 1 listo para instalar, 2 error, 3 nuevo arrancó bien, 4 el nuevo no arrancó

static std::wstring ancho(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0); std::wstring w(n > 0 ? n - 1 : 0, L'\0'); if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n); return w; }
static std::wstring temp() { wchar_t b[MAX_PATH + 2]; DWORD n = GetTempPathW(MAX_PATH, b); return std::wstring(b, n); }
static std::wstring ruta_exe() { wchar_t b[MAX_PATH * 2]; DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH * 2); return std::wstring(b, n); }
static std::wstring flag_vivo() { return temp() + L"olp-cpp-vivo.flag"; }
static void avisar(int tipo, const std::wstring& a = L"", const std::wstring& b = L"") { PostMessageW(g_v, WM_ACT, 0, (LPARAM) new Res{tipo, a, b}); }

// GET con WinHTTP; limite en bytes; devuelve false si algo falla.
static bool http_get(const std::wstring& host, const std::wstring& ruta, std::vector<uint8_t>& out, size_t limite, bool json) {
    HINTERNET s = WinHttpOpen(L"ol-producciones-editor-cpp", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0); if (!s) return false;
    WinHttpSetTimeouts(s, 15000, 15000, 30000, 60000);
    HINTERNET c = WinHttpConnect(s, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0); bool ok = false;
    if (c) { HINTERNET r = WinHttpOpenRequest(c, L"GET", ruta.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (r) {
            DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS; WinHttpSetOption(r, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof redir);
            if (json) WinHttpAddRequestHeaders(r, L"Accept: application/vnd.github+json", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
            if (WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
                DWORD code = 0, sz = sizeof code; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &sz, nullptr);
                if (code == 200) { ok = true; DWORD n;
                    while (WinHttpQueryDataAvailable(r, &n) && n > 0) { size_t o = out.size(); if (o + n > limite) { ok = false; break; } out.resize(o + n); DWORD got = 0; if (!WinHttpReadData(r, &out[o], n, &got)) { ok = false; break; } out.resize(o + got); } }
            }
            WinHttpCloseHandle(r); }
        WinHttpCloseHandle(c); }
    WinHttpCloseHandle(s); return ok;
}
static bool partir_url(const std::wstring& u, std::wstring& host, std::wstring& ruta) {
    if (u.compare(0, 8, L"https://") != 0) return false; size_t i = u.find(L'/', 8); if (i == std::wstring::npos) return false;
    host = u.substr(8, i - 8); ruta = u.substr(i); return !host.empty();
}
static void trabajo(bool manual) {
    std::vector<uint8_t> js; std::wstring repo = ancho(OL_REPO_ACT);
    if (!http_get(L"api.github.com", L"/repos/" + repo + L"/releases/latest", js, 1 << 20, true)) { avisar(2, manual ? L"No pude comprobar si hay versión nueva. Revisa tu conexión a internet." : L""); g_buscando = false; return; }
    ol::Release r = ol::release_leer(std::string(js.begin(), js.end()), OL_ASSET_SUFIJO);
    if (!r.ok) { avisar(manual ? 2 : 0, manual ? L"No hay una versión publicada que pueda instalar." : L""); g_buscando = false; return; }
    if (ol::version_comparar(r.tag, OL_VERSION) <= 0) { avisar(0); g_buscando = false; return; }
    if (r.sha256.size() != 64) { avisar(2, manual ? L"La versión nueva no trae huella de verificación; no la instalo." : L""); g_buscando = false; return; }
    std::wstring host, ruta; if (!partir_url(ancho(r.url), host, ruta)) { avisar(2, L"La dirección de descarga no es segura."); g_buscando = false; return; }
    std::vector<uint8_t> exe;
    if (!http_get(host, ruta, exe, (size_t)r.tam + 1024, false) || (int64_t)exe.size() != r.tam || ol::sha256_hex(exe.data(), exe.size()) != r.sha256) { avisar(2, manual ? L"La descarga de la versión nueva falló o no coincide con la huella; no la instalo." : L""); g_buscando = false; return; }
    std::wstring dest = temp() + L"olp-cpp-nuevo.exe"; FILE* f = _wfopen(dest.c_str(), L"wb");
    if (!f || fwrite(exe.data(), 1, exe.size(), f) != exe.size()) { if (f) fclose(f); avisar(2, L"No pude guardar la descarga."); g_buscando = false; return; }
    fclose(f); avisar(1, dest, ancho(r.tag)); g_buscando = false;
}
static void esperar_arranque(std::wstring exe, std::wstring viejo, PROCESS_INFORMATION pi) {
    for (int i = 0; i < 50; i++) { if (GetFileAttributesW(flag_vivo().c_str()) != INVALID_FILE_ATTRIBUTES) { avisar(3); return; } Sleep(500); }
    TerminateProcess(pi.hProcess, 1); WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    bool vuelto = false; ol::actualizar_volver(std::filesystem::path(exe), vuelto);
    avisar(4, vuelto ? L"1" : L"0");
}
static void aplicar(const std::wstring& nuevo, const std::wstring& tag) {
    std::wstring exe = ruta_exe(), viejo = exe + L".viejo";
    DeleteFileW(flag_vivo().c_str());
    std::string err;
    if (!ol::actualizar_reemplazar(std::filesystem::path(exe), std::filesystem::path(nuevo), err)) {
        g_decir(err.find("carpeta") != std::string::npos ? L"No pude actualizar: la carpeta del programa no se puede escribir. Mov\u00e9 el programa a una carpeta tuya, por ejemplo en Documentos." : L"No pude copiar la versi\u00f3n nueva. Segu\u00eds con la que ten\u00edas.");
        return;
    }
    std::wstring cl = L"\"" + exe + L"\" --actualizado"; std::vector<wchar_t> b(cl.begin(), cl.end()); b.push_back(0);
    STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), b.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { bool v = false; ol::actualizar_volver(std::filesystem::path(exe), v); g_decir(L"No pude abrir la versi\u00f3n nueva. Segu\u00eds con la que ten\u00edas."); return; }
    g_decir(L"Actualizando a la versi\u00f3n " + tag + L". El programa se abre solo en unos segundos.");
    std::thread(esperar_arranque, exe, viejo, pi).detach();
}
void act_iniciar(HWND v, std::function<bool()> ocupado, std::function<void(const std::wstring&)> decir, const std::wstring& cl) {
    g_v = v; g_ocupado = ocupado; g_decir = decir; std::wstring exe = ruta_exe();
    ol::actualizar_limpiar(std::filesystem::path(exe));
    if (cl.find(L"--actualizado") != std::wstring::npos) { g_actualizado = true; SetTimer(v, 3, 4000, nullptr); decir(L"Editor actualizado a la versión " + ancho(OL_VERSION) + L"."); }
    SetTimer(v, 2, 30000, nullptr);   // primera comprobación 30 s después de abrir
}
static void programar() { static std::mt19937 g{std::random_device{}()}; UINT ms = (UINT)(60 * 60 * 1000 + (g() % (30 * 60 * 1000))); SetTimer(g_v, 2, ms, nullptr); }   // entre 1 h y 1 h 30
static void lanzar(bool manual) { if (g_buscando.exchange(true)) return; g_manual = manual; std::thread(trabajo, manual).detach(); }
void act_buscar_ahora() { if (g_buscando) { g_decir(L"Ya estoy buscando."); return; } g_decir(L"Versión " + ancho(OL_VERSION) + L". Buscando actualizaciones."); lanzar(true); }
void act_timer(UINT_PTR id) {
    if (id == 2) { programar(); if (g_pendiente.empty()) lanzar(false); }
    else if (id == 3) { KillTimer(g_v, 3); FILE* f = _wfopen(flag_vivo().c_str(), L"wb"); if (f) { fputc('1', f); fclose(f); } DeleteFileW((ruta_exe() + L".viejo").c_str()); }
    else if (id == 4) { if (!g_pendiente.empty() && !g_ocupado()) { KillTimer(g_v, 4); std::wstring p = g_pendiente, t = g_pend_tag; g_pendiente.clear(); aplicar(p, t); } }
}
void act_mensaje(LPARAM lp) {
    Res* r = (Res*)lp; if (!r) return; std::unique_ptr<Res> dueño(r);
    switch (r->tipo) {
    case 0: if (g_manual) g_decir(L"Ya tienes la última versión."); break;
    case 2: if (!r->a.empty()) g_decir(r->a); break;
    case 1:
        if (g_ocupado()) { g_pendiente = r->a; g_pend_tag = r->b; SetTimer(g_v, 4, 60000, nullptr); g_decir(L"Hay una versión nueva, la " + r->b + L". Se instala cuando termines de trabajar."); }
        else aplicar(r->a, r->b);
        break;
    case 3: ExitProcess(0);   // el nuevo ya arrancó: este se cierra (se comprobó antes que no había nada sin guardar)
    case 4: g_decir(r->a == L"1" ? L"La versión nueva no arrancó bien. Volví a la que tenías. Lo intentaré más tarde." : L"La versión nueva no arrancó y no pude volver atrás. Descarga el programa otra vez."); break;
    }
}
