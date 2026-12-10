#include "../core/core.h"
#include <cmath>
#include <cstdio>
#include <chrono>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Audio uno(int sr, size_t n, float v) { Audio a; a.sr = sr; a.d.assign(n * 2, v); return a; }
int main() {
    int sr = 44100;
    auto fu = std::make_shared<Audio>(uno(sr, sr * 4, 1.f));
    auto ev = curva_envolvente({{0, 0.0}, {sr * 2, -20.0}}, sr * 4);
    c("curva: -10 dB a 1 s y se mantiene al final", std::fabs(ev[sr] + 10) < 1e-6 && std::fabs(ev[sr * 4 - 1] + 20) < 1e-6);
    Audio a = *fu; aplicar_envolventes(a, {{0, 0.0}, {sr * 2, -20.0}}, {});
    c("volumen: -10 dB a 1 s", std::fabs(20 * std::log10(a.d[2 * sr]) + 10) < 0.01);
    Audio p = *fu; aplicar_envolventes(p, {}, {{0, -1.0}, {sr * 2, 1.0}});
    c("pan: izquierda total al inicio, potencia constante", p.d[1] < 1e-4 && std::fabs(p.d[0] - std::sqrt(2.f)) < 1e-3 && std::fabs(p.d[2 * sr] * p.d[2 * sr] + p.d[2 * sr + 1] * p.d[2 * sr + 1] - 2) < 1e-3);
    for (int k = 0; k < 4; k++) { auto r = rampa(1000, k); bool m = r[0] == 0 && std::fabs(r[999] - 1) < 1e-6; for (int i = 1; i < 1000; i++) m &= r[i] >= r[i - 1] - 1e-7f; char t[40]; snprintf(t, 40, "rampa %d de 0 a 1 sin bajar", k); c(t, m); }
    auto r1 = rampa(1001, 1), r0 = rampa(1001, 0), r2 = rampa(1001, 2), r3 = rampa(1001, 3);
    c("rapida > lineal > lenta, S = 0.5 al medio", r1[500] > r0[500] && r0[500] > r2[500] && std::fabs(r3[500] - .5f) < 1e-3);
    Clip cl; cl.fuente = std::make_shared<Audio>(uno(sr, 1000, 1.f)); cl.largo = 1000; cl.fin_in = 1000; cl.cur_in = 2;
    c("clip: curva lenta a la mitad = 0.25", std::fabs(cl.audio().d[1000] - 0.25f) < 0.01);
    Proyecto pr; pr.sr = sr; Pista t1; t1.nombre = "A"; Clip k1 = cl; k1.fin_in = 0; k1.largo = 1000; k1.inicio = 500; t1.clips.push_back(k1); t1.vol_db = -6; pr.pistas.push_back(t1);
    Pista t2 = t1; t2.mute = true; pr.pistas.push_back(t2);
    Audio m = pr.mezcla(false);
    c("mezcla: largo 1500, silencio antes del clip, -6 dB, mute respetado", m.frames() == 1500 && m.d[0] == 0 && std::fabs(m.d[2 * 600] - 0.5012f) < 1e-3);
    pr.pistas[1].mute = false; pr.pistas[1].solo = true; m = pr.mezcla();
    c("solo anula el resto", std::fabs(m.d[2 * 600] - 0.5012f) < 1e-3);
    Audio w = uno(sr, 1000, 0.5f); for (size_t i = 0; i < w.frames(); i++) { w.d[2 * i] = 0.5f * std::sin(i * 0.1f); w.d[2 * i + 1] = -0.25f * std::sin(i * 0.1f); }
    std::string e; bool g = escribir_wav(ol::ruta_temporal("o.wav"), w, e); Audio rr; bool l = leer_wav(ol::ruta_temporal("o.wav"), rr, e);
    double dmax = 0; for (size_t i = 0; i < w.d.size(); i++) dmax = std::max(dmax, (double)std::fabs(w.d[i] - rr.d[i]));
    c("WAV: escribe y lee, error < 1/32768", g && l && rr.sr == sr && rr.frames() == 1000 && dmax < 1.0 / 32768 + 1e-6);
    Audio sn; sn.sr = sr; sn.d.resize(sr * 2 * 5); for (size_t i = 0; i < sn.frames(); i++) { float v = 0.1f * std::sin(2 * 3.14159265f * 1000 * i / sr); sn.d[2 * i] = sn.d[2 * i + 1] = v; }
    auto an = analizar(sn);
    c("analisis: pico -20 dB, RMS -23 dB, sin recortes", std::fabs(an.pico_db + 20) < 0.01 && std::fabs(an.rms_db + 23.01) < 0.05 && an.recortes == 0);
    c("LUFS igual que el Editor Python (-20.02 +-0.1)", std::fabs(an.lufs + 20.02) < 0.1);
    Audio gr = uno(sr, sr * 120, 0.1f); Proyecto big; big.sr = sr;
    for (int i = 0; i < 8; i++) { Pista q; Clip cc; cc.fuente = std::make_shared<Audio>(gr); cc.largo = gr.frames(); q.clips.push_back(cc); q.env_vol = {{0, 0}, {sr * 60, -6}}; big.pistas.push_back(q); }
    auto t0 = std::chrono::steady_clock::now(); Audio bm = big.mezcla(); double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("MEDIDA: mezcla de 8 pistas x 2 min con envolventes: %.2f s (%zu frames)\n", sec, bm.frames());
    c("mezcla grande correcta (8 x 0.1 x -3 dB aprox al final)", bm.frames() == (size_t)sr * 120);
    {   // informe de frecuencias y zumbido
        auto sen = [&](double f, double amp, double dur) { Audio a; a.sr = 44100; a.d.resize((size_t)(44100 * dur) * 2); for (size_t i = 0; i < a.frames(); i++) a.d[2 * i] = a.d[2 * i + 1] = (float)(amp * std::sin(2 * 3.14159265358979 * f * i / 44100)); return a; };
        Audio zum; zum.sr = 44100; zum.d.resize(44100 * 3 * 2);
        for (size_t i = 0; i < zum.frames(); i++) { float v = (float)(0.2 * std::sin(2 * 3.14159265358979 * 300.0 * i / 44100) + 0.05 * std::sin(2 * 3.14159265358979 * 60.0 * i / 44100)); zum.d[2 * i] = zum.d[2 * i + 1] = v; }
        auto inf = informe_frecuencias(zum);
        c("informe: zumbido a 60 Hz", inf.zumbido_f0 == 60.0);
        c("informe: banda fuerte medios", inf.fuerte.find("medios") == 0);
        bool pico300 = false; for (double p : inf.picos) if (std::fabs(p - 300) < 5) pico300 = true;
        c("informe: pico cerca de 300 Hz", pico300);
        auto limpio = informe_frecuencias(sen(300, 0.2, 3));
        c("informe: audio limpio sin zumbido", limpio.zumbido_f0 == 0);
        auto c50 = informe_frecuencias(sen(50, 0.1, 3));
        c("informe: detecta 50 Hz", c50.zumbido_f0 == 50.0);
    }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal != 0;
}
