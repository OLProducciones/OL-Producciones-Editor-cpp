#include "core.h"
#include <map>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>

namespace ol {
static const double PI = 3.14159265358979323846;

// ---------- WAV ----------
static uint32_t u32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t u16(const unsigned char* p) { return p[0] | p[1] << 8; }

bool leer_wav(const std::string& ruta, Audio& a, std::string& error) {
    FILE* f = fopen(ruta.c_str(), "rb");
    if (!f) { error = "No se pudo abrir el archivo."; return false; }
    std::vector<unsigned char> b;
    unsigned char t[65536]; size_t n;
    while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
    fclose(f);
    if (b.size() < 44 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) { error = "No es un WAV."; return false; }
    int fmt = 0, ch = 0, bits = 0; uint32_t sr = 0; const unsigned char* data = nullptr; size_t dlen = 0;
    size_t p = 12;
    while (p + 8 <= b.size()) {
        uint32_t len = u32(&b[p + 4]); const unsigned char* c = &b[p + 8];
        if (!memcmp(&b[p], "fmt ", 4) && p + 8 + 16 <= b.size()) {
            fmt = u16(c); ch = u16(c + 2); sr = u32(c + 4); bits = u16(c + 14);
            if (fmt == 0xFFFE && len >= 26) fmt = u16(c + 24);
        } else if (!memcmp(&b[p], "data", 4)) {
            data = c; dlen = std::min<size_t>(len, b.size() - p - 8); break;
        }
        p += 8 + len + (len & 1);
    }
    if (!data || ch < 1 || ch > 2) { error = "WAV no compatible (solo mono o estéreo)."; return false; }
    int bytes = bits / 8; if (bytes < 1) { error = "WAV no compatible."; return false; }
    size_t fr = dlen / (bytes * ch);
    a.sr = (int)sr; a.d.assign(fr * 2, 0.f);
    for (size_t i = 0; i < fr; i++)
        for (int c = 0; c < 2; c++) {
            const unsigned char* s = data + (i * ch + std::min(c, ch - 1)) * bytes; float v;
            if (fmt == 3 && bits == 32) { float x; memcpy(&x, s, 4); v = x; }
            else if (bits == 8) v = ((int)s[0] - 128) / 128.f;
            else if (bits == 16) v = (int16_t)u16(s) / 32768.f;
            else if (bits == 24) v = (int32_t)((s[0] << 8 | s[1] << 16 | (uint32_t)s[2] << 24)) / 2147483648.f;
            else if (bits == 32) v = (int32_t)u32(s) / 2147483648.f;
            else { error = "Profundidad de bits no compatible."; return false; }
            a.d[i * 2 + c] = v;
        }
    return true;
}

bool escribir_wav(const std::string& ruta, const Audio& a, std::string& error) {
    FILE* f = fopen(ruta.c_str(), "wb");
    if (!f) { error = "No se pudo crear el archivo."; return false; }
    uint32_t n = (uint32_t)(a.d.size() * 2), sr = a.sr;
    unsigned char h[44]; memcpy(h, "RIFF", 4);
    auto w32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = (v >> (8 * i)) & 255; };
    auto w16 = [&](int o, uint16_t v) { h[o] = v & 255; h[o + 1] = v >> 8; };
    w32(4, 36 + n); memcpy(h + 8, "WAVEfmt ", 8); w32(16, 16); w16(20, 1); w16(22, 2); w32(24, sr); w32(28, sr * 4); w16(32, 4); w16(34, 16);
    memcpy(h + 36, "data", 4); w32(40, n);
    fwrite(h, 1, 44, f);
    std::vector<int16_t> o(a.d.size());
    for (size_t i = 0; i < o.size(); i++) { float v = std::max(-1.f, std::min(1.f, a.d[i])); o[i] = (int16_t)std::lrintf(v * 32767.f); }
    bool ok = fwrite(o.data(), 2, o.size(), f) == o.size();
    fclose(f);
    if (!ok) error = "Error al escribir.";
    return ok;
}

