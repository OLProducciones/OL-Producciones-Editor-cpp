// Lectura de MP3, FLAC y OGG Vorbis con decodificadores de dominio publico (carpeta third_party).
#include "core.h"
#define DR_MP3_IMPLEMENTATION
#include "../third_party/dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#include "../third_party/dr_flac.h"
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_HEADER_ONLY
#include "../third_party/stb_vorbis.c"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ol {
static std::string ext_de(const std::string& r) {
    size_t k = r.find_last_of('.'); std::string e = k == std::string::npos ? "" : r.substr(k + 1);
    for (auto& c : e) c = (char)tolower((unsigned char)c); return e;
}
static void a_estereo(const float* d, uint64_t frames, unsigned ch, Audio& a) {
    a.d.resize((size_t)frames * 2);
    for (uint64_t i = 0; i < frames; i++) {
        if (ch == 1) a.d[2 * i] = a.d[2 * i + 1] = d[i];
        else { a.d[2 * i] = d[i * ch]; a.d[2 * i + 1] = d[i * ch + 1]; }
    }
}
bool leer_audio(const std::string& ruta, Audio& a, std::string& error) {
    std::string e = ext_de(ruta);
    if (e == "wav" || e == "wave") return leer_wav(ruta, a, error);
    if (e == "mp3") {
        drmp3_config cfg; drmp3_uint64 n = 0;
        float* d = drmp3_open_file_and_read_pcm_frames_f32(ruta.c_str(), &cfg, &n, nullptr);
        if (!d || !n) { error = "No se pudo leer el MP3."; if (d) drmp3_free(d, nullptr); return false; }
        a.sr = (int)cfg.sampleRate; a_estereo(d, n, cfg.channels, a); drmp3_free(d, nullptr); return true;
    }
    if (e == "flac") {
        unsigned ch = 0, sr = 0; drflac_uint64 n = 0;
        float* d = drflac_open_file_and_read_pcm_frames_f32(ruta.c_str(), &ch, &sr, &n, nullptr);
        if (!d || !n) { error = "No se pudo leer el FLAC."; if (d) drflac_free(d, nullptr); return false; }
        a.sr = (int)sr; a_estereo(d, n, ch, a); drflac_free(d, nullptr); return true;
    }
    if (e == "ogg") {
        int ch = 0, sr = 0; short* d = nullptr; int n = stb_vorbis_decode_filename(ruta.c_str(), &ch, &sr, &d);
        if (n <= 0 || !d) { error = "No se pudo leer el OGG."; if (d) free(d); return false; }
        std::vector<float> f((size_t)n * ch); for (size_t i = 0; i < f.size(); i++) f[i] = d[i] / 32768.f;
        a.sr = sr; a_estereo(f.data(), (uint64_t)n, (unsigned)ch, a); free(d); return true;
    }
    error = "Formato no soportado: ." + e + ". Usa WAV, MP3, FLAC u OGG."; return false;
}
Audio remuestrear(const Audio& a, int sr_nuevo) {
    if (a.sr == sr_nuevo || a.frames() < 2) { Audio c = a; c.sr = sr_nuevo; return c; }
    Audio o; o.sr = sr_nuevo; size_t n = (size_t)((double)a.frames() * sr_nuevo / a.sr), N = a.frames(); o.d.resize(n * 2);
    double r = (double)a.sr / sr_nuevo;
    for (size_t i = 0; i < n; i++) {
        double p = i * r; long k = (long)p; double t = p - k;
        for (int c = 0; c < 2; c++) {
            auto g = [&](long q) { return (double)a.d[2 * (size_t)std::min<long>(std::max<long>(q, 0), (long)N - 1) + c]; };
            double y0 = g(k - 1), y1 = g(k), y2 = g(k + 1), y3 = g(k + 2);
            o.d[2 * i + c] = (float)(y1 + 0.5 * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))));
        }
    }
    return o;
}
}  // namespace ol
