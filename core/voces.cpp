// Separar la voz del fondo y quitar la voz principal: la voz de un locutor suele estar igual en los dos canales
// (al centro), y lo demás repartido. Se usa el centro y la diferencia entre canales, sin adivinar instrumentos.
#include "core.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace ol {
namespace {
using cd = std::complex<double>;
constexpr double PI = 3.14159265358979323846;
void fft(std::vector<cd>& a, bool inversa) {
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double ang = 2 * PI / (double)len * (inversa ? 1 : -1);
        cd wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            cd w(1);
            for (size_t k = 0; k < len / 2; k++) {
                cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    if (inversa) for (auto& x : a) x /= (double)n;
}
}  // namespace


void separar_voces(const Audio& x, Audio& voz, Audio& fondo, double fuerza) {
    voz.sr = x.sr; fondo.sr = x.sr;
    size_t n = x.frames();
    voz.d.assign(n * 2, 0.f); fondo.d.assign(n * 2, 0.f);
    double f = std::min(2.0, std::max(0.0, fuerza));
    for (size_t i = 0; i < n; i++) {
        double l = x.d[2 * i], r = x.d[2 * i + 1];
        double medio = (l + r) * 0.5, lado = (l - r) * 0.5;
        double v = medio * f;                       // lo centrado, que es donde está la voz
        voz.d[2 * i] = voz.d[2 * i + 1] = (float)v;
        fondo.d[2 * i] = (float)lado;               // lo corrido a un lado; en el canal derecho va invertido
        fondo.d[2 * i + 1] = (float)-lado;
    }
}

void quitar_voz(Audio& x, double fuerza) {
    double g = std::min(1.2, std::max(0.0, fuerza));
    size_t n = x.frames();
    for (size_t i = 0; i < n; i++) {
        double l = x.d[2 * i], r = x.d[2 * i + 1];
        x.d[2 * i] = (float)(l - g * r);            // lo que suena igual en los dos canales se anula
        x.d[2 * i + 1] = (float)(r - g * l);
    }
}

void limpiar_voz(Audio& voz, const Audio& fondo, double fuerza) {
    const size_t N = 1024, H = 256;
    size_t n = std::min(voz.frames(), fondo.frames());
    if (n < N) return;
    double f = std::min(1.0, std::max(0.0, fuerza));
    if (f <= 0.0) return;
    size_t tramos = (n - N) / H + 1;
    std::vector<double> ventana(N);
    for (size_t i = 0; i < N; i++) ventana[i] = 0.5 - 0.5 * std::cos(2 * PI * i / (N - 1));
    std::vector<double> salida(n * 2, 0.0), peso(n, 0.0);
    std::vector<double> gan_prev(N / 2 + 1, 1.0);
    for (size_t t = 0; t < tramos; t++) {
        std::vector<cd> bv(N), bf(N);
        for (size_t i = 0; i < N; i++) {
            double v = (voz.d[2 * (t * H + i)] + voz.d[2 * (t * H + i) + 1]) * 0.5;
            double o = (fondo.d[2 * (t * H + i)] - fondo.d[2 * (t * H + i) + 1]) * 0.5;   // el fondo sin el signo del canal derecho
            bv[i] = cd(v * ventana[i], 0.0);
            bf[i] = cd(o * ventana[i], 0.0);
        }
        fft(bv, false); fft(bf, false);
        for (size_t k = 0; k <= N / 2; k++) {
            double mv = std::abs(bv[k]), mf = std::abs(bf[k]);
            // donde lo corrido a los lados suena más que lo centrado, en la pista de voz sobra: se baja
            double r = (mv > 1e-12) ? mf / mv : 0.0;
            double g = 1.0 - f * std::min(1.0, r * r);
            g = 0.6 * gan_prev[k] + 0.4 * g;
            gan_prev[k] = g;
            bv[k] *= g;
            if (k > 0 && k < N / 2) bv[N - k] = std::conj(bv[k]);
        }
        fft(bv, true);
        for (size_t i = 0; i < N; i++) {
            size_t p = t * H + i;
            if (p >= n) break;
            salida[2 * p] += bv[i].real() * ventana[i];
            peso[p] += ventana[i] * ventana[i];
        }
    }
    for (size_t i = 0; i < n; i++) {
        double w = peso[i] > 1e-9 ? peso[i] : 1.0;
        voz.d[2 * i] = voz.d[2 * i + 1] = (float)(salida[2 * i] / w);
    }
}

}  // namespace ol
