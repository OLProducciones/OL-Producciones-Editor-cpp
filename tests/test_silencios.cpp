// Pruebas numericas de los silencios: detectarlos, partir el clip en ellos, quitarlos y recortar los bordes.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
// 1 segundo de tono, medio segundo de silencio y otro segundo de tono
static std::shared_ptr<const Audio> con_hueco() {
    auto a = std::make_shared<Audio>(); a->sr = 44100; size_t n = 44100 * 2 + 22050; a->d.assign(n * 2, 0.f);
    for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); a->d[2 * i] = a->d[2 * i + 1] = v; }
    for (size_t i = 66150; i < n; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); a->d[2 * i] = a->d[2 * i + 1] = v; }
    return a;
}
static Editor con_clip(std::shared_ptr<const Audio> s) {
    Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
    Pista p; p.nombre = "Voz"; Clip c; c.fuente = s; c.inicio = 0; c.off = 0; c.largo = s->frames(); c.nombre = "voz.wav";
    p.clips.push_back(c); e.pr.pistas.push_back(p); return e;
}
static double pico_tramo(const Audio& a, int64_t desde, int64_t hasta) {
    double m = 0; for (int64_t i = desde; i < hasta && i < (int64_t)a.frames(); i++) m = std::max(m, (double)std::fabs(a.d[2 * i])); return m;
}
int main() {
    // 1) partir el clip en los silencios, sin quitar nada: quedan tres trozos
    {
        Editor e = con_clip(con_hueco());
        int n = e.clip_partir_silencios(0, 0, -40, 200, false);
        auto& v = e.pr.pistas[0].clips;
        c("silencios: parte en tres trozos", n == 3 && v.size() == 3);
        c("silencios: el primer trozo empieza en cero", v[0].inicio == 0 && std::llabs(v[0].largo - 44100) < 400);
        // los bordes caen en los cruces por cero, así que se toleran unas muestras
        c("silencios: el del medio es el silencio", std::llabs(v[1].inicio - 44100) < 400 && std::llabs(v[1].largo - 22050) < 800);
        c("silencios: el tercero sigue donde estaba el audio", std::llabs(v[2].inicio - 66150) < 400);
        c("silencios: el trozo del medio esta callado", pico_tramo(v[1].audio(), 100, 20000) < 1e-4);
        c("silencios: se puede deshacer", e.undo() && e.pr.pistas[0].clips.size() == 1);
    }
    // 2) quitar los silencios: quedan dos trozos y ninguno callado
    {
        Editor e = con_clip(con_hueco());
        int n = e.clip_partir_silencios(0, 0, -40, 200, true);
        auto& v = e.pr.pistas[0].clips;
        c("silencios: al quitarlos quedan dos trozos", n == 2 && v.size() == 2);
        c("silencios: ninguno de los dos esta callado", pico_tramo(v[0].audio(), 0, v[0].largo) > 0.2 && pico_tramo(v[1].audio(), 0, v[1].largo) > 0.2);
        // como Reaper: al quitar el silencio el segundo trozo se pega al primero, sin hueco
        c("silencios: al quitar, el segundo trozo se pega al primero", v[1].inicio == v[0].inicio + v[0].largo);
        c("silencios: los trozos quedan sin hueco entre ellos", v[0].inicio == 0 && v[1].fin() == v[0].largo + v[1].largo);
        c("silencios: hay un fundido corto en el corte", v[0].fin_out == 220 && v[1].fin_in == 220);
        c("silencios: el borde original no lleva fundido agregado", v[0].fin_in == 0 && v[1].fin_out == 0);
    }
    // 3) un audio sin silencios no se parte
    {
        auto s = std::make_shared<Audio>(); s->sr = 44100; s->d.assign(44100 * 2, 0.f);
        for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 300 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        Editor e = con_clip(s);
        c("silencios: sin silencios no parte nada", e.clip_partir_silencios(0, 0, -40, 200, true) == 0 && e.pr.pistas[0].clips.size() == 1);
    }
    // 4) el minimo de silencio se respeta: un silencio de 0,1 s no cuenta si pido 0,2
    {
        auto s = std::make_shared<Audio>(); s->sr = 44100; size_t n = 44100 + 4410 + 44100; s->d.assign(n * 2, 0.f);
        for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        for (size_t i = 48510; i < n; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        Editor e = con_clip(s);
        c("silencios: el minimo pedido se respeta", e.clip_partir_silencios(0, 0, -40, 200, true) == 0);
        Editor f = con_clip(s);
        c("silencios: con un minimo mas chico si lo encuentra", f.clip_partir_silencios(0, 0, -40, 50, true) == 2);
    }
    // 5) recortar los bordes: saca el silencio del principio y del final
    {
        auto s = std::make_shared<Audio>(); s->sr = 44100; size_t n = 44100 * 2; s->d.assign(n * 2, 0.f);
        for (size_t i = 44100 / 2; i < 44100 + 44100 / 2; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        Editor e = con_clip(s); auto& cl = e.pr.pistas[0].clips[0];
        bool bien = e.clip_recortar_bordes(0, 0, -40);
        c("silencios: recorta los bordes", bien);
        c("silencios: el clip arranca donde arranca el audio", std::fabs((double)cl.off - 22050) < 200 && std::fabs((double)cl.inicio - 22050) < 200);
        c("silencios: el clip termina donde termina el audio", std::fabs((double)cl.fin() - (44100.0 + 22050)) < 200);
        Audio a = cl.audio();
        c("silencios: ya no queda silencio en el borde", pico_tramo(a, 0, 500) > 0.05);
    }
    // 6) recortar los bordes de un clip que ya esta justo no hace nada
    {
        auto s = std::make_shared<Audio>(); s->sr = 44100; s->d.assign(44100 * 2, 0.f);
        for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 440 * i / 44100)); s->d[2 * i] = s->d[2 * i + 1] = v; }
        Editor e = con_clip(s);
        c("silencios: un clip sin bordes callados no cambia", !e.clip_recortar_bordes(0, 0, -40));
    }
    // 7) toda la pista de una vez: un solo paso de deshacer
    {
        Editor e = con_clip(con_hueco());
        Clip segundo = e.pr.pistas[0].clips[0]; segundo.inicio = 200000; segundo.nombre = "otro.wav";
        e.pr.pistas[0].clips.push_back(segundo);
        size_t antes = e.pr.pistas[0].clips.size();
        int n = e.pista_quitar_silencios(0, -40, 200, true);
        bool partio = n > 0 && e.pr.pistas[0].clips.size() > antes;
        bool un_paso = e.undo() && e.pr.pistas[0].clips.size() == antes;
        c("silencios: toda la pista se deshace de un solo paso", partio && un_paso);
    }
    // 8) varios clips de una vez con un solo paso de deshacer (como los clips marcados)
    {
        Editor e = con_clip(con_hueco());
        Clip segundo = e.pr.pistas[0].clips[0]; segundo.inicio = 200000; segundo.nombre = "otro.wav";
        e.pr.pistas[0].clips.push_back(segundo);
        size_t antes = e.pr.pistas[0].clips.size();
        e.guardar_estado();
        int n = 0;
        n += e.clip_partir_silencios(0, 1, -40, 200, true, false);
        n += e.clip_partir_silencios(0, 0, -40, 200, true, false);
        bool partio = n > 0 && e.pr.pistas[0].clips.size() > antes;
        bool un_paso = e.undo() && e.pr.pistas[0].clips.size() == antes;
        c("silencios: dos clips con un solo paso de deshacer", partio && un_paso);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
