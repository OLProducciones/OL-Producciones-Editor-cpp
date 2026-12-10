// Pruebas numericas de la edicion nueva: duplicar clip, recortar con el cursor, repetir, unir clips y borrar pista.
#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static std::shared_ptr<const Audio> fuente(double seg, double amp, double hz) {
    auto a = std::make_shared<Audio>(); a->sr = 44100; size_t n = (size_t)(seg * 44100); a->d.assign(n * 2, 0.f);
    for (size_t i = 0; i < n; i++) a->d[2 * i] = a->d[2 * i + 1] = (float)(amp * sin(2 * M_PI * hz * i / 44100));
    return a;
}
static Editor con_un_clip() {
    Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
    Pista p; p.nombre = "Voz"; Clip c; c.fuente = fuente(1.0, 0.3, 220); c.inicio = 4410; c.largo = c.fuente->frames(); c.nombre = "voz.wav";
    p.clips.push_back(c); e.pr.pistas.push_back(p); return e;
}
int main() {
    // 1) duplicar el clip
    {
        Editor e = con_un_clip();
        bool bien = e.duplicar_clip(0, 0);
        c("duplicar: hay dos clips", bien && e.pr.pistas[0].clips.size() == 2);
        c("duplicar: el nuevo empieza donde termina el primero", e.pr.pistas[0].clips[1].inicio == e.pr.pistas[0].clips[0].fin());
        c("duplicar: el nuevo dura lo mismo", e.pr.pistas[0].clips[1].largo == e.pr.pistas[0].clips[0].largo);
        c("duplicar: comparte el audio, no lo copia", e.pr.pistas[0].clips[1].fuente == e.pr.pistas[0].clips[0].fuente);
        c("duplicar: se puede deshacer", e.undo() && e.pr.pistas[0].clips.size() == 1);
    }
    // 2) recortar el inicio hasta el cursor
    {
        Editor e = con_un_clip(); auto& cl = e.pr.pistas[0].clips[0];
        int64_t pos = cl.inicio + 22050, off0 = cl.off, fin0 = cl.fin();
        bool bien = e.recortar_clip(0, 0, pos, true);
        c("recortar inicio: el clip empieza en el cursor", bien && cl.inicio == pos);
        c("recortar inicio: corre el audio lo mismo que recorto", cl.off == off0 + 22050);
        c("recortar inicio: termina donde terminaba", cl.fin() == fin0);
        Audio a = cl.audio(); int64_t idx = 22050;
        c("recortar inicio: el audio sigue siendo el mismo", std::fabs(a.d[0] - cl.fuente->d[2 * idx]) < 1e-6);
    }
    // 3) recortar el final desde el cursor
    {
        Editor e = con_un_clip(); auto& cl = e.pr.pistas[0].clips[0];
        int64_t pos = cl.inicio + 11025;
        bool bien = e.recortar_clip(0, 0, pos, false);
        c("recortar final: termina en el cursor", bien && cl.fin() == pos && cl.largo == 11025);
        c("recortar final: el inicio no se movio", cl.inicio == 4410 && cl.off == 0);
    }
    // 4) recortar fuera del clip no hace nada
    {
        Editor e = con_un_clip(); auto& cl = e.pr.pistas[0].clips[0];
        int64_t largo0 = cl.largo;
        c("recortar: antes del inicio no toca nada", !e.recortar_clip(0, 0, cl.inicio - 10, false) && cl.largo == largo0);
        c("recortar: despues del final no toca nada", !e.recortar_clip(0, 0, cl.fin() + 10, true) && cl.largo == largo0);
        c("recortar: justo en el borde no toca nada", !e.recortar_clip(0, 0, cl.inicio, true) && cl.largo == largo0);
    }
    // 5) repetir el clip
    {
        Editor e = con_un_clip();
        int n = e.repetir_clip(0, 0, 3);
        c("repetir: tres copias", n == 3 && e.pr.pistas[0].clips.size() == 4);
        auto& v = e.pr.pistas[0].clips;
        c("repetir: quedan una tras otra sin huecos", v[1].inicio == v[0].fin() && v[2].inicio == v[1].fin() && v[3].inicio == v[2].fin());
    }
    // 6) unir los clips de la pista
    {
        Editor e; e.pr.sr = 44100; e.pr.fx_on = false;
        Pista p; p.nombre = "Voz";
        auto s1 = fuente(0.5, 0.2, 200), s2 = fuente(0.5, 0.2, 300);
        Clip a; a.fuente = s1; a.inicio = 0; a.largo = s1->frames(); a.nombre = "a";
        Clip b; b.fuente = s2; b.inicio = 44100; b.largo = s2->frames(); b.nombre = "b";
        p.clips = {a, b}; e.pr.pistas.push_back(p);
        int cuantos = e.unir_clips(0);
        c("unir: junta los dos clips", cuantos == 2 && e.pr.pistas[0].clips.size() == 1);
        auto& u = e.pr.pistas[0].clips[0];
        c("unir: el clip unico empieza donde el primero", u.inicio == 0);
        c("unir: dura hasta el final del ultimo", u.fin() == 44100 + (int64_t)s2->frames());
        c("unir: el hueco queda en silencio", std::fabs(u.fuente->d[2 * 30000]) < 1e-4);
        c("unir: el segundo audio arranca donde estaba", std::fabs(u.fuente->d[2 * 44100] - s2->d[0]) < 1e-3);
    }
    // 7) borrar la pista
    {
        Editor e; e.pr.sr = 44100;
        Pista a, b, cc;
        a.nombre = "Voz";
        b.nombre = "Musica"; b.destino = 2; b.padre = 2; Envio ev; ev.destino = 2; ev.nivel_db = -3; b.envios.push_back(ev);
        b.sc.fuentes = {2};
        Comp k; k.fuentes = {2}; b.comps.push_back(k);
        cc.nombre = "Bus";
        e.pr.pistas = {a, b, cc};
        bool bien = e.borrar_pista(0);
        auto& v = e.pr.pistas;
        c("borrar pista: quedan dos", bien && v.size() == 2);
        c("borrar pista: la voz ahora es la musica", v[0].nombre == "Musica");
        c("borrar pista: el bus pasa a ser la pista 1", v[0].destino == 1 && v[0].padre == 1);
        c("borrar pista: el envio apunta a la pista 1", v[0].envios.size() == 1 && v[0].envios[0].destino == 1 && v[0].envios[0].nivel_db == -3);
        c("borrar pista: el sidechain apunta a la pista 1", v[0].sc.fuentes.size() == 1 && v[0].sc.fuentes[0] == 1);
        c("borrar pista: los compresores tambien", v[0].comps.size() == 1 && v[0].comps[0].fuentes[0] == 1);
        c("borrar pista: se puede deshacer", e.undo() && e.pr.pistas.size() == 3 && e.pr.pistas[1].destino == 2);
        Editor f; Pista x, y; x.nombre = "A"; Envio e2; e2.destino = 1; x.envios.push_back(e2); y.nombre = "B";
        f.pr.pistas = {x, y}; f.borrar_pista(1);
        c("borrar pista: el envio que quedo sin destino se limpia", f.pr.pistas[0].envios.empty());
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
