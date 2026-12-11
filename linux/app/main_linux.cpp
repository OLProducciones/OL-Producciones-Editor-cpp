// La ventana en GTK 4. Es una cáscara: muestra las dos listas y reparte las teclas
// al controlador, que es quien hace el trabajo y quien habla.
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <string>
#include <vector>
#include "controlador.h"
#include "salida_linux.h"
#include "voz_linux.h"

using ol::Controlador;

namespace {
struct Ventana {
    GtkApplication* app = nullptr;
    GtkWidget* win = nullptr;
    GtkWidget* lista_pistas = nullptr;
    GtkWidget* lista_clips = nullptr;
    GtkWidget* etiqueta = nullptr;
    Controlador* c = nullptr;
};
Ventana V;

void hablar(const std::string& t) { ol::decir(t); }

void llenar(GtkWidget* lista, const std::vector<std::string>& lineas, int sel) {
    GtkWidget* hijo = gtk_widget_get_first_child(lista);
    while (hijo) {
        GtkWidget* siguiente = gtk_widget_get_next_sibling(hijo);
        gtk_list_box_remove(GTK_LIST_BOX(lista), hijo);
        hijo = siguiente;
    }
    for (const std::string& l : lineas) {
        GtkWidget* fila = gtk_list_box_row_new();
        GtkWidget* texto = gtk_label_new(l.c_str());
        gtk_widget_set_halign(texto, GTK_ALIGN_START);
        gtk_widget_set_margin_start(texto, 6);
        gtk_widget_set_margin_end(texto, 6);
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(fila), texto);
        gtk_list_box_append(GTK_LIST_BOX(lista), fila);
    }
    if (sel >= 0 && sel < (int)lineas.size()) {
        GtkListBoxRow* fila = gtk_list_box_get_row_at_index(GTK_LIST_BOX(lista), sel);
        if (fila) gtk_list_box_select_row(GTK_LIST_BOX(lista), fila);
    }
}

void refrescar() {
    Controlador* c = V.c;
    llenar(V.lista_pistas, c->lineas_pistas(), c->pista_sel);
    llenar(V.lista_clips, c->lineas_clips(), c->clip_sel);
    gtk_label_set_text(GTK_LABEL(V.etiqueta), c->estado_txt().c_str());
    gtk_window_set_title(GTK_WINDOW(V.win), c->titulo().c_str());
}

// El diálogo de archivos de GTK. GTK 4 no tiene diálogos que esperan solos, así que
// se abre, se espera la respuesta en un bucle propio y se sigue. El lector lo conoce.
struct Espera { GMainLoop* bucle = nullptr; int respuesta = GTK_RESPONSE_CANCEL; };

void al_responder(GtkNativeDialog*, gint respuesta, gpointer datos) {
    Espera* e = (Espera*)datos;
    e->respuesta = respuesta;
    if (e->bucle) g_main_loop_quit(e->bucle);
}

std::string dialogo_archivo(const char* titulo, GtkFileChooserAction accion, const char* aceptar) {
    GtkFileChooserNative* n = gtk_file_chooser_native_new(titulo, GTK_WINDOW(V.win), accion, aceptar, "_Cancelar");
    Espera e;
    e.bucle = g_main_loop_new(nullptr, FALSE);
    g_signal_connect(n, "response", G_CALLBACK(al_responder), &e);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(n));
    g_main_loop_run(e.bucle);
    std::string ruta;
    if (e.respuesta == GTK_RESPONSE_ACCEPT) {
        GFile* f = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(n));
        if (f) {
            char* p = g_file_get_path(f);
            if (p) { ruta = p; g_free(p); }
            g_object_unref(f);
        }
    }
    g_object_unref(n);
    g_main_loop_unref(e.bucle);
    return ruta;
}

std::string elegir_archivo(const char* titulo, bool guardar) {
    return dialogo_archivo(titulo, guardar ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN, guardar ? "_Guardar" : "_Abrir");
}

std::string elegir_carpeta(const char* titulo) {
    return dialogo_archivo(titulo, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, "_Elegir");
}

