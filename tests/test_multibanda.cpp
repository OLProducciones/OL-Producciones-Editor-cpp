// Pruebas numericas del procesador multibanda: audios sinteticos de voz y musica a varios volumenes, medidos antes y despues.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <random>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Audio voz(double nivel_db, double dur, unsigned sem) {   // armonicos de 130 Hz con silabas (envolvente de 3 Hz) y pausa
    Audio a; a.sr = 44100; a.d.resize((size_t)(dur * a.sr * 2)); std::mt19937 g(sem); std::normal_distribution<double> n(0, 1);
    for (size_t i = 0; i < a.frames(); i++) { double t = (double)i / a.sr, s = 0;
        for (int h = 1; h <= 20; h++) s += std::sin(2 * M_PI * 130 * h * t) / h;
        double env = std::max(0.0, std::sin(2 * M_PI * 3 * t)); env = env * env; if (std::fmod(t, 4.0) > 3.0) env = 0;
        double v = (s * 0.25 * env + n(g) * 0.0005) * std::pow(10.0, nivel_db / 20); a.d[2 * i] = a.d[2 * i + 1] = (float)v; }
    double e = 0; size_t nn = (size_t)(2.8 * a.sr), n0 = (size_t)(0.2 * a.sr); for (size_t i = n0; i < nn; i++) e += (double)a.d[2 * i] * a.d[2 * i];
    double act = 10 * std::log10(e / (nn - n0) + 1e-14), kk = std::pow(10.0, (nivel_db - act) / 20); for (auto& v : a.d) v = (float)(v * kk);   // nivel_db = RMS real de la voz en 0.2 a 2.8 s
    return a;
}
static Audio musica(double nivel_db, double dur, unsigned sem) {   // ruido rosa aproximado + graves tonales
    Audio a; a.sr = 44100; a.d.resize((size_t)(dur * a.sr * 2)); std::mt19937 g(sem); std::normal_distribution<double> n(0, 1); double b0 = 0, b1 = 0, b2 = 0;
    for (size_t i = 0; i < a.frames(); i++) { double w = n(g); b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.963 * b1 + w * 0.2965164; b2 = 0.57 * b2 + w * 1.0526913;
        double r = (b0 + b1 + b2 + w * 0.1848) * 0.12 + 0.4 * std::sin(2 * M_PI * 60 * i / a.sr) + 0.2 * std::sin(2 * M_PI * 3000 * i / a.sr);
        double v = r * std::pow(10.0, nivel_db / 20); a.d[2 * i] = a.d[2 * i + 1] = (float)v; }
    return a;
}
static double pico(const Audio& a) { double m = 0; for (float v : a.d) m = std::max(m, (double)std::fabs(v)); return 20 * std::log10(m + 1e-12); }
static double rms(const Audio& a, size_t i0, size_t i1) { double s = 0; for (size_t i = i0; i < i1 && i < a.frames(); i++) s += (double)a.d[2 * i] * a.d[2 * i]; return 10 * std::log10(s / std::max<size_t>(1, i1 - i0) + 1e-14); }
static double rms_dur(const Audio& a, double t0, double t1) { return rms(a, (size_t)(t0 * a.sr), (size_t)(t1 * a.sr)); }
static double banda_db(const Audio& a, double f0, double f1) { Audio x = a; if (f0 > 0) filtro(x, "hp", f0); if (f1 > 0) filtro(x, "lp", f1); return rms(x, 0, x.frames()); }
int main() {
    // 1) Las cinco bandas, sumadas sin procesar, dan la misma senal (plana)
    { double f[4] = {120, 500, 2000, 7000}; double maxd = 0;
      for (double fr : {60.0, 120.0, 300.0, 500.0, 1000.0, 2000.0, 4000.0, 7000.0, 12000.0}) {
        Audio t; t.sr = 44100; t.d.resize(44100 * 2); for (size_t i = 0; i < t.frames(); i++) t.d[2 * i] = t.d[2 * i + 1] = (float)(0.3 * std::sin(2 * M_PI * fr * i / 44100));
        auto b = mb_separar(t, f); Audio s = b[0]; for (int k = 1; k < 5; k++) for (size_t i = 0; i < s.d.size(); i++) s.d[i] += b[k].d[i];
        maxd = std::max(maxd, std::fabs(rms(s, 22050, 44100) - rms(t, 22050, 44100))); }
      printf("   diferencia maxima al sumar bandas: %.3f dB\n", maxd); c("bandas sumadas planas (menos de 0.5 dB)", maxd < 0.5); }
    // 2) Voz a tres volumenes: queda cerca del objetivo, picos bajo el techo, pausa sin ruido subido
    double sal[3];
    { int k = 0; for (double niv : {-38.0, -24.0, -10.0}) {
        Audio v = voz(niv, 12, 3), y = v; MB m = mb_preset("Voz de radio multibanda"); mb_aplicar(y, m);
        double antes = rms_dur(v, 0.2, 2.8), despues = rms_dur(y, 0.2, 2.8), pk = pico(y), ruido_ant = rms_dur(v, 3.2, 3.9), ruido_des = rms_dur(y, 3.2, 3.9);
        sal[k++] = despues;
        printf("   voz %+.0f dB: RMS antes %.1f, despues %.1f; pico despues %.2f; pausa antes %.1f, despues %.1f\n", niv, antes, despues, pk, ruido_ant, ruido_des);
        c("pico bajo el techo (-1 dB, margen 0.3)", pk <= -1.0 + 0.3);
        c("la distancia voz-pausa no empeora mas de 4 dB (no hincha el ruido)", (despues - ruido_des) > (antes - ruido_ant) - 4.0); } }
    c("voces de -38, -24 y -10 dB terminan a menos de 8 dB una de otra", std::max(sal[0], std::max(sal[1], sal[2])) - std::min(sal[0], std::min(sal[1], sal[2])) < 8.0);
    c("la voz floja sube de nivel", sal[0] > rms_dur(voz(-38, 12, 3), 0.2, 2.8) + 6);
    c("la voz fuerte baja de nivel o se mantiene", sal[2] < rms_dur(voz(-10, 12, 3), 0.2, 2.8) + 1);
    // 3) Musica: picos y sonoridad
    { Audio m0 = musica(-26, 10, 5), y = m0; MB m = mb_preset("Música de radio"); mb_aplicar(y, m);
      double pk = pico(y), l0 = sonoridad_lufs(m0), l1 = sonoridad_lufs(y);
      printf("   musica: pico %.2f dB, sonoridad antes %.1f, despues %.1f LUFS\n", pk, l0, l1);
      c("musica: pico bajo el techo", pk <= -0.5 + 0.3); c("musica: sonoridad sube hacia el objetivo", l1 > l0 + 3);
      // las bandas conservan su relacion: ni se pierde un extremo
      double g0 = banda_db(m0, 0, 120), a0 = banda_db(m0, 2000, 0), g1 = banda_db(y, 0, 120), a1 = banda_db(y, 2000, 0);
      printf("   bandas graves/agudos antes %.1f/%.1f, despues %.1f/%.1f dB\n", g0, a0, g1, a1);
      c("graves y agudos siguen presentes (no caen mas de 6 dB respecto a la subida total)", (g1 - g0) > -6 && (a1 - a0) > -6); }
    // 4) Silencio y audio vacio no revientan
    { Audio s; s.sr = 44100; s.d.assign(44100 * 2, 0.f); MB m = mb_preset("Radio FM"); mb_aplicar(s, m); bool nan = false; for (float v : s.d) if (!std::isfinite(v)) nan = true; c("silencio sin NaN y sigue en silencio", !nan && pico(s) < -90);
      Audio e; e.sr = 44100; mb_aplicar(e, m); c("audio vacio no falla", e.d.empty()); }
    // 5) Tope: con la banda al maximo nunca pasa del techo
    { Audio v = voz(-3, 6, 9), y = v; MB m = mb_preset("Masterizar suave"); mb_aplicar(y, m); c("masterizar: pico bajo -1 dB (margen 0.3)", pico(y) <= -1.0 + 0.3); }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal ? 1 : 0;
}
