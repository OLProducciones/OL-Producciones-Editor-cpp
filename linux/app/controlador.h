// Todo lo que el editor hace, sin ventana: así se puede probar con números y la
// ventana de GTK queda como una cáscara que solo muestra y reparte teclas.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "core/core.h"
#include "reproductor.h"

namespace ol {

class Controlador {
public:
    explicit Controlador(std::function<void(const std::string&)> hablar);
    ~Controlador();

    Editor ed;
    std::string carpeta;                 // carpeta del proyecto; vacía si nunca se guardó
    int pista_sel = 0;
    int clip_sel = 0;
    bool en_clips = false;               // Tab: false es la lista de pistas, true la de clips
    Reproductor* rep = nullptr;          // la pone la ventana; en las pruebas, una falsa
    std::function<void(const std::string&)> hablar;
    double paso_s = 0.1;                 // el paso de las flechas, como en la configuración de Windows

    // lo que la ventana dibuja
    std::vector<std::string> lineas_pistas();
    std::vector<std::string> lineas_clips() const;
    std::string titulo() const;
    std::string tiempo_txt(int64_t muestras) const;
    std::string estado_txt() const;

    // acciones: todas hablan
    void nueva_pista();
    bool importar(const std::string& ruta);
    bool abrir(const std::string& carpeta);
    bool guardar(const std::string& carpeta);
    bool exportar(const std::string& ruta);
    void reproducir();
    void parar(bool volver_al_inicio);
    void mover_cursor(int64_t muestra);
    void mover_paso(bool control, bool mayus, int direccion);
    void al_inicio();
    void al_fin();
    void dividir();
    void borrar_clip();
    void copiar();
    void cortar();
    void pegar();
    void deshacer();
    void rehacer();
    void cambiar_lista();
    void arriba();
    void abajo();
    void decir_posicion();
    void decir_duracion();
    void quitar_seleccion();
    void extender_seleccion(int direccion);
    void decir(const std::string& texto);
    std::string ayuda_corta() const;

    // ---- etapa 2: todo lo demás de la edición ----
    bool iman = false;
    void alternar_iman();
    void seleccionar_todo();
    void alternar_bucle();
    void bucle_inicio();
    void bucle_fin();
    void marcador_poner();
    void marcador_quitar();
    void saltar_marcador(int direccion);
    void region_crear();
    void duplicar_clip();
    void mover_clip_al_cursor();
    void mezclar_todo();
    void unir_clips();
    void borrar_pista();
    void recortar_clip(bool desde_inicio);
    void empujar_clip(int direccion);
    void deslizar_clip(int direccion);
    void cursor_al_pulso();
    void ciclar_toma(int direccion);
    void saltar_borde(int direccion);
    void marcar_en_cursor();
    void marcar_alternar_clip();
    void quitar_marcas();
    void ir_marca(int direccion);
    void armar_pista();
    void reproducir_clip();

private:
    int64_t inicio_rep = 0;              // dónde arrancó la reproducción, para volver ahí al detener
    Pista* pista_actual();
    Clip* clip_actual();
    void corregir_seleccion();
};

}  // namespace ol
