// Delay y reverb propios del Editor (primera version). Algoritmos propios: lineas de retardo con realimentacion filtrada,
// y reverb de red de retardos realimentados (FDN de 8 lineas con matriz de Hadamard). Creado por Osvaldo Luis Ortiz Martinez.
#include "core.h"
#include <cmath>
#include <algorithm>
namespace ol {
static const double PI_ = 3.14159265358979323846;

void delay_aplicar(Audio& x, const Delay& p) {
    if (x.d.empty() || p.mezcla <= 0) return;
    int sr = x.sr; size_t dl = std::max<size_t>(1, (size_t)(p.izq_ms * sr / 1000)), dr = std::max<size_t>(1, (size_t)(p.der_ms * sr / 1000));
    size_t cap = std::max(dl, dr) + 2; std::vector<double> bl(cap, 0), br(cap, 0); size_t w = 0;
    double a_lp = std::exp(-2 * PI_ * p.lp_hz / sr), a_hp = std::exp(-2 * PI_ * p.hp_hz / sr), zl = 0, zr = 0, hl = 0, hr = 0;
    double fb = std::min(0.95, std::max(0.0, p.realim)), seca = std::cos(p.mezcla * PI_ / 2), mojada = std::sin(p.mezcla * PI_ / 2);
    size_t n = x.frames(), cola = p.cola_s > 0 ? (size_t)(p.cola_s * sr) : 0; if (cola) x.d.resize((n + cola) * 2, 0.f);
    for (size_t i = 0; i < n + cola; i++) {
        double inl = x.d[2 * i], inr = x.d[2 * i + 1];
        double ol_ = bl[(w + cap - dl) % cap], or_ = br[(w + cap - dr) % cap];
        // filtro de la realimentacion: pasa bajos y pasa altos suaves (cada repeticion queda mas oscura)
        zl = (1 - a_lp) * ol_ + a_lp * zl; zr = (1 - a_lp) * or_ + a_lp * zr;
        double fl = zl - hl, fr = zr - hr; hl = (1 - a_hp) * zl + a_hp * hl; hr = (1 - a_hp) * zr + a_hp * hr;
        double ml = (inl + inr) * 0.5;
        if (p.pingpong) { bl[w] = ml + fr * fb; br[w] = fl * fb; }   // la izquierda entra con la derecha realimentada: rebota entre lados
        else { bl[w] = inl + fl * fb; br[w] = inr + fr * fb; }
        double wl = ol_, wr = or_;
        x.d[2 * i] = (float)(inl * seca + wl * mojada); x.d[2 * i + 1] = (float)(inr * seca + wr * mojada);
        w = (w + 1) % cap;
    }
}

void multitap_aplicar(Audio& x, const std::vector<Tap>& taps, double mezcla) {
    if (x.d.empty() || taps.empty()) return;
    size_t n = x.frames(), mx = 0; for (auto& t : taps) mx = std::max(mx, (size_t)(t.ms * x.sr / 1000));
    Audio y = x; y.d.assign((n + mx) * 2, 0.f);
    for (auto& t : taps) { size_t d = (size_t)(t.ms * x.sr / 1000); double g = std::pow(10.0, t.db / 20), pl = std::cos((t.pan + 1) * PI_ / 4), pr = std::sin((t.pan + 1) * PI_ / 4);
        double a = std::exp(-2 * PI_ * t.lp_hz / x.sr), z = 0;
        for (size_t i = 0; i < n; i++) { double m = 0.5 * (x.d[2 * i] + x.d[2 * i + 1]); z = (1 - a) * m + a * z;   // pasa bajos por tap
            y.d[2 * (i + d)] += (float)(z * g * pl * 1.414); y.d[2 * (i + d) + 1] += (float)(z * g * pr * 1.414); } }
    x.d.resize((n + mx) * 2, 0.f); double seca = std::cos(mezcla * PI_ / 2), mo = std::sin(mezcla * PI_ / 2);
    for (size_t i = 0; i < x.d.size(); i++) x.d[i] = (float)(x.d[i] * seca + y.d[i] * mo);
}

void reverb_aplicar(Audio& x, const Reverb& p) {
    if (x.d.empty() || p.mezcla <= 0) return;
    const int N = 8; int sr = x.sr;
    static const double base_ms[N] = {29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1};   // tiempos primos entre si
    double tam = 0.4 + 1.6 * std::min(1.0, std::max(0.0, p.tamano));
    size_t len[N]; size_t mx = 0; for (int k = 0; k < N; k++) { len[k] = std::max<size_t>(2, (size_t)(base_ms[k] * tam * sr / 1000.0)); mx = std::max(mx, len[k]); }
    std::vector<std::vector<double>> buf(N); for (int k = 0; k < N; k++) buf[k].assign(len[k], 0); size_t pos[N] = {0};
    double g[N]; for (int k = 0; k < N; k++) g[k] = std::pow(10.0, -3.0 * (len[k] / (double)sr) / std::max(0.1, p.rt60));   // decae 60 dB en rt60 segundos
    double damp = std::min(0.98, std::max(0.0, p.amortig)), lp[N] = {0};
    size_t pre = (size_t)(p.pre_ms * sr / 1000.0); std::vector<double> pbl(pre + 1, 0), pbr(pre + 1, 0); size_t pp = 0;
    size_t n = x.frames(), cola = (size_t)(std::min(8.0, p.rt60 * 1.2) * sr); x.d.resize((n + cola) * 2, 0.f);
    double seca = std::cos(p.mezcla * PI_ / 2), mo = std::sin(p.mezcla * PI_ / 2), ancho = std::min(1.0, std::max(0.0, p.ancho));
    for (size_t i = 0; i < n + cola; i++) {
        double inl = x.d[2 * i], inr = x.d[2 * i + 1], m = 0.5 * (inl + inr);
        double e = pbl[pp]; pbl[pp] = m; pp = (pp + 1) % (pre + 1); (void)pbr;   // pre-retardo
        double o[N]; for (int k = 0; k < N; k++) { o[k] = buf[k][pos[k]]; lp[k] = (1 - damp) * o[k] + damp * lp[k]; o[k] = lp[k] * g[k]; }
        // matriz de Hadamard 8x8 (normalizada): mezcla todas las lineas entre si
        double t[N]; for (int k = 0; k < N; k++) t[k] = o[k];
        for (int h = 1; h < N; h <<= 1) for (int j = 0; j < N; j += h << 1) for (int k = j; k < j + h; k++) { double a = t[k], b = t[k + h]; t[k] = a + b; t[k + h] = a - b; }
        for (int k = 0; k < N; k++) { t[k] *= 1.0 / std::sqrt((double)N); buf[k][pos[k]] = t[k] + e * 0.35; pos[k] = (pos[k] + 1) % len[k]; }
        double wl = 0, wr = 0; for (int k = 0; k < N; k++) { if (k & 1) wr += o[k]; else wl += o[k]; }
        wl *= 0.5; wr *= 0.5; double mid = 0.5 * (wl + wr), lado = 0.5 * (wl - wr); wl = mid + lado * ancho; wr = mid - lado * ancho;
        x.d[2 * i] = (float)(inl * seca + wl * mo); x.d[2 * i + 1] = (float)(inr * seca + wr * mo);
    }
}
}  // namespace ol
