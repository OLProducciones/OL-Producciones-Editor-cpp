// Pruebas numericas de la reduccion de ruido por perfil estimado.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <random>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rms(const Audio& a, int64_t desde, int64_t hasta) {
    double s = 0; int64_t n = 0;
    for (int64_t i = desde; i < hasta && i < (int64_t)a.frames(); i++) { s += (double)a.d[2 * i] * a.d[2 * i]; n++; }
    return n ? std::sqrt(s / n) : 0;
}
static double pico(const Audio& a) { double m = 0; for (float f : a.d) m = std::max(m, (double)std::fabs(f)); return m; }
// ruido de fondo bajo en todo el archivo, con dos trozos de voz (tonos) en el medio
static Audio con_ruido() {
    Audio a; a.sr = 44100; size_t n = 44100 * 4; a.d.assign(n * 2, 0.f);
    std::mt19937 g(11); std::normal_distribution<float> r(0.f, 0.01f);
    for (size_t i = 0; i < n; i++) { float v = r(g); a.d[2 * i] = a.d[2 * i + 1] = v; }
    for (size_t i = 44100; i < 44100 + 22050; i++) { float v = (float)(0.3 * sin(2 * M_PI * 700 * i / 44100)); a.d[2 * i] += v; a.d[2 * i + 1] += v; }
    for (size_t i = 3 * 44100; i < 3 * 44100 + 22050; i++) { float v = (float)(0.3 * sin(2 * M_PI * 700 * i / 44100)); a.d[2 * i] += v; a.d[2 * i + 1] += v; }
    return a;
}
int main() {
    Audio a = con_ruido();
    // 1) baja el ruido en las pausas y deja la voz
    {
        Audio b = a;
        reducir_ruido(b, 18, 0.6);
        double ruido_antes = rms(a, 20000, 40000), ruido_despues = rms(b, 20000, 40000);
        double voz_antes = rms(a, 50000, 60000), voz_despues = rms(b, 50000, 60000);
        double baja_db = 20 * std::log10(ruido_despues / ruido_antes);
        double voz_db = 20 * std::log10(voz_despues / voz_antes);
        c("ruido: baja el fondo en las pausas", baja_db < -8);
        c("ruido: la voz se mantiene", std::fabs(voz_db) < 2.0);
        c("ruido: no deja el audio muerto", pico(b) > 0.2);
        printf("   fondo %.1f dB, voz %.1f dB\n", baja_db, voz_db);
    }
    // 2) cuanto más fuerza, más baja el fondo
    {
        Audio b = a, d = a;
        reducir_ruido(b, 6, 0.6);
        reducir_ruido(d, 24, 0.6);
        double pb = rms(b, 20000, 40000), pd = rms(d, 20000, 40000), pa = rms(a, 20000, 40000);
        c("ruido: con más fuerza baja más", pd < pb && pb < pa);
    }
    // 3) el suavizado evita que el fondo "respire": menos salto de una ventana a la siguiente
    {
        Audio b = a, d = a;
        reducir_ruido(b, 18, 0.0);
        reducir_ruido(d, 18, 0.9);
        auto respiracion = [](const Audio& x) {
            double vals[40];
            for (int k = 0; k < 40; k++) vals[k] = rms(x, 20000 + k * 512, 20000 + (k + 1) * 512);
            double suma = 0;
            for (int k = 1; k < 40; k++) suma += std::fabs(vals[k] - vals[k - 1]);
            return suma / 39;
        };
        c("ruido: el suavizado deja el fondo mas parejo", respiracion(d) < respiracion(b));
    }
    // 4) un audio limpio no se arruina
    {
        Audio limpio; limpio.sr = 44100; limpio.d.assign(44100 * 2, 0.f);
        for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); limpio.d[2 * i] = limpio.d[2 * i + 1] = v; }
        Audio b = limpio;
        reducir_ruido(b, 18, 0.6);
        double db = 20 * std::log10(rms(b, 10000, 30000) / rms(limpio, 10000, 30000));
        c("ruido: un tono limpio casi no cambia", std::fabs(db) < 3.0);
    }
    // 5) audios raros no rompen
    {
        Audio vacio; vacio.sr = 44100;
        Audio b = vacio; reducir_ruido(b, 18, 0.5);
        c("ruido: audio vacío no rompe", b.frames() == 0);
        Audio corto; corto.sr = 44100; corto.d.assign(100 * 2, 0.1f);
        Audio d = corto; reducir_ruido(d, 18, 0.5);
        c("ruido: un audio más corto que un tramo no rompe", d.frames() == corto.frames());
    }
    // 6) sobre un clip, con deshacer
    {
        Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
        Pista p; Clip cl; cl.fuente = std::make_shared<const Audio>(a); cl.largo = a.frames(); p.clips.push_back(cl); e.pr.pistas.push_back(p);
        bool bien = e.clip_transformar(0, 0, [](Audio& x) { reducir_ruido(x, 18, 0.6); });
        Audio res = e.pr.pistas[0].clips[0].audio();
        c("ruido: se aplica al clip", bien && rms(res, 20000, 40000) < rms(a, 20000, 40000) * 0.5);
        c("ruido: se puede deshacer", e.undo() && std::fabs(rms(e.pr.pistas[0].clips[0].audio(), 20000, 40000) - rms(a, 20000, 40000)) < 1e-4);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
