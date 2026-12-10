// Pruebas numericas de exportar cada pista por separado y solo la pista elegida.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static std::shared_ptr<const Audio> tono(double seg, double amp, double hz) {
    auto a = std::make_shared<Audio>(); a->sr = 44100; size_t n = (size_t)(seg * 44100); a->d.assign(n * 2, 0.f);
    for (size_t i = 0; i < n; i++) a->d[2 * i] = a->d[2 * i + 1] = (float)(amp * sin(2 * M_PI * hz * i / 44100));
    return a;
}
static double pico(const Audio& a) { double m = 0; for (float f : a.d) m = std::max(m, (double)std::fabs(f)); return m; }
static Proyecto tres_pistas() {
    Proyecto p; p.sr = 44100; p.fx_on = false;
    Pista v; v.nombre = "Voz"; Clip cv; cv.fuente = tono(1.0, 0.3, 300); cv.largo = cv.fuente->frames(); v.clips.push_back(cv);
    Pista m; m.nombre = "Música"; Clip cm; cm.fuente = tono(1.0, 0.2, 500); cm.largo = cm.fuente->frames(); m.clips.push_back(cm);
    Pista e; e.nombre = "Efectos"; Clip ce; ce.fuente = tono(1.0, 0.1, 900); ce.largo = ce.fuente->frames(); e.clips.push_back(ce);
    p.pistas = {v, m, e};
    return p;
}
int main() {
    // 1) cada pista en su archivo: tres audios con el nombre de la pista
    {
        Proyecto p = tres_pistas();
        auto v = renderizar_pistas(p);
        c("pistas: salen las tres", v.size() == 3);
        c("pistas: con su nombre", v[0].first == "Voz" && v[1].first == "Música" && v[2].first == "Efectos");
        c("pistas: cada una con su volumen", std::fabs(pico(v[0].second) - 0.3) < 0.02 && std::fabs(pico(v[1].second) - 0.2) < 0.02 && std::fabs(pico(v[2].second) - 0.1) < 0.02);
        c("pistas: todas duran lo mismo", v[0].second.frames() == v[1].second.frames() && v[1].second.frames() == v[2].second.frames());
    }
    // 2) el mute saca la pista del archivo
    {
        Proyecto p = tres_pistas(); p.pistas[1].mute = true;
        auto v = renderizar_pistas(p);
        c("pistas: la pista en mute no se exporta", v.size() == 2 && v[0].first == "Voz" && v[1].first == "Efectos");
    }
    // 3) el solo deja solo la pista elegida
    {
        Proyecto p = tres_pistas(); p.pistas[0].solo = true;
        auto v = renderizar_pistas(p);
        c("pistas: con solo sale una sola", v.size() == 1 && v[0].first == "Voz");
        c("pistas: y es la que suena sola", std::fabs(pico(v[0].second) - 0.3) < 0.02);
    }
    // 4) las pistas vacías no generan archivo
    {
        Proyecto p = tres_pistas(); p.pistas[2].clips.clear();
        auto v = renderizar_pistas(p);
        c("pistas: la pista vacía no genera archivo", v.size() == 2);
    }
    // 5) un proyecto sin audio no devuelve nada
    {
        Proyecto p; p.sr = 44100;
        c("pistas: proyecto vacío no devuelve nada", renderizar_pistas(p).empty());
    }
    // 6) el volumen y el panorama de la pista van en su archivo
    {
        Proyecto p = tres_pistas(); p.pistas[0].vol_db = -6;
        auto v = renderizar_pistas(p);
        c("pistas: el archivo lleva su volumen", std::fabs(20 * std::log10(pico(v[0].second) + 1e-12) - 20 * std::log10(0.3) + 6) < 1.0);
        Proyecto q = tres_pistas(); q.pistas[0].pan = -1;   // todo a la izquierda
        auto w = renderizar_pistas(q);
        double izq = 0, der = 0;
        for (size_t i = 0; i < w[0].second.frames(); i++) { izq = std::max(izq, (double)std::fabs(w[0].second.d[2 * i])); der = std::max(der, (double)std::fabs(w[0].second.d[2 * i + 1])); }
        c("pistas: el archivo lleva su panorama", izq > der * 4);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