// ---------- fundidos y clips ----------
std::vector<float> rampa(size_t n, int curva) {
    std::vector<float> r(n);
    for (size_t i = 0; i < n; i++) {
        float t = n > 1 ? (float)i / (float)(n - 1) : 0.f;
        r[i] = curva == 1 ? std::sqrt(t) : curva == 2 ? t * t : curva == 3 ? (1.f - std::cos((float)PI * t)) / 2.f : t;
    }
    return r;
}

Audio Clip::audio() const {
    Audio a; a.sr = fuente ? fuente->sr : 44100;
    if (!fuente) return a;
    size_t fr = fuente->frames();
    int64_t o = std::max<int64_t>(0, off), l = std::max<int64_t>(0, std::min<int64_t>(largo, (int64_t)fr - o));
    a.d.assign(fuente->d.begin() + o * 2, fuente->d.begin() + (o + l) * 2);
    if (gan_db != 0) { float g = (float)std::pow(10.0, gan_db / 20); for (auto& v : a.d) v *= g; }
    size_t n = std::min<size_t>(fin_in, l);
    if (n > 0) { auto r = rampa(n, cur_in); for (size_t i = 0; i < n; i++) { a.d[2 * i] *= r[i]; a.d[2 * i + 1] *= r[i]; } }
    n = std::min<size_t>(fin_out, l);
    if (n > 0) { auto r = rampa(n, cur_out); for (size_t i = 0; i < n; i++) { size_t k = l - n + i; a.d[2 * k] *= r[n - 1 - i]; a.d[2 * k + 1] *= r[n - 1 - i]; } }
    return a;
}

// ---------- envolventes y pan ----------
std::vector<double> curva_envolvente(const std::vector<Punto>& pts, size_t n) {
    std::vector<double> y(n, 0.0);
    if (pts.empty() || !n) return y;
    std::vector<Punto> p = pts; std::sort(p.begin(), p.end());
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        while (k + 1 < p.size() && (int64_t)i >= p[k + 1].first) k++;
        if ((int64_t)i <= p.front().first) y[i] = p.front().second;
        else if ((int64_t)i >= p.back().first) y[i] = p.back().second;
        else { double x0 = (double)p[k].first, x1 = (double)p[k + 1].first; y[i] = p[k].second + (p[k + 1].second - p[k].second) * ((double)i - x0) / (x1 - x0); }
    }
    return y;
}

void panear(Audio& a, double pan) {
    double ang = (pan + 1) * PI / 4; float l = (float)(std::cos(ang) * std::sqrt(2.0)), r = (float)(std::sin(ang) * std::sqrt(2.0));
    for (size_t i = 0; i < a.frames(); i++) { a.d[2 * i] *= l; a.d[2 * i + 1] *= r; }
}

void aplicar_envolventes(Audio& a, const std::vector<Punto>& vol, const std::vector<Punto>& pan) {
    size_t n = a.frames();
    if (!vol.empty()) { auto c = curva_envolvente(vol, n); for (size_t i = 0; i < n; i++) { float g = (float)std::pow(10.0, c[i] / 20); a.d[2 * i] *= g; a.d[2 * i + 1] *= g; } }
    if (!pan.empty()) {
        auto c = curva_envolvente(pan, n);
        for (size_t i = 0; i < n; i++) {
            double p = std::max(-1.0, std::min(1.0, c[i])), ang = (p + 1) * PI / 4;
            a.d[2 * i] *= (float)(std::cos(ang) * std::sqrt(2.0)); a.d[2 * i + 1] *= (float)(std::sin(ang) * std::sqrt(2.0));
        }
    }
}

// ---------- mezcla ----------
size_t Proyecto::largo() const { int64_t f = 0; for (auto& p : pistas) for (auto& c : p.clips) f = std::max(f, c.fin()); return (size_t)f; }

