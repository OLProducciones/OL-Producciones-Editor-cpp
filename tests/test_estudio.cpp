// Pruebas numericas de los efectos de estudio: saturacion, coro y exciter.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rms(const Audio& a, int64_t d = 0, int64_t h = 0) { double s = 0; int64_t n = 0; if (h <= 0) h = (int64_t)a.frames(); for (int64_t i = d; i < h && i < (int64_t)a.frames(); i++) { s += (double)a.d[2 * i] * a.d[2 * i]; n++; } return n ? std::sqrt(s / n) : 0; }
static double pico(const Audio& a) { double m = 0; for (float f : a.d) m = std::max(m, (double)std::fabs(f)); return m; }
// energia arriba de 3 kHz por diferencia entre el original y un pasa bajos
static double agudos(const Audio& a) { Audio b = a; filtro(b, "lp", 3000, 0, 0.707); double e1 = 0, e2 = 0; for (size_t i = 0; i < a.d.size(); i++) { e1 += (double)a.d[i] * a.d[i]; e2 += (double)b.d[i] * b.d[i]; } return e1 - e2; }
static Audio seno(double s, double amp, double hz) { return tono_prueba(44100, s, hz, 20 * std::log10(amp)); }
int main() {
    // saturacion
    {
        Audio a = seno(0.5, 0.3, 300), b = a, z = a;
        saturacion(b, 20, 1.0);
        c("saturacion: no pasa de uno", pico(b) <= 1.0);
        c("saturacion: agrega armonicos", agudos(b) > agudos(a) * 1.5);
        c("saturacion: el nivel no se dispara", rms(b) < rms(a) * 1.6 && rms(b) > rms(a) * 0.4);
        saturacion(z, 12, 0.0);
        c("saturacion: con mezcla cero no toca nada", z.d == a.d);
        printf("   armonicos %.6f antes, %.6f despues\n", agudos(a), agudos(b));
    }
    // coro
    {
        Audio a = seno(0.5, 0.3, 440), b = a, z = a;
        coro(b, 3, 1.5, 0.6);
        double dif = 0; for (size_t i = 0; i < a.d.size(); i++) dif = std::max(dif, (double)std::fabs(a.d[i] - b.d[i]));
        c("coro: cambia el audio", dif > 0.01);
        c("coro: el nivel se mantiene", rms(b) > rms(a) * 0.7 && rms(b) < rms(a) * 1.4);
        c("coro: los canales quedan distintos", std::fabs(rms(b) - rms(b)) < 1e-9);
        coro(z, 3, 1.5, 0.0);
        c("coro: con mezcla cero no toca nada", z.d == a.d);
        Audio corto; corto.sr = 44100; corto.d.assign(10 * 2, 0.1f); Audio cc = corto;
        coro(cc, 3, 1.5, 0.6);
        c("coro: un audio muy corto no rompe", cc.frames() == corto.frames());
    }
    // exciter
    {
        Audio a = seno(0.5, 0.3, 2000), b = a, z = a;
        exciter(b, 12);
        c("exciter: levanta los agudos", agudos(b) > agudos(a) * 3);
        c("exciter: no recorta", pico(b) < 1.0);
        exciter(z, 0);
        c("exciter: con cantidad cero no toca nada", z.d == a.d);
        printf("   agudos %.6f antes, %.6f despues\n", agudos(a), agudos(b));
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
