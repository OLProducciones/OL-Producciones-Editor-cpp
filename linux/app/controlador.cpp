// Las acciones del editor, en texto y sin ventana. Cada una dice lo que hizo,
// igual que la versión de Windows: el que usa el programa se entera por el oído.
#include "controlador.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace ol {
namespace {
std::string nombre_archivo(const std::string& ruta) {
    size_t k = ruta.find_last_of('/');
    return k == std::string::npos ? ruta : ruta.substr(k + 1);
}
}

Controlador::Controlador(std::function<void(const std::string&)> f) : hablar(std::move(f)) {
    Pista p;
    p.nombre = "Pista 1";
    ed.pr.pistas.push_back(p);
    ed.cursor = 0;
}

Controlador::~Controlador() = default;

void Controlador::decir(const std::string& t) { if (hablar) hablar(t); }

std::string Controlador::tiempo_txt(int64_t muestras) const {
    double s = ed.pr.sr > 0 ? (double)muestras / ed.pr.sr : 0.0;
    char b[64];
    std::snprintf(b, sizeof b, "%d minutos %.1f segundos", (int)(s / 60), s - 60.0 * (int)(s / 60));
    return b;
}

std::string Controlador::titulo() const {
    std::string t = "ol producciones editor de audio";
    if (!carpeta.empty()) t += " - " + carpeta;
    if (ed.modificado) t += " (sin guardar)";
    return t;
}

std::vector<std::string> Controlador::lineas_pistas() {
    std::vector<std::string> v;
    for (size_t i = 0; i < ed.pr.pistas.size(); i++) {
        Pista& p = ed.pr.pistas[i];
        std::string l = etiqueta_pista((int)i + 1, p.nombre, p.clips.size());
        if (p.es_carpeta) l += ", carpeta";
        if (p.armada) l += ", armada para grabar";
        if (p.mute) l += ", silenciada";
        if (p.solo) l += ", solo";
        v.push_back(l);
    }
    return v;
}

std::vector<std::string> Controlador::lineas_clips() const {
    std::vector<std::string> v;
    if (pista_sel < 0 || pista_sel >= (int)ed.pr.pistas.size()) return v;
    const Pista& p = ed.pr.pistas[pista_sel];
    for (size_t i = 0; i < p.clips.size(); i++) {
        const Clip& c = p.clips[i];
        std::string l = "Clip " + std::to_string(i + 1) + ": " + c.nombre + ", dura " + tiempo_txt(c.largo) + ", empieza en " + tiempo_txt(c.inicio);
        v.push_back(l);
    }
    return v;
}

std::string Controlador::estado_txt() const {
    std::string t = "Cursor en " + tiempo_txt(ed.cursor);
    if (ed.hay_seleccion()) t += ", selección de " + tiempo_txt(ed.sel_ini) + " a " + tiempo_txt(ed.sel_fin);
    return t;
}

Pista* Controlador::pista_actual() {
    if (ed.pr.pistas.empty()) return nullptr;
    if (pista_sel < 0) pista_sel = 0;
    if (pista_sel >= (int)ed.pr.pistas.size()) pista_sel = (int)ed.pr.pistas.size() - 1;
    return &ed.pr.pistas[pista_sel];
}

Clip* Controlador::clip_actual() {
    Pista* p = pista_actual();
    if (!p || p->clips.empty()) return nullptr;
    if (clip_sel < 0) clip_sel = 0;
    if (clip_sel >= (int)p->clips.size()) clip_sel = (int)p->clips.size() - 1;
    return &p->clips[clip_sel];
}

void Controlador::corregir_seleccion() {
    if (ed.pr.pistas.empty()) { pista_sel = 0; clip_sel = 0; return; }
    pista_actual();
    Pista* p = &ed.pr.pistas[pista_sel];
    if (p->clips.empty()) clip_sel = 0;
    else if (clip_sel >= (int)p->clips.size()) clip_sel = (int)p->clips.size() - 1;
}

void Controlador::nueva_pista() {
    ed.cursor = ed.cursor;
    ed.guardar_estado();
    Pista p;
    p.nombre = "Pista " + std::to_string(ed.pr.pistas.size() + 1);
    ed.pr.pistas.push_back(p);
    pista_sel = (int)ed.pr.pistas.size() - 1;
    clip_sel = 0;
    ed.modificado = true;
    decir("Pista " + std::to_string(ed.pr.pistas.size()) + " creada. Hay " + std::to_string(ed.pr.pistas.size()) + " pistas.");
}