Audio Proyecto::pista_audio(const Pista& p, size_t n, const Audio* extra) const {
    Audio o; o.sr = sr;
    o.d.assign(n * 2, 0.f);
    if (extra) for (size_t i = 0; i < extra->d.size() && i < o.d.size(); i++) o.d[i] += extra->d[i];  // lo que le llega de otras pistas (bus)
    for (auto& c : p.clips) { Audio a = c.audio(); for (size_t i = 0; i < a.d.size() && (size_t)c.inicio * 2 + i < o.d.size(); i++) o.d[(size_t)c.inicio * 2 + i] += a.d[i]; }
    if (!p.fx_nombre.empty() && fx_on) mproces(o, p.fx_nombre);
    if (p.mp.on && fx_on) mproces_aplicar(o, p.mp);
    if (p.mb_on && fx_on) mb_aplicar(o, p.mb);
    if ((p.eq[0] != 0 || p.eq[1] != 0 || p.eq[2] != 0) && fx_on) ecualizar(o, p.eq[0], p.eq[1], p.eq[2]);
    if (p.vol_db != 0) { float g = (float)std::pow(10.0, p.vol_db / 20); for (auto& v : o.d) v *= g; }
    if (p.pan != 0) panear(o, p.pan);
    if (!p.env_vol.empty() || !p.env_pan.empty()) aplicar_envolventes(o, p.env_vol, p.env_pan);
    if (p.canales == 1) { for (size_t i = 0; i < n; i++) o.d[2 * i + 1] = o.d[2 * i]; }          // solo izquierdo
    else if (p.canales == 2) { for (size_t i = 0; i < n; i++) o.d[2 * i] = o.d[2 * i + 1]; }      // solo derecho
    else if (p.canales == 3) { for (size_t i = 0; i < n; i++) { float v = 0.5f * (o.d[2 * i] + o.d[2 * i + 1]); o.d[2 * i] = o.d[2 * i + 1] = v; } }  // mono sumado
    return o;
}

