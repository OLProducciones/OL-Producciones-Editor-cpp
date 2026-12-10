// "Reverb de modulos" con la misma estructura y los mismos parametros que ReaVerb de Reaper (segun su guia oficial de efectos):
// una cadena de modulos que construye la respuesta al impulso: Generador de eco, Archivo, Reverb, Filtro, Normalizar, Invertir y Tiempo/Ganancia/Estirar.
// Despues se convoluciona con Wet, Dry, Width, Pan y Pre-reverb. Implementacion propia, sin codigo de Reaper.
#include "core.h"
#include <cmath>
#include <random>
#include <algorithm>
namespace ol {
static const double PI_ = 3.14159265358979323846;
static double db2l(double d) { return std::pow(10.0, d / 20.0); }

// Sala de verdad: metodo de las imagenes en una caja (reflexiones tempranas reales) + cola difusa con el RT60 de Sabine.
// dimensiones en metros; absorcion media de las paredes 0..1 (la "Dampening" de ReaVerb sube la absorcion de agudos).
static void sala_ir(Audio& ir, double lx, double ly, double lz, double absorcion, double largo_s, double vol_db, double ancho, unsigned semilla) {
    int sr = ir.sr; size_t n = (size_t)(largo_s * sr); if (ir.d.size() < n * 2) ir.d.resize(n * 2, 0.f);
    double V = lx * ly * lz, S = 2 * (lx * ly + lx * lz + ly * lz), a = std::min(0.95, std::max(0.02, absorcion)), rt = 0.161 * V / (S * a);   // Sabine
    double c = 343.0, refl = std::sqrt(1 - a);   // coeficiente de reflexion en amplitud
    double fuente[3] = {lx * 0.3, ly * 0.4, lz * 0.5}, oidos[2][3] = {{lx * 0.65, ly * 0.55 - 0.1 * ancho, lz * 0.5}, {lx * 0.65, ly * 0.55 + 0.1 * ancho, lz * 0.5}};
    double g = db2l(vol_db);
    for (int ch = 0; ch < 2; ch++) {
        int N = 5;   // orden maximo de imagenes en cada eje
        for (int ix = -N; ix <= N; ix++) for (int iy = -N; iy <= N; iy++) for (int iz = -N; iz <= N; iz++) for (int px = 0; px < 2; px++) for (int py = 0; py < 2; py++) for (int pz = 0; pz < 2; pz++) {
            double sx = 2 * ix * lx + (px ? -fuente[0] : fuente[0]), sy = 2 * iy * ly + (py ? -fuente[1] : fuente[1]), sz = 2 * iz * lz + (pz ? -fuente[2] : fuente[2]);
            double dx = sx - oidos[ch][0], dy = sy - oidos[ch][1], dz = sz - oidos[ch][2], d = std::sqrt(dx * dx + dy * dy + dz * dz);
            int reflexiones = std::abs(2 * ix - px) + std::abs(2 * iy - py) + std::abs(2 * iz - pz); (void)reflexiones;
            int nr = std::abs(ix - (px ? 1 : 0)) + std::abs(ix) + std::abs(iy - (py ? 1 : 0)) + std::abs(iy) + std::abs(iz - (pz ? 1 : 0)) + std::abs(iz);
            size_t t = (size_t)(d / c * sr); if (t >= n || d < 0.3) continue;
            ir.d[2 * t + ch] += (float)(g * std::pow(refl, nr) / std::max(1.0, d));
        }
        // cola difusa: ruido con caida de RT60, que entra suave tras las primeras reflexiones (~ 60 ms)
        std::mt19937 gen(semilla * 31 + ch); std::normal_distribution<double> nd(0, 1); double lp = 0, k = std::exp(-2 * PI_ * (8000 * (1 - a * 0.7)) / sr);
        for (size_t i = 0; i < n; i++) { double t = (double)i / sr, env = std::pow(10.0, -3.0 * t / std::max(0.1, rt)) * (1 - std::exp(-t * 40)) * 0.03;
            lp = (1 - k) * nd(gen) + k * lp; ir.d[2 * i + ch] += (float)(g * env * lp * 6); }
    }
}

static void normalizar_pico(Audio& ir, double db) { double m = 0; for (float v : ir.d) m = std::max(m, (double)std::fabs(v)); if (m < 1e-12) return; double k = db2l(db) / m; for (auto& v : ir.d) v = (float)(v * k); }
static void ancho_y_pan(Audio& a, double ancho, double pan) {   // ancho 0..2 (1 = igual); pan -1..1
    double pl = std::cos((pan + 1) * PI_ / 4) * 1.414, pr = std::sin((pan + 1) * PI_ / 4) * 1.414;
    for (size_t i = 0; i < a.frames(); i++) { double l = a.d[2 * i], r = a.d[2 * i + 1], m = 0.5 * (l + r), s = 0.5 * (l - r) * ancho; a.d[2 * i] = (float)((m + s) * pl); a.d[2 * i + 1] = (float)((m - s) * pr); }
}

Audio rv_construir_ir(int sr, const std::vector<RvModulo>& mods, const Audio* archivo) {
    Audio ir; ir.sr = sr; ir.d.clear();
    for (size_t mi = 0; mi < mods.size(); mi++) {
        const RvModulo& m = mods[mi];
        auto asegura = [&](size_t frames) { if (ir.d.size() < frames * 2) ir.d.resize(frames * 2, 0.f); };
        if (m.tipo == RvTipo::Reverb) {
            size_t ini = (size_t)(m.inicio_ms * sr / 1000.0), n = (size_t)(m.largo_ms * sr / 1000.0); Audio g; g.sr = sr; g.d.assign(n * 2, 0.f);
            double tam = std::min(1.0, std::max(0.0, m.tamano)), lx = 3 + 27 * tam, ly = 2.5 + 17 * tam, lz = 2.4 + 9 * tam;   // sala pequena (3 x 2.5 x 2.4 m) a catedral (30 x 19.5 x 11.4 m)
            // la absorcion sale de la longitud pedida: se busca la absorcion cuyo RT60 de Sabine sea la longitud (Length de ReaVerb = tiempo de decaimiento)
            double V = lx * ly * lz, S = 2 * (lx * ly + lx * lz + ly * lz), rt = std::max(0.1, m.largo_ms / 1000.0), a = std::min(0.95, std::max(0.02, 0.161 * V / (S * rt)));
            sala_ir(g, lx, ly, lz, a, m.largo_ms / 1000.0, m.vol_db, m.ancho, (unsigned)(mi + 1));
            // Dampening: apaga los agudos de la cola
            if (m.amortig > 0) { double lp[2] = {0, 0}, k = std::exp(-2 * PI_ * (16000 * std::pow(1 - std::min(0.98, m.amortig), 2) + 1500) / sr); for (size_t i = 0; i < g.frames(); i++) for (int c = 0; c < 2; c++) { lp[c] = (1 - k) * g.d[2 * i + c] + k * lp[c]; g.d[2 * i + c] = (float)lp[c]; } }
            asegura(ini + g.frames()); for (size_t i = 0; i < g.d.size(); i++) ir.d[2 * ini + i] += g.d[i];
        } else if (m.tipo == RvTipo::Eco) {
            size_t ini = (size_t)(m.inicio_ms * sr / 1000.0), n = (size_t)(m.largo_ms * sr / 1000.0); double sp = std::max(1.0, m.espacio_ms); asegura(ini + n + 1);
            std::mt19937 gen(99 + (unsigned)mi); std::uniform_real_distribution<double> u(-1, 1);
            for (double t = 0; t < m.largo_ms; t += sp) { double frac = m.largo_ms > 0 ? t / m.largo_ms : 0; double v = db2l(m.vol_ini_db + (m.vol_fin_db - m.vol_ini_db) * frac);
                double e = t + (m.error > 0 ? u(gen) * m.error * sp * 0.5 * (1 - m.err_dist * 0.5) : 0); size_t p = ini + (size_t)(std::max(0.0, e) * sr / 1000.0); if (p < ir.frames()) { ir.d[2 * p] += (float)v; ir.d[2 * p + 1] += (float)v; } }
        } else if (m.tipo == RvTipo::Archivo) {
            if (!archivo || archivo->d.empty()) continue; Audio a = *archivo; if (a.sr != sr) a = remuestrear(a, sr);
            if (m.mono) for (size_t i = 0; i < a.frames(); i++) { float v = 0.5f * (a.d[2 * i] + a.d[2 * i + 1]); a.d[2 * i] = a.d[2 * i + 1] = v; }
            if (m.normalizar) normalizar_pico(a, -6.0); if (m.atenuar) { for (auto& v : a.d) v *= (float)db2l(-12); }
            asegura(a.frames()); for (size_t i = 0; i < a.d.size(); i++) ir.d[i] += a.d[i];
        } else if (m.tipo == RvTipo::Filtro) {
            if (ir.d.empty()) continue; if (m.hp_hz > 0) filtro(ir, "hp", m.hp_hz); if (m.lp_hz > 0 && m.lp_hz < 0.45 * sr) filtro(ir, "lp", m.lp_hz);
        } else if (m.tipo == RvTipo::Normalizar) { if (!ir.d.empty()) normalizar_pico(ir, m.vol_db); }
        else if (m.tipo == RvTipo::Invertir) {
            if (ir.d.empty()) continue; Audio r = ir; size_t n = r.frames(); for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) r.d[2 * i + c] = ir.d[2 * (n - 1 - i) + c];
            double w = db2l(m.wet_db), d = db2l(m.dry_db); for (size_t i = 0; i < ir.d.size(); i++) ir.d[i] = (float)(ir.d[i] * d + r.d[i] * w);
        } else if (m.tipo == RvTipo::Tiempo) {
            if (ir.d.empty()) continue; size_t pre = (size_t)(m.inicio_ms * sr / 1000.0), antes = std::min(pre, ir.frames());   // lo anterior al inicio queda igual
            Audio parte; parte.sr = sr; parte.d.assign(ir.d.begin() + antes * 2, ir.d.end());
            if (std::fabs(m.estirar - 1.0) > 1e-3 && parte.frames() > 4) { int srf = std::max(1000, (int)(sr * std::max(0.1, m.estirar))); Audio t = parte; t.sr = sr; Audio u = remuestrear(t, srf); u.sr = sr; parte = u; }   // estirar >1 alarga
            size_t maxn = m.largo_ms > 0 ? (size_t)(m.largo_ms * sr / 1000.0) : parte.frames(); if (parte.frames() > maxn) parte.d.resize(maxn * 2);
            double g = db2l(m.vol_db); for (auto& v : parte.d) v *= (float)g; ancho_y_pan(parte, m.ancho, m.pan);
            size_t sil = (size_t)(m.pre_silencio_ms * sr / 1000.0); Audio nuevo; nuevo.sr = sr; nuevo.d.assign((antes + sil + parte.frames()) * 2, 0.f);
            for (size_t i = 0; i < antes * 2; i++) nuevo.d[i] = ir.d[i]; for (size_t i = 0; i < parte.d.size(); i++) nuevo.d[(antes + sil) * 2 + i] = parte.d[i]; ir = nuevo;
        }
    }
    return ir;
}

