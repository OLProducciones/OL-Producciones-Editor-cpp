// Pruebas numericas de la reverb por convolucion.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <random>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
int main() {
    std::mt19937 g(1); std::normal_distribution<double> nd(0, 0.3);
    Audio x; x.sr = 44100; x.d.resize(20000 * 2); for (auto& v : x.d) v = (float)nd(g);
    // 1) IR de un impulso con mezcla 1 y nivel que la deja de ganancia 1: reproduce la entrada
    { Audio ir; ir.sr = 44100; ir.d = {1.f, 1.f}; Audio y = x; convolucion_aplicar(y, ir, 1.0, 0.0); double md = 0; for (size_t i = 0; i < x.d.size(); i++) md = std::max(md, std::fabs((double)y.d[i] * 1.0 / std::sin(M_PI / 2) - x.d[i])); printf("   diferencia maxima %.2e\n", md); c("IR impulso: sale igual que entra", md < 1e-4 && y.d.size() == x.d.size()); }
    // 2) IR con un impulso retrasado 500 muestras: la salida es la entrada desplazada
    { Audio ir; ir.sr = 44100; ir.d.assign(1002, 0.f); ir.d[2 * 500] = ir.d[2 * 500 + 1] = 1.f; Audio y = x; convolucion_aplicar(y, ir, 1.0, 0.0); double md = 0; for (size_t i = 0; i < x.frames(); i++) md = std::max(md, std::fabs((double)y.d[2 * (i + 500)] - x.d[2 * i])); c("IR con retraso de 500 muestras: salida desplazada", md < 1e-4 && y.frames() == x.frames() + 500); }
    // 3) Comparacion con convolucion directa (IR corta aleatoria, mezcla 1, IR normalizada a su energia)
    { Audio ir; ir.sr = 44100; size_t m = 300; ir.d.resize(m * 2); for (auto& v : ir.d) v = (float)nd(g); Audio y = x; convolucion_aplicar(y, ir, 1.0, 0.0);
      double e = 0; for (size_t i = 0; i < m; i++) e += (double)ir.d[2 * i] * ir.d[2 * i] + (double)ir.d[2 * i + 1] * ir.d[2 * i + 1]; double k = 1.0 / std::sqrt(e / 2); double md = 0;
      for (size_t i : {0, 100, 5000, 12345, 19999, 20100}) { double s = 0; for (size_t j = 0; j < m; j++) if (i >= j && i - j < x.frames()) s += (double)x.d[2 * (i - j)] * ir.d[2 * j] * k; md = std::max(md, std::fabs(s - y.d[2 * i])); }
      printf("   contra convolucion directa: error maximo %.2e\n", md); c("coincide con la convolucion directa", md < 1e-3); }
    // 4) IR generada: RT60 medido
    for (const char* tipo : {"Sala", "Plate", "Hall"}) { Audio ir = ir_generar(44100, tipo, 1.6, 10, 0.5, 9000, 80); size_t n = ir.frames(); std::vector<double> sc(n); double s = 0; for (size_t i = n; i-- > 0;) { s += (double)ir.d[2 * i] * ir.d[2 * i]; sc[i] = s; }
      size_t i5 = 0, i35 = 0; for (size_t i = 0; i < n; i++) { double db = 10 * std::log10(sc[i] / sc[0] + 1e-30); if (!i5 && db < -5) i5 = i; if (!i35 && db < -35) { i35 = i; break; } }
      double rt = 2.0 * (i35 - i5) / 44100.0; printf("   IR %s: RT60 medido %.2f s (pedido 1.6)\n", tipo, rt); c((std::string("IR ") + tipo + ": RT60 entre 1.1 y 2.2 s").c_str(), rt > 1.1 && rt < 2.2); }
    { Audio ir = ir_generar(44100, "Hall", 1.5, 20, 0.5, 9000, 80); Audio y = x; convolucion_aplicar(y, ir, 0.25); bool fin = true; for (float v : y.d) if (!std::isfinite(v)) fin = false; c("reverb con IR generada: valores finitos y mas larga que la entrada", fin && y.frames() > x.frames() + 40000); }
    { Audio ir = ir_generar(44100, "Sala", 1.0, 0, 0.5, 9000, 80); Audio y = x; convolucion_aplicar(y, ir, 0.0); c("mezcla 0 no cambia nada", y.d == x.d); }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal ? 1 : 0;
}
