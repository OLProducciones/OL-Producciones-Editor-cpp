#include <cstring>
#include <cstdio>
#include "core.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ol {
static const Norma N[3] = {{"Radio y podcast: -16 LUFS, pico real -1 dB", -16.0, -1.0}, {"EBU R128 (Europa): -23 LUFS, pico real -1 dB", -23.0, -1.0}, {"ATSC A/85 (Estados Unidos): -24 LUFS, pico real -2 dB", -24.0, -2.0}};
const Norma* normas() { return N; }

int igualar_sonoridad(Proyecto& p, double obj, int* saltados) {
    int n = 0, s = 0;
    for (auto& pi : p.pistas) for (auto& c : pi.clips) {
        if (c.largo <= p.sr / 2 || !c.fuente) continue;
        Clip sin = c; sin.gan_db = 0; sin.fin_in = sin.fin_out = 0;
        double l = sonoridad_lufs(sin.audio());
        if (l <= -69) { s++; continue; }
        c.gan_db = std::max(-40.0, std::min(40.0, obj - l)); n++;
    }
    if (saltados) *saltados = s;
    return n;
}

std::vector<std::pair<std::string, Audio>> renderizar_regiones(const Proyecto& p) {
    std::vector<std::pair<std::string, Audio>> o; Audio m = p.mezcla(); int k = 0;
    for (auto& r : p.regiones) {
        k++;
        int64_t a = std::max<int64_t>(0, r.ini), b = std::min<int64_t>(r.fin, (int64_t)m.frames());
        if (b <= a) continue;
        Audio s; s.sr = m.sr; s.d.assign(m.d.begin() + a * 2, m.d.begin() + b * 2);
        o.emplace_back(std::to_string(k) + " " + r.nombre, std::move(s));
    }
    return o;
}

std::vector<std::pair<std::string, Audio>> renderizar_pistas(const Proyecto& p) {
    std::vector<std::pair<std::string, Audio>> r;
    size_t n = p.largo(); if (!n) return r;
    bool hay_solo = false; for (auto& t : p.pistas) if (t.solo) hay_solo = true;
    for (auto& t : p.pistas) {
        if (t.mute) continue;
        if (hay_solo && !t.solo) continue;
        if (t.clips.empty()) continue;
        Audio a = p.pista_audio(t, n, nullptr);
        if (a.frames() == 0) continue;
        r.push_back({t.nombre.empty() ? std::string("pista") : t.nombre, a});
    }
    return r;
}

static double silencio_ini(const Audio& a, bool inicio) {
    size_t n = a.frames(); double lim = std::pow(10.0, -50.0 / 20);
    for (size_t k = 0; k < n; k++) { size_t i = inicio ? k : n - 1 - k; if (std::max(std::fabs(a.d[2 * i]), std::fabs(a.d[2 * i + 1])) > lim) return (double)k / a.sr; }
    return (double)n / a.sr;
}