gboolean al_tecla(GtkEventControllerKey*, guint keyval, guint, GdkModifierType estado, gpointer) {
    Controlador* c = V.c;
    const bool ctrl = (estado & GDK_CONTROL_MASK) != 0;
    const bool alt = (estado & GDK_ALT_MASK) != 0;
    const bool mayus = (estado & GDK_SHIFT_MASK) != 0;
    const guint k = gdk_keyval_to_lower(keyval);
    bool hecho = true;

    if (keyval == GDK_KEY_space) {
        if (ctrl && mayus) c->quitar_marcas();
        else if (ctrl && c->rep && c->rep->sonando()) c->parar(false);
        else if (ctrl) c->marcar_alternar_clip();
        else if (c->rep && c->rep->sonando()) c->parar(true);
        else c->reproducir();
    } else if (keyval == GDK_KEY_Left || keyval == GDK_KEY_Right) {
        int dir = keyval == GDK_KEY_Left ? -1 : 1;
        if (ctrl && alt) c->ir_marca(dir);
        else if (alt && mayus) c->deslizar_clip(dir);
        else if (alt) c->empujar_clip(dir);
        else if (mayus && !ctrl) c->extender_seleccion(dir);
        else c->mover_paso(ctrl, mayus, dir);
    } else if (keyval == GDK_KEY_Up) {
        c->arriba();
    } else if (keyval == GDK_KEY_Down) {
        c->abajo();
    } else if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) {
        c->cambiar_lista();
    } else if (keyval == GDK_KEY_Home) {
        c->al_inicio();
    } else if (keyval == GDK_KEY_End) {
        c->al_fin();
    } else if (keyval == GDK_KEY_Delete) {
        if (ctrl && mayus) c->borrar_pista();
        else c->borrar_clip();
    } else if (keyval == GDK_KEY_Escape) {
        c->quitar_seleccion();
    } else if (keyval == GDK_KEY_F6) {
        c->reproducir_clip();
    } else if (keyval == GDK_KEY_F7) {
        c->armar_pista();
    } else if (keyval == GDK_KEY_F12) {
        c->decir(c->ayuda_corta());
    } else if (keyval == GDK_KEY_bracketleft || keyval == GDK_KEY_bracketright) {
        if (ctrl) c->recortar_clip(keyval == GDK_KEY_bracketleft);
        else c->saltar_marcador(keyval == GDK_KEY_bracketright ? 1 : -1);
    } else if (keyval == GDK_KEY_comma || keyval == GDK_KEY_period) {
        c->saltar_borde(keyval == GDK_KEY_period ? 1 : -1);
    } else if (ctrl && alt && mayus && k == GDK_KEY_m) {
        c->mover_clip_al_cursor();
    } else if (ctrl && mayus && !alt && k == GDK_KEY_m) {
        c->mezclar_todo();
    } else if (ctrl && mayus && !alt && k == GDK_KEY_u) {
        c->unir_clips();
    } else if (ctrl && mayus && !alt && k == GDK_KEY_o) {
        std::string dir = elegir_carpeta("Abrir proyecto");
        if (!dir.empty()) c->abrir(dir);
        else c->decir("Abrir cancelado.");
    } else if (ctrl && mayus && k == GDK_KEY_t) {
        c->decir_posicion();
    } else if (ctrl && mayus && k == GDK_KEY_j) {
        c->decir_duracion();
    } else if (ctrl && alt && k == GDK_KEY_r) {
        std::string ruta = elegir_archivo("Exportar a WAV", true);
        if (!ruta.empty()) c->exportar(ruta);
        else c->decir("Exportar cancelado.");
    } else if (ctrl && k == GDK_KEY_s) {
        std::string dir = c->carpeta;
        if (dir.empty()) dir = elegir_carpeta("Guardar el proyecto en una carpeta");
        if (!dir.empty()) c->guardar(dir);
        else c->decir("Guardar cancelado.");
    } else if (ctrl && k == GDK_KEY_t) {
        c->nueva_pista();
    } else if (ctrl && k == GDK_KEY_z) {
        c->deshacer();
    } else if (ctrl && k == GDK_KEY_y) {
        c->rehacer();
    } else if (ctrl && k == GDK_KEY_c) {
        c->copiar();
    } else if (ctrl && k == GDK_KEY_x) {
        c->cortar();
    } else if (ctrl && k == GDK_KEY_v) {
        c->pegar();
    } else if (ctrl && k == GDK_KEY_a) {
        c->seleccionar_todo();
    } else if (ctrl && k == GDK_KEY_d) {
        c->duplicar_clip();
    } else if (ctrl && k == GDK_KEY_b) {
        c->cursor_al_pulso();
    } else if (alt && k == GDK_KEY_i) {
        std::string ruta = elegir_archivo("Importar audio", false);
        if (!ruta.empty()) c->importar(ruta);
        else c->decir("Importar cancelado.");
    } else if (alt && k == GDK_KEY_s) {
        c->alternar_iman();
    } else if (!ctrl && !alt && k == GDK_KEY_s) {
        c->dividir();
    } else if (!ctrl && !alt && k == GDK_KEY_m) {
        if (mayus) c->marcador_quitar();
        else c->marcador_poner();
    } else if (!ctrl && !alt && k == GDK_KEY_l) {
        c->alternar_bucle();
    } else if (!ctrl && !alt && k == GDK_KEY_i) {
        c->bucle_inicio();
    } else if (!ctrl && !alt && k == GDK_KEY_o) {
        c->bucle_fin();
    } else if (!ctrl && !alt && k == GDK_KEY_r) {
        if (mayus) c->region_crear();
        else hecho = false;
    } else if (!ctrl && !alt && k == GDK_KEY_t) {
        c->ciclar_toma(mayus ? -1 : 1);
    } else if (!ctrl && !alt && k == GDK_KEY_a) {
        c->marcar_en_cursor();
    } else {
        hecho = false;
    }

    if (hecho) refrescar();
    return hecho ? TRUE : FALSE;
}