Audio Proyecto::mezcla(bool maestro) const {
    size_t n = largo(); Audio m; m.sr = sr; m.d.assign(n * 2, 0.f);
    bool hay_solo = false; for (auto& p : pistas) hay_solo |= p.solo;
    std::vector<char> mus(pistas.size(), 0); bool usa_duck = false;
    if (duck.on && pistas.size() >= 2) {
        usa_duck = true;
        if (duck.tiene_musica) { for (int k : duck.musica) if (k >= 0 && k < (int)pistas.size()) mus[k] = 1; }
        else for (size_t k = 0; k < pistas.size(); k++) mus[k] = (int)k != duck.voz;
    }
    std::vector<float> g;
    std::vector<std::vector<float>> gsc(pistas.size());
    for (size_t k = 0; k < pistas.size(); k++) {
        const Comp& cc = pistas[k].sc; if (!cc.on || !n) continue;
        Audio v; v.sr = sr; v.d.assign(n * 2, 0.f); bool hay = false;
        if (cc.fuentes.empty()) { v = pista_audio(pistas[k], n); hay = true; }
        else for (int s : cc.fuentes) if (s >= 0 && s < (int)pistas.size() && s != (int)k && !pistas[s].mute) { hay = true; Audio a = pista_audio(pistas[s], n); for (size_t i = 0; i < v.d.size(); i++) v.d[i] += a.d[i]; }
        if (hay) gsc[k] = comp_ganancia(v, cc);
    }
    std::vector<std::vector<std::vector<float>>> gsc_mas(pistas.size());   // ganancia de cada compresor adicional
    for (size_t k = 0; k < pistas.size(); k++) {
        const auto& cs = pistas[k].comps; if (cs.empty() || !n) continue;
        gsc_mas[k].resize(cs.size());
        for (size_t j = 0; j < cs.size(); j++) {
            const Comp& cc = cs[j]; if (!cc.on) continue;
            Audio v; v.sr = sr; v.d.assign(n * 2, 0.f); bool hay = false;
            if (cc.fuentes.empty()) { v = pista_audio(pistas[k], n); hay = true; }
            else for (int s : cc.fuentes) if (s >= 0 && s < (int)pistas.size() && s != (int)k && !pistas[s].mute) { hay = true; Audio a = pista_audio(pistas[s], n); for (size_t i = 0; i < v.d.size(); i++) v.d[i] += a.d[i]; }
            if (hay) gsc_mas[k][j] = comp_ganancia(v, cc);
        }
    }
    auto apsc = [&](size_t k, Audio& a) {
        if (!gsc[k].empty()) comp_aplicar(a, gsc[k], pistas[k].sc);
        for (size_t j = 0; j < pistas[k].comps.size(); j++) if (j < gsc_mas[k].size() && !gsc_mas[k][j].empty()) comp_aplicar(a, gsc_mas[k][j], pistas[k].comps[j]);
        const EspacioPista& e = pistas[k].esp;   // delay y luego reverb; la cola que pasa del final del proyecto se corta
        if (n && (e.delay_on || e.rev_on)) { if (e.delay_on) delay_aplicar(a, e.delay); if (e.rev_on) reverb_aplicar(a, e.rev); a.d.resize(n * 2); }
        if (n && pistas[k].rv_on && !pistas[k].rv.modulos.empty()) { rv_aplicar(a, pistas[k].rv, pistas[k].rv_ir.get()); a.d.resize(n * 2); }
    };
    if (usa_duck && n) {
        bool hay_v = false, hay_m = false; Audio v; v.sr = sr; v.d.assign(n * 2, 0.f);
        for (size_t k = 0; k < pistas.size(); k++) { if (mus[k]) hay_m = true; else if (!pistas[k].mute) { hay_v = true; Audio a = pista_audio(pistas[k], n); for (size_t i = 0; i < v.d.size(); i++) v.d[i] += a.d[i]; } }
        if (hay_v && hay_m) g = duck_ganancia(v, duck.red, duck.umbral, duck.ataque, duck.lib);
    }
    // Rutas: la salida de cada pista va a su destino (bus) o, si no tiene, a su carpeta (padre), o a la mezcla.
    // Las carpetas se anidan; un bucle de rutas se corta. Se procesa de lo más profundo a lo más cercano a la mezcla,
    // y cada pista (carpeta o bus) procesa sus clips más lo que le llega, con sus efectos y su volumen.
    size_t np = pistas.size(); std::vector<int> eff(np, -1), prof(np, 0);
    for (size_t k = 0; k < np; k++) {
        int d = pistas[k].destino >= 0 ? pistas[k].destino : pistas[k].padre;
        if (d < 0 || d >= (int)np || d == (int)k) continue;
        int x = d, pasos = 0; bool ciclo = false;
        while (x >= 0 && pasos++ <= (int)np) { int nx = pistas[x].destino >= 0 ? pistas[x].destino : pistas[x].padre; if (nx < 0 || nx >= (int)np) break; if (nx == (int)k) { ciclo = true; break; } x = nx; }
        if (!ciclo) eff[k] = d;
    }
    for (size_t k = 0; k < np; k++) { int x = (int)k, p = 0; while (eff[x] >= 0 && p <= (int)np) { x = eff[x]; p++; } prof[k] = p; }
    std::vector<int> orden(np); for (size_t k = 0; k < np; k++) orden[k] = (int)k;
    std::stable_sort(orden.begin(), orden.end(), [&](int x, int y) { return prof[x] > prof[y]; });
    std::vector<int> pos(np); for (size_t i = 0; i < np; i++) pos[orden[i]] = (int)i;
    auto cadena_alcanza = [&](int desde, int hasta) { int x = desde, p = 0; while (x >= 0 && p++ <= (int)np) { if (x == hasta) return true; x = pistas[x].destino >= 0 ? pistas[x].destino : pistas[x].padre; } return false; };
    auto ancestro = [&](size_t k, auto cond) { int x = eff[k], p = 0; while (x >= 0 && p++ <= (int)np) { if (cond(pistas[x])) return true; x = eff[x]; } return false; };
    std::vector<char> solo_desc(np, 0);   // tiene una pista con solo por debajo: debe dejar pasar el audio
    if (hay_solo) for (size_t k = 0; k < np; k++) if (pistas[k].solo) { int x = eff[k], p = 0; while (x >= 0 && p++ <= (int)np) { solo_desc[x] = 1; x = eff[x]; } }
    std::map<int, Audio> entrada;
    auto sumar = [&](int d, const Audio& a, float gn) { auto& e = entrada[d]; if (e.d.empty()) { e.sr = sr; e.d.assign(n * 2, 0.f); } for (size_t i = 0; i < a.d.size() && i < e.d.size(); i++) e.d[i] += a.d[i] * gn; };
    for (int k : orden) {
        const Pista& p = pistas[k];
        bool propio, pasa;
        if (hay_solo) { propio = p.solo || ancestro(k, [](const Pista& q) { return q.solo; }); pasa = propio || solo_desc[k]; }
        else { propio = !p.mute && !ancestro(k, [](const Pista& q) { return q.mute; }); pasa = propio; }
        if (!pasa) continue;
        auto it = entrada.find(k);
        Pista q; const Pista* pp = &p; if (!propio) { q = p; q.clips.clear(); pp = &q; }
        Audio a = pista_audio(*pp, n, it != entrada.end() ? &it->second : nullptr);
        if (!g.empty() && mus[k]) for (size_t i = 0; i < n; i++) { a.d[2 * i] *= g[i]; a.d[2 * i + 1] *= g[i]; }
        // envíos auxiliares: copia con su nivel a otra pista que se procese después (así no hay bucles)
        for (const Envio& e : p.envios) {
            int d = e.destino;
            if (!propio || d < 0 || d >= (int)np || d == k || pos[d] <= pos[k] || e.nivel_db <= -60.0 || pistas[d].destino >= 0 || !pistas[d].envios.empty() || cadena_alcanza(d, k)) continue;
            Audio s;
            if (e.pre) { Pista r = p; r.vol_db = 0; r.pan = 0; r.env_vol.clear(); r.env_pan.clear(); s = pista_audio(r, n); } else s = a;
            if (e.pre) { if (!g.empty() && mus[k]) for (size_t i = 0; i < n; i++) { s.d[2 * i] *= g[i]; s.d[2 * i + 1] *= g[i]; } apsc(k, s); }
            else { Audio t = a; apsc(k, t); s = t; }
            sumar(d, s, (float)std::pow(10.0, e.nivel_db / 20.0));
        }
        apsc(k, a);
        if (eff[k] >= 0) sumar(eff[k], a, 1.f); else for (size_t i = 0; i < a.d.size(); i++) m.d[i] += a.d[i];
    }
    if (maestro && n) limitador(m, limite_master);
    return m;
}