Veredicto listo_emitir(const Audio& m, const Norma& nm) {
    Veredicto v; char b[256];
    if (m.frames() == 0) { v.problemas.push_back("No hay audio."); return v; }
    Analisis a = analizar(m); double d = a.lufs - nm.lufs;
    if (a.lufs <= -70) v.problemas.push_back("Casi no se oye nada (sonoridad por debajo de -70).");
    else if (d < -1.5) { snprintf(b, 256, "Suena bajo: %.1f LUFS, el objetivo es %.0f. Sube %.1f decibelios.", a.lufs, nm.lufs, -d); v.problemas.push_back(b); }
    else if (d > 1.5) { snprintf(b, 256, "Suena fuerte: %.1f LUFS, el objetivo es %.0f. Baja %.1f decibelios.", a.lufs, nm.lufs, d); v.problemas.push_back(b); }
    if (a.recortes) { snprintf(b, 256, "Hay %lld muestras recortadas. Baja la ganancia en el origen.", (long long)a.recortes); v.problemas.push_back(b); }
    if (std::fabs(a.dc) > 0.01) v.problemas.push_back("Hay desvío de continua (DC).");
    double i = silencio_ini(m, true), f = silencio_ini(m, false);
    if (i > 1.5) { snprintf(b, 256, "Empieza con %.1f segundos de silencio. Recórtalo.", i); v.problemas.push_back(b); }
    if (f > 3.0) { snprintf(b, 256, "Termina con %.1f segundos de silencio. Recórtalo.", f); v.problemas.push_back(b); }
    return v;
}
int colchon_musica(Proyecto& pr, int voz, const std::vector<int>& musica, double red_db, double umbral_db, double ataque_ms, double lib_ms) {
    if (voz < 0 || voz >= (int)pr.pistas.size()) return 0;
    double pico_db = -96;
    for (auto& c : pr.pistas[voz].clips) {
        Audio a = c.audio();
        for (size_t i = 0; i < a.d.size(); i++) pico_db = std::max(pico_db, 20.0 * std::log10(std::max(1e-6, (double)std::fabs(a.d[i]))));
    }
    double red = std::min(40.0, std::max(1.0, std::fabs(red_db)));
    double sobre = pico_db - umbral_db;                       // cuánto pasa la voz del umbral
    double razon = 4.0;
    if (sobre > red + 1.0) razon = sobre / (sobre - red);
    razon = std::min(20.0, std::max(1.5, razon));
    int hechas = 0;
    for (int k : musica) {
        if (k < 0 || k >= (int)pr.pistas.size() || k == voz) continue;
        Comp& c = pr.pistas[k].sc;
        c.on = true; c.fuentes = {voz};
        c.umbral = umbral_db; c.razon = razon; c.ataque = ataque_ms; c.lib = lib_ms;
        c.rodilla = 3; c.rms = 0; c.previo = 0; c.hp = 20; c.lp = 20000; c.mezcla = 100; c.seca = 0; c.salida = 0; c.tope = 60;
        hechas++;
    }
    return hechas;
}
std::wstring aviso_tiempo(double transcurrido_s, double total_s) {
    auto dur = [](double s) {
        int t = (int)(s + 0.5); if (t < 0) t = 0;
        int m = t / 60, r = t % 60;
        wchar_t b[96];
        if (m == 0) { swprintf(b, 96, L"%d segundos", r); return std::wstring(b); }
        if (r == 0) { if (m == 1) return std::wstring(L"1 minuto"); swprintf(b, 96, L"%d minutos", m); return std::wstring(b); }
        if (m == 1) swprintf(b, 96, L"1 minuto %d segundos", r);
        else swprintf(b, 96, L"%d minutos %d segundos", m, r);
        return std::wstring(b);
    };
    std::wstring s = L"Van " + dur(transcurrido_s) + L".";
    double queda = total_s - transcurrido_s;
    if (queda <= 0.5) s += L" Se terminó.";
    else s += L" Quedan " + dur(queda) + L".";
    return s;
}
}  // namespace ol

namespace ol {
Audio audio_recortar(const Audio& a, int64_t ini, int64_t fin) {
    Audio s; s.sr = a.sr; int64_t n = (int64_t)a.frames(); ini = std::max<int64_t>(0, ini); fin = std::min(fin, n);
    if (fin > ini) s.d.assign(a.d.begin() + ini * 2, a.d.begin() + fin * 2); return s;
}
bool exportar_wav(const std::string& ruta, const Audio& a, int bits, std::string& error) {
    if (bits == 16) return escribir_wav(ruta, a, error);
    if (bits != 24 && bits != 32) { error = "Formato no válido."; return false; }
    FILE* f = fopen(ruta.c_str(), "wb"); if (!f) { error = "No se pudo crear el archivo."; return false; }
    int bytes = bits / 8; uint32_t n = (uint32_t)(a.d.size() * bytes), sr = (uint32_t)a.sr; unsigned char h[44]; memcpy(h, "RIFF", 4);
    auto w32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = (v >> (8 * i)) & 255; };
    auto w16 = [&](int o, uint16_t v) { h[o] = v & 255; h[o + 1] = v >> 8; };
    w32(4, 36 + n); memcpy(h + 8, "WAVEfmt ", 8); w32(16, 16); w16(20, bits == 32 ? 3 : 1); w16(22, 2); w32(24, sr); w32(28, sr * 2 * bytes); w16(32, 2 * bytes); w16(34, bits); memcpy(h + 36, "data", 4); w32(40, n);
    fwrite(h, 1, 44, f); bool ok = true;
    if (bits == 32) ok = fwrite(a.d.data(), 4, a.d.size(), f) == a.d.size();
    else { std::vector<unsigned char> o(a.d.size() * 3); for (size_t i = 0; i < a.d.size(); i++) { float v = std::max(-1.f, std::min(1.f, a.d[i])); int32_t q = (int32_t)std::lrintf(v * 8388607.f); o[3 * i] = q & 255; o[3 * i + 1] = (q >> 8) & 255; o[3 * i + 2] = (q >> 16) & 255; } ok = fwrite(o.data(), 1, o.size(), f) == o.size(); }
    fclose(f); if (!ok) error = "Error al escribir."; return ok;
}
double normalizar_lufs(Audio& a, double objetivo, double techo_db) {
    double l = sonoridad_lufs(a); if (l <= -69.0) return 0.0;
    double g = objetivo - l; float k = (float)std::pow(10.0, g / 20.0); for (auto& v : a.d) v *= k;
    limitador(a, techo_db); return g;
}

