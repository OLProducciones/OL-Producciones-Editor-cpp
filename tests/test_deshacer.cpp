// Prueba de "todo cambio de audio se puede deshacer": cada operacion se aplica,
// se guarda el proyecto en texto, se deshace y se compara el texto guardado.
// Si el proyecto vuelve identico, el deshacer cubre esa operacion.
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

// huella del proyecto guardado: el texto y el contenido de cada archivo de audio,
// asi se detectan tambien los cambios que se hacen dentro del audio del clip
static std::string foto(const Proyecto& pr) {
    std::string dir = ol::ruta_temporal("ol_deshacer");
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
        while ((le = fread(b, 1, sizeof b, f)) > 0) {
            tam += le;
            for (size_t i = 0; i < le; i++) { h ^= (unsigned char)b[i]; h *= 1099511628211ULL; }
        }
        fclose(f);
        s += n + " " + std::to_string(tam) + " " + std::to_string(h) + "\n";
    }
    return s;
}

static std::shared_ptr<Audio> tono(double seg, double hz, double amp, double silencio_medio = 0.0) {
    auto a = std::make_shared<Audio>(); a->sr = 44100;
    int64_t n = (int64_t)(seg * 44100);
    a->d.assign(n * 2, 0.f);
    for (int64_t i = 0; i < n; i++) {
        bool mudo = false;
        if (silencio_medio > 0) {
            int64_t desde = n / 2 - (int64_t)(silencio_medio * 44100 / 2), hasta = n / 2 + (int64_t)(silencio_medio * 44100 / 2);
            if (i >= desde && i < hasta) mudo = true;
        }
        float v = mudo ? 0.f : (float)(amp * sin(2 * M_PI * hz * i / 44100.0));
        a->d[i * 2] = v; a->d[i * 2 + 1] = v;
    }
    return a;
}

// proyecto de base: dos pistas, clips pegados y separados, un marcador y una region
static Editor base() {
    Editor e; e.pr.sr = 44100; e.pr.bpm = 120;
    Pista a; a.nombre = "Voz";
    auto s1 = tono(2.0, 440, 0.4), s2 = tono(2.0, 550, 0.4), s3 = tono(3.0, 660, 0.4, 1.0);
    Clip c1; c1.fuente = s1; c1.largo = s1->frames(); c1.inicio = 0; c1.nombre = "uno";
    Clip c2; c2.fuente = s2; c2.largo = s2->frames(); c2.inicio = 2 * 44100; c2.nombre = "dos";
    Clip c3; c3.fuente = s3; c3.largo = s3->frames(); c3.inicio = 6 * 44100; c3.nombre = "tres";
    a.clips = {c1, c2, c3};
    Pista b; b.nombre = "Musica";
    auto s4 = tono(2.0, 220, 0.3);
    Clip c4; c4.fuente = s4; c4.largo = s4->frames(); c4.inicio = 6 * 44100; c4.nombre = "cuatro";
    b.clips = {c4};
    e.pr.pistas = {a, b};
    e.pr.marcadores = {{3 * 44100, "marca"}};
    e.pr.regiones = {{0, 44100, "region"}};
    return e;
}

struct Caso { const char* nombre; std::function<void(Editor&)> preparar; std::function<bool(Editor&)> hacer; };

