#include "../core/core.h"
#include "../core/lame_datos.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
int main(int argc, char** argv) {
    std::string lib = argc > 1 ? argv[1] : "./libmp3lame.so"; std::string er;
    c("sin cargar LAME, exportar falla con aviso claro", !mp3_disponible() && !exportar_mp3(ol::ruta_temporal("x.mp3"), Audio(), 128, er) && er.find("libmp3lame") != std::string::npos);
    c("cargar una ruta que no existe devuelve false", !mp3_cargar("/no/existe/libmp3lame.so"));
    if (!mp3_cargar(lib)) { printf("no pude cargar %s\n", lib.c_str()); return 2; }
    c("LAME cargado", mp3_disponible());
    Audio a; a.sr = 44100; size_t n = 44100 * 5; a.d.resize(n * 2);
    for (size_t i = 0; i < n; i++) { float v = 0.3f * (float)std::sin(2 * M_PI * 440 * i / 44100.0) + 0.1f * (float)std::sin(2 * M_PI * 3000 * i / 44100.0); a.d[2 * i] = v; a.d[2 * i + 1] = 0.8f * v; }
    c("la DLL va dentro del programa y se saca entera (misma huella sha256)", [&] {
        if (!extraer_lame(ol::ruta_temporal("lame_sacada.dll"))) return false;
        FILE* g = fopen(ol::ruta_temporal("lame_sacada.dll").c_str(), "rb"); if (!g) return false; std::vector<uint8_t> v; uint8_t b[4096]; size_t n;
        while ((n = fread(b, 1, sizeof b, g)) > 0) v.insert(v.end(), b, b + n); fclose(g);
        return v.size() == (size_t)ol_lame_dll_tam && sha256_hex(v.data(), v.size()) == "788abd505b138c638f6ba79e1c4adb52869b971f50bcc0cbfc183d91ccda8cee";
    }());
    c("exportar a 128 kbps", exportar_mp3(ol::ruta_temporal("t128.mp3"), a, 128, er));
    c("tasa inválida falla", !exportar_mp3(ol::ruta_temporal("t.mp3"), a, 8, er) && !exportar_mp3(ol::ruta_temporal("t.mp3"), a, 999, er));
    FILE* f = fopen(ol::ruta_temporal("t128.mp3").c_str(), "rb"); long tam = 0; if (f) { fseek(f, 0, SEEK_END); tam = ftell(f); fclose(f); }
    c("tamaño de 5 s a 128 kbps cerca de 80 KB (entre 70 y 90)", tam > 70000 && tam < 90000);
    Audio b; bool l = leer_audio(ol::ruta_temporal("t128.mp3"), b, er);
    c("el MP3 se vuelve a leer, 44100 Hz y la duración correcta (±0.1 s)", l && b.sr == 44100 && std::fabs((double)b.frames() / 44100 - 5.0) < 0.1);
    // comparar energía en la parte central y la correlación con el original (el MP3 retrasa ~1105 muestras: se busca el mejor desfase)
    double mejor = 0, ea = 0; size_t i0 = 50000, i1 = 150000;
    for (size_t i = i0; i < i1; i++) { ea += a.d[2 * i] * a.d[2 * i]; }
    for (int d = 0; d < 3000; d += 1) { double s = 0, e2 = 0; for (size_t i = i0; i < i1; i += 7) { double x = a.d[2 * i], y = b.d[2 * (i + d)]; s += x * y; e2 += y * y; } double cor = s / std::sqrt((ea / (i1 - i0) * (i1 - i0) / 7) * e2 + 1e-12); if (cor > mejor) mejor = cor; }
    printf("  correlación máxima %.4f\n", mejor);
    c("correlación con el original > 0.98", mejor > 0.98);
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal != 0;
}
