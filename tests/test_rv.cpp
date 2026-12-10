// Pruebas numericas de la reverb de modulos (estructura de ReaVerb).
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <random>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rt60(const Audio& ir) { size_t n = ir.frames(); std::vector<double> sc(n); double s = 0; for (size_t i = n; i-- > 0;) { s += (double)ir.d[2 * i] * ir.d[2 * i]; sc[i] = s; }
    size_t i5 = 0, i35 = 0; for (size_t i = 0; i < n; i++) { double db = 10 * std::log10(sc[i] / sc[0] + 1e-30); if (!i5 && db < -5) i5 = i; if (!i35 && db < -35) { i35 = i; break; } } return 2.0 * (i35 - i5) / ir.sr; }
static Audio impulso(double dur) { Audio a; a.sr = 44100; a.d.assign((size_t)(dur * 44100 * 2), 0.f); a.d[0] = a.d[1] = 1.f; return a; }
int main() {
    // 1) IR del modulo Reverb: la longitud pedida es el RT60 (decaimiento); mas sala, mas largo para igual absorcion
    for (double len : {600.0, 1200.0, 2500.0}) { RvModulo r; r.tipo = RvTipo::Reverb; r.largo_ms = len; r.tamano = 0.4; r.amortig = 0; Audio ir = rv_construir_ir(44100, {r}); double rt = rt60(ir);
        printf("   reverb largo %.0f ms: RT60 medido %.2f s\n", len, rt); c(("reverb: RT60 cercano al pedido (" + std::to_string((int)len) + " ms)").c_str(), rt > 0.55 * len / 1000 && rt < 1.6 * len / 1000); }
    // 2) Reflexiones tempranas reales: el primer pico llega con el tiempo del sonido directo (distancia / 343 m/s)
    { RvModulo r; r.tipo = RvTipo::Reverb; r.largo_ms = 800; r.tamano = 0.3; Audio ir = rv_construir_ir(44100, {r}); size_t pico = 0; double mx = 0; for (size_t i = 0; i < 4000; i++) { double v = std::fabs(ir.d[2 * i]); if (v > mx) { mx = v; pico = i; } }
      printf("   primer pico fuerte en %.1f ms\n", pico * 1000.0 / 44100); c("el sonido directo llega en menos de 20 ms y es el pico mas fuerte", pico > 0 && pico * 1000.0 / 44100 < 20); }
    // 3) Eco: numero de ecos = largo / espaciado, con volumen que cae del inicial al final
    { RvModulo e; e.tipo = RvTipo::Eco; e.inicio_ms = 100; e.largo_ms = 400; e.espacio_ms = 100; e.vol_ini_db = 0; e.vol_fin_db = -20; Audio ir = rv_construir_ir(44100, {e}); int cuenta = 0; for (size_t i = 0; i < ir.frames(); i++) if (std::fabs(ir.d[2 * i]) > 1e-4) cuenta++;
      double a1 = std::fabs(ir.d[2 * 4410]), a2 = std::fabs(ir.d[2 * (4410 + 4410)]); printf("   ecos %d, primero %.2f, segundo %.2f\n", cuenta, a1, a2); c("eco: 4 ecos, el primero a 100 ms con volumen 1 y el segundo mas bajo", cuenta == 4 && std::fabs(a1 - 1) < 0.01 && a2 < a1); }
    // 4) Filtro: pasa altos de 1 kHz quita casi todo el ruido de 100 Hz del IR
    { RvModulo r; r.tipo = RvTipo::Reverb; r.largo_ms = 500; RvModulo f; f.tipo = RvTipo::Filtro; f.hp_hz = 1000; Audio a = rv_construir_ir(44100, {r}), b = rv_construir_ir(44100, {r, f});
      auto bajos = [](Audio x) { filtro(x, "lp", 200); double e = 0; for (float v : x.d) e += (double)v * v; return 10 * std::log10(e + 1e-20); };
      double da = bajos(a), db = bajos(b); printf("   graves del IR: sin filtro %.1f dB, con pasa altos %.1f dB\n", da, db); c("filtro pasa altos baja los graves del IR en mas de 12 dB", da - db > 12); }
    // 5) Normalizar: el pico queda en el nivel pedido
    { RvModulo r; r.tipo = RvTipo::Reverb; r.largo_ms = 500; RvModulo nz; nz.tipo = RvTipo::Normalizar; nz.vol_db = -6; Audio ir = rv_construir_ir(44100, {r, nz}); double m = 0; for (float v : ir.d) m = std::max(m, (double)std::fabs(v)); c("normalizar: pico en -6 dB", std::fabs(20 * std::log10(m) + 6) < 0.05); }
    // 6) Tiempo/Estirar: estirar 2 duplica el largo de la IR; largo maximo la recorta
    { RvModulo r; r.tipo = RvTipo::Reverb; r.largo_ms = 500; RvModulo t; t.tipo = RvTipo::Tiempo; t.estirar = 2.0; t.largo_ms = 0; Audio a = rv_construir_ir(44100, {r}), b = rv_construir_ir(44100, {r, t}); double q = (double)b.frames() / a.frames(); printf("   estirar 2: largo x%.2f\n", q); c("estirar 2 duplica el largo (entre 1.8 y 2.2)", q > 1.8 && q < 2.2);
      RvModulo m = t; m.estirar = 1.0; m.largo_ms = 200; Audio c2 = rv_construir_ir(44100, {r, m}); c("largo maximo recorta la IR a 200 ms", std::fabs(c2.frames() / 44.1 - 200) < 2); }
    // 7) Invertir: con Dry apagado la IR es la inversa en el tiempo
    { RvModulo e; e.tipo = RvTipo::Eco; e.largo_ms = 300; e.espacio_ms = 150; RvModulo iv; iv.tipo = RvTipo::Invertir; iv.wet_db = 0; iv.dry_db = -150; Audio a = rv_construir_ir(44100, {e}), b = rv_construir_ir(44100, {e, iv}); size_t n = a.frames(); double md = 0; for (size_t i = 0; i < n; i++) md = std::max(md, std::fabs((double)b.d[2 * i] - a.d[2 * (n - 1 - i)])); c("invertir: IR al reves", md < 1e-4); }
    // 8) rv_aplicar: Dry y Wet; pre-reverb retrasa lo seco
    { RvParams p = rv_preset("Estudio"); p.wet_db = -150; p.dry_db = 0; Audio a = impulso(0.2), b = a; rv_aplicar(b, p); c("wet apagado: queda solo lo seco", std::fabs(b.d[0] - 1) < 1e-4);
      p.wet_db = 0; p.dry_db = -150; p.pre_reverb_ms = 0; Audio w = impulso(0.2); rv_aplicar(w, p); double e = 0; for (float v : w.d) e += (double)v * v; c("dry apagado: solo reverb, con energia", e > 0.1 && std::fabs(w.d[0]) < 1.5);
      RvParams q = rv_preset("Estudio"); q.pre_reverb_ms = 50; q.wet_db = -150; Audio s = impulso(0.2); rv_aplicar(s, q); c("pre-reverb 50 ms: lo seco sale 50 ms despues", std::fabs(s.d[2 * 2205]) > 0.9 && std::fabs(s.d[0]) < 1e-3); }
    // 9) Todos los presets: finitos y con cola
    for (auto& nom : rv_presets()) { Audio a = impulso(0.3); rv_aplicar(a, rv_preset(nom)); bool fin = true; double mx = 0; for (float v : a.d) { if (!std::isfinite(v)) fin = false; mx = std::max(mx, (double)std::fabs(v)); } c(("preset " + nom + ": estable y sin recorte").c_str(), fin && mx < 2.0 && a.frames() > 44100 * 0.4); }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal ? 1 : 0;
}
