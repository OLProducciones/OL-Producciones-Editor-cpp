// Pruebas numericas de estirar la duracion sin cambiar el tono.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Audio tono(double seg, double amp, double hz, int sr = 44100) {
    Audio a; a.sr = sr; size_t n = (size_t)(seg * sr); a.d.assign(n * 2, 0.f);
    for (size_t i = 0; i < n; i++) a.d[2 * i] = a.d[2 * i + 1] = (float)(amp * sin(2 * M_PI * hz * i / sr));
    return a;
}
// frecuencia medida por cruces por cero en el medio del audio
static double frecuencia(const Audio& a) {
    int64_t ini = (int64_t)a.frames() / 4, fin = (int64_t)a.frames() * 3 / 4;
    int cruces = 0;
    for (int64_t i = ini + 1; i < fin; i++) if ((a.d[2 * i - 2] < 0 && a.d[2 * i] >= 0)) cruces++;
    double seg = (double)(fin - ini) / a.sr;
    return cruces / seg;
}
static double pico(const Audio& a) { double m = 0; for (float f : a.d) m = std::max(m, (double)std::fabs(f)); return m; }
int main() {
    Audio a = tono(2.0, 0.3, 440);
    // 1) el doble de largo y la mitad de largo
    {
        Audio b = estirar_tiempo(a, 2.0);
        c("estirar: el doble de largo", std::llabs((int64_t)b.frames() - (int64_t)a.frames() * 2) < 2000);
        Audio d = estirar_tiempo(a, 0.5);
        c("estirar: la mitad de largo", std::llabs((int64_t)d.frames() - (int64_t)a.frames() / 2) < 2000);
    }
    // 2) el tono no cambia
    {
        Audio b = estirar_tiempo(a, 2.0), d = estirar_tiempo(a, 0.5);
        c("estirar: el tono se mantiene al alargar", std::fabs(frecuencia(b) - 440) < 12);
        c("estirar: el tono se mantiene al acortar", std::fabs(frecuencia(d) - 440) < 12);
    }
    // 3) el volumen se mantiene parecido (no hay saltos ni silencios)
    {
        Audio b = estirar_tiempo(a, 1.5);
        c("estirar: el volumen se mantiene", std::fabs(pico(b) - 0.3) < 0.06);
        // no hay tramos callados en el medio
        double min_pico = 1e9;
        for (int64_t i = 4410; i < (int64_t)b.frames() - 4410; i += 4410) {
            double m = 0; for (int64_t j = i; j < i + 4410 && j < (int64_t)b.frames(); j++) m = std::max(m, (double)std::fabs(b.d[2 * j]));
            min_pico = std::min(min_pico, m);
        }
        c("estirar: no deja huecos en el medio", min_pico > 0.1);
    }
    // 4) factor 1 devuelve lo mismo
    {
        Audio b = estirar_tiempo(a, 1.0);
        c("estirar: factor 1 no toca nada", b.frames() == a.frames() && b.d == a.d);
    }
    // 5) casos raros no rompen
    {
        Audio vacio; vacio.sr = 44100;
        c("estirar: audio vacío no rompe", estirar_tiempo(vacio, 2.0).frames() == 0);
        c("estirar: factor cero no rompe", estirar_tiempo(a, 0).frames() == a.frames());
    }
    // 6) sobre un clip: queda mas largo y se puede deshacer
    {
        Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
        Pista p; Clip cl; cl.fuente = std::make_shared<const Audio>(a); cl.largo = a.frames(); p.clips.push_back(cl); e.pr.pistas.push_back(p);
        int64_t antes = e.pr.pistas[0].clips[0].largo;
        bool bien = e.clip_transformar(0, 0, [](Audio& x) { x = estirar_tiempo(x, 1.5); });
        int64_t despues = e.pr.pistas[0].clips[0].largo;
        c("estirar: el clip queda más largo", bien && std::llabs(despues - (int64_t)(antes * 1.5)) < 2000);
        c("estirar: el clip se puede deshacer", e.undo() && e.pr.pistas[0].clips[0].largo == antes);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
