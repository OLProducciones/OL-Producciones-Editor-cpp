// Reverb por convolucion al estilo de ReaVerb de Reaper: se convoluciona el audio con una respuesta al impulso (IR).
// La IR puede venir de un WAV del usuario o generarse (sala, estudio, plate, hall, camara). Algoritmos propios.
#include "core.h"
#include <cmath>
#include <complex>
#include <random>
#include <algorithm>
namespace ol {
using cd = std::complex<double>;
static const double PI_ = 3.14159265358979323846;
static void fft(std::vector<cd>& a, bool inv) {
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { double ang = 2 * PI_ / len * (inv ? -1 : 1); cd wl(std::cos(ang), -std::sin(ang));
        for (size_t i = 0; i < n; i += len) { cd w(1); for (size_t j = 0; j < len / 2; j++) { cd u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } } }
    if (inv) for (auto& v : a) v /= (double)n;
}
// Convolucion de un canal con la IR (suma y solapa por bloques con FFT). Devuelve n + largo(ir) - 1 muestras.
static std::vector<float> conv_canal(const std::vector<float>& x, const std::vector<float>& ir) {
    size_t n = x.size(), m = ir.size(); std::vector<float> y(n + m - 1, 0.f); if (!n || !m) return y;
    size_t nf = 1; while (nf < 2 * m) nf <<= 1; size_t bloque = nf - m + 1;
    std::vector<cd> H(nf); for (size_t i = 0; i < m; i++) H[i] = ir[i]; fft(H, false);
    std::vector<cd> X(nf);
    for (size_t p = 0; p < n; p += bloque) { size_t k = std::min(bloque, n - p); std::fill(X.begin(), X.end(), cd(0)); for (size_t i = 0; i < k; i++) X[i] = x[p + i];
        fft(X, false); for (size_t i = 0; i < nf; i++) X[i] *= H[i]; fft(X, true);
        for (size_t i = 0; i < k + m - 1; i++) y[p + i] += (float)X[i].real(); }
    return y;
}
void convolucion_aplicar(Audio& x, const Audio& ir, double mezcla, double nivel_ir_db) {
    if (x.d.empty() || ir.d.empty() || mezcla <= 0) return;
    size_t n = x.frames(), m = ir.frames(); std::vector<float> L(n), R(n), il(m), ir_(m);
    for (size_t i = 0; i < n; i++) { L[i] = x.d[2 * i]; R[i] = x.d[2 * i + 1]; }
    for (size_t i = 0; i < m; i++) { il[i] = ir.d[2 * i]; ir_[i] = ir.d[2 * i + 1]; }
    // normaliza la IR por su energia: la mezcla seca/mojada queda comparable con cualquier IR
    double e = 0; for (size_t i = 0; i < m; i++) e += (double)il[i] * il[i] + (double)ir_[i] * ir_[i]; double k = std::pow(10.0, nivel_ir_db / 20) / std::sqrt(e / 2 + 1e-20);
    for (auto& v : il) v = (float)(v * k); for (auto& v : ir_) v = (float)(v * k);
    auto wl = conv_canal(L, il), wr = conv_canal(R, ir_);
    double seca = std::cos(mezcla * PI_ / 2), mo = std::sin(mezcla * PI_ / 2); size_t total = wl.size();
    x.d.resize(total * 2, 0.f);
    for (size_t i = 0; i < total; i++) { double dl = i < n ? L[i] : 0, dr = i < n ? R[i] : 0; x.d[2 * i] = (float)(dl * seca + wl[i] * mo); x.d[2 * i + 1] = (float)(dr * seca + wr[i] * mo); }
}

// IR generada: reflexiones tempranas + cola de ruido con caida exponencial (RT60), pre-retardo, corte de graves y agudos.
Audio ir_generar(int sr, const std::string& tipo, double rt60, double pre_ms, double tamano, double hicut_hz, double locut_hz) {
    double t_cola = std::min(8.0, rt60 * 1.1 + 0.1); size_t n = (size_t)(t_cola * sr), pre = (size_t)(pre_ms * sr / 1000.0);
    Audio ir; ir.sr = sr; ir.d.assign((n + pre) * 2, 0.f); std::mt19937 g(tipo.size() * 7919 + 13); std::normal_distribution<double> nd(0, 1); std::uniform_real_distribution<double> ud(0, 1);
    double densidad_temprana = tipo == "Plate" ? 0 : tipo == "Cámara" ? 6 : tipo == "Hall" ? 10 : tipo == "Estudio" ? 8 : 12;   // reflexiones tempranas
    double brillo = tipo == "Plate" ? 0.0 : tipo == "Cámara" ? 0.3 : tipo == "Hall" ? 0.5 : 0.6;   // cuanto se apaga el agua en agudos
    double tam = 0.4 + 1.6 * tamano;
    for (int c = 0; c < 2; c++) {
        double lp = 0; double a_lp = std::exp(-2 * PI_ * std::min(hicut_hz, 0.45 * sr) / sr);
        for (size_t i = 0; i < n; i++) { double t = (double)i / sr, env = std::pow(10.0, -3.0 * t / rt60); double r = nd(g) * env * (1 - std::exp(-t * 60 / tam));   // la cola crece de forma suave
            lp = (1 - a_lp) * r + a_lp * lp; double oscuro = brillo + (1 - brillo) * std::exp(-t / (rt60 * 0.5)); ir.d[2 * (i + pre) + c] = (float)(lp * (0.5 + 0.5 * oscuro)); }
        for (int e = 0; e < (int)densidad_temprana; e++) { size_t pos = pre + (size_t)((0.004 + ud(g) * 0.05 * tam) * sr); if (pos < ir.frames()) ir.d[2 * pos + c] += (float)((ud(g) < 0.5 ? -1 : 1) * (0.7 - 0.05 * e)); }
    }
    if (locut_hz > 0) { filtro(ir, "hp", locut_hz); }
    return ir;
}
}  // namespace ol
