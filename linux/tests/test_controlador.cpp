// Pruebas del controlador: todas las acciones, con números, sin ventana ni sonido.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include "../app/controlador.h"
#include "../app/reproductor.h"

using namespace ol;

static int bien = 0, mal = 0;
static void revisar(bool cond, const std::string& que) {
    if (cond) { bien++; std::printf("OK   %s\n", que.c_str()); }
    else { mal++; std::printf("FALLA %s\n", que.c_str()); }
}

class FalsoReproductor : public Reproductor {
public:
    bool iniciar(const Audio& a, int64_t desde) override { audio = a; pos = desde; tocando = true; llamadas++; return true; }
    void parar() override { tocando = false; }
    bool sonando() const override { return tocando; }
    int64_t posicion() const override { return pos; }
    Audio audio; int64_t pos = 0; bool tocando = false; int llamadas = 0;
};

int main() {
    std::vector<std::string> dicho;
    Controlador c([&](const std::string& t) { dicho.push_back(t); });
    FalsoReproductor rep;
    c.rep = &rep;

    // 1. arranca con una pista
    revisar(c.ed.pr.pistas.size() == 1, "arranca con una pista");
    revisar(c.lineas_pistas().size() == 1 && c.lineas_pistas()[0].find("Pista 1") == 0, "la lista muestra la pista 1");

    // 2. nueva pista
    c.nueva_pista();
    revisar(c.ed.pr.pistas.size() == 2, "Control T crea una segunda pista");
    revisar(c.pista_sel == 1, "queda elegida la pista nueva");
    revisar(!dicho.empty() && dicho.back().find("Pista 2 creada") != std::string::npos, "avisa que creó la pista 2");

    // 3. importar un WAV de 2 segundos en el cursor
    std::string wav = ruta_temporal("ol_prueba_importar.wav");
    Audio tono = tono_prueba(44100, 2.0, 440, -6);
    std::string error;
    revisar(escribir_wav(wav, tono, error), "se pudo escribir el WAV de prueba");
    c.pista_sel = 0;
    c.ed.cursor = 44100;   // un segundo
    revisar(c.importar(wav), "importa el WAV");
    revisar(c.ed.pr.pistas[0].clips.size() == 1, "queda un clip en la pista 1");
    revisar(c.ed.pr.pistas[0].clips[0].inicio == 44100, "el clip entra en el cursor, no en cero");
    revisar(c.ed.pr.pistas[0].clips[0].largo == 88200, "el clip dura dos segundos");
    revisar(dicho.back().find("Importado") != std::string::npos, "avisa lo que importó");

    // 4. el cursor se mueve con el paso, con Control y con Control Mayúsculas
    //    (con un audio largo, para que los diez segundos entren en el proyecto)
    std::string largo_wav = ruta_temporal("ol_prueba_largo.wav");
    Audio largo = tono_prueba(44100, 60.0, 220, -9);
    revisar(escribir_wav(largo_wav, largo, error), "se pudo escribir el WAV de un minuto");
    Controlador c3([&](const std::string& t) { dicho.push_back(t); });
    FalsoReproductor rep3;
    c3.rep = &rep3;
    revisar(c3.importar(largo_wav), "importa el minuto de audio");
    const int64_t decima = 4410;      // 0,1 segundos a 44100
    const int64_t diez = 441000;      // 10 segundos
    c3.ed.cursor = 0;
    c3.mover_paso(false, false, 1);
    revisar(c3.ed.cursor == decima, "la flecha mueve una décima");
    c3.mover_paso(true, false, 1);
    revisar(c3.ed.cursor == decima + diez, "Control y flecha mueven diez segundos");
    c3.mover_paso(false, false, -1);
    revisar(c3.ed.cursor == diez, "la flecha atrás vuelve una décima");
    c3.mover_paso(true, true, 1);
    revisar(c3.ed.cursor == diez + 4410, "Control Mayúsculas y flecha mueven una décima");
    c3.mover_cursor(-5000);
    revisar(c3.ed.cursor == 0, "el cursor no se va antes de cero");
    c3.mover_cursor(999999999);
    revisar(c3.ed.cursor == (int64_t)c3.ed.pr.largo(), "el cursor no se pasa del final");
    revisar(c3.ed.pr.largo() == 44100 * 60, "el proyecto dura lo que el audio");
    std::filesystem::remove(largo_wav);

    // 5. dividir en el cursor
    c.ed.cursor = 44100 + 22050;   // bien adentro del clip, que empieza en 1 segundo y dura 2
    c.dividir();
    revisar(c.ed.pr.pistas[0].clips.size() == 2, "S divide el clip en dos");
    revisar(dicho.back().find("Dividido") != std::string::npos, "avisa dónde dividió");

    // 6. borrar un clip y deshacerlo
    c.clip_sel = 0;
    c.borrar_clip();
    revisar(c.ed.pr.pistas[0].clips.size() == 1, "Suprimir borra el clip elegido");
    c.deshacer();
    revisar(c.ed.pr.pistas[0].clips.size() == 2, "Control Z devuelve el clip");
    revisar(c.ed.cursor == 44100 + 22050, "deshacer devuelve también el cursor");
    c.rehacer();
    revisar(c.ed.pr.pistas[0].clips.size() == 1, "Control Y vuelve a borrarlo");

    // 7. guardar y abrir el proyecto
    std::string carpeta = ruta_temporal("ol_prueba_proyecto");
    std::filesystem::remove_all(carpeta);
    revisar(c.guardar(carpeta), "guarda el proyecto en una carpeta");
    revisar(std::filesystem::exists(std::filesystem::path(carpeta) / "proyecto.json"), "queda el proyecto.json");

    Controlador c2([&](const std::string& t) { dicho.push_back(t); });
    FalsoReproductor rep2;
    c2.rep = &rep2;
    revisar(c2.abrir(carpeta), "abre el proyecto guardado");
    revisar(c2.ed.pr.pistas.size() == 2, "el proyecto abierto tiene las dos pistas");
    revisar(c2.ed.pr.pistas[0].clips.size() == 1, "y el clip que quedó");
    revisar(!c2.ed.pr.pistas[0].clips.empty() && c2.ed.pr.pistas[0].clips[0].largo == 66150, "el clip abierto conserva su duración");
    revisar(c2.carpeta == carpeta, "recuerda en qué carpeta está");

    // 8. exportar
    std::string salida = ruta_temporal("ol_prueba_export.wav");
    std::filesystem::remove(salida);
    revisar(c2.exportar(salida), "exporta a WAV");
    Audio vuelto;
    revisar(leer_wav(salida, vuelto, error), "el WAV exportado se puede leer");
    revisar(vuelto.frames() > 0 && vuelto.frames() <= (size_t)c2.ed.pr.largo(), "el exportado dura lo que el proyecto");

    // 9. reproducir y parar
    c2.ed.cursor = 44100;
    c2.reproducir();
    revisar(rep2.llamadas == 1 && rep2.tocando, "Espacio manda a reproducir");
    revisar(rep2.pos == 44100, "reproduce desde el cursor");
    c2.parar(true);
    revisar(!rep2.tocando, "Espacio otra vez detiene");
    revisar(c2.ed.cursor == 44100, "al detener, el cursor vuelve a donde arrancó");
    revisar(dicho.back().find("Detenido") != std::string::npos, "avisa que se detuvo");

    // 10. listas y estado
    c2.en_clips = false;
    c2.cambiar_lista();
    revisar(c2.en_clips, "Tab pasa a la lista de clips");
    revisar(dicho.back().find("Lista de clips") != std::string::npos, "avisa que cambió de lista");
    c2.arriba();
    c2.abajo();
    c2.decir_posicion();
    revisar(dicho.back().find("Quedan") != std::string::npos, "dice dónde está y cuánto queda");
    c2.decir_duracion();
    revisar(dicho.back().find("dura") != std::string::npos, "dice la duración");

    // 11. selección
    c2.ed.cursor = 0;
    c2.extender_seleccion(1);
    revisar(c2.ed.hay_seleccion(), "Mayúsculas y flecha hace selección");
    c2.quitar_seleccion();
    revisar(!c2.ed.hay_seleccion(), "Escape quita la selección");

    // 12. el tiempo se dice como en Windows
    revisar(c.tiempo_txt(44100) == "0 minutos 1.0 segundos", "el tiempo se dice como en Windows");
    revisar(c.tiempo_txt(1323000) == "0 minutos 30.0 segundos", "treinta segundos se dicen bien");

    std::printf("RESULTADO: %d ok, %d fallas\n", bien, mal);
    std::filesystem::remove(wav);
    std::filesystem::remove(salida);
    std::filesystem::remove_all(carpeta);
    return mal == 0 ? 0 : 1;
}
