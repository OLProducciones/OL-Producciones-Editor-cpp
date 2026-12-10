// Procesador multibanda de radio propio (M-Proces completo): AGC, cinco bandas con expansor, compresor y limitador, y tope final.
// Algoritmo propio, hecho para este Editor. Creado por Osvaldo Luis Ortiz Martinez.
#include "core.h"
#include <cmath>
#include <algorithm>
namespace ol {
static double db2l(double d) { return std::pow(10.0, d / 20.0); }
static double l2db(double l) { return 20.0 * std::log10(l + 1e-12); }

static void lr4(Audio& x, const char* t, double f) { filtro(x, t, f); filtro(x, t, f); }   // Linkwitz-Riley de 4.º orden
static Audio suma(const Audio& a, const Audio& b) { Audio r = a; for (size_t i = 0; i < r.d.size(); i++) r.d[i] += b.d[i]; return r; }
static void pasa_todo(Audio& x, double f) { Audio lo = x, hi = x; lr4(lo, "lp", f); lr4(hi, "hp", f); x = suma(lo, hi); }

std::vector<Audio> mb_separar(const Audio& x, const double f[4]) {
    std::vector<Audio> b(5); Audio resto = x;
    for (int k = 0; k < 4; k++) {
        Audio lo = resto, hi = resto; lr4(lo, "lp", f[k]); lr4(hi, "hp", f[k]);
        b[k] = lo; resto = hi;
        for (int j = k + 1; j < 4; j++) pasa_todo(b[k], f[j]);   // alinea la fase con las bandas que se separan despues
    }
    b[4] = resto; return b;
}

static void expansor(Audio& x, double umbral_db, double razon, double ataque_ms, double lib_ms) {
    if (razon <= 1.0001) return;
    double ca = std::exp(-1.0 / (0.001 * ataque_ms * x.sr)), cl = std::exp(-1.0 / (0.001 * lib_ms * x.sr)), env = 0, g = 1;
    for (size_t i = 0; i < x.frames(); i++) {
        double p = std::max(std::fabs(x.d[2 * i]), std::fabs(x.d[2 * i + 1]));
        env = p > env ? ca * env + (1 - ca) * p : cl * env + (1 - cl) * p;   // detector de pico suavizado
        double e = l2db(env), obj = e < umbral_db ? std::pow(10.0, (e - umbral_db) * (razon - 1) / 20.0) : 1.0;
        g = obj < g ? ca * g + (1 - ca) * obj : cl * g + (1 - cl) * obj;
        x.d[2 * i] *= (float)g; x.d[2 * i + 1] *= (float)g;
    }
}

static void agc(Audio& x, double objetivo_db, double max_sube, double max_baja, double puerta_db) {
    // ganancia lenta sobre el nivel RMS de unos 400 ms; no sube cuando hay silencio
    double c = std::exp(-1.0 / (0.4 * x.sr)), e2 = 0, g = 1, ca = std::exp(-1.0 / (0.25 * x.sr)), cl = std::exp(-1.0 / (1.5 * x.sr));
    for (size_t i = 0; i < x.frames(); i++) {
        double p = 0.5 * ((double)x.d[2 * i] * x.d[2 * i] + (double)x.d[2 * i + 1] * x.d[2 * i + 1]);
        e2 = c * e2 + (1 - c) * p;
        double nivel = 10 * std::log10(e2 + 1e-14), obj_db = objetivo_db - nivel;
        obj_db = std::max(-max_baja, std::min(max_sube, obj_db));
        if (nivel < puerta_db) obj_db = 0;   // en silencio la ganancia vuelve a 0 dB, sin subir el ruido
        double obj = db2l(obj_db);
        g = obj < g ? ca * g + (1 - ca) * obj : cl * g + (1 - cl) * obj;   // baja rapido, sube despacio
        x.d[2 * i] *= (float)g; x.d[2 * i + 1] *= (float)g;
    }
}

void mb_aplicar(Audio& x, const MB& p) {
    if (x.d.empty()) return;
    if (p.agc_on) agc(x, p.agc_objetivo, p.agc_sube, p.agc_baja, p.agc_puerta);
    double f[4] = {p.cruce[0], p.cruce[1], p.cruce[2], p.cruce[3]};
    std::vector<Audio> b = mb_separar(x, f);
    for (int k = 0; k < 5; k++) {
        const MBBanda& q = p.banda[k]; Audio& y = b[k];
        if (!q.on) { for (auto& v : y.d) v = 0; continue; }
        expansor(y, q.exp_umbral, q.exp_razon, 5, 120);
        compresor(y, q.umbral, q.razon, q.ataque, q.lib, q.makeup, 6.0, 10.0);
        if (q.limitar) limitador(y, q.techo, 2.0);
        double g = db2l(q.nivel); for (auto& v : y.d) v *= (float)g;
    }
    Audio s = b[0]; for (int k = 1; k < 5; k++) s = suma(s, b[k]);
    x = s;
    if (p.tope_on) limitador(x, p.techo, 5.0);
}

const std::vector<std::string>& mb_presets() {
    static const std::vector<std::string> n = {"Radio FM", "Voz de radio multibanda", "Música de radio", "Masterizar suave"};
    return n;
}

MB mb_preset(const std::string& nombre) {
    MB m;   // valores por defecto: neutros
    double crc[4] = {120, 500, 2000, 7000}; for (int i = 0; i < 4; i++) m.cruce[i] = crc[i];
    auto fija = [&](double um, double rz, double mk, double at, double li, double tope) {
        for (int k = 0; k < 5; k++) { m.banda[k].umbral = um; m.banda[k].razon = rz; m.banda[k].makeup = mk; m.banda[k].ataque = at; m.banda[k].lib = li; m.banda[k].techo = tope; }
    };
    if (nombre == "Voz de radio multibanda") {
        m.agc_objetivo = -20; m.agc_sube = 16; fija(-26, 3.5, 4, 6, 140, -3); m.banda[0].umbral = -30; m.banda[0].razon = 3; m.banda[4].umbral = -30; m.banda[4].razon = 2.5; m.banda[4].nivel = 1; m.techo = -1;
        for (int k = 0; k < 5; k++) { m.banda[k].exp_umbral = -58; m.banda[k].exp_razon = 1.6; }
    } else if (nombre == "Música de radio") {
        m.agc_on = true; m.agc_objetivo = -17; m.agc_sube = 6; fija(-20, 2.5, 3, 12, 200, -2); m.banda[0].nivel = 1; m.banda[4].nivel = 1; m.techo = -0.5;
    } else if (nombre == "Masterizar suave") {
        m.agc_on = true; m.agc_objetivo = -16; m.agc_sube = 9; m.agc_baja = 9; fija(-22, 2, 2, 20, 250, -1.5); m.techo = -1;
    } else {  // Radio FM: densa, para sonar fuerte
        m.agc_objetivo = -15; m.agc_sube = 12; fija(-22, 4, 5, 4, 100, -2); m.banda[0].nivel = 1.5; m.banda[4].nivel = 1.5; m.techo = -0.5;
        for (int k = 0; k < 5; k++) { m.banda[k].exp_umbral = -55; m.banda[k].exp_razon = 1.5; }
    }
    return m;
}
}  // namespace ol
