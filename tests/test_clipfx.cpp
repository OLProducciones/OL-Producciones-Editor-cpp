// Pruebas numericas de procesar el clip solo: transformar, ganancia, normalizar, eco y reverb sobre el clip.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static std::shared_ptr<const Audio> fuente(double seg, double amp, double hz) {
    auto a = std::make_shared<Audio>(); a->sr = 44100; size_t n = (size_t)(seg * 44100); a->d.assign(n * 2, 0.f);
    for (size_t i = 0; i < n; i++) a->d[2 * i] = a->d[2 * i + 1] = (float)(amp * sin(2 * M_PI * hz * i / 44100));
    return a;
}
static Editor con_clip(int64_t off = 0, int64_t largo = 44100) {
    Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
    Pista p; p.nombre = "Voz"; Clip c; c.fuente = fuente(2.0, 0.25, 440); c.inicio = 0; c.off = off; c.largo = largo; c.nombre = "voz.wav";
    p.clips.push_back(c); e.pr.pistas.push_back(p); return e;
}
static double pico(const Audio& a) { double m = 0; for (float f : a.d) m = std::max(m, (double)std::fabs(f)); return m; }
int main() {
    // 1) transformar trabaja solo sobre el trozo del clip
    {
        Editor e = con_clip(22050, 11025);
        bool bien = e.clip_transformar(0, 0, [](Audio& a) { for (auto& f : a.d) f *= 2; });
        auto& cl = e.pr.pistas[0].clips[0];
        c("clip: se transforma", bien);
        c("clip: queda con su propio audio", cl.off == 0 && cl.largo == 11025);
        c("clip: el audio es el doble de fuerte", std::fabs(pico(*cl.fuente) - 0.5) < 0.01);
        c("clip: el clip empieza donde empezaba", cl.inicio == 0);
        c("clip: se puede deshacer", e.undo() && e.pr.pistas[0].clips[0].off == 22050 && e.pr.pistas[0].clips[0].largo == 11025);
    }
    // 2) el eco alarga el clip y deja cola
    {
        Editor e = con_clip();
        Delay d; d.izq_ms = 200; d.der_ms = 200; d.realim = 0.3; d.mezcla = 0.4; d.cola_s = 1.0;
        int64_t antes = e.pr.pistas[0].clips[0].largo;
        e.clip_transformar(0, 0, [&](Audio& a) { delay_aplicar(a, d); });
        int64_t despues = e.pr.pistas[0].clips[0].largo;
        c("clip: el eco alarga el clip", despues > antes);
        Audio a2 = e.pr.pistas[0].clips[0].audio();
        double antes_eco = 0, en_eco = 0;
        for (int64_t i = 100; i < 4000; i++) antes_eco = std::max(antes_eco, (double)std::fabs(a2.d[2 * i]));
        for (int64_t i = 9000; i < 13000; i++) en_eco = std::max(en_eco, (double)std::fabs(a2.d[2 * i]));
        c("clip: en el tiempo del eco hay audio", en_eco > 0.02);
        c("clip: el eco no cambia el principio", antes_eco > 0.05);
    }
    // 3) la ganancia del clip
    {
        Editor e = con_clip();
        bool bien = e.clip_ganancia(0, 0, -6);
        c("clip: la ganancia se guarda", bien && std::fabs(e.pr.pistas[0].clips[0].gan_db + 6) < 1e-9);
        Audio a = e.pr.pistas[0].clips[0].audio();
        double db = 20 * std::log10(pico(a) + 1e-12);
        c("clip: con menos 6 decibelios suena a la mitad", std::fabs(db - 20 * std::log10(0.125)) < 0.2);
    }
    // 4) normalizar el clip a una sonoridad
    {
        Editor e = con_clip();
        bool bien = e.clip_normalizar(0, 0, -16, -1);
        Audio a = e.pr.pistas[0].clips[0].audio();
        double l = sonoridad_lufs(a);
        c("clip: normalizar lo lleva a menos 16 LUFS", bien && std::fabs(l + 16) < 0.6);
        c("clip: normalizar no pasa el techo", 20 * std::log10(pico(a) + 1e-12) <= -0.9);
    }
    // 5) procesar un clip que no existe no rompe nada
    {
        Editor e = con_clip();
        c("clip: un clip que no existe no rompe", !e.clip_transformar(0, 5, [](Audio&) {}) && !e.clip_ganancia(0, 5, 0));
        c("clip: una pista que no existe no rompe", !e.clip_transformar(3, 0, [](Audio&) {}));
    }
    // 6) el clip procesado se guarda y se vuelve a abrir igual
    {
        Editor e = con_clip();
        e.clip_transformar(0, 0, [](Audio& a) { for (auto& f : a.d) f *= 0.5; });
        int64_t largo = e.pr.pistas[0].clips[0].largo;
        double p0 = pico(*e.pr.pistas[0].clips[0].fuente);
        std::string err;
        bool g = guardar_proyecto(e.pr, ol::ruta_temporal("ol-clipfx"), err);
        Proyecto q; bool ab = g && abrir_proyecto(q, ol::ruta_temporal("ol-clipfx"), err);
        c("clip: el proyecto guarda el clip procesado", ab && q.pistas[0].clips[0].largo == largo && std::fabs(pico(*q.pistas[0].clips[0].fuente) - p0) < 1e-3);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
