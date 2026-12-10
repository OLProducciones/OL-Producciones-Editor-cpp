// Pruebas numericas del colchon de musica: la musica baja cuando habla la voz.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rms(const Audio& a, int64_t d, int64_t h) { double s = 0; int64_t n = 0; for (int64_t i = d; i < h && i < (int64_t)a.frames(); i++) { s += (double)a.d[2 * i] * a.d[2 * i]; n++; } return n ? std::sqrt(s / n) : 0; }
static double db(double x) { return 20 * std::log10(std::max(x, 1e-12)); }
// voz: dos trozos de tono fuerte; musica: tono suave constante
static Proyecto armar() {
    Proyecto pr; pr.sr = 44100;
    auto v = std::make_shared<Audio>(tono_prueba(44100, 2.0, 700, -20));
    for (int64_t i = 22050; i < 44100; i++) { v->d[2 * i] = 0; v->d[2 * i + 1] = 0; }   // el segundo medio segundo es silencio
    Pista pv; pv.nombre = "voz"; Clip cv; cv.fuente = v; cv.largo = (int64_t)v->frames(); pv.clips.push_back(cv); pr.pistas.push_back(pv);
    auto m = std::make_shared<Audio>(tono_prueba(44100, 2.0, 220, -6));
    Pista pm; pm.nombre = "musica"; Clip cm; cm.fuente = m; cm.largo = (int64_t)m->frames(); pm.clips.push_back(cm); pr.pistas.push_back(pm);
    return pr;
}
int main() {
    Proyecto pr = armar();
    Audio antes = pr.mezcla();
    // con la música sola, el nivel de la música en la pausa de la voz y con la voz
    c("colchon: toca la pista de música", colchon_musica(pr, 0, {1}, 12, -40, 20, 60) == 1);
    c("colchon: la música queda con sidechain de la voz", pr.pistas[1].sc.on && pr.pistas[1].sc.fuentes.size() == 1 && pr.pistas[1].sc.fuentes[0] == 0);
    Audio despues = pr.mezcla();
    double con_voz_antes = db(rms(antes, 5000, 20000)), con_voz_despues = db(rms(despues, 5000, 20000));
    double pausa_antes = db(rms(antes, 30000, 42000)), pausa_despues = db(rms(despues, 30000, 42000));
    printf("   con voz: %.1f dB antes, %.1f dB despues; en la pausa %.1f y %.1f\n", con_voz_antes, con_voz_despues, pausa_antes, pausa_despues);
    c("colchon: con la voz encima la musica baja", con_voz_antes - con_voz_despues > 4);
    c("colchon: en la pausa no cambia nada", std::fabs(pausa_antes - pausa_despues) < 1);
    Proyecto pr2 = armar();
    colchon_musica(pr2, 0, {1}, 20, -40, 20, 60);
    Audio mas = pr2.mezcla();
    c("colchon: con mas reduccion baja mas", db(rms(mas, 5000, 20000)) < con_voz_despues - 1);
    // casos raros
    Proyecto pr3 = armar();
    c("colchon: una pista que no existe no rompe", colchon_musica(pr3, 5, {1}, 12, -40, 30, 400) == 0);
    c("colchon: la voz no se pone el sidechain a sí misma", colchon_musica(pr3, 0, {0}, 12, -40, 30, 400) == 0);
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
