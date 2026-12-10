// Efectos: mismos algoritmos y constantes que engine.py (filtros biquad, ecualizador, compresor, limitador de pico real, autoduck).
#include "core.h"
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>

namespace ol {
static const double PI = 3.14159265358979323846;

void biquad(const char* t, double f0, int sr, double gdb, double q, double b[3], double a[3]) {
    double A = std::pow(10.0, gdb / 40), w = 2 * PI * f0 / sr, cw = std::cos(w), sw = std::sin(w), al = sw / (2 * q), s = 2 * std::sqrt(A) * al;
    std::string k = t;
    if (k == "hp") { b[0] = (1 + cw) / 2; b[1] = -(1 + cw); b[2] = b[0]; a[0] = 1 + al; a[1] = -2 * cw; a[2] = 1 - al; }
    else if (k == "lp") { b[0] = (1 - cw) / 2; b[1] = 1 - cw; b[2] = b[0]; a[0] = 1 + al; a[1] = -2 * cw; a[2] = 1 - al; }
    else if (k == "notch") { b[0] = 1; b[1] = -2 * cw; b[2] = 1; a[0] = 1 + al; a[1] = -2 * cw; a[2] = 1 - al; }
    else if (k == "peak") { b[0] = 1 + al * A; b[1] = -2 * cw; b[2] = 1 - al * A; a[0] = 1 + al / A; a[1] = -2 * cw; a[2] = 1 - al / A; }
    else if (k == "lowshelf") {
        b[0] = A * ((A + 1) - (A - 1) * cw + s); b[1] = 2 * A * ((A - 1) - (A + 1) * cw); b[2] = A * ((A + 1) - (A - 1) * cw - s);
        a[0] = (A + 1) + (A - 1) * cw + s; a[1] = -2 * ((A - 1) + (A + 1) * cw); a[2] = (A + 1) + (A - 1) * cw - s;
    } else {  // highshelf
        b[0] = A * ((A + 1) + (A - 1) * cw + s); b[1] = -2 * A * ((A - 1) + (A + 1) * cw); b[2] = A * ((A + 1) + (A - 1) * cw - s);
        a[0] = (A + 1) - (A - 1) * cw + s; a[1] = 2 * ((A - 1) - (A + 1) * cw); a[2] = (A + 1) - (A - 1) * cw - s;
    }
    for (int i = 0; i < 3; i++) { b[i] /= a[0]; } a[1] /= a[0]; a[2] /= a[0]; a[0] = 1;
}

void filtro(Audio& x, const char* tipo, double f0, double gdb, double q) {
    double b[3], a[3]; biquad(tipo, f0, x.sr, gdb, q, b, a);
    for (int c = 0; c < 2; c++) {
        double z1 = 0, z2 = 0;
        for (size_t i = 0; i < x.frames(); i++) { double v = x.d[2 * i + c], y = b[0] * v + z1; z1 = b[1] * v - a[1] * y + z2; z2 = b[2] * v - a[2] * y; x.d[2 * i + c] = (float)y; }
    }
}

void ecualizar(Audio& x, double g, double m, double a) {
    if (g != 0) filtro(x, "lowshelf", 120, g);
    if (m != 0) filtro(x, "peak", 2000, m, 0.8);
    if (a != 0) filtro(x, "highshelf", 6000, a);
}

static std::vector<float> suavizar(const std::vector<float>& e, int sr, double ms) {
    double c = std::exp(-1.0 / std::max(1.0, sr * ms / 1000.0)), y = 0; std::vector<float> o(e.size());
    for (size_t i = 0; i < e.size(); i++) { y = (1 - c) * e[i] + c * y; o[i] = (float)y; }
    return o;
}

void compresor(Audio& x, double umbral, double razon, double ataque, double lib, double makeup, double rodilla, double rms_ms) {
    size_t n = x.frames(); if (!n) return; int sr = x.sr;
    std::vector<float> p(n); for (size_t i = 0; i < n; i++) p[i] = (float)(((double)x.d[2 * i] * x.d[2 * i] + (double)x.d[2 * i + 1] * x.d[2 * i + 1]) / 2);
    auto ps = suavizar(p, sr, rms_ms);
    double k = 1.0 - 1.0 / std::max(1.0, razon), w = std::max(0.0, rodilla);
    std::vector<double> red(n);
    for (size_t i = 0; i < n; i++) {
        double nivel = 10.0 * std::log10(std::max((double)ps[i], 1e-10)), s = nivel - umbral;
        red[i] = w > 0 ? (s <= -w / 2 ? 0.0 : s >= w / 2 ? s * k : k * (s + w / 2) * (s + w / 2) / (2 * w)) : std::max(s, 0.0) * k;
    }
    const size_t B = 32, nb = (n + B - 1) / B;
    double ca = std::exp(-(double)B / std::max(1.0, sr * ataque / 1000.0)), cr = std::exp(-(double)B / std::max(1.0, sr * lib / 1000.0)), g = 0;
    std::vector<double> sal(nb);
    for (size_t i = 0; i < nb; i++) { double r = -1e300; for (size_t j = i * B; j < std::min(n, (i + 1) * B); j++) r = std::max(r, red[j]); if (i * B + B > n) { /* edge: el relleno repite el ultimo valor */ } double c = r > g ? ca : cr; g = c * g + (1 - c) * r; sal[i] = g; }
    for (size_t i = 0; i < n; i++) {
        double gdb;
        if (nb <= 1) gdb = sal[0];
        else { double pos = ((double)i - B / 2.0) / B; if (pos <= 0) gdb = sal[0]; else if (pos >= nb - 1) gdb = sal[nb - 1]; else { size_t j = (size_t)pos; double f = pos - j; gdb = sal[j] + (sal[j + 1] - sal[j]) * f; } }
        float gan = (float)std::pow(10.0, (makeup - gdb) / 20.0); x.d[2 * i] *= gan; x.d[2 * i + 1] *= gan;
    }
}

static std::vector<float> pico_real(const Audio& x) {
    size_t n = x.frames(); std::vector<float> pico(n);
    for (size_t i = 0; i < n; i++) pico[i] = std::max(std::fabs(x.d[2 * i]), std::fabs(x.d[2 * i + 1]));
    if (n < 4) return pico;
    for (int ph = 1; ph <= 3; ph++) {
        double h[33];
        for (int j = -16; j <= 16; j++) { double u = ph / 4.0 + j, sc = std::sin(PI * u) / (PI * u); h[j + 16] = sc * (0.5 + 0.5 * std::cos(PI * j / 17.0)); }
        for (int c = 0; c < 2; c++)
            for (size_t i = 0; i < n; i++) {
                double y = 0;
                for (int j = -16; j <= 16; j++) { long k = (long)i - j; if (k >= 0 && k < (long)n) y += h[j + 16] * x.d[2 * k + c]; }
                pico[i] = std::max(pico[i], (float)std::fabs(y));
            }
    }
    return pico;
}

void limitador(Audio& x, double techo_db, double ant_ms) {
    size_t n = x.frames(); if (!n) return;
    double techo = std::pow(10.0, techo_db / 20); auto pk = pico_real(x);
    std::vector<double> req(n); for (size_t i = 0; i < n; i++) req[i] = std::min(1.0, techo / std::max((double)pk[i], 1e-9));
    long N = std::max(1L, (long)(x.sr * ant_ms / 1000));
    // minimo deslizante centrado de ancho 2N+1 con bordes repetidos (igual que maximum_filter1d(-req))
    std::vector<double> m(n); std::deque<long> dq; long W = 2 * N + 1;
    auto val = [&](long i) { return req[std::min<long>(std::max<long>(i, 0), (long)n - 1)]; };
    for (long i = -N; i < (long)n + N; i++) {
        while (!dq.empty() && val(dq.back()) >= val(i)) dq.pop_back(); dq.push_back(i);
        long c = i - N; if (c >= 0 && c < (long)n) { while (dq.front() < c - N) dq.pop_front(); m[c] = val(dq.front()); }
    }
    (void)W;
    std::vector<double> cs(n + 2 * N + 1, 0.0);
    for (long i = 0; i < (long)n + 2 * N; i++) { long k = std::min<long>(std::max<long>(i - N, 0), (long)n - 1); cs[i + 1] = cs[i] + m[k]; }
    for (size_t i = 0; i < n; i++) { float g = (float)std::min(1.0, (cs[i + 2 * N + 1] - cs[i]) / (2 * N + 1)); x.d[2 * i] *= g; x.d[2 * i + 1] *= g; }
}

void mproces(Audio& x, const std::string& preset) {
    static const std::map<std::string, std::vector<double>> P = {
        {"Voz de radio", {80.0, 2.0, 2.0, 3.0, -22.0, 3.5, 5.0, -1.0}}, {"Voz suave", {70.0, 1.0, 1.0, 1.5, -20.0, 2.0, 3.0, -1.0}},
        {"Voz fuerte (más compresión)", {90.0, 3.0, 3.0, 4.0, -26.0, 5.0, 8.0, -0.5}}, {"Música de radio", {30.0, 1.5, 0.0, 2.0, -18.0, 2.5, 3.0, -0.5}}};
    auto it = P.find(preset); if (it == P.end()) return; auto& p = it->second;
    filtro(x, "hp", p[0]); ecualizar(x, p[1], p[2], p[3]); compresor(x, p[4], p[5], 8.0, 150.0, p[6]); limitador(x, p[7]);
}

const std::vector<std::string>& mp_presets() {
    static const std::vector<std::string> n = {"Voz de radio", "Voz suave", "Voz fuerte (más compresión)", "Música de radio", "Maestro de voz"};
    return n;
}
MProces mp_preset(const std::string& nombre) {
    MProces p;   // mismos valores que los preajustes de siempre: filtro, ecualizador, compresor y limitador
    if (nombre == "Voz de radio") { p.hp_hz = 80; p.graves = 2; p.medios = 2; p.agudos = 3; p.umbral = -22; p.razon = 3.5; p.makeup = 5; p.techo = -1; }
    else if (nombre == "Voz suave") { p.hp_hz = 70; p.graves = 1; p.medios = 1; p.agudos = 1.5; p.umbral = -20; p.razon = 2; p.makeup = 3; p.techo = -1; }
    else if (nombre == "Voz fuerte (más compresión)") { p.hp_hz = 90; p.graves = 3; p.medios = 3; p.agudos = 4; p.umbral = -26; p.razon = 5; p.makeup = 8; p.techo = -0.5; }
    else if (nombre == "Música de radio") { p.hp_hz = 30; p.graves = 1.5; p.medios = 0; p.agudos = 2; p.umbral = -18; p.razon = 2.5; p.makeup = 3; p.techo = -0.5; }
        if (nombre == "Maestro de voz") { p.hp_hz = 90; p.graves = 2; p.medios = 3; p.agudos = 2; p.umbral = -24; p.razon = 4; p.makeup = 6; p.techo = -1; }
    return p;
}
void mproces_aplicar(Audio& x, const MProces& p) {
    if (p.hp_hz > 20) filtro(x, "hp", p.hp_hz);
    if (p.graves != 0 || p.medios != 0 || p.agudos != 0) ecualizar(x, p.graves, p.medios, p.agudos);
    compresor(x, p.umbral, p.razon, 8.0, 150.0, p.makeup);
    if (p.techo > -60) limitador(x, p.techo);
}

const std::vector<std::string>& presets_voz() {
    static const std::vector<std::string> n = {"Voz de radio", "Voz suave", "Voz fuerte", "Voz de locutor con aire", "Voz telefónica", "Voz para publicidad"};
    return n;
}
void aplicar_preset_voz(Pista& p, int n) {
    p.mp = MProces(); p.mp.on = true; p.rv_on = false; p.mb_on = false; p.mb = MB();
    if (n == 0) { p.mp.hp_hz = 80; p.mp.graves = 2; p.mp.medios = 2; p.mp.agudos = 3; p.mp.umbral = -22; p.mp.razon = 3.5; p.mp.makeup = 5; p.mp.techo = -1; }
    else if (n == 1) { p.mp.hp_hz = 70; p.mp.graves = 1; p.mp.medios = 1; p.mp.agudos = 1.5; p.mp.umbral = -20; p.mp.razon = 2; p.mp.makeup = 3; p.mp.techo = -1; }
    else if (n == 2) { p.mp.hp_hz = 90; p.mp.graves = 3; p.mp.medios = 3; p.mp.agudos = 4; p.mp.umbral = -26; p.mp.razon = 5; p.mp.makeup = 8; p.mp.techo = -0.5; }
    else if (n == 3) { p.mp.hp_hz = 100; p.mp.graves = 1; p.mp.medios = 3; p.mp.agudos = 4; p.mp.umbral = -24; p.mp.razon = 4; p.mp.makeup = 6; p.mp.techo = -1;
        p.rv = rv_preset("Plate"); p.rv.wet_db = -18; p.rv_on = true; }
    else if (n == 4) { p.mp.hp_hz = 300; p.mp.graves = -6; p.mp.medios = -2; p.mp.agudos = 6; p.mp.umbral = -20; p.mp.razon = 3; p.mp.makeup = 4; p.mp.techo = -1; }
    else if (n == 5) { p.mp.hp_hz = 90; p.mp.graves = 2; p.mp.medios = 3; p.mp.agudos = 5; p.mp.umbral = -28; p.mp.razon = 6; p.mp.makeup = 9; p.mp.techo = -0.5;
        p.mb = mb_preset("Voz de radio multibanda"); p.mb_on = true; }
}

// Cambia la duración sin cambiar el tono (WSOLA): ventanas que se solapan buscando la parte que mejor empalma.
Audio tono_prueba(int sr, double segundos, double hz, double nivel_db) {
    Audio a; a.sr = sr > 0 ? sr : 44100;
    int64_t n = (int64_t)(segundos * a.sr);
    if (n <= 0 || hz <= 0) return a;
    double amp = std::pow(10.0, nivel_db / 20.0);
    a.d.assign(n * 2, 0.f);
    for (int64_t i = 0; i < n; i++) {
        float v = (float)(amp * std::sin(2.0 * 3.14159265358979323846 * hz * i / a.sr));
        a.d[2 * i] = a.d[2 * i + 1] = v;
    }
    return a;
}
void saturacion(Audio& x, double cantidad_db, double mezcla) {
    double g = std::pow(10.0, std::min(24.0, std::max(0.0, cantidad_db)) / 20.0);
    double m = std::min(1.0, std::max(0.0, mezcla));
    if (m <= 0.0) return;
    double pico_in = 0; for (float f : x.d) pico_in = std::max(pico_in, (double)std::fabs(f));
    if (pico_in < 1e-9) return;
    double norm = pico_in / std::tanh(g * pico_in);                       // el pico entra y sale con el mismo nivel
    for (size_t i = 0; i < x.d.size(); i++) {
        double v = x.d[i];
        double sat = std::tanh(v * g) * norm;
        x.d[i] = (float)((1.0 - m) * v + m * sat);
    }
}
void coro(Audio& x, double profundidad_ms, double velocidad_hz, double mezcla) {
    size_t n = x.frames();
    double m = std::min(1.0, std::max(0.0, mezcla));
    if (n < 64 || m <= 0.0) return;
    double base = std::max(1.0, 12.0 * x.sr / 1000.0);                    // 12 ms de retardo base
    double prof = std::max(0.0, profundidad_ms) * x.sr / 1000.0;
    double vel = std::max(0.01, velocidad_hz);
    Audio orig = x;
    for (size_t i = 0; i < n; i++) {
        for (int c = 0; c < 2; c++) {
            double fase = 2.0 * 3.14159265358979323846 * vel * (double)i / x.sr + (c ? 3.14159265358979323846 : 0.0);
            double d = base + prof * (0.5 + 0.5 * std::sin(fase));
            double pos = (double)i - d;
            if (pos < 0) continue;
            size_t i0 = (size_t)pos; double fr = pos - (double)i0;
            double a = orig.d[2 * i0 + c], b = (i0 + 1 < n) ? orig.d[2 * (i0 + 1) + c] : a;
            double v = a + (b - a) * fr;
            x.d[2 * i + c] = (float)((1.0 - m) * orig.d[2 * i + c] + m * 0.7 * (orig.d[2 * i + c] + v));
        }
    }
}
void exciter(Audio& x, double cantidad_db) {
    double m = std::pow(10.0, std::min(24.0, std::max(0.0, cantidad_db)) / 20.0);
    if (m <= 1.0) return;
    Audio agudos = x;
    filtro(agudos, "hp", 3000, 0, 0.707);
    for (size_t i = 0; i < agudos.d.size(); i++) {
        double v = agudos.d[i];
        agudos.d[i] = (float)(std::tanh(v * 6.0) * 0.5);                  // armónicos nuevos, sin subir el nivel seco
    }
    for (size_t i = 0; i < x.d.size(); i++) x.d[i] = (float)(x.d[i] + (m - 1.0) * agudos.d[i]);
}
void convertir_mono(Audio& x) {
    for (size_t i = 0; i + 1 < x.d.size(); i += 2) { float v = 0.5f * (x.d[i] + x.d[i + 1]); x.d[i] = x.d[i + 1] = v; }
}
Audio wipe_generar(int sr, double segundos, double desde_hz, double hasta_hz) {
    Audio a; a.sr = sr > 0 ? sr : 44100;
    int64_t n = (int64_t)(segundos * a.sr);
    if (n <= 0) return a;
    a.d.assign(n * 2, 0.f);
    double y1 = 0, y2 = 0;
    uint32_t semilla = 22222;
    for (int64_t i = 0; i < n; i++) {
        double t = (double)i / (double)n;
        double hz = desde_hz + (hasta_hz - desde_hz) * t;                       // el barrido, de una frecuencia a la otra
        semilla = semilla * 1664525u + 1013904223u;                             // ruido con semilla fija: siempre igual
        double r = (double)(semilla >> 9) / 4194304.0 - 1.0;
        double corte = std::min(0.5, 2.0 * 3.14159265358979323846 * hz / a.sr);  // paso bajo que sigue al barrido
        y1 += corte * (r - y1);
        y2 += corte * (y1 - y2);
        double env = std::sin(3.14159265358979323846 * t);                      // entra y sale suave
        float v = (float)(0.5 * env * env * y2 * 3.0);
        a.d[2 * i] = a.d[2 * i + 1] = v;
    }
    double pico = 0; for (float f : a.d) pico = std::max(pico, (double)std::fabs(f));
    if (pico > 1e-9) { double g = 0.7 / pico; for (auto& f : a.d) f = (float)(f * g); }   // siempre al mismo nivel, sin saturar
    return a;
}
Audio estirar_tiempo(const Audio& x, double factor) {
    if (x.frames() == 0 || factor <= 0) return x;
    if (std::fabs(factor - 1.0) < 1e-4) return x;
    const int64_t W = 2048, Hs = W / 2, S = 512;      // ventana, salto de salida y búsqueda
    int64_t n_in = (int64_t)x.frames();
    int64_t n_out = (int64_t)std::llround(n_in * factor);
    Audio y; y.sr = x.sr; y.d.assign((size_t)n_out * 2, 0.f);
    std::vector<float> hann((size_t)W);
    for (int64_t i = 0; i < W; i++) hann[(size_t)i] = (float)(0.5 - 0.5 * std::cos(2 * M_PI * i / (W - 1)));
    std::vector<double> prev_tail((size_t)Hs, 0.0);   // lo último que quedó escrito, para empalmar
    bool hay_prev = false;
    for (int64_t k = 0; ; k++) {
        int64_t salida = k * Hs;
        if (salida >= n_out) break;
        int64_t ideal = (int64_t)std::llround((double)salida / factor);
        int64_t mejor = std::max<int64_t>(0, std::min<int64_t>(ideal, n_in - 1));
        if (hay_prev) {
            double mejor_corr = -1e30; int64_t elegido = mejor;
            for (int64_t off = -S; off <= S; off += 16) {
                int64_t p = ideal + off;
                if (p < 0 || p + Hs > n_in) continue;
                double corr = 0;
                for (int64_t i = 0; i < Hs; i += 4) corr += prev_tail[(size_t)i] * (double)x.d[2 * (p + i)];
                if (corr > mejor_corr) { mejor_corr = corr; elegido = p; }
            }
            mejor = elegido;
        }
        for (int64_t i = 0; i < W; i++) {
            int64_t pi = mejor + i, po = salida + i;
            if (pi >= n_in || po >= n_out) break;
            for (int c = 0; c < 2; c++) y.d[2 * po + c] += (float)(x.d[2 * pi + c] * hann[(size_t)i]);
        }
        for (int64_t i = 0; i < Hs; i++) {
            int64_t pi = mejor + Hs + i;
            prev_tail[(size_t)i] = (pi < n_in) ? (double)x.d[2 * pi] * hann[(size_t)(Hs + i)] : 0.0;
        }
        hay_prev = true;
    }
    // se recorta la cola para que la duración sea la pedida
    if ((int64_t)y.frames() > n_out) y.d.resize((size_t)n_out * 2);
    return y;
}

// Puerta de ruido y expansor: lo que está por debajo del umbral baja la reducción pedida.
// El detector promedia unos milisegundos, mira un poco para adelante y sostiene la puerta abierta un tiempo,
// para no cortar en cada cruce por cero ni en el arranque de una palabra.
void puerta_ruido(Audio& x, double umbral_db, double reduccion_db, double ataque_ms, double lib_ms) {
    size_t n = x.frames(); if (!n) return;
    double u = std::pow(10.0, umbral_db / 20.0);
    double red = std::pow(10.0, -std::fabs(reduccion_db) / 20.0);
    double ca = std::exp(-1.0 / (0.001 * std::max(0.1, ataque_ms) * x.sr));
    double cl = std::exp(-1.0 / (0.001 * std::max(0.1, lib_ms) * x.sr));
    double suav = std::exp(-1.0 / (0.005 * x.sr));          // promedio de unos 5 milisegundos
    std::vector<double> env(n);
    for (size_t i = 0; i < n; i++) {                        // de adelante para atrás
        double m = std::max(std::fabs((double)x.d[2 * i]), std::fabs((double)x.d[2 * i + 1]));
        env[i] = (i == 0) ? m : m + (env[i - 1] - m) * suav;
    }
    for (size_t i = n - 1; i-- > 0;) env[i] = std::max(env[i], env[i + 1] * suav);   // y de atrás para adelante
    int64_t sostener = (int64_t)(0.050 * x.sr), hold = 0;   // 50 milisegundos de sostén
    double g = 1.0;
    for (size_t i = 0; i < n; i++) {
        bool abierta = env[i] > u;
        if (abierta) hold = sostener; else if (hold > 0) hold--;
        double objetivo = (abierta || hold > 0) ? 1.0 : red;
        double k = objetivo < g ? ca : cl;      // baja rápido, sube despacio
        g = objetivo + (g - objetivo) * k;
        x.d[2 * i] *= (float)g; x.d[2 * i + 1] *= (float)g;
    }
}
std::vector<float> duck_ganancia(const Audio& v, double red, double umbral_db, double ataque, double lib) {
    size_t n = v.frames(); std::vector<float> rect(n); for (size_t i = 0; i < n; i++) rect[i] = std::max(std::fabs(v.d[2 * i]), std::fabs(v.d[2 * i + 1]));
    auto corto = suavizar(rect, v.sr, 20.0); float pico = 0; for (float f : corto) pico = std::max(pico, f);
    double um = std::max(std::pow(10.0, -55.0 / 20.0), std::min(std::pow(10.0, umbral_db / 20.0), (double)pico * 0.1));
    std::vector<float> act(n); for (size_t i = 0; i < n; i++) act[i] = corto[i] > um ? 1.f : 0.f;
    auto sa = suavizar(act, v.sr, ataque), sr2 = suavizar(act, v.sr, lib); double fl = std::pow(10.0, red / 20.0); std::vector<float> g(n);
    for (size_t i = 0; i < n; i++) g[i] = (float)(1.0 - std::max(sa[i], sr2[i]) * (1.0 - fl));
    return g;
}

// ---------- compresor con sidechain (parametros como ReaComp) ----------
const std::vector<ParamComp>& comp_params() {
    static const std::vector<ParamComp> P = {
        {"umbral", "Umbral", "decibelios", -60, 0, 0.5, -24},
        {"razon", "Razón", "a 1", 1, 100, 0.5, 4},
        {"ataque", "Ataque", "milisegundos", 0, 500, 1, 3},
        {"lib", "Liberación", "milisegundos", 1, 5000, 5, 100},
        {"rodilla", "Rodilla", "decibelios", 0, 24, 0.5, 0},
        {"rms", "Tamaño RMS, cero es pico", "milisegundos", 0, 500, 1, 0},
        {"previo", "Previo, anticipación", "milisegundos", 0, 250, 1, 0},
        {"hp", "Filtro del sidechain, graves cortados desde", "hertz", 20, 1000, 10, 20},
        {"lp", "Filtro del sidechain, agudos cortados desde", "hertz", 1000, 20000, 100, 20000},
        {"mezcla", "Mezcla húmeda", "por ciento", 0, 100, 1, 100},
        {"seca", "Mezcla seca", "por ciento", 0, 100, 1, 0},
        {"salida", "Ganancia de salida", "decibelios", -24, 24, 0.5, 0},
        {"tope", "Bajada máxima", "decibelios", 1, 60, 1, 60},
        {"auto", "Ganancia automática, 0 apagada y 1 encendida", "", 0, 1, 1, 0}};
    return P;
}
double comp_get(const Comp& c, int i) {
    switch (i) { case 0: return c.umbral; case 1: return c.razon; case 2: return c.ataque; case 3: return c.lib; case 4: return c.rodilla; case 5: return c.rms; case 6: return c.previo;
    case 7: return c.hp; case 8: return c.lp; case 9: return c.mezcla; case 10: return c.seca; case 11: return c.salida; case 12: return c.tope; case 13: return c.auto_gan ? 1 : 0; }
    return 0;
}
void comp_set(Comp& c, int i, double v) {
    auto& p = comp_params(); if (i < 0 || i >= (int)p.size()) return;
    v = std::min(p[i].max, std::max(p[i].min, v)); v = std::round(v / p[i].paso) * p[i].paso; v = std::min(p[i].max, std::max(p[i].min, v));
    switch (i) { case 0: c.umbral = v; break; case 1: c.razon = v; break; case 2: c.ataque = v; break; case 3: c.lib = v; break; case 4: c.rodilla = v; break; case 5: c.rms = v; break; case 6: c.previo = v; break;
    case 7: c.hp = v; break; case 8: c.lp = v; break; case 9: c.mezcla = v; break; case 10: c.seca = v; break; case 11: c.salida = v; break; case 12: c.tope = v; break; case 13: c.auto_gan = v >= 0.5; break; }
}
std::string comp_decir_valor(int i, double v) {
    auto& p = comp_params(); char b[160];
    if (i == 13) return v >= 0.5 ? "encendida" : "apagada";
    if (i == 1 && v >= 100) return "infinita";
    if (i == 5 && v == 0) return "pico";
    if (i == 12 && v >= 60) return "sin tope";
    std::string num; snprintf(b, sizeof b, std::fabs(v - std::round(v)) < 1e-9 ? "%.0f" : "%.1f", std::fabs(v)); num = b;
    for (auto& ch : num) if (ch == '.') ch = ',';
    return std::string(v < 0 ? "menos " : "") + num + " " + p[i].unidad;
}
std::string comp_decir(const Comp& c, int i) { return std::string(comp_params()[i].nombre) + ", " + comp_decir_valor(i, comp_get(c, i)); }

std::vector<float> comp_ganancia(const Audio& det, const Comp& c) {
    size_t n = det.frames(); std::vector<float> g(n, 1.f); if (!n) return g;
    Audio d = det;
    if (c.hp > 20.5) filtro(d, "hp", c.hp);
    if (c.lp < 19999) filtro(d, "lp", c.lp);
    std::vector<float> p(n);
    if (c.rms > 0) { for (size_t i = 0; i < n; i++) p[i] = (float)(((double)d.d[2 * i] * d.d[2 * i] + (double)d.d[2 * i + 1] * d.d[2 * i + 1]) / 2); p = suavizar(p, det.sr, c.rms); }
    else for (size_t i = 0; i < n; i++) { double a = std::max(std::fabs(d.d[2 * i]), std::fabs(d.d[2 * i + 1])); p[i] = (float)(a * a); }
    double k = 1.0 - 1.0 / std::max(1.0, c.razon), w = std::max(0.0, c.rodilla), tope = std::max(1.0, c.tope);
    double ca = std::exp(-1.0 / std::max(1.0, det.sr * c.ataque / 1000.0)), cr = std::exp(-1.0 / std::max(1.0, det.sr * c.lib / 1000.0)), r = 0;
    std::vector<float> rd(n);
    for (size_t i = 0; i < n; i++) {
        double nivel = 10.0 * std::log10(std::max((double)p[i], 1e-10)), s = nivel - c.umbral;
        double obj = w > 0 ? (s <= -w / 2 ? 0.0 : s >= w / 2 ? s * k : k * (s + w / 2) * (s + w / 2) / (2 * w)) : std::max(s, 0.0) * k;
        obj = std::min(obj, tope);
        double co = obj > r ? ca : cr; r = (1 - co) * obj + co * r; rd[i] = (float)r;
    }
    size_t sh = (size_t)(c.previo * det.sr / 1000.0);
    for (size_t i = 0; i < n; i++) { float v = rd[std::min(n - 1, i + sh)]; g[i] = (float)std::pow(10.0, -v / 20.0); }
    return g;
}
void comp_aplicar(Audio& x, const std::vector<float>& g, const Comp& c) {
    double sal = c.salida + (c.auto_gan ? -c.umbral * (1.0 - 1.0 / std::max(1.0, c.razon)) * 0.5 : 0);
    float gs = (float)std::pow(10.0, sal / 20.0), mh = (float)(c.mezcla / 100.0), ms = (float)(c.seca / 100.0);
    for (size_t i = 0; i < x.frames() && i < g.size(); i++) { float f = ms + mh * gs * g[i]; x.d[2 * i] *= f; x.d[2 * i + 1] *= f; }
}
void migrar_duck(Proyecto& pr) {
    if (!pr.duck.on || pr.duck.migrado || pr.pistas.size() < 2) return;
    for (auto& p : pr.pistas) if (p.sc.on) { pr.duck.on = false; pr.duck.migrado = true; return; }     // ya tiene compresores propios: no se toca ni se duplica
    std::vector<char> mus(pr.pistas.size(), 0);
    if (pr.duck.tiene_musica) { for (int k : pr.duck.musica) if (k >= 0 && k < (int)pr.pistas.size()) mus[k] = 1; }
    else for (size_t k = 0; k < pr.pistas.size(); k++) mus[k] = (int)k != pr.duck.voz;
    std::vector<int> voces; for (size_t k = 0; k < pr.pistas.size(); k++) if (!mus[k]) voces.push_back((int)k);
    if (voces.empty()) return;
    for (size_t k = 0; k < pr.pistas.size(); k++) if (mus[k]) {
        Comp c; c.on = true; c.fuentes = voces; c.umbral = pr.duck.umbral; c.razon = 100; c.ataque = pr.duck.ataque; c.lib = pr.duck.lib;
        c.rms = 20; c.tope = std::fabs(pr.duck.red); pr.pistas[k].sc = c;
    }
    pr.duck.migrado = true; pr.duck.on = false;     // duck_json queda igual para que el Editor de Python siga bajando la música
}
}  // namespace ol
