#include "voz_linux.h"
#include <dlfcn.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>

extern char** environ;

namespace ol {
namespace {
// Se carga en tiempo de ejecución, como la DLL de NVDA en Windows: si no está,
// el programa igual arranca y avisa por la salida de error.
typedef void* (*FnOpen)(const char*, const char*, const char*, int);
typedef int (*FnSay)(void*, int, const char*);
typedef int (*FnStop)(void*);
typedef void (*FnClose)(void*);

void* g_lib = nullptr;
void* g_conn = nullptr;
FnOpen g_open = nullptr;
FnSay g_say = nullptr;
FnStop g_stop = nullptr;
FnClose g_close = nullptr;
bool g_spdsay = false;
pid_t g_ultimo = -1;
const char* g_motor = "ninguno";

const int SPD_MODE_SINGLE = 0;   // speechd_types.h: SPD_MODE_SINGLE = 0
const int SPD_TEXT = 3;          // speechd_types.h: SPD_TEXT = 3

bool hay_spdsay() {
    const char* rutas[] = {"/usr/bin/spd-say", "/usr/local/bin/spd-say", "/bin/spd-say"};
    for (const char* r : rutas) if (access(r, X_OK) == 0) return true;
    return false;
}

void recoger_hijo() {
    if (g_ultimo > 0) { int st = 0; waitpid(g_ultimo, &st, WNOHANG); g_ultimo = -1; }
}
}

void voz_iniciar() {
    const char* nombres[] = {"libspeechd.so.2", "libspeechd.so.1", "libspeechd.so"};
    for (const char* n : nombres) {
        g_lib = dlopen(n, RTLD_NOW);
        if (g_lib) break;
    }
    if (g_lib) {
        g_open = (FnOpen)dlsym(g_lib, "spd_open");
        g_say = (FnSay)dlsym(g_lib, "spd_say");
        g_stop = (FnStop)dlsym(g_lib, "spd_stop");
        g_close = (FnClose)dlsym(g_lib, "spd_close");
        if (g_open && g_say) {
            g_conn = g_open("ol-producciones-editor", "main", nullptr, SPD_MODE_SINGLE);
            if (g_conn) { g_motor = "speech-dispatcher"; return; }
        }
    }
    if (hay_spdsay()) { g_spdsay = true; g_motor = "spd-say"; return; }
    g_motor = "ninguno";
}

bool voz_disponible() { return g_conn != nullptr || g_spdsay; }
const char* voz_motor() { return g_motor; }

void decir(const std::string& texto) {
    if (texto.empty()) return;
    if (g_conn && g_say) {
        if (g_stop) g_stop(g_conn);   // corta lo anterior, como el cliente de NVDA
        g_say(g_conn, SPD_TEXT, texto.c_str());
        return;
    }
    if (g_spdsay) {
        recoger_hijo();
        char* argv[] = {const_cast<char*>("spd-say"), const_cast<char*>("-C"), const_cast<char*>(texto.c_str()), nullptr};
        pid_t p = -1;
        if (posix_spawnp(&p, "spd-say", nullptr, nullptr, argv, environ) == 0) g_ultimo = p;
        return;
    }
    std::fprintf(stderr, "%s\n", texto.c_str());   // sin motor de voz: al menos queda escrito
}

void voz_parar() {
    if (g_conn && g_stop) g_stop(g_conn);
}

void voz_cerrar() {
    recoger_hijo();
    if (g_conn && g_close) g_close(g_conn);
    g_conn = nullptr;
    if (g_lib) dlclose(g_lib);
    g_lib = nullptr;
}
}  // namespace ol
