// Pruebas numericas del wipe, de volver a la toma original y de la duración del programa.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static double rms(const Audio& a, int64_t d, int64_t h) { double s = 0; int64_t n = 0; for (int64_t i = d; i < h && i < (int64_t)a.frames(); i++) { s += (double)a.d[2 * i] * a.d[2 * i]; n++; } return n ? std::sqrt(s / n) : 0; }
int main() {
    // 1) wipe
    {
        Audio w = wipe_generar(44100, 1.0, 400, 6000);
        c("wipe: dura lo pedido", std::llabs((int64_t)w.frames() - 44100) < 2);
        double pico = 0; for (float f : w.d) pico = std::max(pico, (double)std::fabs(f));
        c("wipe: no satura", pico > 0.05 && pico < 0.99);
        double ini = rms(w, 0, 2000), medio = rms(w, 20000, 24000), fin = rms(w, 42000, 44000);
        c("wipe: entra suave, crece en el medio y sale suave", ini < medio * 0.6 && fin < medio * 0.6);
        printf("   inicio %.3f, medio %.3f, final %.3f\n", ini, medio, fin);
        c("wipe: cero segundos no rompe", wipe_generar(44100, 0, 400, 6000).frames() == 0);
        auto cruces = [](const Audio& x, int64_t d, int64_t h) { int n = 0; for (int64_t i = d + 1; i < h; i++) if ((x.d[2 * (i - 1)] < 0) != (x.d[2 * i] < 0)) n++; return n; };
        Audio sube = wipe_generar(44100, 1.0, 300, 8000);
        int ini_c = cruces(sube, 2000, 12000), fin_c = cruces(sube, 32000, 42000);
        c("wipe: el barrido sube de frecuencia", fin_c > ini_c * 2);
        printf("   cruces al principio %d, al final %d\n", ini_c, fin_c);
        Audio baja = wipe_generar(44100, 1.0, 8000, 300);
        c("wipe: el barrido también puede bajar", cruces(baja, 2000, 12000) > cruces(baja, 32000, 42000) * 2);
    }
    // 2) volver a la toma original
    {
        Editor e; e.pr.sr = 44100;
        auto base = std::make_shared<Audio>(tono_prueba(44100, 0.5, 300, -12));
        auto otra = std::make_shared<Audio>(tono_prueba(44100, 0.5, 600, -12));
        Pista p; p.nombre = "A"; Clip k; k.fuente = base; k.largo = (int64_t)base->frames(); p.clips.push_back(k);
        e.pr.pistas.push_back(p);
        c("toma original: al principio no hay nada que volver", !e.toma_original(0, 0));
        e.toma_agregar(0, 0, otra, "Toma 2");
        e.toma_ciclar(0, 0, 1);
        c("toma original: después de cambiar estamos en la otra toma", e.pr.pistas[0].clips[0].toma_nombre == "Toma 2");
        c("toma original: vuelve a la Toma 1", e.toma_original(0, 0) && e.pr.pistas[0].clips[0].toma_nombre == "Toma 1");
        c("toma original: el audio vuelve a ser el original", e.pr.pistas[0].clips[0].fuente == base);
    }
    // 3) duración del programa en la configuración
    {
        Config a; a.programa_s = 1800;
        Config b; config_leer(config_serializar(a), b);
        c("programa: la duración vuelve igual", b.programa_s == 1800);
        Config d; config_leer("programa=0\n", d);
        c("programa: se puede dejar sin definir", d.programa_s == 0);
        Config f; config_leer("programa=99999\n", f);
        c("programa: una duración absurda no entra", f.programa_s == 0);
    }
    // 4) convertir a mono
    {
        Audio a; a.sr = 44100; a.d = {0.4f, 0.2f, -0.4f, 0.2f};
        convertir_mono(a);
        c("mono: los dos canales quedan iguales", a.d[0] == a.d[1] && a.d[2] == a.d[3]);
        c("mono: el nivel es el promedio", std::fabs(a.d[0] - 0.3f) < 1e-6 && std::fabs(a.d[2] + 0.1f) < 1e-6);
        Audio v; convertir_mono(v);
        c("mono: audio vacío no rompe", v.frames() == 0);
    }
    // 5) norma de emisión en la configuración
    {
        Config a; a.norma = 2;
        Config b; config_leer(config_serializar(a), b);
        c("norma: la elegida vuelve igual", b.norma == 2);
        Config d; config_leer("norma=5\n", d);
        c("norma: una norma que no existe no entra", d.norma == 0);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