std::string config_serializar(const Config& c) {
    char b[200]; std::string s;
    snprintf(b, 200, "paso=%.4f\n", c.paso_s); s += b;
    snprintf(b, 200, "hueco=%.4f\n", c.hueco_s); s += b;
    snprintf(b, 200, "limite=%.4f\n", c.limite_master); s += b;
    snprintf(b, 200, "intervalo=%d\n", c.intervalo_min); s += b;
    snprintf(b, 200, "modo=%d\n", c.modo_teclas); s += b;
    snprintf(b, 200, "aviso=%d\n", c.aviso_s); s += b;
    snprintf(b, 200, "cfg=%d\n", c.cfg_ver); s += b;
    snprintf(b, 200, "programa=%d\n", c.programa_s); s += b;
    snprintf(b, 200, "norma=%d\n", c.norma); s += b;
    for (auto& t : c.teclas) { snprintf(b, 200, "tecla=%d:%d\n", t.first, t.second); s += b; }
    return s;
}
bool config_leer(const std::string& txt, Config& c) {
    c = Config(); bool algo = false; bool tiene_cfg = false; size_t i = 0;
    while (i < txt.size()) {
        size_t f = txt.find('\n', i); if (f == std::string::npos) f = txt.size();
        std::string l = txt.substr(i, f - i); i = f + 1;
        size_t e = l.find('='); if (e == std::string::npos) continue;
        std::string k = l.substr(0, e), v = l.substr(e + 1);
        for (auto& ch : v) if (ch == ',') ch = '.';   // por si el archivo se escribió con coma decimal
        if (k == "paso") { double d = atof(v.c_str()); if (d > 0 && d < 10) { c.paso_s = d; algo = true; } }
        else if (k == "hueco") { double d = atof(v.c_str()); if (d >= 0 && d < 600) { c.hueco_s = d; algo = true; } }
        else if (k == "limite") { double d = atof(v.c_str()); if (d <= 0 && d >= -96) { c.limite_master = d; algo = true; } }
        else if (k == "intervalo") { int n = atoi(v.c_str()); if (n >= 5 && n <= 1440) { c.intervalo_min = n; algo = true; } }
        else if (k == "modo") { int n = atoi(v.c_str()); if (n == 0 || n == 1) { c.modo_teclas = n; algo = true; } }
        else if (k == "aviso") { int n = atoi(v.c_str()); if (n >= 0 && n <= 600) { c.aviso_s = n; algo = true; } }
        else if (k == "cfg") { int n = atoi(v.c_str()); if (n >= 0 && n <= 99) { c.cfg_ver = n; algo = true; tiene_cfg = true; } }
        else if (k == "programa") { int n = atoi(v.c_str()); if (n >= 0 && n <= 36000) { c.programa_s = n; algo = true; } }
        else if (k == "norma") { int n = atoi(v.c_str()); if (n >= 0 && n <= 2) { c.norma = n; algo = true; } }
        else if (k == "tecla") { size_t d = v.find(':'); if (d != std::string::npos) { c.teclas.push_back({atoi(v.substr(0, d).c_str()), atoi(v.substr(d + 1).c_str())}); algo = true; } }
    }
    if (!tiene_cfg || c.cfg_ver < 2) { c.aviso_s = 30; c.cfg_ver = 2; }   // los archivos viejos estrenan el aviso del tiempo encendido, cada 30 segundos
    return algo;
}
}  // namespace ol
