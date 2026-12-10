// Pruebas numericas del delay, multi-tap y reverb.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Audio impulso(double dur) { Audio a; a.sr = 44100; a.d.assign((size_t)(dur * 44100 * 2), 0.f); a.d[0] = a.d[1] = 1.f; return a; }
static double lv(const Audio& a, size_t i, int ch = 0) { return i < a.frames() ? a.d[2 * i + ch] : 0; }
int main() {
    { Audio a = impulso(0.1), b = a; Delay d; d.mezcla = 0; delay_aplicar(b, d); c("delay con mezcla 0 no cambia nada", a.d == b.d); }
    { Audio a = impulso(0.1); Delay d; d.izq_ms = d.der_ms = 100; d.realim = 0.5; d.mezcla = 1.0; d.lp_hz = 20000; d.hp_hz = 1; d.cola_s = 1.5; delay_aplicar(a, d);
      size_t t1 = 4410, t2 = 8820; double e1 = std::fabs(lv(a, t1)), e2 = std::fabs(lv(a, t2));
      printf("   eco 1: %.3f en 100 ms, eco 2: %.3f en 200 ms\n", e1, e2);
      c("el primer eco cae a los 100 ms con amplitud cercana a 1", e1 > 0.85 && e1 < 1.1); c("el segundo eco es la mitad del primero (realimentacion 0.5)", std::fabs(e2 / e1 - 0.5) < 0.1);
      c("entre ecos hay silencio", std::fabs(lv(a, 2000)) < 1e-3); }
    { Audio a = impulso(0.1); Delay d; d.izq_ms = 100; d.der_ms = 100; d.realim = 0.6; d.mezcla = 1.0; d.pingpong = true; d.lp_hz = 20000; d.hp_hz = 1; d.cola_s = 1.0; delay_aplicar(a, d);
      double l1 = std::fabs(lv(a, 4410, 0)), r1 = std::fabs(lv(a, 4410, 1)), l2 = std::fabs(lv(a, 8820, 0)), r2 = std::fabs(lv(a, 8820, 1));
      printf("   ping-pong: 100 ms L %.2f R %.2f; 200 ms L %.2f R %.2f\n", l1, r1, l2, r2);
      c("ping-pong: el primer eco sale por la izquierda y el segundo por la derecha", l1 > 0.5 && r1 < 0.05 && r2 > 0.2 && l2 < 0.05); }
    { Audio a = impulso(0.05); Delay d; d.realim = 0.9; d.mezcla = 0.5; d.cola_s = 6; delay_aplicar(a, d); double mx = 0; for (float v : a.d) mx = std::max(mx, (double)std::fabs(v)); bool fin = true; for (float v : a.d) if (!std::isfinite(v)) fin = false;
      c("realimentacion alta no se desboca", fin && mx < 1.5); }
    { Audio a = impulso(0.05); std::vector<Tap> t = {{100, 0, -1, 20000}, {200, -6, 1, 20000}, {350, -12, 0, 20000}}; multitap_aplicar(a, t, 1.0);
      double l1 = std::fabs(lv(a, 4410, 0)), r1 = std::fabs(lv(a, 4410, 1)), l2 = std::fabs(lv(a, 8820, 0)), r2 = std::fabs(lv(a, 8820, 1));
      printf("   multitap: tap1 L %.2f R %.2f; tap2 L %.2f R %.2f; largo %.2f s\n", l1, r1, l2, r2, a.frames() / 44100.0);
      c("multi-tap: pan por tap (tap 1 a la izquierda, tap 2 a la derecha)", l1 > 5 * r1 && r2 > 5 * l2); c("multi-tap: el tap 2 es 6 dB menor que el 1", std::fabs(20 * std::log10(r2 / l1) + 6) < 1.5); }
    { Audio a = impulso(0.05); Reverb r; r.mezcla = 1.0; r.rt60 = 1.5; r.pre_ms = 0; reverb_aplicar(a, r);
      // curva de Schroeder: integral invertida de la energia; RT60 por la caida de -5 a -35 dB extrapolada
      size_t n = a.frames(); std::vector<double> sc(n); double s = 0; for (size_t i = n; i-- > 0;) { s += (double)a.d[2 * i] * a.d[2 * i]; sc[i] = s; }
      double ref = sc[0]; size_t i5 = 0, i35 = 0; for (size_t i = 0; i < n; i++) { double db = 10 * std::log10(sc[i] / ref + 1e-30); if (!i5 && db < -5) i5 = i; if (!i35 && db < -35) { i35 = i; break; } }
      double rt = 2.0 * (i35 - i5) / 44100.0; printf("   reverb: RT60 medido %.2f s (pedido 1.5 s), cola %.2f s\n", rt, n / 44100.0);
      c("reverb: RT60 medido cercano al pedido (entre 1.0 y 2.2 s)", rt > 1.0 && rt < 2.2);
      double e = 0; for (float v : a.d) e += (double)v * v; c("reverb: energia finita y estable", std::isfinite(e) && e < 50); }
    { Audio a = impulso(0.05); Reverb r; r.mezcla = 1.0; r.rt60 = 0.8; reverb_aplicar(a, r); Audio b = impulso(0.05); r.rt60 = 2.5; reverb_aplicar(b, r);
      auto cola = [](const Audio& a) { double e = 0; for (size_t i = 44100; i < 66150 && i < a.frames(); i++) e += (double)a.d[2 * i] * a.d[2 * i]; return e; };
      c("reverb: mas rt60 deja mas energia en la cola", cola(b) > 3 * cola(a)); }
    { Audio a = impulso(0.05); Reverb r; r.mezcla = 0; Audio b = a; reverb_aplicar(b, r); c("reverb con mezcla 0 no cambia nada", a.d == b.d); }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal ? 1 : 0;
}