void rv_aplicar(Audio& x, const RvParams& p, const Audio* archivo) {
    if (x.d.empty()) return; Audio ir = rv_construir_ir(x.sr, p.modulos, archivo); if (ir.d.empty()) return;
    size_t n = x.frames(); Audio mojada = x; convolucion_aplicar(mojada, ir, 1.0, -6.0);   // IR a energia fija (-6 dB): el nivel lo ponen Wet y Dry
    ancho_y_pan(mojada, p.ancho, p.pan);
    size_t pre = (size_t)(p.pre_reverb_ms * x.sr / 1000.0), total = std::max(mojada.frames(), n + pre); double w = db2l(p.wet_db), d = db2l(p.dry_db);
    Audio y; y.sr = x.sr; y.d.assign(total * 2, 0.f);
    for (size_t i = 0; i < n; i++) { y.d[2 * (i + pre)] += (float)(x.d[2 * i] * d); y.d[2 * (i + pre) + 1] += (float)(x.d[2 * i + 1] * d); }   // Pre-reverb: lo seco se retrasa, la reverb queda por delante
    for (size_t i = 0; i < mojada.frames(); i++) { y.d[2 * i] += (float)(mojada.d[2 * i] * w); y.d[2 * i + 1] += (float)(mojada.d[2 * i + 1] * w); }
    x = y;
}