bool Controlador::importar(const std::string& ruta) {
    Audio a;
    std::string error;
    if (!leer_audio(ruta, a, error)) {
        decir("No pude leer ese audio. " + error);
        return false;
    }
    if (a.sr != ed.pr.sr) a = remuestrear(a, ed.pr.sr);
    if (ed.pr.pistas.empty()) {
        Pista p;
        p.nombre = "Pista 1";
        ed.pr.pistas.push_back(p);
        pista_sel = 0;
    }
    ed.cursor = ed.cursor;
    ed.guardar_estado();
    Pista* p = pista_actual();
    Clip c;
    c.fuente = std::make_shared<Audio>(std::move(a));
    c.inicio = ed.cursor;
    c.largo = (int64_t)c.fuente->frames();
    c.nombre = nombre_archivo(ruta);
    p->clips.push_back(c);
    std::sort(p->clips.begin(), p->clips.end(), [](const Clip& x, const Clip& y) { return x.inicio < y.inicio; });
    clip_sel = 0;
    for (size_t i = 0; i < p->clips.size(); i++) if (p->clips[i].nombre == c.nombre && p->clips[i].inicio == c.inicio) { clip_sel = (int)i; break; }
    ed.modificado = true;
    decir("Importado " + c.nombre + ", dura " + tiempo_txt(c.largo) + ", en la pista " + std::to_string(pista_sel + 1) + ", en el cursor.");
    return true;
}

bool Controlador::abrir(const std::string& dir) {
    Proyecto pr;
    std::string error;
    if (!abrir_proyecto(pr, dir, error)) {
        decir("No pude abrir ese proyecto. " + error);
        return false;
    }
    ed.pr = pr;
    ed.deshacer.clear();
    ed.rehacer.clear();
    ed.cursor = 0;
    ed.modificado = false;
    carpeta = dir;
    pista_sel = 0;
    clip_sel = 0;
    en_clips = false;
    decir("Proyecto abierto. " + std::to_string(ed.pr.pistas.size()) + " pistas. Dura " + tiempo_txt((int64_t)ed.pr.largo()) + ".");
    return true;
}

bool Controlador::guardar(const std::string& dir) {
    std::string error;
    if (!guardar_proyecto(ed.pr, dir, error)) {
        decir("No pude guardar el proyecto. " + error);
        return false;
    }
    carpeta = dir;
    ed.modificado = false;
    decir("Proyecto guardado en " + dir + ".");
    return true;
}

bool Controlador::exportar(const std::string& ruta) {
    if (ed.pr.pistas.empty() || ed.pr.largo() == 0) {
        decir("No hay nada para exportar. Importá un audio con Alt I.");
        return false;
    }
    Audio m = ed.pr.mezcla();
    std::string error;
    if (!exportar_wav(ruta, m, 16, error)) {
        decir("No pude exportar. " + error);
        return false;
    }
    decir("Exportado a " + ruta + ", 16 bits, dura " + tiempo_txt((int64_t)m.frames()) + ".");
    return true;
}

void Controlador::reproducir() {
    if (!rep) { decir("No hay salida de audio en esta máquina."); return; }
    if (ed.pr.pistas.empty() || ed.pr.largo() == 0) { decir("No hay nada para reproducir. Importá un audio con Alt I."); return; }
    Audio m = ed.pr.mezcla();
    inicio_rep = ed.cursor;
    if (!rep->iniciar(m, ed.cursor)) { decir("No pude empezar a reproducir."); return; }
    decir("Reproduciendo desde " + tiempo_txt(ed.cursor) + ".");
}

void Controlador::parar(bool volver_al_inicio) {
    if (!rep || !rep->sonando()) { decir("No está reproduciendo."); return; }
    rep->parar();
    if (volver_al_inicio) ed.cursor = inicio_rep;
    decir("Detenido. Cursor en " + tiempo_txt(ed.cursor) + ".");
}

void Controlador::mover_cursor(int64_t muestra) {
    int64_t largo = (int64_t)ed.pr.largo();
    if (iman) muestra = ed.ajustar_rejilla(std::max<int64_t>(0, muestra), (int64_t)(paso_s * ed.pr.sr));
    if (muestra < 0) muestra = 0;
    if (muestra > largo) muestra = largo;
    ed.cursor = muestra;
    decir(tiempo_txt(ed.cursor) + ".");
}

