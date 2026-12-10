// Pruebas numericas de: dividir en marcadores, fundido cruzado, mezclar todo y tono de prueba.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <filesystem>
using namespace ol;
static int ok = 0, mal = 0;
static void chk(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Audio tono(double s, double amp, double hz, int sr) { return tono_prueba(sr, s, hz, 20 * std::log10(amp)); }
int main() {
    // 1) tono de prueba
    {
        Audio a = tono_prueba(44100, 1.0, 440, -6);
        c("tono: dura lo pedido", std::llabs((int64_t)a.frames() - 44100) < 2);
        double pico = 0; for (float f : a.d) pico = std::max(pico, (double)std::fabs(f));
        c("tono: el nivel es el pedido", std::fabs(20 * std::log10(pico) + 6) < 0.1);
        // cuenta de cruces por cero para ver la frecuencia
        int cruces = 0; for (size_t i = 1; i < a.frames(); i++) if ((a.d[2 * (i - 1)] < 0) != (a.d[2 * i] < 0)) cruces++;
        c("tono: la frecuencia es la pedida", std::llabs((int64_t)(cruces / 2) - 440) < 3);
        c("tono: cero segundos no rompe", tono_prueba(44100, 0, 440, -6).frames() == 0);
    }
    // 2) dividir en marcadores
    {
        Editor e; e.pr.sr = 44100; Pista p; p.nombre = "A";
        auto s = std::make_shared<Audio>(tono(2.0, 0.3, 300, 44100));
        Clip k; k.fuente = s; k.largo = (int64_t)s->frames(); p.clips.push_back(k); e.pr.pistas.push_back(p);
        e.marcador_agregar(22050, "uno"); e.marcador_agregar(44100, "dos"); e.marcador_agregar(88200, "afuera");
        int cortes = e.dividir_en_marcadores(0);
        c("marcadores: corta en los dos marcadores de adentro", cortes == 2);
        c("marcadores: quedan tres clips", e.pr.pistas[0].clips.size() == 3);
        c("marcadores: los cortes caen justo", e.pr.pistas[0].clips[1].inicio == 22050 && e.pr.pistas[0].clips[2].inicio == 44100);
        c("marcadores: los pedazos suman el original", e.pr.pistas[0].clips[0].largo + e.pr.pistas[0].clips[1].largo + e.pr.pistas[0].clips[2].largo == (int64_t)s->frames());
        c("marcadores: se puede deshacer", e.undo() && e.pr.pistas[0].clips.size() == 1);
        Editor ed2; ed2.pr.sr = 44100; Pista q; q.nombre = "sin marcas";
        auto s2 = std::make_shared<Audio>(tono(1.0, 0.3, 300, 44100));
        Clip k2; k2.fuente = s2; k2.largo = 44100; q.clips.push_back(k2); ed2.pr.pistas.push_back(q);
        c("marcadores: sin marcadores no corta", ed2.dividir_en_marcadores(0) == 0 && ed2.pr.pistas[0].clips.size() == 1);
    }
    // 3) fundido cruzado
    {
        Editor e; e.pr.sr = 44100;
        auto s1 = std::make_shared<Audio>(tono(1.0, 0.3, 300, 44100)), s2 = std::make_shared<Audio>(tono(1.0, 0.3, 500, 44100));
        Pista p; p.nombre = "A";
        Clip a; a.fuente = s1; a.largo = 44100; p.clips.push_back(a);
        Clip b; b.fuente = s2; b.largo = 44100; b.inicio = 44100; p.clips.push_back(b);
        e.pr.pistas.push_back(p);
        int64_t fin_antes = e.pr.pistas[0].clips[1].fin();
        bool bien = e.fundido_cruzado(0, 0, 4410);
        auto& cs = e.pr.pistas[0].clips;
        c("cruzado: se hace", bien);
        c("cruzado: el de atrás se adelanta 100 ms", cs[1].inicio == 44100 - 4410);
        c("cruzado: el primero se apaga al final", cs[0].fin_out == 4410);
        c("cruzado: el segundo entra con fundido", cs[1].fin_in == 4410);
        c("cruzado: el audio se acorta lo que se pisan", cs[1].fin() == fin_antes - 4410);
        // la suma en el cruce no se va al doble ni queda muerta
        Audio m = e.pr.mezcla(false);
        double en_cruce = 0, antes = 0;
        for (int64_t i = 44100 - 2205; i < 44100 - 2205 + 1000; i++) en_cruce = std::max(en_cruce, (double)std::fabs(m.d[2 * i]));
        for (int64_t i = 1000; i < 2000; i++) antes = std::max(antes, (double)std::fabs(m.d[2 * i]));
        c("cruzado: en el cruce el nivel no se dispara", en_cruce < antes * 1.6);
        printf("   pico antes %.3f, en el cruce %.3f\n", antes, en_cruce);
        c("cruzado: se puede deshacer", e.undo() && e.pr.pistas[0].clips[1].inicio == 44100);
        c("cruzado: en el último clip no hay con quién fundir", !e.fundido_cruzado(0, 1, 1000));
    }
    // 4) mezclar todo
    {
        Editor e; e.pr.sr = 44100;
        for (int k = 0; k < 2; k++) {
            auto s = std::make_shared<Audio>(tono(1.0, 0.2, 300 + 200 * k, 44100));
            Pista p; p.nombre = "P" + std::to_string(k + 1);
            Clip c; c.fuente = s; c.largo = 44100; p.clips.push_back(c); e.pr.pistas.push_back(p);
        }
        Audio antes = e.pr.mezcla();
        int nv = e.mezclar_todo();
        c("mezclar: devuelve la pista nueva", nv == 2);
        c("mezclar: la pista nueva tiene un clip del largo de la mezcla", e.pr.pistas[nv].clips.size() == 1 && e.pr.pistas[nv].clips[0].largo == (int64_t)antes.frames());
        c("mezclar: las otras pistas quedan silenciadas", e.pr.pistas[0].mute && e.pr.pistas[1].mute);
        Audio despues = e.pr.mezcla();
        double peor = 0;
        for (size_t i = 0; i < antes.d.size() && i < despues.d.size(); i++) peor = std::max(peor, (double)std::fabs(antes.d[i] - despues.d[i]));
        c("mezclar: la mezcla nueva suena igual que la de antes", peor < 1e-4);
        printf("   diferencia maxima %.6f\n", peor);
        c("mezclar: se puede deshacer", e.undo() && e.pr.pistas.size() == 2);
    }
    // 5) la pista armada se guarda y se lee con el proyecto
    {
        namespace fs = std::filesystem;
        fs::path base = fs::temp_directory_path() / "ol_prueba_armada";
        fs::remove_all(base);
        Proyecto pr; pr.sr = 44100;
        auto s = std::make_shared<Audio>(tono(0.2, 0.2, 300, 44100));
        Pista p; p.nombre = "voz"; p.armada = true; Clip c; c.fuente = s; c.largo = (int64_t)s->frames(); p.clips.push_back(c);
        pr.pistas.push_back(p);
        Pista q; q.nombre = "musica"; pr.pistas.push_back(q);
        std::string err;
        bool g = guardar_proyecto(pr, base.string(), err);
        Proyecto leido;
        bool a = g && abrir_proyecto(leido, base.string(), err);
        chk("armada: se guarda y vuelve armada", a && leido.pistas.size() == 2 && leido.pistas[0].armada && !leido.pistas[1].armada);
        fs::remove_all(base);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
