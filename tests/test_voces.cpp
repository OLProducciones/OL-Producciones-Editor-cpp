// Pruebas numericas de separar la voz del fondo y quitar la voz principal.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <random>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rms(const Audio& a, int64_t desde, int64_t hasta) {
    double s = 0; int64_t n = 0;
    for (int64_t i = desde; i < hasta && i < (int64_t)a.frames(); i++) { s += (double)a.d[2 * i] * a.d[2 * i]; n++; }
    return n ? std::sqrt(s / n) : 0;
}
static double db(double x) { return 20 * std::log10(std::max(x, 1e-12)); }
// voz centrada (igual en los dos canales) en el primer segundo; musica corrida a la izquierda en el segundo
static Audio con_voz_y_musica() {
    Audio a; a.sr = 44100; size_t n = 44100 * 2; a.d.assign(n * 2, 0.f);
    for (size_t i = 0; i < 44100; i++) { float v = (float)(0.3 * sin(2 * M_PI * 700 * i / 44100)); a.d[2 * i] = v; a.d[2 * i + 1] = v; }
    for (size_t i = 44100; i < n; i++) a.d[2 * i] = (float)(0.3 * sin(2 * M_PI * 220 * i / 44100));   // solo izquierda
    return a;
}
int main() {
    Audio a = con_voz_y_musica();
    // 1) las dos pistas juntas devuelven el original
    {
        Audio v, f;
        separar_voces(a, v, f, 1.0);
        double peor = 0;
        for (size_t i = 0; i < a.d.size(); i++) peor = std::max(peor, (double)std::fabs(v.d[i] + f.d[i] - a.d[i]));
        c("voces: voz mas fondo devuelve el original", peor < 1e-5);
        c("voces: las dos pistas duran lo mismo", v.frames() == a.frames() && f.frames() == a.frames());
    }
    // 2) la voz queda en su pista y el fondo en la otra
    {
        Audio v, f;
        separar_voces(a, v, f, 1.0);
        double voz_en_voz = db(rms(v, 5000, 40000)), voz_en_fondo = db(rms(f, 5000, 40000));
        c("voces: la voz queda en la pista de voz", std::fabs(voz_en_voz - db(rms(a, 5000, 40000))) < 0.5);
        c("voces: la voz casi no queda en el fondo", voz_en_voz - voz_en_fondo > 40);
        printf("   voz %.1f dB en su pista, %.1f dB en el fondo\n", voz_en_voz, voz_en_fondo);
        double mus_en_fondo = db(rms(f, 50000, 80000)), mus_en_voz = db(rms(v, 50000, 80000));
        c("voces: la musica corrida queda en el fondo", mus_en_fondo > -30);
        printf("   musica %.1f dB en el fondo, %.1f dB en la voz\n", mus_en_fondo, mus_en_voz);
    }
    // 3) la fuerza refuerza la voz en su pista
    {
        Audio v1, f1, v2, f2;
        separar_voces(a, v1, f1, 1.0);
        separar_voces(a, v2, f2, 1.5);
        c("voces: la fuerza sube la voz", db(rms(v2, 5000, 40000)) - db(rms(v1, 5000, 40000)) > 3);
    }
    // 3b) limpiar la pista de voz con la del fondo: se va la musica corrida, la voz queda
    {
        Audio v, f;
        separar_voces(a, v, f, 1.0);
        double mus_antes = db(rms(v, 50000, 80000)), voz_antes = db(rms(v, 5000, 40000));
        limpiar_voz(v, f, 1.0);
        double mus_despues = db(rms(v, 50000, 80000)), voz_despues = db(rms(v, 5000, 40000));
        c("limpiar voz: la musica que estaba a un lado se va de la pista de voz", mus_antes - mus_despues > 8);
        c("limpiar voz: la voz se mantiene", std::fabs(voz_antes - voz_despues) < 2.0);
        printf("   musica %.1f a %.1f dB, voz %.1f a %.1f dB\n", mus_antes, mus_despues, voz_antes, voz_despues);
        Audio v2, f2;
        separar_voces(a, v2, f2, 1.0);
        limpiar_voz(v2, f2, 0.0);
        c("limpiar voz: con fuerza cero no toca nada", std::fabs(rms(v2, 50000, 80000) - rms(v, 50000, 80000)) > 0.0);
        Audio vacio;
        Audio vv; limpiar_voz(vv, vacio, 0.7);
        c("limpiar voz: audios vacios no rompen", vv.frames() == 0);
    }
    // 4) quitar la voz principal
    {
        Audio b = a;
        quitar_voz(b, 1.0);
        double voz_antes = db(rms(a, 5000, 40000)), voz_despues = db(rms(b, 5000, 40000));
        c("quitar voz: la voz centrada casi desaparece", voz_antes - voz_despues > 40);
        double mus_antes = db(rms(a, 50000, 80000)), mus_despues = db(rms(b, 50000, 80000));
        c("quitar voz: la musica de un lado se mantiene", std::fabs(mus_antes - mus_despues) < 1.0);
        printf("   voz %.1f a %.1f dB, musica %.1f a %.1f dB\n", voz_antes, voz_despues, mus_antes, mus_despues);
        Audio suave = a;
        quitar_voz(suave, 0.5);
        c("quitar voz: con media fuerza queda algo de voz", db(rms(suave, 5000, 40000)) > voz_despues + 3);
    }
    // 5) audios raros no rompen
    {
        Audio vacio; vacio.sr = 44100; Audio v, f;
        separar_voces(vacio, v, f, 1.0);
        c("voces: audio vacio no rompe", v.frames() == 0 && f.frames() == 0);
        Audio mono; mono.sr = 44100; mono.d.assign(1000 * 2, 0.1f);
        Audio v2, f2;
        separar_voces(mono, v2, f2, 1.0);
        c("voces: un audio igual en los dos canales queda todo en la voz", std::fabs(rms(f2, 0, 1000)) < 1e-6 && rms(v2, 0, 1000) > 0.09);
        Audio q = mono; quitar_voz(q, 1.0);
        c("quitar voz: un audio igual en los dos canales queda en silencio", std::fabs(q.d[0]) < 1e-6);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