RvParams rv_preset(const std::string& n) {
    RvParams p; RvModulo r; r.tipo = RvTipo::Reverb; r.inicio_ms = 0; r.largo_ms = 1200; r.vol_db = 0; r.tamano = 0.3; r.amortig = 0.4; r.ancho = 1;
    RvModulo f; f.tipo = RvTipo::Filtro; f.hp_hz = 120; f.lp_hz = 9000; RvModulo nz; nz.tipo = RvTipo::Normalizar; nz.vol_db = -3;
    p.wet_db = -14; p.dry_db = 0;
    if (n == "Sala pequeña") { r.tamano = 0.15; r.largo_ms = 500; p.wet_db = -12; }
    else if (n == "Estudio") { r.tamano = 0.25; r.largo_ms = 800; p.wet_db = -13; }
    else if (n == "Plate") { r.tamano = 0.4; r.largo_ms = 1800; r.amortig = 0.2; f.hp_hz = 200; p.wet_db = -15; }
    else if (n == "Hall") { r.tamano = 0.75; r.largo_ms = 2600; r.amortig = 0.5; p.pre_reverb_ms = 25; p.wet_db = -15; }
    else if (n == "Catedral") { r.tamano = 1.0; r.largo_ms = 4500; r.amortig = 0.6; p.pre_reverb_ms = 40; p.wet_db = -17; }
    p.modulos = {r, f, nz}; return p;
}
const std::vector<std::string>& rv_presets() { static const std::vector<std::string> v = {"Sala pequeña", "Estudio", "Plate", "Hall", "Catedral"}; return v; }
}  // namespace ol
