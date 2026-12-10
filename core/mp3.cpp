// Exportar a MP3 con LAME cargado en tiempo de ejecución (libmp3lame.dll junto al programa). LAME es LGPL: no va dentro del .exe.
#include "core.h"
#include "lame_datos.h"
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // windows.h define min y max y rompe std::min con MSVC
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace ol {
namespace {
struct Lame {
    void* lib = nullptr;
    void* (*init)() = nullptr; int (*close)(void*) = nullptr; int (*params)(void*) = nullptr;
    int (*set_sr)(void*, int) = nullptr; int (*set_ch)(void*, int) = nullptr; int (*set_out_sr)(void*, int) = nullptr; int (*set_brate)(void*, int) = nullptr; int (*set_q)(void*, int) = nullptr;
    int (*enc)(void*, const float*, int, unsigned char*, int) = nullptr; int (*flush)(void*, unsigned char*, int) = nullptr;
} L;
template <class T> bool sym(void* lib, const char* n, T& f) {
#ifdef _WIN32
    f = (T)GetProcAddress((HMODULE)lib, n);
#else
    f = (T)dlsym(lib, n);
#endif
    return f != nullptr;
}
}
// saca la DLL que va dentro del ejecutable a la ruta indicada
bool extraer_lame(const std::string& ruta) {
    FILE* f = fopen(ruta.c_str(), "wb"); if (!f) return false;
    size_t w = fwrite(ol_lame_dll, 1, ol_lame_dll_tam, f); bool ok = fclose(f) == 0 && w == (size_t)ol_lame_dll_tam; return ok;
}
bool mp3_cargar(const std::string& ruta) {
    if (L.lib) return true;
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, 0, ruta.c_str(), -1, nullptr, 0); std::wstring w(n > 0 ? n - 1 : 0, L'\0'); if (n > 1) MultiByteToWideChar(CP_UTF8, 0, ruta.c_str(), -1, &w[0], n);
    void* lib = (void*)LoadLibraryW(w.c_str());
#else
    void* lib = dlopen(ruta.c_str(), RTLD_NOW);
#endif
    if (!lib) return false;
    Lame t; t.lib = lib;
    if (!(sym(lib, "lame_init", t.init) && sym(lib, "lame_close", t.close) && sym(lib, "lame_init_params", t.params) && sym(lib, "lame_set_in_samplerate", t.set_sr) && sym(lib, "lame_set_num_channels", t.set_ch) &&
          sym(lib, "lame_set_out_samplerate", t.set_out_sr) && sym(lib, "lame_set_brate", t.set_brate) && sym(lib, "lame_set_quality", t.set_q) && sym(lib, "lame_encode_buffer_interleaved_ieee_float", t.enc) && sym(lib, "lame_encode_flush", t.flush))) return false;
    L = t; return true;
}
bool mp3_disponible() { return L.lib != nullptr; }
void mp3_soltar() {
    if (!L.lib) return;
#ifdef _WIN32
    FreeLibrary((HMODULE)L.lib);
#else
    dlclose(L.lib);
#endif
    L = Lame();
}
#ifdef _WIN32
static std::wstring dir_exe() { wchar_t b[MAX_PATH * 2]; DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH * 2); std::wstring s(b, n); size_t k = s.find_last_of(L"\\/"); return k == std::wstring::npos ? L"" : s.substr(0, k); }
static std::wstring dir_datos() { wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH); if (n == 0 || n >= MAX_PATH) return L""; std::wstring s(b, n); return s + L"\\ol producciones editor de audio"; }
static std::string a_utf8(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr); std::string s(n > 0 ? n - 1 : 0, '\0'); if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr); return s; }
#endif
// asegura LAME: busca la DLL junto al programa, después en la carpeta de datos y, si no está, la saca del propio ejecutable
bool mp3_asegurar() {
    if (L.lib) return true;
#ifdef _WIN32
    std::wstring de = dir_exe();
    if (!de.empty() && mp3_cargar(a_utf8(de + L"\\libmp3lame.dll"))) return true;
    std::wstring lo = dir_datos(); if (lo.empty()) return false;
    std::wstring f = lo + L"\\libmp3lame.dll";
    if (!mp3_cargar(a_utf8(f))) {
        CreateDirectoryW(lo.c_str(), nullptr);
        if (!extraer_lame(a_utf8(f))) return false;
        if (!mp3_cargar(a_utf8(f))) return false;
    }
    return true;
#else
    return false;
#endif
}
bool exportar_mp3(const std::string& ruta, const Audio& a, int kbps, std::string& error) {
    if (!L.lib) { error = "Falta libmp3lame.dll junto al programa."; return false; }
    if (kbps < 32 || kbps > 320) { error = "Tasa no válida."; return false; }
    void* g = L.init(); if (!g) { error = "No se pudo iniciar el codificador."; return false; }
    L.set_sr(g, a.sr); L.set_ch(g, 2); L.set_out_sr(g, a.sr); L.set_brate(g, kbps); L.set_q(g, 2);
    if (L.params(g) < 0) { L.close(g); error = "Parámetros del codificador no válidos."; return false; }
    FILE* f = fopen(ruta.c_str(), "wb"); if (!f) { L.close(g); error = "No se pudo crear el archivo."; return false; }
    size_t frames = a.frames(), paso = 8192; std::vector<unsigned char> buf((size_t)(1.25 * paso + 7200)); bool ok = true;
    for (size_t i = 0; i < frames && ok; i += paso) {
        int n = (int)std::min(paso, frames - i); int r = L.enc(g, a.d.data() + i * 2, n, buf.data(), (int)buf.size());
        if (r < 0) ok = false; else if (r > 0 && fwrite(buf.data(), 1, (size_t)r, f) != (size_t)r) ok = false;
    }
    if (ok) { int r = L.flush(g, buf.data(), (int)buf.size()); if (r < 0 || (r > 0 && fwrite(buf.data(), 1, (size_t)r, f) != (size_t)r)) ok = false; }
    fclose(f); L.close(g); if (!ok) error = "Error al codificar o escribir el MP3."; return ok;
}
}  // namespace ol