// ---------- analisis ----------
double sonoridad_lufs(const Audio& a) {   // aproximada: RMS ponderado con filtro K simple, puerta absoluta -70
    size_t blk = (size_t)a.sr * 400 / 1000, hop = blk / 4;
    if (a.frames() < blk) return -70.0;
    // filtro K: paso alto 38 Hz + estante de agudos +4 dB (biquads de BS.1770 recalculados por sr)
    auto biq = [&](std::vector<float>& x, double b0, double b1, double b2, double a1, double a2) {
        double z1 = 0, z2 = 0; for (auto& v : x) { double y = b0 * v + z1; z1 = b1 * v - a1 * y + z2; z2 = b2 * v - a2 * y; v = (float)y; } };
    std::vector<float> ch[2]; for (int c = 0; c < 2; c++) { ch[c].resize(a.frames()); for (size_t i = 0; i < a.frames(); i++) ch[c][i] = a.d[2 * i + c]; }
    double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    double K = std::tan(PI * f0 / a.sr), Vh = std::pow(10.0, G / 20), Vb = std::pow(Vh, 0.4996667741545416);
    double a0 = 1 + K / Q + K * K, sb0 = (Vh + Vb * K / Q + K * K) / a0, sb1 = 2 * (K * K - Vh) / a0, sb2 = (Vh - Vb * K / Q + K * K) / a0, sa1 = 2 * (K * K - 1) / a0, sa2 = (1 - K / Q + K * K) / a0;
    double f1 = 38.13547087602444, Q1 = 0.5003270373238773, K1 = std::tan(PI * f1 / a.sr), d = 1 + K1 / Q1 + K1 * K1;
    double ha1 = 2 * (K1 * K1 - 1) / d, ha2 = (1 - K1 / Q1 + K1 * K1) / d;
    for (int c = 0; c < 2; c++) { biq(ch[c], sb0, sb1, sb2, sa1, sa2); biq(ch[c], 1, -2, 1, ha1, ha2); }
    std::vector<double> e;
    for (size_t s = 0; s + blk <= a.frames(); s += hop) { double z = 0; for (int c = 0; c < 2; c++) { double q = 0; for (size_t i = s; i < s + blk; i++) q += (double)ch[c][i] * ch[c][i]; z += q / blk; } e.push_back(z); }
    auto lk = [](double z) { return -0.691 + 10 * std::log10(std::max(z, 1e-20)); };
    double sum = 0; size_t n = 0; for (double z : e) if (lk(z) > -70) { sum += z; n++; }
    if (!n) return -70.0;
    double rel = lk(sum / n) - 10, s2 = 0; size_t n2 = 0; for (double z : e) if (lk(z) > -70 && lk(z) > rel) { s2 += z; n2++; }
    return n2 ? lk(s2 / n2) : -70.0;
}