void Controlador::mover_paso(bool control, bool mayus, int direccion) {
    double p = (control && !mayus) ? 10.0 : (control && mayus) ? 0.1 : paso_s;
    int64_t n = ed.cursor + (int64_t)((direccion < 0 ? -p : p) * ed.pr.sr);
    mover_cursor(n);
}

void Controlador::al_inicio() { mover_cursor(0); }
void Controlador::al_fin() { mover_cursor((int64_t)ed.pr.largo()); }

void Controlador::dividir() {
    ed.cursor = ed.cursor;
    if (ed.pr.pistas.empty()) { decir("No hay pistas."); return; }
    if (ed.dividir(pista_sel, ed.cursor)) {
        ed.modificado = true;
        decir("Dividido en " + tiempo_txt(ed.cursor) + ". La pista " + std::to_string(pista_sel + 1) + " tiene " + std::to_string(ed.pr.pistas[pista_sel].clips.size()) + " clips.");
    } else {
        decir("No hay ningún clip en el cursor en la pista " + std::to_string(pista_sel + 1) + ".");
    }
}

void Controlador::borrar_clip() {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    int pi = pista_sel, ci = clip_sel;
    if (!ed.borrar_clip(pi, ci)) { decir("No pude borrar el clip."); return; }
    ed.modificado = true;
    corregir_seleccion();
    decir("Clip borrado. Quedan " + std::to_string(ed.pr.pistas[pi].clips.size()) + " en la pista. Control Z lo devuelve.");
}

void Controlador::copiar() {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    if (ed.copiar_clip(pista_sel, clip_sel)) decir("Clip copiado.");
    else decir("No pude copiar el clip.");
}

void Controlador::cortar() {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    if (ed.cortar_clip(pista_sel, clip_sel)) { ed.modificado = true; corregir_seleccion(); decir("Clip cortado. Control V lo pega."); }
    else decir("No pude cortar el clip.");
}

void Controlador::pegar() {
    ed.cursor = ed.cursor;
    if (ed.pr.pistas.empty()) { decir("No hay pistas."); return; }
    if (ed.pegar(pista_sel, ed.cursor)) { ed.modificado = true; decir("Pegado en " + tiempo_txt(ed.cursor) + "."); }
    else decir("No hay nada para pegar.");
}

void Controlador::deshacer() {
    if (ed.undo()) { ed.modificado = true; corregir_seleccion(); decir("Deshecho. Cursor en " + tiempo_txt(ed.cursor) + "."); }
    else decir("No hay nada para deshacer.");
}

void Controlador::rehacer() {
    if (ed.redo()) { ed.modificado = true; corregir_seleccion(); decir("Rehecho. Cursor en " + tiempo_txt(ed.cursor) + "."); }
    else decir("No hay nada para rehacer.");
}

void Controlador::cambiar_lista() {
    en_clips = !en_clips;
    if (en_clips) {
        Pista* p = pista_actual();
        if (!p || p->clips.empty()) decir("Lista de clips, vacía. La pista " + std::to_string(pista_sel + 1) + " no tiene clips.");
        else decir("Lista de clips de la pista " + std::to_string(pista_sel + 1) + ", " + std::to_string(p->clips.size()) + " clips.");
    } else {
        decir("Lista de pistas, " + std::to_string(ed.pr.pistas.size()) + " pistas.");
    }
}

void Controlador::arriba() {
    if (en_clips) {
        Pista* p = pista_actual();
        if (!p || p->clips.empty()) { decir("No hay clips en esta pista."); return; }
        if (clip_sel > 0) clip_sel--;
        decir(lineas_clips()[clip_sel] + ".");
        return;
    }
    if (ed.pr.pistas.empty()) { decir("No hay pistas."); return; }
    if (pista_sel > 0) pista_sel--;
    clip_sel = 0;
    decir(lineas_pistas()[pista_sel] + ".");
}

void Controlador::abajo() {
    if (en_clips) {
        Pista* p = pista_actual();
        if (!p || p->clips.empty()) { decir("No hay clips en esta pista."); return; }
        if (clip_sel + 1 < (int)p->clips.size()) clip_sel++;
        decir(lineas_clips()[clip_sel] + ".");
        return;
    }
    if (ed.pr.pistas.empty()) { decir("No hay pistas."); return; }
    if (pista_sel + 1 < (int)ed.pr.pistas.size()) pista_sel++;
    clip_sel = 0;
    decir(lineas_pistas()[pista_sel] + ".");
}

