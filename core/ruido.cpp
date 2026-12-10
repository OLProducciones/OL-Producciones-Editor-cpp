// Reducción de ruido por perfil estimado: se calcula el piso de ruido de cada frecuencia mirando los momentos más
// callados del propio audio, y se baja solo esa parte, sin tocar la voz. Trabaja por tramos con FFT y ventana Hann.
#include "core.h"
#include <cmath>
#include <algorithm>
#include <complex>

namespace ol {
namespace {
constexpr double PI = 3.14159265358979323846;
using cd = std::complex<double>;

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

void reducir_ruido(Audio& x, double reduccion_db, double suavizado) {
    const size_t N = 1024, H = 256;
    size_t n = x.frames();
    if (n < N) return;
    size_t tramos = (n - N) / H + 1;
    std::vector<double> ventana(N);
    for (size_t i = 0; i < N; i++) ventana[i] = 0.5 - 0.5 * std::cos(2 * PI * i / (N - 1));

    // 1) espectros de todos los tramos, del canal izquierdo
    std::vector<std::vector<double>> mag(tramos, std::vector<double>(N / 2 + 1));
    std::vector<std::vector<cd>> esp(tramos, std::vector<cd>(N));
    for (size_t t = 0; t < tramos; t++) {
        std::vector<cd> b(N);
        for (size_t i = 0; i < N; i++) b[i] = cd(x.d[2 * (t * H + i)] * ventana[i], 0.0);
        fft(b, false);
        esp[t] = b;
        for (size_t k = 0; k <= N / 2; k++) mag[t][k] = std::abs(b[k]);
    }
    // 2) piso de ruido por frecuencia, mirando los tramos más callados del archivo.
    // Si en una frecuencia el piso es casi lo mismo que lo que suena siempre, ahí no hay ruido: no se toca.
    std::vector<double> energia(tramos, 0.0);
    for (size_t t = 0; t < tramos; t++) { double s = 0; for (size_t k = 0; k <= N / 2; k++) s += mag[t][k] * mag[t][k]; energia[t] = s; }
    std::vector<size_t> orden(tramos);
    for (size_t t = 0; t < tramos; t++) orden[t] = t;
    std::sort(orden.begin(), orden.end(), [&](size_t a, size_t b) { return energia[a] < energia[b]; });
    size_t callados = std::max<size_t>(1, (size_t)(tramos * 0.15));
    std::vector<double> piso(N / 2 + 1, 0.0);
    for (size_t k = 0; k <= N / 2; k++) {
        double suma = 0;
        for (size_t j = 0; j < callados; j++) suma += mag[orden[j]][k];
        piso[k] = suma / callados;
        // Si esa frecuencia suena siempre igual (un tono sostenido), no hay ruido que sacar: se deja quieta.
        std::vector<double> columna(tramos);
        for (size_t t = 0; t < tramos; t++) columna[t] = mag[t][k];
        std::nth_element(columna.begin(), columna.begin() + tramos / 10, columna.end());
        double abajo = columna[tramos / 10];
        std::nth_element(columna.begin(), columna.begin() + tramos / 2, columna.end());
        double medio = columna[tramos / 2];
        if (abajo > 0.7 * medio) piso[k] = 0.0;
    }
    // 3) se baja el ruido y se vuelve a armar
    double piso_gan = std::pow(10.0, -std::fabs(reduccion_db) / 20.0);
    double alfa = std::min(0.99, std::max(0.0, suavizado));
    std::vector<double> gan_prev(N / 2 + 1, 1.0);
    std::vector<double> salida(n * 2, 0.0), peso(n, 0.0);
    for (size_t t = 0; t < tramos; t++) {
        std::vector<cd> b = esp[t];
        for (size_t k = 0; k <= N / 2; k++) {
            double m = mag[t][k];
            double r = (m > 1e-12) ? std::min(1.0, piso[k] * 1.8 / m) : 1.0;
            double g = std::sqrt(std::max(0.0, 1.0 - r * r));     // resta de potencia, suave
            g = std::max(g, piso_gan);                            // nunca baja más de lo pedido
            g = alfa * gan_prev[k] + (1 - alfa) * g;              // suavizado en el tiempo, para no "respirar"
            gan_prev[k] = g;
            b[k] *= g;
            if (k > 0 && k < N / 2) b[N - k] = std::conj(b[k]);   // espectro simétrico
        }
        fft(b, true);
        for (size_t i = 0; i < N; i++) {
            size_t p = t * H + i;
            if (p >= n) break;
            salida[2 * p] += b[i].real() * ventana[i];
            peso[p] += ventana[i] * ventana[i];
        }
    }
    for (size_t i = 0; i < n; i++) {
        double w = peso[i] > 1e-9 ? peso[i] : 1.0;
        x.d[2 * i] = (float)(salida[2 * i] / w);
        x.d[2 * i + 1] = (float)(salida[2 * i + 1] / w);
    }
}

}  // namespace ol
