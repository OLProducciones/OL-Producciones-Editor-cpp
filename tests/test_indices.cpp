// Prueba de indices imposibles: ninguna operacion con una pista o un clip que no existe
// puede romper el programa ni tocar el proyecto. Devuelve "no hice nada" y listo.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
using namespace ol;

static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }

static std::string foto(const Proyecto& pr) {
    std::string dir = ol::ruta_temporal("ol_indices");
    std::error_code ec; std::filesystem::remove_all(dir, ec);
    std::string er;
    if (!guardar_proyecto(pr, dir, er)) return "ERROR " + er;
    std::vector<std::string> nombres;
    for (auto& f : std::filesystem::directory_iterator(dir, ec)) nombres.push_back(f.path().filename().string());
    std::sort(nombres.begin(), nombres.end());
    std::string s;
    for (auto& n : nombres) {
        FILE* f = fopen((std::string(dir) + "/" + n).c_str(), "rb");
        if (!f) return "ERROR sin archivo";
        unsigned long long h = 1469598103934665603ULL; unsigned long long tam = 0;
        char b[8192]; size_t le;
        while ((le = fread(b, 1, sizeof b, f)) > 0) { tam += le; for (size_t i = 0; i < le; i++) { h ^= (unsigned char)b[i]; h *= 1099511628211ULL; } }
        fclose(f); s += n + " " + std::to_string(tam) + " " + std::to_string(h) + "\n";
    }
    return s;
}

static std::shared_ptr<Audio> tono(double seg, double hz, double amp) {
    auto a = std::make_shared<Audio>(); a->sr = 44100;
    int64_t n = (int64_t)(seg * 44100); a->d.assign(n * 2, 0.f);
    for (int64_t i = 0; i < n; i++) { float v = (float)(amp * sin(2 * M_PI * hz * i / 44100.0)); a->d[i * 2] = v; a->d[i * 2 + 1] = v; }
    return a;
}

static Editor base() {
    Editor e; e.pr.sr = 44100;
    Pista a; a.nombre = "Voz";
    auto s1 = tono(2.0, 440, 0.4), s2 = tono(2.0, 550, 0.4);
    Clip c1; c1.fuente = s1; c1.largo = s1->frames(); c1.inicio = 0; c1.nombre = "uno";
    Clip c2; c2.fuente = s2; c2.largo = s2->frames(); c2.inicio = 4 * 44100; c2.nombre = "dos";
    a.clips = {c1, c2}; e.pr.pistas = {a};
    e.pr.marcadores = {{2 * 44100, "marca"}};
    return e;
}