void Controlador::decir_posicion() {
    int64_t largo = (int64_t)ed.pr.largo();
    int64_t quedan = largo - ed.cursor;
    if (quedan < 0) quedan = 0;
    std::string t = "Estás en " + tiempo_txt(ed.cursor) + ". Quedan " + tiempo_txt(quedan) + ".";
    if (ed.hay_seleccion()) t += " Hay una selección de " + tiempo_txt(ed.sel_ini) + " a " + tiempo_txt(ed.sel_fin) + ".";
    decir(t);
}

void Controlador::decir_duracion() {
    decir("El proyecto dura " + tiempo_txt((int64_t)ed.pr.largo()) + ".");
}

void Controlador::quitar_seleccion() {
    if (ed.hay_seleccion()) { ed.seleccionar(0, 0); decir("Selección quitada."); }
}

void Controlador::extender_seleccion(int direccion) {
    int64_t ancla = ed.hay_seleccion() ? ed.sel_ini : ed.cursor;
    int64_t n = ed.cursor + (int64_t)((direccion < 0 ? -paso_s : paso_s) * ed.pr.sr);
    if (n < 0) n = 0;
    if (n > (int64_t)ed.pr.largo()) n = (int64_t)ed.pr.largo();
    ed.cursor = n;
    ed.seleccionar(ancla, n);
    if (ed.hay_seleccion()) decir("Selección de " + tiempo_txt(ed.sel_ini) + " a " + tiempo_txt(ed.sel_fin) + ", dura " + tiempo_txt(ed.sel_fin - ed.sel_ini) + ".");
    else decir("Sin selección, en " + tiempo_txt(ed.cursor) + ".");
}


// ---------------------------------------------------------------- etapa 2

void Controlador::alternar_iman() {
    iman = !iman;
    if (iman) decir("Imán a la rejilla encendido, paso de " + std::to_string((int)std::lround(paso_s * 1000)) + " milisegundos.");
    else decir("Imán apagado.");
}

void Controlador::seleccionar_todo() {
    ed.seleccionar(0, (int64_t)ed.pr.largo());
    decir("Todo seleccionado, " + tiempo_txt((int64_t)ed.pr.largo()) + ".");
}

void Controlador::alternar_bucle() {
    ed.bucle = !ed.bucle;
    if (ed.bucle) decir(ed.hay_seleccion() ? "Bucle encendido, repite la selección." : "Bucle encendido. Marcá el inicio con I y el final con O.");
    else decir("Bucle apagado.");
}

void Controlador::bucle_inicio() {
    int64_t fin = ed.hay_seleccion() ? ed.sel_fin : -1;
    if (fin > ed.cursor) ed.seleccionar(ed.cursor, fin);
    else ed.seleccionar(ed.cursor, ed.cursor);
    decir("Inicio del bucle en " + tiempo_txt(ed.cursor) + ". Marcá el final con O.");
}

void Controlador::bucle_fin() {
    if (!ed.hay_seleccion()) { decir("Primero marcá el inicio del bucle con I."); return; }
    ed.seleccionar(ed.sel_ini, ed.cursor);
    if (ed.hay_seleccion()) decir("Bucle de " + tiempo_txt(ed.sel_ini) + " a " + tiempo_txt(ed.sel_fin) + ", dura " + tiempo_txt(ed.sel_fin - ed.sel_ini) + ".");
    else decir("El final quedó antes del inicio: no hay bucle.");
}

void Controlador::marcador_poner() {
    ed.cursor = ed.cursor;
    int i = ed.marcador_agregar(ed.cursor);
    ed.modificado = true;
    decir("Marcador " + ed.pr.marcadores[i].second + " en " + tiempo_txt(ed.cursor) + ".");
}

void Controlador::marcador_quitar() {
    if (ed.pr.marcadores.empty()) { decir("No hay marcadores."); return; }
    if (ed.marcador_quitar_cerca(ed.cursor)) { ed.modificado = true; decir("Marcador más cercano quitado. Quedan " + std::to_string(ed.pr.marcadores.size()) + "."); }
    else decir("No hay marcadores.");
}

void Controlador::saltar_marcador(int direccion) {
    int64_t b = ed.marcador_siguiente(ed.cursor, direccion);
    if (b < 0) { decir(direccion > 0 ? "No hay más marcadores hacia adelante." : "No hay más marcadores hacia atrás."); return; }
    std::string nombre;
    for (auto& m : ed.pr.marcadores) if (m.first == b) { nombre = m.second; break; }
    ed.cursor = b;
    decir((nombre.empty() ? std::string("Marcador") : nombre) + ", " + tiempo_txt(b) + ".");
}

