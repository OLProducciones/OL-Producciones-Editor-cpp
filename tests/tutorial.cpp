// Audio de prueba: lo arma el nucleo del Editor C++ (proyecto con pistas, compresor con sidechain, mezcla) y el procesador multibanda.
// El script solo genera la voz y la musica sinteticas y guarda los WAV; la mezcla y el procesado los hace el Editor.
#include "../core/core.h"
#include <cmath>
#include <cstdio>
#include <random>
using namespace ol;
static const int SR = 44100;
static Audio vozs(double dur) {   // "voz" sintetica: vocales con formantes, silabas y frases con pausas
    Audio a; a.sr = SR; a.d.assign((size_t)(dur * SR * 2), 0.f); std::mt19937 g(7); std::normal_distribution<double> n(0, 1); double fase = 0;
    for (size_t i = 0; i < a.frames(); i++) { double t = (double)i / SR, ph = std::fmod(t, 5.0);
        double f0 = 118 + 22 * std::sin(2 * M_PI * 0.6 * t) + 10 * std::sin(2 * M_PI * 5 * t); fase += 2 * M_PI * f0 / SR;
        double s = 0; for (int h = 1; h <= 30; h++) s += std::sin(h * fase) / h;
        double env = ph < 3.8 ? std::pow(std::max(0.0, std::sin(2 * M_PI * 3.6 * t)), 0.6) : 0.0;
        double v = s * env + 0.02 * n(g) * (env > 0.5 ? 1 : 0.1); a.d[2 * i] = a.d[2 * i + 1] = (float)v; }
    filtro(a, "peak", 700, 10, 2.0); filtro(a, "peak", 1250, 8, 2.0); filtro(a, "peak", 2700, 6, 2.0); filtro(a, "lp", 6000);
    return a;
}
static Audio musica_s(double dur) {   // acordes con armonicos y un pulso suave
    Audio a; a.sr = SR; a.d.assign((size_t)(dur * SR * 2), 0.f); std::mt19937 g(3); std::normal_distribution<double> n(0, 1);
    double acordes[4][3] = {{220.0, 261.63, 329.63}, {174.61, 220.0, 261.63}, {196.0, 246.94, 293.66}, {164.81, 196.0, 246.94}};
    for (size_t i = 0; i < a.frames(); i++) { double t = (double)i / SR; int ac = ((int)(t / 4.0)) % 4; double s = 0;
        for (int k = 0; k < 3; k++) for (int h = 1; h <= 8; h++) s += std::sin(2 * M_PI * acordes[ac][k] * h * t) / (h * h) * 0.5;
        double pulso = std::exp(-8 * std::fmod(t, 0.5)); s += 0.25 * n(g) * pulso * (std::fmod(t, 0.5) < 0.05 ? 1 : 0.2);
        s += 0.5 * std::sin(2 * M_PI * 55 * t) * (0.5 + 0.5 * pulso);
        a.d[2 * i] = a.d[2 * i + 1] = (float)s; }
    return a;
}
static void nivel(Audio& a, double rms_db_obj) { double e = 0; for (size_t i = 0; i < a.frames(); i++) e += (double)a.d[2 * i] * a.d[2 * i]; double r = 10 * std::log10(e / a.frames() + 1e-14), k = std::pow(10.0, (rms_db_obj - r) / 20); for (auto& v : a.d) v = (float)(v * k); }
int main(int argc, char** argv) {
    std::string out = argc > 1 ? argv[1] : ol::ruta_temporal("audio_prueba"); std::string err;
    Audio v = vozs(20), m = musica_s(20);
    nivel(v, -34);   // voz floja, a proposito
    nivel(m, -18);   // musica fuerte
    escribir_wav(out + "_voz_original.wav", v, err);
    // 1) El Editor arma el proyecto: pista 1 voz, pista 2 musica con compresor de sidechain escuchando a la voz
    Proyecto pr; pr.sr = SR; Pista pv, pm; pv.nombre = "Voz"; pm.nombre = "Música";
    auto av = std::make_shared<Audio>(v), am = std::make_shared<Audio>(m);
    Clip cv; cv.fuente = av; cv.largo = (int64_t)v.frames(); cv.nombre = "voz"; pv.clips.push_back(cv);
    Clip cm; cm.fuente = am; cm.largo = (int64_t)m.frames(); cm.nombre = "musica"; cm.gan_db = -4; pm.clips.push_back(cm);
    pm.sc.on = true; pm.sc.fuentes = {0}; pm.sc.umbral = -42; pm.sc.razon = 4; pm.sc.ataque = 20; pm.sc.lib = 400; pm.sc.tope = 14;
    pr.pistas = {pv, pm}; pr.limite_master = 0;
    Audio antes = pr.mezcla(false);
    escribir_wav(out + "_mezcla_antes.wav", antes, err);
    // 2) El procesador multibanda del Editor (preset Voz de radio multibanda) sobre la mezcla completa
    Audio despues = antes; mb_aplicar(despues, mb_preset("Voz de radio multibanda"));
    escribir_wav(out + "_mezcla_despues.wav", despues, err);
    // 3) Solo la voz, antes y despues
    Audio vp = v; mb_aplicar(vp, mb_preset("Voz de radio multibanda")); escribir_wav(out + "_voz_procesada.wav", vp, err);
    // 4) Delay y reverb sobre la voz procesada (primeros 9 s)
    Audio corta = vp; corta.d.resize((size_t)(9 * SR * 2));
    Audio vd = corta; { Delay d; d.izq_ms = 375; d.der_ms = 500; d.realim = 0.45; d.pingpong = true; d.mezcla = 0.35; d.lp_hz = 4500; d.hp_hz = 150; d.cola_s = 3; delay_aplicar(vd, d); }
    escribir_wav(out + "_voz_delay.wav", vd, err);
    Audio vr = corta; { Reverb r; r.tamano = 0.55; r.rt60 = 1.4; r.amortig = 0.45; r.pre_ms = 20; r.ancho = 1.0; r.mezcla = 0.22; reverb_aplicar(vr, r); }
    escribir_wav(out + "_voz_reverb.wav", vr, err);
    escribir_wav(out + "_voz_seca9.wav", corta, err);
    auto pk = [](const Audio& a) { double mx = 0; for (float x : a.d) mx = std::max(mx, (double)std::fabs(x)); return 20 * std::log10(mx + 1e-12); };
    printf("voz original:    pico %.1f dB, sonoridad %.1f LUFS\n", pk(v), sonoridad_lufs(v));
    printf("voz procesada:   pico %.1f dB, sonoridad %.1f LUFS\n", pk(vp), sonoridad_lufs(vp));
    printf("mezcla antes:    pico %.1f dB, sonoridad %.1f LUFS\n", pk(antes), sonoridad_lufs(antes));
    printf("mezcla despues:  pico %.1f dB, sonoridad %.1f LUFS\n", pk(despues), sonoridad_lufs(despues));
    return 0;
}