Analisis analizar(const Audio& a) {
    Analisis r{-120, -120, -70, 0, 0, 0};
    if (a.d.empty()) return r;
    double pk = 0, q = 0, dc = 0; size_t sil = 0, N = a.d.size(); int64_t rec = 0;
    for (size_t i = 0; i < N; i++) { double v = a.d[i], m = std::fabs(v); pk = std::max(pk, m); q += v * v; dc += v; if (m >= 0.9999) rec++; if (m < std::pow(10.0, -50.0 / 20)) sil++; }
    r.pico_db = pk > 0 ? 20 * std::log10(pk) : -120; r.rms_db = q > 0 ? 10 * std::log10(q / N) : -120;
    r.dc = dc / N; r.recortes = rec; r.silencio_pct = 100.0 * sil / N; r.lufs = sonoridad_lufs(a);
    return r;
}

Analisis analizar_rango(const Audio& a, int64_t desde, int64_t hasta) {
    desde = std::max<int64_t>(0, desde); hasta = std::min<int64_t>((int64_t)a.frames(), hasta);
    if (hasta <= desde) return Analisis{-96, -96, -70, 0, 100, 0};
    Audio t = a; t.d.assign(a.d.begin() + desde * 2, a.d.begin() + hasta * 2);
    return analizar(t);
}
Niveles medidores(const Proyecto& pr, int64_t desde, int64_t hasta) {
    Niveles n; n.maestro = analizar_rango(pr.mezcla(false), desde, hasta);
    for (size_t k = 0; k < pr.pistas.size(); k++) {
        Pista p = pr.pistas[k]; p.mute = false; p.solo = false;   // el medidor muestra la pista aunque esté en mute
        n.pistas.push_back(analizar_rango(pr.pista_audio(p, (size_t)std::max<int64_t>(0, hasta)), desde, hasta));
    }
    return n;
}

// ---------- informe de frecuencias y zumbido ----------
static void fft_rec(std::vector<std::complex<double>>& a) {
    size_t n = a.size();
    if (n <= 1) return;
    for (size_t i = 1, j = 0; i < n; i++) {   // bit reversal
        size_t b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j ^= b;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double ang = -2 * PI / len;
        std::complex<double> wn(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1, 0);
            for (size_t j = 0; j < len / 2; j++) {
                auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wn;
            }
        }
    }
}

static std::vector<double> espectro_prom(const Audio& a, int& n_fft) {
    size_t total = a.frames();
    n_fft = 16384;
    if (total < 1024) total = 1024;
    while ((size_t)n_fft > total) n_fft >>= 1;
    std::vector<double> mag(n_fft / 2 + 1, 0.0), ventana(n_fft);
    for (int i = 0; i < n_fft; i++) ventana[i] = 0.5 - 0.5 * std::cos(2 * PI * i / (n_fft - 1));   // Hann como numpy
    int paso = n_fft / 2, n_vent = 0;
    for (size_t ini = 0; ini + n_fft <= a.frames(); ini += paso) {
        std::vector<std::complex<double>> b(n_fft);
        for (int i = 0; i < n_fft; i++) b[i] = ((double)a.d[(ini + i) * 2] + (double)a.d[(ini + i) * 2 + 1]) * 0.5 * ventana[i];
        fft_rec(b);
        for (int i = 0; i <= n_fft / 2; i++) mag[i] += std::abs(b[i]);
        n_vent++;
    }
    if (n_vent == 0) {   // audio más corto que una ventana: una sola con ceros
        std::vector<std::complex<double>> b(n_fft, {0, 0});
        for (size_t i = 0; i < a.frames(); i++) b[i] = ((double)a.d[i * 2] + (double)a.d[i * 2 + 1]) * 0.5 * ventana[i];
        fft_rec(b);
        for (int i = 0; i <= n_fft / 2; i++) mag[i] += std::abs(b[i]);
        n_vent = 1;
    }
    for (auto& m : mag) m /= n_vent;
    return mag;
}

