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

    // ---- etapa 2: todo lo demás de la edición ----
    {
        Controlador c4([&](const std::string& t) { dicho.push_back(t); });
        FalsoReproductor rep4;
        c4.rep = &rep4;
        std::string w10 = ruta_temporal("ol_prueba_diez.wav");
        Audio diez = tono_prueba(44100, 10.0, 330, -9);
        escribir_wav(w10, diez, error);
        c4.importar(w10);
        c4.ed.cursor = 0;

        // imán
        c4.alternar_iman();
        revisar(c4.iman, "Alt S prende el imán");
        c4.mover_cursor(7000);
        revisar(c4.ed.cursor == 8820, "con imán el cursor cae en la rejilla");
        c4.alternar_iman();
        c4.mover_cursor(7000);
        revisar(c4.ed.cursor == 7000, "sin imán el cursor va exacto");

        // selección de todo
        c4.seleccionar_todo();
        revisar(c4.ed.sel_ini == 0 && c4.ed.sel_fin == (int64_t)c4.ed.pr.largo(), "Control A selecciona todo");

        // bucle
        c4.alternar_bucle();
        revisar(c4.ed.bucle, "L prende el bucle");
        c4.ed.cursor = 44100;
        c4.bucle_inicio();
        revisar(c4.ed.sel_ini == 44100, "I marca el inicio del bucle");
        c4.ed.cursor = 88200;
        c4.bucle_fin();
        revisar(c4.ed.sel_fin == 88200, "O marca el final del bucle");
        c4.alternar_bucle();
        revisar(!c4.ed.bucle, "L apaga el bucle");

        // marcadores
        c4.ed.cursor = 22050;
        c4.marcador_poner();
        revisar(c4.ed.pr.marcadores.size() == 1, "M pone un marcador");
        revisar(dicho.back().find("Marcador") != std::string::npos, "avisa el marcador");
        c4.ed.cursor = 0;
        c4.saltar_marcador(1);
        revisar(c4.ed.cursor == 22050, "el corchete salta al marcador");
        c4.marcador_quitar();
        revisar(c4.ed.pr.marcadores.empty(), "Mayúsculas M quita el marcador");

        // región
        c4.ed.cursor = 44100;
        c4.extender_seleccion(1);
        c4.region_crear();
        revisar(c4.ed.pr.regiones.size() == 1, "Mayúsculas R crea una región con la selección");
        c4.quitar_seleccion();

        // duplicar y unir
        c4.pista_sel = 0;
        c4.clip_sel = 0;
        c4.duplicar_clip();
        revisar(c4.ed.pr.pistas[0].clips.size() == 2, "Control D duplica el clip");
        c4.unir_clips();
        revisar(c4.ed.pr.pistas[0].clips.size() == 1, "Control Mayúsculas U une los clips");

        // recortar
        c4.clip_sel = 0;
        c4.ed.cursor = 44100;
        c4.recortar_clip(true);
        revisar(c4.ed.pr.pistas[0].clips[0].inicio == 44100, "Control corchete izquierdo recorta el principio");
        c4.ed.cursor = 88200;
        c4.recortar_clip(false);
        revisar(c4.ed.pr.pistas[0].clips[0].fin() == 88200, "Control corchete derecho recorta el final");

        // empujar y deslizar
        int64_t antes = c4.ed.pr.pistas[0].clips[0].inicio;
        c4.empujar_clip(1);
        revisar(c4.ed.pr.pistas[0].clips[0].inicio == antes + 441, "Alt flecha derecha empuja el clip diez milisegundos");
        c4.deslizar_clip(1);
        revisar(c4.ed.pr.pistas[0].clips[0].inicio == antes + 441, "Alt Mayúsculas flecha desliza el audio sin mover el clip");

        // borde siguiente y cursor al pulso
        c4.ed.cursor = 0;
        c4.saltar_borde(1);
        revisar(c4.ed.cursor == antes + 441, "el punto salta al borde del clip");
        c4.ed.cursor = 30000;
        c4.cursor_al_pulso();
        revisar(c4.ed.cursor == c4.ed.pulso_cercano(30000), "Control B pega el cursor al pulso");

        // tomas
        c4.clip_sel = 0;
        const std::string toma_de_antes = c4.ed.pr.pistas[0].clips[0].toma_nombre;
        c4.ed.toma_agregar(0, 0, std::make_shared<Audio>(tono_prueba(44100, 1.0, 550, -9)), "Toma 2");
        c4.ciclar_toma(1);
        revisar(c4.ed.pr.pistas[0].clips[0].toma_nombre == "Toma 2", "T cambia de toma");
        c4.ciclar_toma(-1);
        revisar(c4.ed.pr.pistas[0].clips[0].toma_nombre == toma_de_antes, "Mayúsculas T vuelve a la toma anterior");

        // marcas de clips
        c4.ed.cursor = 60000;
        c4.marcar_en_cursor();
        revisar(c4.ed.marcados.size() == 1, "A marca el clip que está en el cursor");
        c4.clip_sel = 0;
        c4.marcar_alternar_clip();
        revisar(c4.ed.marcados.empty(), "Control Espacio desmarca el clip elegido");
        c4.marcar_alternar_clip();
        c4.ir_marca(1);
        revisar(c4.ed.marcados.size() == 1 && c4.en_clips, "Control Alt flecha lleva a la marca");
        c4.quitar_marcas();
        revisar(c4.ed.marcados.empty(), "Control Mayúsculas Espacio quita todas las marcas");

        // armar la pista y reproducir el clip
        c4.pista_sel = 0;
        c4.armar_pista();
        revisar(c4.ed.pr.pistas[0].armada, "F7 arma la pista para grabar");
        c4.clip_sel = 0;
        int llamadas_antes = rep4.llamadas;
        c4.reproducir_clip();
        revisar(rep4.llamadas == llamadas_antes + 1 && rep4.tocando, "F6 reproduce el clip elegido");

        // mezclar todo y borrar pista
        c4.nueva_pista();
        revisar(c4.ed.pr.pistas.size() == 2, "hay dos pistas para mezclar");
        c4.mezclar_todo();
        revisar(c4.ed.pr.pistas.size() == 3, "Control Mayúsculas M mezcla en una pista nueva");
        revisar(c4.ed.pr.pistas[0].mute && c4.ed.pr.pistas[1].mute, "las pistas viejas quedan silenciadas");
        int antes_pistas = (int)c4.ed.pr.pistas.size();
        c4.pista_sel = 2;
        c4.borrar_pista();
        revisar((int)c4.ed.pr.pistas.size() == antes_pistas - 1, "Control Mayúsculas Suprimir borra la pista");
        std::filesystem::remove(w10);
    }

    std::printf("RESULTADO: %d ok, %d fallas\n", bien, mal);
    std::filesystem::remove(wav);
    std::filesystem::remove(salida);
    std::filesystem::remove_all(carpeta);
    return mal == 0 ? 0 : 1;
}