void activar(GtkApplication* app, gpointer) {
    V.c = new Controlador(hablar);
    std::string error;
    V.c->rep = ol::reproductor_crear(error);

    V.win = gtk_application_window_new(app);
    gtk_window_set_default_size(GTK_WINDOW(V.win), 900, 600);

    GtkWidget* caja = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_window_set_child(GTK_WINDOW(V.win), caja);

    GtkWidget* marco_pistas = gtk_frame_new("Pistas");
    V.lista_pistas = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(V.lista_pistas), GTK_SELECTION_SINGLE);
    gtk_widget_set_can_focus(V.lista_pistas, FALSE);
    gtk_frame_set_child(GTK_FRAME(marco_pistas), V.lista_pistas);
    gtk_widget_set_vexpand(marco_pistas, TRUE);
    gtk_box_append(GTK_BOX(caja), marco_pistas);

    GtkWidget* marco_clips = gtk_frame_new("Clips de la pista elegida");
    V.lista_clips = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(V.lista_clips), GTK_SELECTION_SINGLE);
    gtk_widget_set_can_focus(V.lista_clips, FALSE);
    gtk_frame_set_child(GTK_FRAME(marco_clips), V.lista_clips);
    gtk_widget_set_vexpand(marco_clips, TRUE);
    gtk_box_append(GTK_BOX(caja), marco_clips);

    V.etiqueta = gtk_label_new("");
    gtk_widget_set_halign(V.etiqueta, GTK_ALIGN_START);
    gtk_widget_set_margin_start(V.etiqueta, 6);
    gtk_widget_set_margin_bottom(V.etiqueta, 6);
    gtk_box_append(GTK_BOX(caja), V.etiqueta);

    GtkEventController* teclas = gtk_event_controller_key_new();
    g_signal_connect(teclas, "key-pressed", G_CALLBACK(al_tecla), nullptr);
    gtk_widget_add_controller(V.win, teclas);

    refrescar();
    gtk_widget_set_visible(V.win, TRUE);

    std::string saludo = "ol producciones editor de audio. Creado por Osvaldo Luis Ortiz Martínez. Proyecto nuevo, una pista. Alt I importa un audio. F12 dice las teclas.";
    if (!V.c->rep) saludo += " Sin salida de audio: " + error + ".";
    ol::decir(saludo);
}
}  // namespace

int main(int argc, char** argv) {
    ol::voz_iniciar();
#if GLIB_CHECK_VERSION(2, 74, 0)
    GtkApplication* app = gtk_application_new("ol.producciones.editor", G_APPLICATION_DEFAULT_FLAGS);
#else
    GtkApplication* app = gtk_application_new("ol.producciones.editor", G_APPLICATION_FLAGS_NONE);
#endif
    g_signal_connect(app, "activate", G_CALLBACK(activar), nullptr);
    int r = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    delete V.c;
    ol::voz_cerrar();
    return r;
}
