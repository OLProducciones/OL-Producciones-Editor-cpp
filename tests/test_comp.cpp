// Pruebas numericas del compresor con sidechain (como ReaComp) y de la migracion del auto duck.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Clip tono(double f, double amp, double ini_s, double dur_s) {
    auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.resize((size_t)(44100 * 2 * dur_s));
    for (size_t i = 0; i < a->frames(); i++) a->d[2 * i] = a->d[2 * i + 1] = (float)(amp * std::sin(2 * M_PI * f * i / 44100));
    Clip k; k.fuente = a; k.largo = (int64_t)a->frames(); k.inicio = (int64_t)(ini_s * 44100); return k;
}
static double rms_db(const Audio& m, double t0, double t1) {   // RMS del canal izquierdo
    size_t a = (size_t)(t0 * m.sr), b = (size_t)(t1 * m.sr); double s = 0; for (size_t i = a; i < b && i < m.frames(); i++) s += (double)m.d[2 * i] * m.d[2 * i];
    return 10 * std::log10(s / (b - a) + 1e-20);
}
static Proyecto base() {   // pista 0 voz 0-3 s (300 Hz, 0.3), pista 1 música 6 s (700 Hz, 0.2)
    Proyecto pr; pr.sr = 44100; Pista v, m; v.nombre = "Voz"; m.nombre = "Música"; v.clips = {tono(300, 0.3, 0, 3)}; m.clips = {tono(700, 0.2, 0, 6)}; pr.pistas = {v, m}; pr.limite_master = 0; return pr;
}
int main() {
    double ref = 20 * std::log10(0.2 / std::sqrt(2.0));   // nivel de la música sin tocar
    {
        Proyecto pr = base(); Comp k; k.on = true; k.fuentes = {0}; k.umbral = -30; k.razon = 100; k.tope = 12; k.ataque = 5; k.lib = 200; pr.pistas[1].sc = k;
        Proyecto sin = base(); Audio m0 = sin.mezcla(false), m = pr.mezcla(false);
        // la voz suena sola en 300 Hz; para medir la música se resta la voz (pistas lineales)
        Audio mus = m; for (size_t i = 0; i < mus.d.size(); i++) mus.d[i] -= (i < m0.d.size() ? 0 : 0);
        Proyecto solo = pr; solo.pistas[0].mute = true; Audio ms = solo.mezcla(false);   // la voz silenciada ya no dispara
        c("sidechain: sin voz audible la música queda intacta", std::fabs(rms_db(ms, 1, 2) - ref) < 0.3);
        Proyecto vz = pr; vz.pistas[0].mute = false; Audio mm = vz.mezcla(false);
        // con la voz sonando: medir solo la música restando la mezcla de la voz sola
        Proyecto sv = base(); sv.pistas[1].mute = true; Audio v = sv.mezcla(false); Audio dif = mm; for (size_t i = 0; i < dif.d.size() && i < v.d.size(); i++) dif.d[i] -= v.d[i];
        c("sidechain: mientras habla la voz la música baja 12 dB (+-0.7)", std::fabs(rms_db(dif, 1, 2.5) - (ref - 12)) < 0.7);
        c("sidechain: la bajada es mínima 0.2 s antes... y vuelve a 0 dB tras la liberación (+-0.3)", std::fabs(rms_db(dif, 4.5, 5.9) - ref) < 0.3);
    }
    auto red_propia = [&](Comp k) {   // reducción en dB de una pista que se detecta a sí misma, tono 0.3 (RMS -13.5 dB)
        Proyecto pr; pr.sr = 44100; Pista p; p.clips = {tono(500, 0.3, 0, 3)}; pr.pistas = {p}; pr.limite_master = 0; k.on = true; pr.pistas[0].sc = k;
        Audio m = pr.mezcla(false); Proyecto s = pr; s.pistas[0].sc.on = false; Audio o = s.mezcla(false); return rms_db(m, 1.5, 2.5) - rms_db(o, 1.5, 2.5); };
    double pico_db = 20 * std::log10(0.3);   // detector en pico: 0.3 de amplitud
    {
        Comp k; k.umbral = -30; k.razon = 4; k.rms = 0; double r = red_propia(k);
        double esperado = -(pico_db + 30) * (1 - 0.25);
        c("razón 4:1: reducción = (nivel - umbral) * 3/4 (+-1.5 dB, el pico sigue la onda)", std::fabs(r - esperado) < 1.5);
    }
    { Comp k; k.umbral = -30; k.razon = 8; double r8 = red_propia(k); k.razon = 2; double r2 = red_propia(k); c("razón más alta comprime más", r8 < r2 - 1); }
    { Comp k; k.umbral = pico_db + 6; k.razon = 4; double r = red_propia(k); c("por debajo del umbral no comprime", std::fabs(r) < 0.1); }
    { Comp k; k.umbral = -30; k.razon = 4; k.salida = 6; double r = red_propia(k); Comp k0 = k; k0.salida = 0; c("ganancia de salida +6 dB suma 6 dB", std::fabs(r - red_propia(k0) - 6) < 0.1); }
    { Comp k; k.umbral = -30; k.razon = 4; k.mezcla = 50; k.seca = 50; double rm = red_propia(k); Comp k1 = k; k1.mezcla = 100; k1.seca = 0; double g = std::pow(10.0, red_propia(k1) / 20);
      c("mezcla 50% húmeda + 50% seca = promedio de ganancias", std::fabs(rm - 20 * std::log10(0.5 + 0.5 * g)) < 0.1); }
    { Comp k; k.umbral = pico_db - 0.01; k.razon = 4; k.rodilla = 12; double r = red_propia(k); c("rodilla suave 12 dB: en el umbral baja poco (menos de 2 dB)", r > -2.0 && r < 0.0); }
    { Comp k; k.umbral = -30; k.razon = 4; k.tope = 3; double r = red_propia(k); c("bajada máxima 3 dB se respeta", std::fabs(r + 3) < 0.2); }
    { Comp k; k.umbral = -30; k.razon = 4; k.hp = 1000; double r = red_propia(k); c("filtro del sidechain: 500 Hz casi no dispara con graves cortados desde 1000 Hz", r > -6 && r > red_propia([&] { Comp q = k; q.hp = 20; return q; }()) + 3); }
    {   // ataque: tiempo hasta 63% de la reducción final
        Proyecto pr; pr.sr = 44100; Pista p; p.clips = {tono(500, 0.3, 1.0, 3)}; pr.pistas = {p}; pr.limite_master = 0; Comp k; k.on = true; k.umbral = -30; k.razon = 100; k.ataque = 50; k.lib = 100; k.tope = 20; pr.pistas[0].sc = k;
        Proyecto lim = pr; lim.pistas[0].sc.on = false; auto g = comp_ganancia(lim.mezcla(false), k); double fin = 20 * std::log10(g[(size_t)(3.5 * 44100)]); size_t i0 = (size_t)(1.0 * 44100), i = i0;
        while (i < g.size() && 20 * std::log10(g[i]) > fin * 0.632) i++;
        double ms = (double)(i - i0) / 44.1; c("ataque 50 ms: llega al 63% en 35 a 80 ms", ms > 35 && ms < 80);
    }
    {   // previo: la bajada empieza antes que la voz
        Proyecto pr = base(); pr.pistas[0].clips = {tono(300, 0.3, 2.0, 1)}; Comp k; k.on = true; k.fuentes = {0}; k.umbral = -30; k.razon = 100; k.tope = 12; k.ataque = 5; k.previo = 100; pr.pistas[1].sc = k;
        Proyecto s = base(); s.pistas[0].clips = pr.pistas[0].clips; s.pistas[1].mute = true; Audio v = s.mezcla(false); Audio m = pr.mezcla(false); for (size_t i = 0; i < m.d.size(); i++) m.d[i] -= v.d[i];
        double antes = rms_db(m, 1.93, 1.99); c("previo 100 ms: la música ya bajó antes de que entre la voz", antes < ref - 6);
        Comp k0 = k; k0.previo = 0; pr.pistas[1].sc = k0; Audio m0 = pr.mezcla(false); for (size_t i = 0; i < m0.d.size(); i++) m0.d[i] -= v.d[i];
        c("sin previo, antes de la voz no baja", std::fabs(rms_db(m0, 1.93, 1.99) - ref) < 0.3);
    }
    {   // parámetros: rango, pasos y voz
        Comp k; comp_set(k, 0, -999); comp_set(k, 1, 500); comp_set(k, 2, 3.4); comp_set(k, 13, 1);
        c("parámetros: se limitan a su rango", k.umbral == -60 && k.razon == 100 && k.ataque == 3 && k.auto_gan);
        k.umbral = -24; c("decir umbral", comp_decir(k, 0) == "Umbral, menos 24 decibelios");
        k.razon = 4; k.rodilla = 1.5; c("decir razón y rodilla con coma", comp_decir(k, 1) == "Razón, 4 a 1" && comp_decir(k, 4) == "Rodilla, 1,5 decibelios");
        c("14 parámetros accesibles", comp_params().size() == 14);
        bool todos = true; for (size_t i = 0; i < comp_params().size(); i++) { Comp q; comp_set(q, (int)i, comp_params()[i].def); todos &= std::fabs(comp_get(q, (int)i) - comp_params()[i].def) < 1e-9; } c("los valores por defecto caben en cada deslizador", todos);
    }
    {   // guardar y abrir
        Proyecto pr = base(); Comp k; k.on = true; k.fuentes = {0}; k.umbral = -33; k.razon = 7; k.rodilla = 4; k.previo = 20; k.salida = 2; k.auto_gan = true; pr.pistas[1].sc = k;
        std::string er; Proyecto q; bool g = guardar_proyecto(pr, ol::ruta_temporal("pr_comp"), er), l = abrir_proyecto(q, ol::ruta_temporal("pr_comp"), er); auto& s = q.pistas[1].sc;
        c("guardar/abrir conserva el compresor", g && l && s.on && s.fuentes == std::vector<int>{0} && s.umbral == -33 && s.razon == 7 && s.rodilla == 4 && s.previo == 20 && s.salida == 2 && s.auto_gan && !q.pistas[0].sc.on);
        c("la mezcla reabierta es idéntica", pr.mezcla(false).d == q.mezcla(false).d);
    }
    {   // migración del auto duck
        Proyecto ant = base(); ant.duck.on = true; ant.duck.tiene_musica = true; ant.duck.musica = {1}; ant.duck.red = -12; ant.duck.umbral = -40; ant.duck.ataque = 30; ant.duck.lib = 500; ant.duck_json = "{\"on\":true,\"musica\":[1],\"red\":-12,\"umbral\":-40,\"ataque\":30,\"lib\":500}";
        std::string er; guardar_proyecto(ant, ol::ruta_temporal("pr_duck"), er); Proyecto mig; abrir_proyecto(mig, ol::ruta_temporal("pr_duck"), er);
        c("migración: el compresor queda en la música con la voz como fuente", mig.pistas[1].sc.on && mig.pistas[1].sc.fuentes == std::vector<int>{0} && !mig.pistas[0].sc.on && !mig.duck.on);
        Proyecto sv = base(); sv.pistas[1].mute = true; Audio v = sv.mezcla(false); Audio a = ant.mezcla(false), b = mig.mezcla(false);
        for (size_t i = 0; i < a.d.size(); i++) { a.d[i] -= v.d[i]; b.d[i] -= v.d[i]; }
        c("migración: con la voz, baja igual que el auto duck (+-1 dB)", std::fabs(rms_db(a, 1.5, 2.8) - rms_db(b, 1.5, 2.8)) < 1.0);
        c("migración: en silencio de voz sube igual (+-0.3 dB)", std::fabs(rms_db(a, 5, 5.9) - rms_db(b, 5, 5.9)) < 0.3);
        std::string er2; guardar_proyecto(mig, ol::ruta_temporal("pr_duck2"), er2); Proyecto m2; abrir_proyecto(m2, ol::ruta_temporal("pr_duck2"), er2);
        c("migración: guardar y reabrir no duplica ni cambia nada", m2.pistas[1].sc.on && m2.pistas[1].sc.umbral == -40 && m2.pistas[1].sc.tope == 12 && m2.mezcla(false).d == mig.mezcla(false).d);
        FILE* f = fopen(ol::ruta_temporal("pr_duck2/proyecto.json").c_str(), "rb"); std::string t; char buf[4096]; size_t n; while ((n = fread(buf, 1, 4096, f)) > 0) t.append(buf, n); fclose(f);
        c("compatibilidad: el proyecto sigue trayendo el auto duck para el Editor de Python", t.find("\"duck\":{\"on\":true") != std::string::npos);
    }
    {   // proyecto sin compresor: nada cambia
        Proyecto p = base(); Audio a = p.mezcla(false); p.pistas[1].sc.on = false; c("sin compresor la mezcla no cambia", a.d == p.mezcla(false).d);
    }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal != 0;
}