int main() {
    std::vector<Caso> casos = {
        {"deshacer: dividir un clip", nullptr, [](Editor& e) { return e.dividir(0, 44100); }},
        {"deshacer: borrar un clip", nullptr, [](Editor& e) { return e.borrar_clip(0, 0); }},
        {"deshacer: cortar un clip", nullptr, [](Editor& e) { return e.cortar_clip(0, 0); }},
        {"deshacer: pegar un clip", nullptr, [](Editor& e) { e.copiar_clip(0, 0); return e.pegar(0, 9 * 44100); }},
        {"deshacer: mover un clip", nullptr, [](Editor& e) { return e.mover_clip(0, 0, 44100); }},
        {"deshacer: duplicar un clip", nullptr, [](Editor& e) { return e.duplicar_clip(0, 2); }},
        {"deshacer: recortar un clip", nullptr, [](Editor& e) { return e.recortar_clip(0, 0, 44100, true); }},
        {"deshacer: repetir un clip", nullptr, [](Editor& e) { return e.repetir_clip(0, 2, 2) > 0; }},
        {"deshacer: unir dos clips pegados", nullptr, [](Editor& e) { return e.unir_clips(0) > 0; }},
        {"deshacer: ganancia del clip", nullptr, [](Editor& e) { return e.clip_ganancia(0, 0, -6.0); }},
        {"deshacer: normalizar el clip", nullptr, [](Editor& e) { return e.clip_normalizar(0, 0, -16.0, -1.0); }},
        {"deshacer: recortar los bordes",
            [](Editor& e) { auto a = tono(1.5, 660, 0.4);
                            for (int64_t i = 0; i < a->frames(); i++)
                                if (i < 13230 || i > a->frames() - 13230) { a->d[i * 2] = 0.f; a->d[i * 2 + 1] = 0.f; }
                            Clip c; c.fuente = a; c.largo = a->frames(); c.inicio = 9 * 44100; c.nombre = "bordes";
                            e.pr.pistas[0].clips.push_back(c); },
            [](Editor& e) { return e.clip_recortar_bordes(0, 3, -50.0); }},
        {"deshacer: partir por silencios", nullptr, [](Editor& e) { return e.clip_partir_silencios(0, 2, -50.0, 100.0, false) > 0; }},
        {"deshacer: quitar silencios de la pista", nullptr, [](Editor& e) { return e.pista_quitar_silencios(0, -50.0, 100.0, true) > 0; }},
        {"deshacer: ajustar el clip a los pulsos",
            [](Editor& e) { e.mover_clip(0, 2, 6 * 44100 + 1000); },
            [](Editor& e) { return e.ajustar_clip_a_pulsos(0, 2); }},
        {"deshacer: fundido cruzado", nullptr, [](Editor& e) { return e.fundido_cruzado(0, 0, 4410); }},
        {"deshacer: insertar un hueco", nullptr, [](Editor& e) { return e.insertar_hueco(0, 44100, 22050) > 0; }},
        {"deshacer: cerrar los huecos", nullptr, [](Editor& e) { return e.cerrar_huecos(0) > 0; }},
        {"deshacer: duplicar la pista", nullptr, [](Editor& e) { return e.duplicar_pista(0); }},
        {"deshacer: borrar la pista", nullptr, [](Editor& e) { return e.borrar_pista(1); }},
        {"deshacer: congelar la pista",
            [](Editor& e) { e.pr.pistas[0].eq[0] = 3.0; e.pr.pistas[0].eq[2] = -2.0; },
            [](Editor& e) { return e.congelar_pista(0); }},
        {"deshacer: descongelar la pista",
            [](Editor& e) { e.pr.pistas[0].eq[1] = 2.0; e.congelar_pista(0); },
            [](Editor& e) { return e.descongelar_pista(0); }},
        {"deshacer: cambiar de toma",
            [](Editor& e) { e.toma_agregar(0, 0, tono(2.0, 330, 0.2), "Toma 2"); },
            [](Editor& e) { return e.toma_ciclar(0, 0, 1); }},
        {"deshacer: borrar una toma",
            [](Editor& e) { e.toma_agregar(0, 0, tono(2.0, 330, 0.2), "Toma 2"); },
            [](Editor& e) { return e.toma_borrar(0, 0); }},
        {"deshacer: volver a la toma original",
            [](Editor& e) { e.toma_agregar(0, 0, tono(2.0, 330, 0.2), "Toma 2"); e.toma_ciclar(0, 0, 1); },
            [](Editor& e) { return e.toma_original(0, 0); }},
        {"deshacer: empujar el audio del clip", nullptr, [](Editor& e) { return e.empujar_clip(0, 2, 2205); }},
        {"deshacer: deslizar el audio del clip",
            [](Editor& e) { e.pr.pistas[0].clips[2].largo = 44100; },
            [](Editor& e) { return e.deslizar_clip(0, 2, 2205); }},
        {"deshacer: ajustar el clip al marcador",
            [](Editor& e) { e.pr.marcadores.push_back({650 * 441, "cerca"}); },
            [](Editor& e) { return e.ajustar_a_marcador(0, 2); }},
        {"deshacer: poner un marcador", nullptr, [](Editor& e) { return e.marcador_agregar(5 * 44100, "nueva") >= 0; }},
        {"deshacer: quitar un marcador", nullptr, [](Editor& e) { return e.marcador_quitar_cerca(3 * 44100); }},
        {"deshacer: region desde la seleccion",
            [](Editor& e) { e.seleccionar(4 * 44100, 5 * 44100); },
            [](Editor& e) { return e.region_desde_seleccion("corte") >= 0; }},
        {"deshacer: quitar el audio de la seleccion",
            [](Editor& e) { e.seleccionar(0, 44100); },
            [](Editor& e) { return e.seleccion_quitar(0, false) > 0; }},
        {"deshacer: mezclar todas las pistas", nullptr, [](Editor& e) { return e.mezclar_todo() >= 0; }},
        {"deshacer: dividir en los marcadores",
            [](Editor& e) { e.pr.marcadores.push_back({44100, "dentro"}); },
            [](Editor& e) { return e.dividir_en_marcadores(0) > 0; }},
    };
    for (auto& cs : casos) {
        Editor e = base();
        if (cs.preparar) cs.preparar(e);
        std::string antes = foto(e.pr);
        bool hecho = cs.hacer(e);
        std::string despues = foto(e.pr);
        bool cambio = (despues != antes) && despues.rfind("ERROR", 0) != 0;
        bool volvio = false;
        if (cambio) { e.undo(); volvio = (foto(e.pr) == antes); }
        bool bien = hecho && cambio && volvio;
        if (!bien) printf("   (hecho=%d cambio=%d volvio=%d)\n", (int)hecho, (int)cambio, (int)volvio);
        c(cs.nombre, bien);
    }
    // el deshacer encadenado vuelve paso a paso
    {
        Editor e = base();
        std::string cero = foto(e.pr);
        e.dividir(0, 44100); std::string uno = foto(e.pr);
        e.clip_ganancia(0, 0, -6); std::string dos = foto(e.pr);
        e.borrar_clip(0, 1); std::string tres = foto(e.pr);
        c("deshacer: tres cambios, tres deshaceres, uno por uno",
          e.undo() && foto(e.pr) == dos && e.undo() && foto(e.pr) == uno && e.undo() && foto(e.pr) == cero);
        c("deshacer: sin mas pasos devuelve falso", !e.undo());
        c("rehacer: vuelve el primero", e.redo() && foto(e.pr) == uno);
    }
    // deshacer y rehacer dejan el proyecto listo para seguir trabajando
    {
        Editor e = base();
        e.dividir(0, 44100); e.undo();
        c("deshacer: se puede seguir editando despues", e.dividir(0, 3 * 44100) && e.pr.pistas[0].clips.size() == 4);
    }
    // ---- rehacer: cada operacion vuelve exacta con Control Y ----
    for (auto& cs : casos) {
        Editor e = base();
        if (cs.preparar) cs.preparar(e);
        std::string antes = foto(e.pr);
        if (!cs.hacer(e)) continue;
        std::string despues = foto(e.pr);
        e.undo();
        bool volvio = (foto(e.pr) == antes);
        bool rehizo = e.redo() && foto(e.pr) == despues;
        if (!(volvio && rehizo)) printf("   (volvio=%d rehizo=%d)\n", (int)volvio, (int)rehizo);
        c((std::string("rehacer: ") + cs.nombre).c_str(), volvio && rehizo);
    }
    // ---- una operacion que no hace nada no gasta un paso de deshacer ----
    {
        struct N { const char* nombre; std::function<void(Editor&)> preparar; std::function<bool(Editor&)> no_hace; };
        std::vector<N> nadas = {
            {"dividir fuera de todo clip", nullptr, [](Editor& e) { return e.dividir(0, 99 * 44100); }},
            {"borrar un clip que no existe", nullptr, [](Editor& e) { return e.borrar_clip(0, 99); }},
            {"cortar un clip que no existe", nullptr, [](Editor& e) { return e.cortar_clip(0, 99); }},
            {"pegar sin nada copiado", nullptr, [](Editor& e) { return e.pegar(0, 0); }},
            {"unir con un solo clip en la pista",
                [](Editor& e) { e.pr.pistas[0].clips.resize(1); },
                [](Editor& e) { return e.unir_clips(0) > 0; }},
            {"partir por silencios sin silencios", nullptr, [](Editor& e) { return e.clip_partir_silencios(0, 0, -50.0, 100.0, false) > 0; }},
            {"quitar silencios donde no hay",
                [](Editor& e) { e.pr.pistas[0].clips.resize(1); },
                [](Editor& e) { return e.pista_quitar_silencios(0, -50.0, 100.0, true) > 0; }},
            {"ajustar a los pulsos cuando ya esta en el pulso", nullptr, [](Editor& e) { return e.ajustar_clip_a_pulsos(0, 1); }},
            {"dividir en marcadores sin marcadores adentro",
                [](Editor& e) { e.pr.marcadores.clear(); },
                [](Editor& e) { return e.dividir_en_marcadores(0) > 0; }},
            {"fundido cruzado sin clip siguiente", nullptr, [](Editor& e) { return e.fundido_cruzado(0, 2, 1000); }},
            {"insertar hueco donde no hay clips", nullptr, [](Editor& e) { return e.insertar_hueco(0, 50 * 44100, 1000) > 0; }},
            {"cerrar huecos cuando no hay",
                [](Editor& e) { e.pr.pistas[0].clips.resize(2); },
                [](Editor& e) { return e.cerrar_huecos(0) > 0; }},
            {"congelar una pista sin efectos", nullptr, [](Editor& e) { return e.congelar_pista(0); }},
            {"descongelar una pista que no esta congelada", nullptr, [](Editor& e) { return e.descongelar_pista(0); }},
            {"cambiar de toma con una sola toma", nullptr, [](Editor& e) { return e.toma_ciclar(0, 0, 1); }},
            {"volver a la toma original ya estando en ella", nullptr, [](Editor& e) { return e.toma_original(0, 0); }},
            {"deslizar el audio cuando no queda lugar", nullptr, [](Editor& e) { return e.deslizar_clip(0, 0, 44100); }},
            {"ajustar al marcador sin marcadores",
                [](Editor& e) { e.pr.marcadores.clear(); },
                [](Editor& e) { return e.ajustar_a_marcador(0, 2); }},
            {"quitar un marcador cuando no hay ninguno",
                [](Editor& e) { e.pr.marcadores.clear(); },
                [](Editor& e) { return e.marcador_quitar_cerca(20 * 44100); }},
            {"region sin seleccion", nullptr, [](Editor& e) { return e.region_desde_seleccion("x") >= 0; }},
            {"quitar la seleccion sin seleccion", nullptr, [](Editor& e) { return e.seleccion_quitar(0, false) > 0; }},
            {"mezclar todo sin pistas",
                [](Editor& e) { e.pr.pistas.clear(); },
                [](Editor& e) { return e.mezclar_todo() >= 0; }},
        };
        for (auto& n : nadas) {
            Editor e = base();
            if (n.preparar) n.preparar(e);
            std::string antes = foto(e.pr);
            bool hizo = n.no_hace(e);
            bool igual = (foto(e.pr) == antes);
            bool gasto_paso = e.undo();
            bool bien = !hizo && igual && !gasto_paso;
            if (!bien) printf("   (hizo=%d igual=%d gasto_paso=%d)\n", (int)hizo, (int)igual, (int)gasto_paso);
            c((std::string("sin gastar paso: ") + n.nombre).c_str(), bien);
        }
    }
    // ---- la seleccion de tiempo vuelve con el deshacer, como en Reaper ----
    {
        Editor e = base();
        e.seleccionar(0, 44100);
        bool quito = e.seleccion_quitar(0, false) > 0;
        bool limpia = !e.hay_seleccion();
        bool volvio = e.undo() && e.sel_ini == 0 && e.sel_fin == 44100;
        c("deshacer: devuelve la seleccion de tiempo", quito && limpia && volvio);
        bool otra = e.redo() && !e.hay_seleccion();
        c("rehacer: vuelve a dejar la seleccion como estaba despues del corte", otra);
        e.undo();
        e.seleccionar(2 * 44100, 3 * 44100);
        e.dividir(0, 44100);
        bool dos = e.undo() && e.sel_ini == 2 * 44100 && e.sel_fin == 3 * 44100;
        c("deshacer: cada paso devuelve su propia seleccion", dos);
    }
    // ---- si vuelve al punto donde se guardo, ya no hay cambios pendientes ----
    {
        Editor e = base();
        e.pasos_guardados = e.pasos;            // se guardo el proyecto tal como esta
        e.dividir(0, 44100);
        bool sucio = e.modificado;
        e.undo();
        bool limpio = !e.modificado;
        c("deshacer hasta el punto de guardado deja el proyecto sin cambios pendientes", sucio && limpio);
        e.redo();
        bool otra_vez = e.modificado;
        e.dividir(0, 3 * 44100);
        e.undo();
        bool sigue = e.modificado;
        c("rehacer y volver a editar marca cambios otra vez", otra_vez && sigue);
    }
    // el cursor tambien vuelve: deshacer y rehacer lo devuelven, como en Reaper
    {
        Editor e; e.pr.sr = 1000;
        auto tono = [] { auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 4000, 0.2f); return a; };
        Pista p; p.nombre = "voz"; Clip c1; c1.inicio = 0; c1.fuente = tono(); c1.largo = 4000; p.clips = {c1};
        e.pr.pistas = {p};
        e.cursor = 1500;
        c("deshacer: el cursor se guarda con el paso", e.dividir(0, 1500) && e.deshacer.size() == 1);
        e.cursor = 3800;                       // el cursor se mueve despues de editar
        c("deshacer: vuelve el cursor de antes de la edicion", e.undo() && e.cursor == 1500);
        c("rehacer: vuelve el cursor de antes de deshacer", e.redo() && e.cursor == 3800);
        c("deshacer otra vez deja el cursor otra vez", e.undo() && e.cursor == 1500);
    }
    printf("\nRESULTADO: %d ok, %d fallas\n", ok, mal);
    return mal ? 1 : 0;
}