InformeFrec informe_frecuencias(const Audio& a) {
    InformeFrec r;
    if (a.d.empty()) return r;
    int n_fft; auto mag = espectro_prom(a, n_fft);
    double bin_hz = (double)a.sr / n_fft;
    static const struct { const char* n; double lo, hi; } BD[] = {
        {"graves profundos, 20 a 60", 20, 60}, {"graves, 60 a 250", 60, 250}, {"medios, 250 a 2.000", 250, 2000},
        {"presencia, 2.000 a 6.000", 2000, 6000}, {"agudos, 6.000 a 20.000", 6000, 20000}};
    double emax = 1e-20;
    std::vector<double> e(5, 1e-20);
    for (int b = 0; b < 5; b++) {
        size_t i0 = (size_t)(BD[b].lo / bin_hz), i1 = std::min((size_t)(BD[b].hi / bin_hz), mag.size());
        for (size_t i = i0; i < i1; i++) e[b] += mag[i] * mag[i];
        emax = std::max(emax, e[b]);
    }
    int fuerte = 0;
    for (int b = 0; b < 5; b++) { r.bandas.push_back({BD[b].n, 10 * std::log10(e[b] / emax)}); if (e[b] == emax) fuerte = b; }
    r.fuerte = BD[fuerte].n;
    double suelo = *std::max_element(mag.begin(), mag.end()) * 1e-2;   // picos a menos de 40 dB del máximo no valen
    std::vector<std::pair<double, double>> picos;
    for (size_t i = 3; i + 3 < mag.size(); i++) {
        std::vector<double> v = {mag[i - 3], mag[i - 2], mag[i - 1], mag[i + 1], mag[i + 2], mag[i + 3]};
        std::nth_element(v.begin(), v.begin() + 3, v.end()); double med = v[3] + 1e-12;
        if (mag[i] > suelo && mag[i] > mag[i - 1] && mag[i] >= mag[i + 1] && mag[i] > med * 3.1622776601683795)
            picos.push_back({i * bin_hz, mag[i]});
    }
    std::sort(picos.begin(), picos.end(), [](const std::pair<double, double>& a, const std::pair<double, double>& b) { return a.second > b.second; });
    for (size_t i = 0; i < picos.size() && i < 3; i++) r.picos.push_back(picos[i].first);
    // zumbido: 60 o 50 Hz con armónicos, prominencia > 8 dB y nivel audible (> -45 dBFS)
    double mejor_prom = 0;
    for (double f0 : {60.0, 50.0}) {
        std::vector<double> prom, cuales;
        for (int k = 1; k <= 5; k++) {
            double fc = f0 * k;
            if (fc >= a.sr / 2 - 20) break;
            size_t p0 = (size_t)std::max(0.0, (fc - 2) / bin_hz), p1 = std::min(mag.size() - 1, (size_t)((fc + 2) / bin_hz));
            double pico = 0; for (size_t i = p0; i <= p1; i++) pico = std::max(pico, mag[i]);
            std::vector<double> v;
            for (double d = -15; d <= -6; d++) { size_t i = (size_t)((fc + d) / bin_hz); if (i < mag.size()) v.push_back(mag[i]); }
            for (double d = 6; d <= 15; d++) { size_t i = (size_t)((fc + d) / bin_hz); if (i < mag.size()) v.push_back(mag[i]); }
            if (v.empty()) continue;
            std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); double med = v[v.size() / 2] + 1e-12;
            double p = 20 * std::log10(pico / med);
            prom.push_back(p);
            double dbfs = 20 * std::log10(pico * 8.0 / n_fft + 1e-12);
            if (p > 8.0 && dbfs > -45.0) cuales.push_back(fc);
        }
        if (prom.size() >= 2 && (prom[0] > 8.0 || (prom[0] > 5.0 && prom[1] > 8.0)) && !cuales.empty() && cuales[0] == f0 && prom[0] > mejor_prom) {
            mejor_prom = prom[0]; r.zumbido_f0 = f0; r.zumbido_prom = prom[0]; r.zumbido_armonicos = cuales;
        }
    }
    return r;
}
}  // namespace ol
