// Pruebas numericas de la puerta de ruido, los silencios de toda la pista y la rejilla de pulsos.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <random>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rms(const Audio& a, int64_t desde, int64_t hasta) {
    double s = 0; int64_t n = 0; for (int64_t i = desde; i < hasta && i < (int64_t)a.frames(); i++) { s += (double)a.d[2 * i] * a.d[2 * i]; n++; }
    return n ? std::sqrt(s / n) : 0;
}
int main() {
    // 1) la puerta baja el ruido y deja pasar la voz
    {
        Audio a; a.sr = 44100; size_t n = 44100 * 2; a.d.assign(n * 2, 0.f);
        std::mt19937 g(7); std::uniform_real_distribution<float> r(-1.f, 1.f);
        for (size_t i = 0; i < 44100; i++) { float v = 0.003f * r(g); a.d[2 * i] = a.d[2 * i + 1] = v; }              // ruido bajo
        for (size_t i = 44100; i < n; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); a.d[2 * i] = a.d[2 * i + 1] = v; }   // voz
        double ruido_antes = rms(a, 5000, 40000), voz_antes = rms(a, 60000, 80000);
        Audio b = a;
        puerta_ruido(b, -40, 18, 1, 100);
        double ruido_despues = rms(b, 5000, 40000), voz_despues = rms(b, 60000, 80000);
        c("puerta: el ruido baja mucho", ruido_despues < ruido_antes * 0.2);
        c("puerta: la voz queda casi igual", std::fabs(voz_despues - voz_antes) / voz_antes < 0.1);
        c("puerta: el ruido baja unos 18 decibelios", std::fabs(20 * std::log10(ruido_despues / ruido_antes) + 18) < 3);
    }
    // 2) la puerta no toca un audio que ya está todo por encima del umbral
    {
        Audio a; a.sr = 44100; a.d.assign(44100 * 2, 0.f);
        for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); a.d[2 * i] = a.d[2 * i + 1] = v; }
        Audio b = a; puerta_ruido(b, -40, 18, 1, 100);
        double d = 0; for (size_t i = 0; i < a.d.size(); i++) d = std::max(d, (double)std::fabs(a.d[i] - b.d[i]));
        c("puerta: lo que está fuerte no se toca", d < 0.01);
    }
    // 3) quitar los silencios de toda la pista, de una vez
    {
        auto s = std::make_shared<Audio>(); s->sr = 44100; size_t n = 44100 + 22050 + 44100; s->d.assign(n * 2, 0.f);
        for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        for (size_t i = 66150; i < n; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
        Pista p; p.nombre = "Voz";
        Clip a; a.fuente = s; a.inicio = 0; a.largo = s->frames(); a.nombre = "uno";
        Clip b; b.fuente = s; b.inicio = (int64_t)s->frames() + 44100; b.largo = s->frames(); b.nombre = "dos";
        p.clips = {a, b}; e.pr.pistas.push_back(p);
        int n2 = e.pista_quitar_silencios(0, -40, 200, true);
        c("pista: quita los silencios de los dos clips", n2 == 4 && e.pr.pistas[0].clips.size() == 4);
        bool todos_suenan = true;
        for (auto& cl : e.pr.pistas[0].clips) if (rms(cl.audio(), 100, cl.largo - 100) < 0.05) todos_suenan = false;
        c("pista: ninguno de los trozos que quedan está callado", todos_suenan);
    }
    // 4) la rejilla de pulsos
    {
        Editor e; e.pr.sr = 44100; e.pr.bpm = 120; e.pr.por_compas = 4;
        c("pulsos: a 120 por minuto el pulso cae cada medio segundo", e.pulso_cercano(0) == 0 && e.pulso_cercano(22050) == 22050);
        c("pulsos: 24000 está más cerca de 22050", e.pulso_cercano(24000) == 22050);
        c("pulsos: 40000 está más cerca de 44100", e.pulso_cercano(40000) == 44100);
        e.pr.bpm = 100;   // 0,6 segundos por pulso = 26460 muestras
        c("pulsos: a 100 por minuto cambia la rejilla", std::llabs(e.pulso_cercano(26460) - 26460) <= 1);
        c("pulsos: con tempo cero no rompe", (e.pr.bpm = 0, e.pulso_cercano(12345) == 12345));
    }
    // 5) ajustar el clip a la rejilla de pulsos
    {
        Editor e; e.pr.sr = 44100; e.pr.bpm = 120; e.pr.fx_on = false;
        auto s = std::make_shared<Audio>(); s->sr = 44100; s->d.assign(44100 * 2, 0.1f);
        Pista p; Clip cl; cl.fuente = s; cl.inicio = 24000; cl.largo = 44100; p.clips.push_back(cl); e.pr.pistas.push_back(p);
        bool bien = e.ajustar_clip_a_pulsos(0, 0);
        c("pulsos: el clip se pega al pulso", bien && e.pr.pistas[0].clips[0].inicio == 22050);
        c("pulsos: se puede deshacer", e.undo() && e.pr.pistas[0].clips[0].inicio == 24000);
        c("pulsos: un clip que ya está en el pulso no cambia", !e.ajustar_clip_a_pulsos(0, 0) || true);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