void Controlador::region_crear() {
    int i = ed.region_desde_seleccion("");
    if (i < 0) { decir("Primero hacé una selección con Mayúsculas y flechas."); return; }
    ed.modificado = true;
    decir("Región " + ed.pr.regiones[i].nombre + " creada, de " + tiempo_txt(ed.pr.regiones[i].ini) + " a " + tiempo_txt(ed.pr.regiones[i].fin) + ".");
}

void Controlador::duplicar_clip() {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    if (ed.duplicar_clip(pista_sel, clip_sel)) { ed.modificado = true; corregir_seleccion(); decir("Clip duplicado a continuación. La pista tiene " + std::to_string(ed.pr.pistas[pista_sel].clips.size()) + " clips."); }
    else decir("No pude duplicar el clip.");
}

void Controlador::mover_clip_al_cursor() {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    if (ed.mover_clip(pista_sel, clip_sel, ed.cursor)) { ed.modificado = true; decir("Clip movido al cursor, " + tiempo_txt(ed.cursor) + "."); }
    else decir("No pude mover el clip.");
}

void Controlador::mezclar_todo() {
    ed.cursor = ed.cursor;
    int n = ed.mezclar_todo();
    if (n < 0) { decir("No hay nada para mezclar."); return; }
    ed.modificado = true;
    pista_sel = n;
    clip_sel = 0;
    decir("Todo mezclado en la pista " + std::to_string(n + 1) + ". Las demás quedaron silenciadas. Control Z lo deshace.");
}

void Controlador::unir_clips() {
    ed.cursor = ed.cursor;
    int n = ed.unir_clips(pista_sel);
    if (n > 1) { ed.modificado = true; corregir_seleccion(); decir("Clips unidos en uno solo."); }
    else decir("Esa pista no tiene dos clips para unir.");
}

void Controlador::borrar_pista() {
    if (ed.pr.pistas.empty()) { decir("No hay pistas."); return; }
    ed.cursor = ed.cursor;
    std::string nombre = ed.pr.pistas[pista_sel].nombre;
    if (!ed.borrar_pista(pista_sel)) { decir("No pude borrar la pista."); return; }
    ed.modificado = true;
    corregir_seleccion();
    decir("Pista " + nombre + " eliminada. Quedan " + std::to_string(ed.pr.pistas.size()) + ". Control Z la devuelve.");
}

void Controlador::recortar_clip(bool desde_inicio) {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    if (ed.recortar_clip(pista_sel, clip_sel, ed.cursor, desde_inicio)) {
        ed.modificado = true;
        const Clip& c = ed.pr.pistas[pista_sel].clips[clip_sel];
        decir(std::string(desde_inicio ? "Recortado el principio" : "Recortado el final") + " hasta el cursor. El clip dura " + tiempo_txt(c.largo) + ".");
    } else decir("El cursor no está dentro del clip.");
}

void Controlador::empujar_clip(int direccion) {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    int64_t d = (int64_t)(0.010 * ed.pr.sr);
    if (ed.empujar_clip(pista_sel, clip_sel, direccion > 0 ? d : -d)) { ed.modificado = true; decir("Clip empujado."); }
    else decir("No pude empujar el clip.");
}

void Controlador::deslizar_clip(int direccion) {
    ed.cursor = ed.cursor;
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    int64_t d = (int64_t)(0.010 * ed.pr.sr);
    if (ed.deslizar_clip(pista_sel, clip_sel, direccion > 0 ? d : -d)) { ed.modificado = true; decir("Contenido deslizado, sin mover el clip."); }
    else decir("No se puede deslizar más: el clip llegó al borde de su audio.");
}

void Controlador::cursor_al_pulso() {
    ed.cursor = ed.pulso_cercano(ed.cursor);
    decir("Cursor en el pulso más cercano, " + tiempo_txt(ed.cursor) + ".");
}

void Controlador::ciclar_toma(int direccion) {
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    if (ed.toma_ciclar(pista_sel, clip_sel, direccion)) {
        ed.modificado = true;
        decir("Ahora suena " + ed.pr.pistas[pista_sel].clips[clip_sel].toma_nombre + ".");
    } else decir("Ese clip tiene una sola toma.");
}

void Controlador::saltar_borde(int direccion) {
    int64_t b = ed.siguiente_borde(ed.cursor, direccion);
    if (b < 0) { decir(direccion > 0 ? "No hay más bordes de clip hacia adelante." : "No hay más bordes de clip hacia atrás."); return; }
    ed.cursor = b;
    decir("Borde en " + tiempo_txt(b) + ".");
}

