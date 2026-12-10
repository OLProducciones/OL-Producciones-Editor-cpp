// Importar MP3, FLAC y OGG: duracion, frecuencia y nivel. Los archivos los genera ffmpeg antes (ver tests/generar_formatos.sh).
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double cruces(const Audio& a, double t0, double t1) {   // frecuencia por cruces de cero en el canal izquierdo
    size_t i0 = (size_t)(t0 * a.sr), i1 = (size_t)(t1 * a.sr); int z = 0;
    for (size_t i = i0 + 1; i < i1 && i < a.frames(); i++) if ((a.d[2 * (i - 1)] < 0) != (a.d[2 * i] < 0)) z++;
    return z / 2.0 / (t1 - t0);
}
static double rms(const Audio& a, double t0, double t1) { size_t i0 = (size_t)(t0 * a.sr), i1 = (size_t)(t1 * a.sr); double s = 0; for (size_t i = i0; i < i1; i++) s += (double)a.d[2 * i] * a.d[2 * i]; return std::sqrt(s / (i1 - i0)); }
int main() {
    {   // los archivos de prueba los arma tests/generar_formatos.sh; si no estan, no hay nada que comparar aca
        Audio probe; std::string er;
        if (!leer_audio(ol::ruta_temporal("fmt_tono.wav"), probe, er)) {
            printf("sin archivos de prueba (tests/generar_formatos.sh): se saltea\n");
            return 0;
        }
    }
    for (const char* e : {"wav", "mp3", "flac", "ogg"}) {
        Audio a; std::string er; std::string r = ol::ruta_temporal("fmt_tono.") + e; char n[120];
        bool l = leer_audio(r, a, er);
        snprintf(n, 120, "%s: se lee", e); c(n, l);
        if (!l) continue;
        snprintf(n, 120, "%s: dura 2 s (+-0.1)", e); c(n, std::fabs(a.frames() / (double)a.sr - 2.0) < 0.1);
        snprintf(n, 120, "%s: 1000 Hz (+-15)", e); c(n, std::fabs(cruces(a, 0.5, 1.5) - 1000) < 15);
        snprintf(n, 120, "%s: nivel RMS (-16.5 dB) (+-1 dB)", e); c(n, std::fabs(20 * std::log10(rms(a, 0.5, 1.5) / (0.2113 * 0.7071))) < 1.0);
        snprintf(n, 120, "%s: estéreo", e); c(n, a.d.size() == a.frames() * 2);
    }
    Audio m; std::string er; c("mono WAV pasa a estéreo igual", leer_audio(ol::ruta_temporal("fmt_mono.mp3"), m, er) && m.d.size() == m.frames() * 2 && std::fabs(m.d[2000] - m.d[2001]) < 1e-6);
    Audio x; c("formato raro avisa", !leer_audio(ol::ruta_temporal("fmt_x.xyz"), x, er) && er.find("Formato no soportado") != std::string::npos);
    Audio w; leer_audio(ol::ruta_temporal("fmt_tono.wav"), w, er); Audio w2 = remuestrear(w, 48000);
    c("remuestrear 44100 a 48000: dura igual y mantiene los 1000 Hz", std::fabs(w2.frames() / 48000.0 - w.frames() / (double)w.sr) < 0.001 && std::fabs(cruces(w2, 0.5, 1.5) - 1000) < 10 && std::fabs(rms(w2, 0.5, 1.5) / rms(w, 0.5, 1.5) - 1) < 0.01);
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal != 0;
}