int main() {
    // cada prueba: un nombre y una llamada con indices imposibles
    struct P { const char* nombre; std::function<bool(Editor&)> llamada; };
    std::vector<P> pruebas = {
        {"dividir", [](Editor& e) { return e.dividir(-1, 44100) || e.dividir(99, 44100) || e.dividir(0, -5); }},
        {"borrar clip", [](Editor& e) { return e.borrar_clip(-1, 0) || e.borrar_clip(99, 0) || e.borrar_clip(0, -1) || e.borrar_clip(0, 99); }},
        {"copiar clip", [](Editor& e) { return e.copiar_clip(-1, 0) || e.copiar_clip(0, 99); }},
        {"cortar clip", [](Editor& e) { return e.cortar_clip(-1, 0) || e.cortar_clip(0, 99); }},
        {"pegar", [](Editor& e) { return e.pegar(-1, 0) || e.pegar(99, 0); }},
        {"mover clip", [](Editor& e) { return e.mover_clip(-1, 0, 0) || e.mover_clip(0, 99, 0); }},
        {"duplicar clip", [](Editor& e) { return e.duplicar_clip(-1, 0) || e.duplicar_clip(0, 99); }},
        {"recortar clip", [](Editor& e) { return e.recortar_clip(-1, 0, 44100, true) || e.recortar_clip(0, 99, 44100, true); }},
        {"repetir clip", [](Editor& e) { return e.repetir_clip(-1, 0, 2) > 0 || e.repetir_clip(0, 99, 2) > 0; }},
        {"unir clips", [](Editor& e) { return e.unir_clips(-1) > 0 || e.unir_clips(99) > 0; }},
        {"ganancia del clip", [](Editor& e) { return e.clip_ganancia(-1, 0, -6) || e.clip_ganancia(0, 99, -6); }},
        {"normalizar el clip", [](Editor& e) { return e.clip_normalizar(-1, 0, -16, -1) || e.clip_normalizar(0, 99, -16, -1); }},
        {"recortar bordes", [](Editor& e) { return e.clip_recortar_bordes(-1, 0, -50) || e.clip_recortar_bordes(0, 99, -50); }},
        {"partir por silencios", [](Editor& e) { return e.clip_partir_silencios(-1, 0, -50, 100, false) > 0 || e.clip_partir_silencios(0, 99, -50, 100, false) > 0; }},
        {"quitar silencios de la pista", [](Editor& e) { return e.pista_quitar_silencios(-1, -50, 100, true) > 0 || e.pista_quitar_silencios(99, -50, 100, true) > 0; }},
        {"ajustar a los pulsos", [](Editor& e) { return e.ajustar_clip_a_pulsos(-1, 0) || e.ajustar_clip_a_pulsos(0, 99); }},
        {"dividir en marcadores", [](Editor& e) { return e.dividir_en_marcadores(-1) > 0 || e.dividir_en_marcadores(99) > 0; }},
        {"fundido cruzado", [](Editor& e) { return e.fundido_cruzado(-1, 0, 100) || e.fundido_cruzado(0, 99, 100); }},
        {"borrar pista", [](Editor& e) { return e.borrar_pista(-1) || e.borrar_pista(99); }},
        {"cambiar de toma", [](Editor& e) { return e.toma_ciclar(-1, 0, 1) || e.toma_ciclar(0, 99, 1); }},
        {"agregar toma", [](Editor& e) { return e.toma_agregar(-1, 0, tono(1, 300, 0.2), "x") || e.toma_agregar(0, 99, tono(1, 300, 0.2), "x"); }},
        {"borrar toma", [](Editor& e) { return e.toma_borrar(-1, 0) || e.toma_borrar(0, 99); }},
        {"toma original", [](Editor& e) { return e.toma_original(-1, 0) || e.toma_original(0, 99); }},
        {"empujar clip", [](Editor& e) { return e.empujar_clip(-1, 0, 100) || e.empujar_clip(0, 99, 100); }},
        {"deslizar clip", [](Editor& e) { return e.deslizar_clip(-1, 0, 100) || e.deslizar_clip(0, 99, 100); }},
        {"ajustar al marcador", [](Editor& e) { return e.ajustar_a_marcador(-1, 0) || e.ajustar_a_marcador(0, 99); }},
        {"insertar hueco", [](Editor& e) { return e.insertar_hueco(-1, 44100, 1000) > 0 || e.insertar_hueco(99, 44100, 1000) > 0; }},
        {"duplicar pista", [](Editor& e) { return e.duplicar_pista(-1) || e.duplicar_pista(99); }},
        {"cerrar huecos", [](Editor& e) { return e.cerrar_huecos(-1) > 0 || e.cerrar_huecos(99) > 0; }},
        {"congelar pista", [](Editor& e) { return e.congelar_pista(-1) || e.congelar_pista(99); }},
        {"descongelar pista", [](Editor& e) { return e.descongelar_pista(-1) || e.descongelar_pista(99); }},
        {"copiar la seleccion", [](Editor& e) { e.seleccionar(0, 44100); return e.seleccion_copiar(-1) || e.seleccion_copiar(99); }},
        {"quitar la seleccion", [](Editor& e) { e.seleccionar(0, 44100); return e.seleccion_quitar(99, false) > 0; }},
        {"marcar clip", [](Editor& e) { return e.marcar_alternar(-1, 0) != -1 || e.marcar_alternar(0, 99) != -1; }},
        {"marcar clip en una posicion", [](Editor& e) { return e.marcar_clip_en(-1, 0) != -1 || e.marcar_clip_en(99, 0) != -1; }},
        {"esta marcado", [](Editor& e) { return e.esta_marcado(-1, 0) || e.esta_marcado(0, 99); }},
    };
    for (auto& p : pruebas) {
        Editor e = base();
        std::string antes = foto(e.pr);
        bool hizo_algo = p.llamada(e);
        bool igual = (foto(e.pr) == antes);
        bool bien = !hizo_algo && igual;
        if (!bien) printf("   (hizo_algo=%d proyecto_igual=%d)\n", (int)hizo_algo, (int)igual);
        c((std::string("indice imposible: ") + p.nombre).c_str(), bien);
    }
    {   // pista -1 quiere decir "todas las pistas", como dice la ayuda de la orden
        Editor e = base();
        e.seleccionar(0, 44100);
        std::string antes = foto(e.pr);
        bool quito = e.seleccion_quitar(-1, false) > 0;
        bool cambio = foto(e.pr) != antes;
        bool volvio = e.undo() && foto(e.pr) == antes;
        c("quitar la seleccion: pista -1 es todas las pistas y se deshace", quito && cambio && volvio);
    }
    // el proyecto sigue usable despues de todos los intentos fallidos
    {
        Editor e = base();
        for (auto& p : pruebas) p.llamada(e);
        c("indice imposible: el proyecto sigue entero y se puede editar",
          e.pr.pistas.size() == 1 && e.pr.pistas[0].clips.size() == 2 && e.dividir(0, 44100) && e.pr.pistas[0].clips.size() == 3);
        c("indice imposible: el deshacer no acumulo pasos vacios", e.undo() && !e.undo());
    }
    printf("\nRESULTADO: %d ok, %d fallas\n", ok, mal);
    return mal ? 1 : 0;
}