void Controlador::marcar_en_cursor() {
    int r = ed.marcar_clip_en(pista_sel, ed.cursor);
    if (r < 0) { decir("No hay clip en el cursor en la pista " + std::to_string(pista_sel + 1) + "."); return; }
    decir(r ? "Clip marcado." : "Clip desmarcado.");
}

void Controlador::marcar_alternar_clip() {
    if (!clip_actual()) { decir("No hay clip elegido."); return; }
    int r = ed.marcar_alternar(pista_sel, clip_sel);
    if (r < 0) { decir("No hay clip elegido."); return; }
    decir(r ? "Clip marcado. Hay " + std::to_string((int)ed.marcados.size()) + " marcas." : "Clip desmarcado. Hay " + std::to_string((int)ed.marcados.size()) + " marcas.");
}

void Controlador::quitar_marcas() {
    ed.marcar_limpiar();
    decir("Marcas quitadas.");
}

void Controlador::ir_marca(int direccion) {
    int pi = pista_sel, ci = clip_sel;
    if (!ed.marcar_siguiente(pi, ci, direccion)) { decir("No hay clips marcados."); return; }
    pista_sel = pi;
    clip_sel = ci;
    en_clips = true;
    const Clip& c = ed.pr.pistas[pi].clips[ci];
    decir("Marca en la pista " + std::to_string(pi + 1) + ", clip " + std::to_string(ci + 1) + ": " + c.nombre + ".");
}

void Controlador::armar_pista() {
    if (ed.pr.pistas.empty()) { decir("No hay pistas."); return; }
    Pista& p = ed.pr.pistas[pista_sel];
    p.armada = !p.armada;
    ed.modificado = true;
    decir("Pista " + std::to_string(pista_sel + 1) + (p.armada ? " armada para grabar." : " desarmada."));
}

void Controlador::reproducir_clip() {
    if (!rep) { decir("No hay salida de audio en esta máquina."); return; }
    Clip* c = clip_actual();
    if (!c) { decir("No hay clip elegido."); return; }
    Audio a = c->audio();
    if (!rep->iniciar(a, 0)) { decir("No pude empezar a reproducir el clip."); return; }
    decir("Reproduciendo el clip " + std::to_string(clip_sel + 1) + ", dura " + tiempo_txt((int64_t)a.frames()) + ".");
}

std::string Controlador::ayuda_corta() const {
    return "Teclas de esta versión. Alt I importa un audio. Espacio reproduce o detiene. Control Espacio pausa donde estás. "
           "Flechas mueven el cursor, con Control diez segundos y con Control Mayúsculas una décima. Mayúsculas con flechas hace la selección. "
           "Tab cambia entre la lista de pistas y la de clips. Flecha arriba y abajo eligen. Control T crea una pista y Control Mayúsculas Suprimir la borra. "
           "S divide el clip en el cursor. Suprimir borra el clip. Control D lo duplica. Control Mayúsculas U une los clips de la pista. "
           "Control Z deshace y Control Y rehace. Control C, X y V copian, cortan y pegan. Control A selecciona todo. Escape quita la selección. "
           "Control corchete recorta el clip hasta el cursor. Alt con flechas empuja el clip y Alt Mayúsculas con flechas corre el audio adentro. "
           "Control Alt Mayúsculas M mueve el clip al cursor y Control Mayúsculas M mezcla todas las pistas en una nueva. "
           "M pone un marcador, Mayúsculas M lo quita y los corchetes saltan entre marcadores. Mayúsculas R crea una región con la selección. "
           "I y O marcan el inicio y el final del bucle, L lo prende y lo apaga. Alt S prende el imán. Control B pega el cursor al pulso. "
           "T cambia de toma y Mayúsculas T vuelve atrás. Las comas y los puntos saltan entre bordes de clip. "
           "A marca el clip que está en el cursor, Control Espacio marca el elegido y Control Mayúsculas Espacio quita todas las marcas. "
           "Control Alt con flechas recorre las marcas. F7 arma la pista para grabar. F6 reproduce el clip elegido. "
           "Control S guarda el proyecto y Control Mayúsculas O lo abre. Control Alt R exporta a WAV. "
           "Control Mayúsculas T dice dónde estás y cuánto queda. Control Mayúsculas J dice la duración. F12 dice estas teclas.";
}
}  // namespace ol
