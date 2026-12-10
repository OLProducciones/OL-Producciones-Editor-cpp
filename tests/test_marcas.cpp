// Pruebas numericas de las marcas de clips (trabajar varios clips a la vez).
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static Editor con_tres_clips() {
    Editor e; e.pr.sr = 44100;
    auto s = std::make_shared<Audio>(tono_prueba(44100, 1.0, 300, -12));
    Pista p; p.nombre = "A";
    for (int k = 0; k < 3; k++) { Clip c; c.fuente = s; c.largo = 44100; c.inicio = 44100 * k; c.nombre = "clip" + std::to_string(k + 1); p.clips.push_back(c); }
    e.pr.pistas.push_back(p);
    Pista q; q.nombre = "B"; Clip d; d.fuente = s; d.largo = 44100; d.inicio = 0; q.clips.push_back(d);
    e.pr.pistas.push_back(q);
    return e;
}
int main() {
    Editor e = con_tres_clips();
    c("marcas: al principio no hay ninguna", e.marcados_validos() == 0);
    c("marcas: marcar un clip devuelve 1", e.marcar_alternar(0, 1) == 1 && e.esta_marcado(0, 1));
    c("marcas: queda una marca", e.marcados_validos() == 1);
    c("marcas: el mismo clip se desmarca", e.marcar_alternar(0, 1) == 0 && !e.esta_marcado(0, 1) && e.marcados_validos() == 0);
    c("marcas: un clip que no existe no se marca", e.marcar_alternar(0, 9) == -1 && e.marcar_alternar(7, 0) == -1);
    e.marcar_alternar(0, 0); e.marcar_alternar(0, 2); e.marcar_alternar(1, 0);
    c("marcas: tres marcas en dos pistas", e.marcados_validos() == 3);
    // marcar el clip que está bajo una posición
    e.marcar_limpiar();
    c("marcas: marca el clip que cubre la posición", e.marcar_clip_en(0, 44100 + 100) == 1 && e.esta_marcado(0, 1));
    c("marcas: fuera de todo clip no marca", e.marcar_clip_en(0, 10 * 44100) == 0);
    // recorrer las marcas
    e.marcar_limpiar();
    e.marcar_alternar(0, 0); e.marcar_alternar(0, 2); e.marcar_alternar(1, 0);
    int pi = 0, ci = 0;
    c("marcas: la siguiente después de la primera es el clip 3", e.marcar_siguiente(pi, ci, 1) && pi == 0 && ci == 2);
    c("marcas: la siguiente es la de la otra pista", e.marcar_siguiente(pi, ci, 1) && pi == 1 && ci == 0);
    c("marcas: al final vuelve a la primera", e.marcar_siguiente(pi, ci, 1) && pi == 0 && ci == 0);
    c("marcas: hacia atrás da la vuelta", e.marcar_siguiente(pi, ci, -1) && pi == 1 && ci == 0);
    // se podan las marcas de clips que ya no existen
    e.borrar_clip(0, 2);
    c("marcas: al borrar un clip la marca se poda", e.marcados_validos() == 2);
    e.marcar_limpiar();
    c("marcas: quitar todas deja cero", e.marcados_validos() == 0);
    // las marcas no tocan el proyecto ni el deshacer
    Editor f = con_tres_clips();
    size_t antes = f.deshacer.size();
    f.marcar_alternar(0, 0);
    c("marcas: marcar no ensucia el deshacer", f.deshacer.size() == antes);
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
