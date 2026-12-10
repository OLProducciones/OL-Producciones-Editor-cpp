#include "../core/core.h"
#include <cstdio>
#include <cmath>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
int main() {
    Editor e; e.pr.sr = 44100; Pista p; p.nombre = "A";
    auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.assign(44100 * 2 * 4, 0.5f);
    Clip cl; cl.fuente = a; cl.largo = 44100 * 4; cl.nombre = "uno"; p.clips.push_back(cl); e.pr.pistas.push_back(p);
    c("dividir a 1 s da 2 clips con offsets", e.dividir(0, 44100) && e.pr.pistas[0].clips.size() == 2 && e.pr.pistas[0].clips[1].off == 44100 && e.pr.pistas[0].clips[1].largo == 3 * 44100 && e.pr.pistas[0].clips[0].largo == 44100);
    c("dividir fuera de un clip falla", !e.dividir(0, 99 * 44100));
    c("deshacer devuelve 1 clip", e.undo() && e.pr.pistas[0].clips.size() == 1);
    c("rehacer vuelve a 2", e.redo() && e.pr.pistas[0].clips.size() == 2);
    e.dividir(0, 2 * 44100);
    c("cortar y pegar mueve el clip", e.cortar_clip(0, 1) && e.pr.pistas[0].clips.size() == 2 && e.pegar(0, 10 * 44100) && e.pr.pistas[0].clips.back().inicio == 10 * 44100);
    c("mover clip reordena", e.mover_clip(0, 2, 0) && e.pr.pistas[0].clips.front().inicio == 0);
    c("borrar clip", e.borrar_clip(0, 0) && e.pr.pistas[0].clips.size() == 2);
    c("indices malos no rompen", !e.borrar_clip(5, 0) && !e.borrar_clip(0, 9) && !e.pegar(3, 0));
    e.pr.pistas[0].env_vol = {{0, 0.0}, {44100, -6.0}}; e.pr.marcadores = {{100, "Ñandú \"x\""}}; e.pr.regiones = {{1, 5, "R"}};
    std::string er; bool g = guardar_proyecto(e.pr, ol::ruta_temporal("pcpp"), er); Proyecto q; bool l = abrir_proyecto(q, ol::ruta_temporal("pcpp"), er);
    c("guardar y abrir en C++ conserva todo", g && l && q.pistas[0].clips.size() == 2 && q.pistas[0].env_vol.size() == 2 && q.marcadores[0].second == "Ñandú \"x\"" && q.regiones[0].nombre == "R");
    Audio m1 = e.pr.mezcla(false), m2 = q.mezcla(false); bool igual = m1.d == m2.d && m1.frames() > 0;
    c("la mezcla antes y después de guardar es idéntica", igual);
    {
        Proyecto q; q.sr = 44100; Pista p1; auto mk = [&](float amp) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.resize(44100 * 2 * 6); for (size_t i = 0; i < a->frames(); i++) a->d[2 * i] = a->d[2 * i + 1] = amp * std::sin(2 * 3.14159265f * 300 * i / 44100); Clip k; k.fuente = a; k.largo = 44100 * 6; return k; };
        Clip c1 = mk(0.03f), c2 = mk(0.3f), c3 = mk(0.f); c2.inicio = 7 * 44100; p1.clips = {c1, c2, c3}; q.pistas.push_back(p1);
        int salt = 0; int n = igualar_sonoridad(q, -16.0, &salt);
        c("igualar: 2 clips cambiados, 1 en silencio", n == 2 && salt == 1);
        double l1 = sonoridad_lufs(q.pistas[0].clips[0].audio()), l2 = sonoridad_lufs(q.pistas[0].clips[1].audio());
        c("igualar: ambos a -16 LUFS (+-0.1)", std::fabs(l1 + 16) < 0.1 && std::fabs(l2 + 16) < 0.1);
        q.regiones = {{44100, 3 * 44100, "Cuña uno"}, {50 * 44100, 60 * 44100, "fuera"}};
        auto rr = renderizar_regiones(q);
        c("regiones: 1 archivo de 2 s con nombre", rr.size() == 1 && rr[0].first == "1 Cuña uno" && rr[0].second.frames() == 2 * 44100);
        Audio mz = q.mezcla(); auto ve = listo_emitir(mz, normas()[0]);
        c("listo para emitir: audio a -16 sin problemas de nivel", ve.problemas.empty() || ve.problemas[0].find("Suena") == std::string::npos);
    }
    {   // edición en cascada (ripple)
        Editor r; r.pr.sr = 44100; auto mk = [&](int64_t ini, int64_t seg) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.assign(44100 * 2 * seg, 0.2f); Clip k; k.fuente = a; k.inicio = ini * 44100; k.largo = seg * 44100; return k; };
        Pista pa; pa.clips = {mk(0, 2), mk(3, 2), mk(6, 2)}; Pista pb; pb.clips = {mk(6, 2)};
        r.pr.pistas = {pa, pb};
        r.borrar_clip(0, 1);
        c("cascada apagada: borrar no mueve", r.pr.pistas[0].clips[1].inicio == 6 * 44100);
        r.undo();
        r.cascada = 1; r.borrar_clip(0, 1);
        c("cascada una pista: 6 -> 4", r.pr.pistas[0].clips[1].inicio == 4 * 44100);
        c("cascada una pista: la otra pista no se mueve", r.pr.pistas[1].clips[0].inicio == 6 * 44100);
        r.undo();
        r.cascada = 2; r.borrar_clip(0, 1);
        c("cascada todas: b1 6 -> 4", r.pr.pistas[1].clips[0].inicio == 4 * 44100);
        r.undo();
        r.cascada = 1; r.copiar_clip(0, 0); r.pegar(0, 44100);
        c("cascada pegar: el de 3 -> 5 y el de 6 -> 8", r.pr.pistas[0].clips[2].inicio == 5 * 44100 && r.pr.pistas[0].clips[3].inicio == 8 * 44100);
        c("cascada pegar: el pegado queda en 1", r.pr.pistas[0].clips[1].inicio == 44100);
        c("cascada deshacer devuelve posiciones", r.undo() && r.pr.pistas[0].clips.size() == 3 && r.pr.pistas[0].clips[1].inicio == 3 * 44100);
    }
    {   // tomas (versiones alternativas de un clip)
        Editor t; t.pr.sr = 44100;
        auto mk = [&](float amp) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.assign(44100 * 4, amp); Clip k; k.fuente = a; k.largo = 44100 * 2; return k; };
        Pista p; p.clips = {mk(0.1f)}; t.pr.pistas = {p};
        c("sin tomas, ciclar falla sin romper", !t.toma_ciclar(0, 0, 1) && t.pr.pistas[0].clips[0].toma_nombre == "Toma 1");
        auto a500 = std::make_shared<Audio>(); a500->sr = 44100; a500->d.assign(44100 * 4, 0.5f);
        auto a900 = std::make_shared<Audio>(); a900->sr = 44100; a900->d.assign(44100 * 4, 0.9f);
        t.toma_agregar(0, 0, a500, "plena 500"); t.toma_agregar(0, 0, a900, "plena 900");
        c("dos alternativas", t.pr.pistas[0].clips[0].tomas.size() == 2);
        t.toma_ciclar(0, 0, 1);
        c("siguiente: activa plena 500 y cambia la fuente", t.pr.pistas[0].clips[0].toma_nombre == "plena 500" && t.pr.pistas[0].clips[0].fuente == a500);
        t.toma_ciclar(0, 0, 1); t.toma_ciclar(0, 0, 1);
        c("da la vuelta: Toma 1", t.pr.pistas[0].clips[0].toma_nombre == "Toma 1");
        t.toma_ciclar(0, 0, -1);
        c("anterior: plena 900", t.pr.pistas[0].clips[0].toma_nombre == "plena 900");
        c("deshacer devuelve la toma", t.undo() && t.pr.pistas[0].clips[0].toma_nombre == "Toma 1");
        t.toma_borrar(0, 0);
        c("borrar la activa promueve la primera alternativa", t.pr.pistas[0].clips[0].toma_nombre == "plena 500" && t.pr.pistas[0].clips[0].tomas.size() == 1);
        std::string er; bool g = guardar_proyecto(t.pr, ol::ruta_temporal("ptomas"), er); Proyecto q2; bool l = abrir_proyecto(q2, ol::ruta_temporal("ptomas"), er);
        c("guardar/abrir conserva las tomas", g && l && q2.pistas[0].clips[0].toma_nombre == "plena 500" && q2.pistas[0].clips[0].tomas.size() == 1 && q2.pistas[0].clips[0].tomas[0].second == "plena 900" && q2.pistas[0].clips[0].tomas[0].first->d == a900->d);
    }
    {   // empujar y ajustar a marcadores
        Editor n; n.pr.sr = 44100;
        auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.assign(44100 * 8, 0.2f);
        Pista p; Clip k; k.fuente = a; k.inicio = 3 * 44100; k.largo = 2 * 44100; p.clips = {k}; n.pr.pistas = {p};
        n.empujar_clip(0, 0, 441);   // 10 ms
        c("empujar +10 ms mueve justo", n.pr.pistas[0].clips[0].inicio == 3 * 44100 + 441);
        n.empujar_clip(0, 0, -441);
        c("empujar -10 ms vuelve", n.pr.pistas[0].clips[0].inicio == 3 * 44100);
        n.pr.pistas[0].clips[0].inicio = 100; n.empujar_clip(0, 0, -441);
        c("empujar no baja de 0", n.pr.pistas[0].clips[0].inicio == 0);
        c("sin marcadores, ajustar falla", !n.ajustar_a_marcador(0, 0));
        n.pr.marcadores = {{3 * 44100 + 100, "uno"}, {9 * 44100, "dos"}};
        n.pr.pistas[0].clips[0].inicio = 3 * 44100 - 50;
        n.ajustar_a_marcador(0, 0);
        c("ajustar al marcador más cercano", n.pr.pistas[0].clips[0].inicio == 3 * 44100 + 100);
        c("deshacer devuelve la posición", n.undo() && n.pr.pistas[0].clips[0].inicio == 3 * 44100 - 50);
    }
    {   // congelar y descongelar pista
        Editor z; z.pr.sr = 44100;
        auto mk = [&](int64_t ini) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.resize(44100 * 2 * 2); for (size_t i = 0; i < a->frames(); i++) a->d[2 * i] = a->d[2 * i + 1] = 0.2f * std::sin(2 * 3.14159265f * 300 * i / 44100); Clip k; k.fuente = a; k.inicio = ini; k.largo = 44100 * 2; return k; };
        Pista p; p.nombre = "Voz"; p.clips = {mk(44100), mk(4 * 44100)}; p.eq[0] = 3; p.eq[1] = -2; p.eq[2] = 1;
        z.pr.pistas = {p};
        Audio antes = z.pr.mezcla(false);
        c("congelar: un solo clip y efectos apagados", z.congelar_pista(0) && z.pr.pistas[0].clips.size() == 1 && z.pr.pistas[0].eq[0] == 0);
        Audio despues = z.pr.mezcla(false);
        double dif = 0; for (size_t i = 0; i < antes.d.size(); i++) dif = std::max(dif, (double)std::fabs(antes.d[i] - despues.d[i]));
        c("la mezcla no cambia al congelar", dif < 1e-4);
        c("congelar dos veces falla", !z.congelar_pista(0));
        c("empieza donde el primer clip", z.pr.pistas[0].clips[0].inicio == 44100);
        c("descongelar devuelve clips y efectos", z.descongelar_pista(0) && z.pr.pistas[0].clips.size() == 2 && z.pr.pistas[0].eq[0] == 3);
        Audio final = z.pr.mezcla(false);
        double dif2 = 0; for (size_t i = 0; i < antes.d.size(); i++) dif2 = std::max(dif2, (double)std::fabs(antes.d[i] - final.d[i]));
        c("la mezcla vuelve a ser la original", dif2 < 1e-4);
        c("descongelar sin congelar falla", !z.descongelar_pista(0));
        z.pr.pistas[0].eq[0] = 0; z.pr.pistas[0].eq[1] = 0; z.pr.pistas[0].eq[2] = 0;
        c("sin efectos no se congela", !z.congelar_pista(0));
    }
    {   // plantillas de pista
        Pista p; p.nombre = "Voz del informativo"; p.vol_db = -3; p.pan = 0.2; p.fx_nombre = "Voz de radio"; p.eq[0] = 2; p.eq[1] = -1; p.eq[2] = 3; p.env_vol = {{0, -6.0}, {44100, 0.0}};
        std::string er;
        c("guardar plantilla", guardar_plantilla(p, p.nombre, ol::ruta_temporal("plantillas_cpp.json"), er));
        std::map<std::string, Pista> pl;
        c("cargar plantillas", cargar_plantillas(ol::ruta_temporal("plantillas_cpp.json"), pl) && pl.count("Voz del informativo"));
        auto& q = pl["Voz del informativo"];
        c("ajustes conservados", q.vol_db == -3 && q.pan == 0.2 && q.fx_nombre == "Voz de radio" && q.eq[0] == 2 && q.eq[2] == 3 && q.env_vol.size() == 2);
        Pista p2; p2.vol_db = -9;
        guardar_plantilla(p2, "Voz del informativo", ol::ruta_temporal("plantillas_cpp.json"), er);
        std::map<std::string, Pista> pl2; cargar_plantillas(ol::ruta_temporal("plantillas_cpp.json"), pl2);
        c("sobrescribe", pl2["Voz del informativo"].vol_db == -9 && pl2.size() == 1);
        std::map<std::string, Pista> pl3;
        c("archivo ausente da mapa vacío", !cargar_plantillas(ol::ruta_temporal("no_existe_xyz.json"), pl3) && pl3.empty());
    }
    {   // buses: enviar una pista a otra
        Proyecto pr; pr.sr = 44100;
        Pista mus; mus.nombre = "Música"; Pista bus; bus.nombre = "Bus";
        pr.pistas.push_back(mus); pr.pistas.push_back(bus);
        auto fu = std::make_shared<Audio>(); fu->sr = 44100; fu->d.resize(44100 * 2 * 2);
        for (size_t i = 0; i < fu->frames(); i++) fu->d[2 * i] = fu->d[2 * i + 1] = 0.2f * std::sin(2 * 3.14159265f * 400 * i / 44100);
        Clip cl; cl.fuente = fu; cl.largo = 44100 * 2; cl.nombre = "tema";
        pr.pistas[0].clips.push_back(cl);
        Audio sin_bus = pr.mezcla(false);
        pr.pistas[0].destino = 1; pr.pistas[1].vol_db = -6;
        Audio con_bus = pr.mezcla(false);
        float g = (float)std::pow(10.0, -6.0 / 20);
        double dif = 0; for (size_t i = 0; i < sin_bus.d.size(); i++) dif = std::max(dif, (double)std::fabs(con_bus.d[i] - sin_bus.d[i] * g));
        c("bus: aplica el volumen del bus al envío", dif < 1e-5);
        pr.pistas[1].eq[0] = 12;
        Audio con_eq = pr.mezcla(false);
        bool igual = true; for (size_t i = 0; i < con_bus.d.size(); i++) if (std::fabs(con_bus.d[i] - con_eq.d[i]) > 1e-6) { igual = false; break; }
        c("bus: el bus ecualiza lo recibido", !igual);
        pr.pistas[1].eq[0] = 0; pr.pistas[0].destino = -1;
        Audio otra = pr.mezcla(false);
        c("bus: sin envío suena como al principio", otra.d == sin_bus.d);
        pr.pistas[0].destino = 1; pr.pistas[1].destino = 0;   // intento de ciclo
        Audio cic = pr.mezcla(false);
        bool fin = true; for (float v : cic.d) if (!std::isfinite(v)) { fin = false; break; }
        c("bus: ciclo imposible, el bus no envía", fin);
        pr.pistas[1].destino = -1;
        pr.pistas[0].mute = true;
        Audio mudo = pr.mezcla(false);
        bool cero = true; for (float v : mudo.d) if (v != 0.f) { cero = false; break; }
        c("bus: pista silenciada no envía", cero);
        pr.pistas[0].mute = false;
        std::string er;
        c("bus: guardar", guardar_proyecto(pr, ol::ruta_temporal("pr_bus_cpp"), er));
        Proyecto q;
        c("bus: abrir conserva el envío", abrir_proyecto(q, ol::ruta_temporal("pr_bus_cpp"), er) && q.pistas[0].destino == 1 && q.pistas[1].destino == -1);
        Audio re = q.mezcla(false);
        double dif2 = 0; for (size_t i = 0; i < con_bus.d.size() && i < re.d.size(); i++) dif2 = std::max(dif2, (double)std::fabs(re.d[i] - con_bus.d[i]));
        c("bus: la mezcla reabierta suena igual", dif2 < 1e-5);
    }
    {   // insertar hueco en el cursor
        Proyecto pr; pr.sr = 44100; Pista voz; voz.nombre = "Voz"; Pista mus2; mus2.nombre = "Música";
        auto mk = [&](float fr, double s, int64_t ini) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.resize((size_t)(44100 * 2 * s));
            for (size_t i = 0; i < a->frames(); i++) a->d[2 * i] = a->d[2 * i + 1] = 0.2f * std::sin(2 * 3.14159265f * fr * i / 44100);
            Clip k; k.fuente = a; k.largo = (int64_t)(44100 * s); k.inicio = ini; return k; };
        voz.clips = {mk(300, 4, 0), mk(500, 2, 5 * 44100)}; mus2.clips = {mk(700, 8, 0)};
        pr.pistas = {voz, mus2};
        Editor h; h.pr = pr; h.cascada = 0;
        c("hueco: divide el clip que cruza y corre los de atrás", h.insertar_hueco(0, 2 * 44100, 2 * 44100) == 2
            && h.pr.pistas[0].clips.size() == 3 && h.pr.pistas[0].clips[1].inicio == 4 * 44100 && h.pr.pistas[0].clips[2].inicio == 7 * 44100);
        c("hueco: la otra pista no se mueve", h.pr.pistas[1].clips.size() == 1 && h.pr.pistas[1].clips[0].inicio == 0);
        c("hueco: deshacer devuelve todo", h.undo() && h.pr.pistas[0].clips.size() == 2);
        h.cascada = 2; h.pr.marcadores = {{44100, "A"}, {3 * 44100, "B"}};
        h.pr.regiones = {{0, 44100, "R1"}, {6 * 44100, 7 * 44100, "R2"}, {44100, 3 * 44100, "R3"}};
        int mv = h.insertar_hueco(0, 2 * 44100, 2 * 44100);
        c("hueco: con cascada 2 mueve todas y divide la que cruza", mv == 3 && h.pr.pistas[1].clips.size() == 2 && h.pr.pistas[1].clips[1].inicio == 4 * 44100);
        c("hueco: marcadores y regiones se corren o alargan", h.pr.marcadores[1].first == 5 * 44100 && h.pr.regiones[1].ini == 8 * 44100 && h.pr.regiones[2].fin == 5 * 44100 && h.pr.regiones[0].fin == 44100);
        c("hueco: deshacer también devuelve marcadores", h.undo() && h.pr.marcadores[1].first == 3 * 44100 && h.pr.pistas[1].clips.size() == 1);
        size_t nd = h.deshacer.size();
        c("hueco: sin nada que mover no deja deshacer", h.insertar_hueco(0, 100 * 44100, 44100) == 0 && h.deshacer.size() == nd);
    }
    {   // deslizar el contenido del clip sin mover sus bordes
        auto fu = std::make_shared<Audio>(); fu->sr = 44100; fu->d.resize(44100 * 2 * 4);
        for (size_t i = 0; i < fu->frames(); i++) fu->d[2 * i] = fu->d[2 * i + 1] = 0.2f * std::sin(2 * 3.14159265f * 400 * i / 44100);
        Proyecto pr; pr.sr = 44100; Pista p; p.nombre = "Voz";
        Clip k; k.fuente = fu; k.off = 44100; k.largo = 2 * 44100; p.clips = {k}; pr.pistas = {p};
        Editor s; s.pr = pr; int64_t ini = s.pr.pistas[0].clips[0].inicio, lar = s.pr.pistas[0].clips[0].largo;
        c("deslizar: baja el offset sin mover el clip", s.deslizar_clip(0, 0, -4410) && s.pr.pistas[0].clips[0].off == 44100 - 4410
            && s.pr.pistas[0].clips[0].inicio == ini && s.pr.pistas[0].clips[0].largo == lar);
        c("deslizar: deshacer restaura", s.undo() && s.pr.pistas[0].clips[0].off == 44100);
        c("deslizar: tope del final de la fuente", s.deslizar_clip(0, 0, 999 * 44100) && s.pr.pistas[0].clips[0].off == (int64_t)fu->frames() - lar);
        size_t nd = s.deshacer.size();
        c("deslizar: en el tope no deja deshacer", !s.deslizar_clip(0, 0, 1) && s.deshacer.size() == nd);
        c("deslizar: tope en cero", s.deslizar_clip(0, 0, -999LL * 44100) && s.pr.pistas[0].clips[0].off == 0);
        Clip entero; entero.fuente = fu; entero.largo = (int64_t)fu->frames(); s.pr.pistas[0].clips.push_back(entero);
        c("deslizar: clip sin margen no se mueve", !s.deslizar_clip(0, 1, 4410));
    }
    {   // duplicar pista y cerrar huecos
        Proyecto pr; pr.sr = 44100; Pista v; v.nombre = "Voz"; v.vol_db = -3; v.pan = 0.2; Pista mu; mu.nombre = "Música";
        auto mk = [&](float fr, double s, int64_t ini) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.resize((size_t)(44100 * 2 * s));
            for (size_t i = 0; i < a->frames(); i++) a->d[2 * i] = a->d[2 * i + 1] = 0.2f * std::sin(2 * 3.14159265f * fr * i / 44100);
            Clip k; k.fuente = a; k.largo = (int64_t)(44100 * s); k.inicio = ini; return k; };
        v.clips = {mk(300, 1, 0), mk(500, 1, 3 * 44100)}; mu.clips = {mk(700, 2, 9 * 44100)};
        pr.pistas = {v, mu};
        Editor d; d.pr = pr;
        c("duplicar: queda debajo con nombre copia", d.duplicar_pista(0) && d.pr.pistas.size() == 3 && d.pr.pistas[1].nombre == "Voz (copia)");
        c("duplicar: copia clips y ajustes, comparte audio", d.pr.pistas[1].clips.size() == 2 && d.pr.pistas[1].vol_db == -3 && d.pr.pistas[1].clips[0].fuente == d.pr.pistas[0].clips[0].fuente);
        c("duplicar: deshacer quita la copia", d.undo() && d.pr.pistas.size() == 2);
        c("cerrar: junta en orden, el primero quieto", d.cerrar_huecos(0) == 1 && d.pr.pistas[0].clips[0].inicio == 0 && d.pr.pistas[0].clips[1].inicio == 44100);
        c("cerrar: la otra pista no se mueve", d.pr.pistas[1].clips[0].inicio == 9 * 44100);
        c("cerrar: deshacer devuelve", d.undo() && d.pr.pistas[0].clips[1].inicio == 3 * 44100);
        d.pr.pistas[1].clips.push_back(mk(800, 1, 15 * 44100));
        d.cascada = 2;
        c("cerrar: con cascada 2 junta todas", d.cerrar_huecos(0) == 2 && d.pr.pistas[0].clips[1].inicio == 44100 && d.pr.pistas[1].clips[1].inicio == 11 * 44100);
        d.cascada = 0;
        size_t nd = d.deshacer.size();
        c("cerrar: sin huecos no deja deshacer", d.cerrar_huecos(0) == 0 && d.deshacer.size() == nd);
    }
    {   // saltar entre bordes de clip
        Proyecto pr; pr.sr = 44100; Pista a, b; auto mk = [&](double s, int64_t ini) { auto x = std::make_shared<Audio>(); x->sr = 44100; x->d.assign((size_t)(44100 * 2 * s), 0.1f); Clip k; k.fuente = x; k.largo = (int64_t)(44100 * s); k.inicio = ini; return k; };
        a.clips = {mk(2, 0), mk(1, 3 * 44100)}; b.clips = {mk(1, 44100)}; pr.pistas = {a, b};
        Editor e; e.pr = pr; int64_t p = 0; std::vector<int64_t> r;
        for (int i = 0; i < 4; i++) { int64_t q = e.siguiente_borde(p, 1); if (q < 0) break; p = q; r.push_back(q / 44100); }
        c("borde: recorre 1,2,3,4 hacia adelante", r == std::vector<int64_t>({1, 2, 3, 4}) && e.siguiente_borde(4 * 44100, 1) < 0);
        c("borde: hacia atrás y sin más al inicio", e.siguiente_borde(4 * 44100, -1) == 3 * 44100 && e.siguiente_borde(0, -1) < 0);
    }
    c("etiqueta: pista vacía dice vacía", etiqueta_pista(2, "Voz", 0) == "Pista 2: Voz, vacía");
    c("etiqueta: con clips no dice vacía", etiqueta_pista(1, "Voz", 3) == "Pista 1: Voz, 3 clips" && etiqueta_pista(1, "Voz", 1) == "Pista 1: Voz, 1 clip");
    {
        Editor e; e.pr.sr = 1000; auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 10000, 0.5f);
        for (int k = 0; k < 2; k++) { Pista p; Clip cl; cl.fuente = a; cl.largo = 10000; p.clips.push_back(cl); e.pr.pistas.push_back(p); }
        e.seleccionar(6000, 3000);
        c("seleccion ordena extremos", e.sel_ini == 3000 && e.sel_fin == 6000 && e.hay_seleccion());
        e.seleccionar(5, 5); c("seleccion vacía se borra", !e.hay_seleccion()); e.seleccionar(3000, 6000);
        c("copiar seleccion: trozo de 3 s con offset", e.seleccion_copiar(0) && e.portapapeles[0].inicio == 3000 && e.portapapeles[0].off == 3000 && e.portapapeles[0].largo == 3000);
        int n = e.seleccion_quitar(0, true);
        c("quitar en una pista: deja 2 trozos, la otra pista intacta", n == 1 && e.pr.pistas[0].clips.size() == 2 && e.pr.pistas[1].clips.size() == 1 && e.pr.pistas[0].clips[0].largo == 3000 && e.pr.pistas[0].clips[1].inicio == 6000 && e.pr.pistas[0].clips[1].off == 6000 && !e.hay_seleccion());
        c("deshacer devuelve el clip entero", e.undo() && e.pr.pistas[0].clips.size() == 1 && e.pr.pistas[0].clips[0].largo == 10000);
        e.seleccionar(3000, 6000); e.cascada = 1; n = e.seleccion_quitar(0, false);
        c("cascada cierra el hueco", n == 1 && e.pr.pistas[0].clips[1].inicio == 3000 && e.pr.pistas[0].clips[1].off == 6000);
        e.undo(); e.cascada = 0; e.seleccionar(3000, 6000); n = e.seleccion_quitar(-1, false);
        c("quitar en todas las pistas", n == 2 && e.pr.pistas[0].clips.size() == 2 && e.pr.pistas[1].clips.size() == 2);
        e.undo(); e.seleccionar(3000, 6000);
        c("region desde seleccion", e.region_desde_seleccion("") == 0 && e.pr.regiones[0].ini == 3000 && e.pr.regiones[0].fin == 6000 && e.pr.regiones[0].nombre == "Región 1");
        int i1 = e.marcador_agregar(8000), i2 = e.marcador_agregar(2000), i3 = e.marcador_agregar(2000);
        c("marcadores ordenados y sin duplicar", i1 == 0 && i2 == 0 && i3 == 0 && e.pr.marcadores.size() == 2 && e.pr.marcadores[0].first == 2000);
        c("marcador siguiente y anterior", e.marcador_siguiente(0, 1) == 2000 && e.marcador_siguiente(2000, 1) == 8000 && e.marcador_siguiente(8000, 1) < 0 && e.marcador_siguiente(8000, -1) == 2000 && e.marcador_siguiente(2000, -1) < 0);
        c("quitar marcador más cercano", e.marcador_quitar_cerca(7000) && e.pr.marcadores.size() == 1 && e.pr.marcadores[0].first == 2000);
        c("rejilla de 500 ms redondea", e.ajustar_rejilla(1240, 500) == 1000 && e.ajustar_rejilla(1260, 500) == 1500);
        c("rejilla: el marcador atrae", e.ajustar_rejilla(2100, 500) == 2000 && e.ajustar_rejilla(10100, 500) == 10000);
        c("rejilla paso 0 no cambia", e.ajustar_rejilla(1234, 0) == 1234);
    }
    {
        Editor e; e.pr.sr = 22050; auto a = std::make_shared<Audio>(); a->sr = 22050; a->d.assign(2 * 22050, 0.f); for (int i = 0; i < 2000; i++) { a->d[2 * i] = a->d[2 * i + 1] = (float)std::sin(i * 0.2) * 0.5f; }
        Pista p; Clip cl; cl.fuente = a; cl.largo = 22050; p.clips.push_back(cl); e.pr.pistas.push_back(p);
        Audio seca = e.pr.mezcla(false);
        e.pr.pistas[0].esp.delay_on = true; e.pr.pistas[0].esp.delay.izq_ms = e.pr.pistas[0].esp.delay.der_ms = 250; e.pr.pistas[0].esp.delay.mezcla = 0.5; e.pr.pistas[0].esp.delay.realim = 0.3;
        Audio con = e.pr.mezcla(false);
        auto en = [&](const Audio& x, size_t i0, size_t i1) { double s = 0; for (size_t i = i0; i < i1; i++) s += x.d[2 * i] * x.d[2 * i]; return s; };
        c("delay de pista: mismo largo, eco donde estaba en silencio", con.frames() == seca.frames() && en(seca, 5500, 9000) < 1e-9 && en(con, 5500, 9000) > 0.1);
        e.pr.pistas[0].esp.delay_on = false; e.pr.pistas[0].esp.rev_on = true; Audio rv = e.pr.mezcla(false);
        c("reverb de pista: cola después del sonido", rv.frames() == seca.frames() && en(rv, 3000, 12000) > 0.01);
        e.pr.pistas[0].esp.delay_on = true; e.pr.pistas[0].esp.delay.izq_ms = 333; e.pr.pistas[0].esp.rev.rt60 = 2.2; e.pr.pistas[0].esp.rev.tamano = 0.8;
        std::string er; Proyecto q; bool g = guardar_proyecto(e.pr, ol::ruta_temporal("pesp"), er) && abrir_proyecto(q, ol::ruta_temporal("pesp"), er);
        const auto& z = q.pistas[0].esp;
        c("guardar y abrir conserva delay y reverb de pista", g && z.delay_on && z.rev_on && std::fabs(z.delay.izq_ms - 333) < 1e-9 && std::fabs(z.rev.rt60 - 2.2) < 1e-9 && std::fabs(z.rev.tamano - 0.8) < 1e-9);
        Audio m1 = e.pr.mezcla(false), m2 = q.mezcla(false); c("la mezcla con espacio es idéntica tras abrir", m1.d == m2.d);
    }
    {
        c("versión: 0.8.3 es mayor que 0.8.2 y que 0.7.99", version_comparar("0.8.3", "0.8.2") == 1 && version_comparar("v0.8.3", "0.7.99") == 1);
        c("versión: 0.10 es mayor que 0.9 (números, no texto)", version_comparar("0.10.0", "0.9.5") == 1 && version_comparar("0.9", "0.10") == -1);
        c("versión: 0.8 igual a v0.8.0, y vacío es menor", version_comparar("0.8", "v0.8.0") == 0 && version_comparar("", "0.1") == -1);
        const char* abc = "abc"; c("sha256 de abc", sha256_hex((const uint8_t*)abc, 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        c("sha256 de vacío", sha256_hex(nullptr, 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        std::string mil(1000000, 'a'); c("sha256 de un millón de a", sha256_hex((const uint8_t*)mil.data(), mil.size()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
        std::string js = "{\"tag_name\":\"v0.8.3\",\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"LEEME.txt\",\"size\":10,\"browser_download_url\":\"https://x/LEEME.txt\"},{\"name\":\"ol-editor-64bits.exe\",\"size\":1167360,\"digest\":\"sha256:abcd\",\"browser_download_url\":\"https://github.com/o/r/releases/download/v0.8.3/ol-editor-64bits.exe\"}]}";
        Release r = release_leer(js, "-64bits.exe");
        c("release: elige el asset correcto con tag, tamaño y huella", r.ok && r.tag == "v0.8.3" && r.tam == 1167360 && r.sha256 == "abcd" && r.nombre == "ol-editor-64bits.exe");
        c("release: sin asset que coincida no sirve", !release_leer(js, "-32bits.exe").ok);
        std::string js2 = js; js2.replace(js2.find("\"prerelease\":false"), 19, "\"prerelease\":true");
        c("release: prerelease se ignora", !release_leer(js2, "-64bits.exe").ok);
        std::string js3 = js; js3.replace(js3.find("https://github"), 14, "http://github.");
        c("release: solo https", !release_leer(js3, "-64bits.exe").ok);
        c("release: basura no rompe", !release_leer("no es json", "x").ok && !release_leer("{}", "x").ok && !release_leer("", "x").ok);
    }
    {
        Editor e; e.pr.sr = 1000; e.pr.limite_master = 20;
        auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 1000, 0.f); for (int i = 0; i < 1000; i++) a->d[2 * i] = a->d[2 * i + 1] = 0.5f;
        Pista p0; Clip cl; cl.fuente = a; cl.largo = 1000; p0.clips.push_back(cl); p0.vol_db = -6; e.pr.pistas.push_back(p0);
        Pista bus; bus.nombre = "bus"; e.pr.pistas.push_back(bus);
        auto nivel = [&](const Audio& m) { double s = 0; for (size_t i = 100; i < 900; i++) s += std::fabs(m.d[2 * i]); return s / 800; };
        double base = nivel(e.pr.mezcla(false));   // 0.5 * 10^(-6/20) = 0.2506
        c("sin envíos: solo la pista a -6 dB", std::fabs(base - 0.2506) < 0.002);
        e.pr.pistas[0].envios.push_back({1, 0, false});
        c("envío post a 0 dB: duplica (pista + bus) con el volumen de la pista", std::fabs(nivel(e.pr.mezcla(false)) - 2 * base) < 0.003);
        e.pr.pistas[0].envios[0].pre = true;
        c("envío pre ignora el volumen de la pista (0.5 + 0.2506)", std::fabs(nivel(e.pr.mezcla(false)) - (0.5 + base)) < 0.003);
        e.pr.pistas[0].envios[0].nivel_db = -20;
        c("envío pre a -20 dB", std::fabs(nivel(e.pr.mezcla(false)) - (0.05 + base)) < 0.003);
        e.pr.pistas[0].envios[0].nivel_db = -60;
        c("envío en -60 dB está apagado", std::fabs(nivel(e.pr.mezcla(false)) - base) < 0.003);
        e.pr.pistas[0].envios[0].nivel_db = 0; e.pr.pistas[1].envios.push_back({0, 0, false});
        c("el destino no puede enviar: sin bucles, no cuenta", std::fabs(nivel(e.pr.mezcla(false)) - base) < 0.003);
        e.pr.pistas[1].envios.clear(); e.pr.pistas[0].mute = true;
        c("pista muda no envía", nivel(e.pr.mezcla(false)) < 1e-6);
        e.pr.pistas[0].mute = false; e.pr.pistas[0].envios[0].nivel_db = -3; e.pr.pistas[0].envios[0].pre = true;
        std::string er; Proyecto q; bool g = guardar_proyecto(e.pr, ol::ruta_temporal("penv"), er) && abrir_proyecto(q, ol::ruta_temporal("penv"), er);
        c("guardar y abrir conserva los envíos", g && q.pistas[0].envios.size() == 1 && q.pistas[0].envios[0].destino == 1 && q.pistas[0].envios[0].pre && std::fabs(q.pistas[0].envios[0].nivel_db + 3) < 1e-9 && q.mezcla(false).d == e.pr.mezcla(false).d);
    }
    {
        Audio a; a.sr = 44100; a.d.resize(2 * 44100); for (int i = 0; i < 44100; i++) a.d[2 * i] = a.d[2 * i + 1] = 0.3f * (float)std::sin(i * 0.05);
        std::string er; Audio b16, b24, b32; bool o1 = exportar_wav(ol::ruta_temporal("e16.wav"), a, 16, er) && leer_audio(ol::ruta_temporal("e16.wav"), b16, er), o2 = exportar_wav(ol::ruta_temporal("e24.wav"), a, 24, er) && leer_audio(ol::ruta_temporal("e24.wav"), b24, er), o3 = exportar_wav(ol::ruta_temporal("e32.wav"), a, 32, er) && leer_audio(ol::ruta_temporal("e32.wav"), b32, er);
        auto maxerr = [&](const Audio& x) { double m = 0; for (size_t i = 0; i < a.d.size() && i < x.d.size(); i++) m = std::max(m, (double)std::fabs(a.d[i] - x.d[i])); return m; };
        c("exportar wav 16, 24 y 32 y volver a leer", o1 && o2 && o3 && b16.frames() == 44100 && b24.frames() == 44100 && b32.frames() == 44100);
        c("error de cuantización: 16 bits < 4e-5, 24 bits < 2e-7, 32 bits exacto", maxerr(b16) < 4e-5 && maxerr(b24) < 2e-7 && maxerr(b32) == 0.0);
        printf("  err16=%g err24=%g\n", maxerr(b16), maxerr(b24)); c("formato inválido falla", !exportar_wav(ol::ruta_temporal("e.wav"), a, 8, er));
        Audio r = audio_recortar(a, 1000, 3000); c("recortar da 2000 muestras desde la 1000", r.frames() == 2000 && r.d[0] == a.d[2000] && audio_recortar(a, 50000, 60000).frames() == 0 && audio_recortar(a, 44000, 99999).frames() == 100);
        Audio v; v.sr = 44100; v.d.resize(2 * 44100 * 6); for (size_t i = 0; i < v.d.size() / 2; i++) v.d[2 * i] = v.d[2 * i + 1] = 0.05f * (float)std::sin(i * 0.07) + 0.03f * (float)std::sin(i * 0.31);
        double antes = sonoridad_lufs(v), g = normalizar_lufs(v, -16.0, -1.0), despues = sonoridad_lufs(v);
        double pico = 0; for (float x : v.d) pico = std::max(pico, (double)std::fabs(x));
        c("normalizar a -16 LUFS: llega a ±0.3 y el pico no pasa de -1 dBFS", std::fabs(despues + 16.0) < 0.3 && pico <= std::pow(10.0, -1.0 / 20) + 1e-3 && std::fabs(g - (-16.0 - antes)) < 1e-6);
        Audio sil; sil.sr = 44100; sil.d.assign(2 * 44100, 0.f); c("normalizar un silencio no hace nada", normalizar_lufs(sil, -16, -1) == 0.0);
    }

    {   // T1: carpetas de pistas (anidadas), canales de salida y varios compresores
        Editor e; e.pr.sr = 1000; e.pr.limite_master = 20;
        auto tono = [](float v) { auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 1000, v); return a; };
        auto nivel = [&](const Audio& m) { double s = 0; for (size_t i = 100; i < 900; i++) s += std::fabs(m.d[2 * i]); return s / 800; };
        auto poner = [&](float v, const char* nom) { Pista p; p.nombre = nom; Clip cl; cl.fuente = tono(v); cl.largo = 1000; p.clips.push_back(cl); e.pr.pistas.push_back(p); return (int)e.pr.pistas.size() - 1; };
        int a = poner(0.4f, "voz"); int b = poner(0.2f, "musica");
        int carpeta = poner(0.f, "carpeta"); e.pr.pistas[carpeta].es_carpeta = true;
        c("sin carpetas la mezcla suma las dos pistas", std::fabs(nivel(e.pr.mezcla(false)) - 0.6) < 0.002);
        e.pr.pistas[a].padre = carpeta; e.pr.pistas[b].padre = carpeta;
        c("las dos pistas van a la carpeta y la carpeta a la mezcla: igual 0.6", std::fabs(nivel(e.pr.mezcla(false)) - 0.6) < 0.002);
        e.pr.pistas[carpeta].vol_db = -6;
        c("el volumen de la carpeta baja a las dos: 0.6 * 0.5012", std::fabs(nivel(e.pr.mezcla(false)) - 0.6 * std::pow(10.0, -6.0 / 20)) < 0.003);
        e.pr.pistas[carpeta].vol_db = 0; e.pr.pistas[carpeta].mute = true;
        c("carpeta muda calla a sus hijas", nivel(e.pr.mezcla(false)) < 1e-6);
        e.pr.pistas[carpeta].mute = false; e.pr.pistas[carpeta].solo = true;
        c("solo en la carpeta suena solo lo de la carpeta", std::fabs(nivel(e.pr.mezcla(false)) - 0.6) < 0.002);
        e.pr.pistas[carpeta].solo = false; e.pr.pistas[a].solo = true;
        c("solo en una hija suena la hija a través de la carpeta", std::fabs(nivel(e.pr.mezcla(false)) - 0.4) < 0.002);
        e.pr.pistas[a].solo = false;
        int sub = poner(0.f, "subcarpeta"); e.pr.pistas[sub].es_carpeta = true; e.pr.pistas[sub].padre = carpeta; e.pr.pistas[b].padre = sub;
        c("carpeta dentro de carpeta: 0.6 igual", std::fabs(nivel(e.pr.mezcla(false)) - 0.6) < 0.002);
        e.pr.pistas[sub].vol_db = -6;
        c("la subcarpeta baja solo a la musica: 0.4 + 0.2 * 0.5012", std::fabs(nivel(e.pr.mezcla(false)) - (0.4 + 0.2 * std::pow(10.0, -6.0 / 20))) < 0.003);
        e.pr.pistas[sub].vol_db = 0;
        e.pr.pistas[carpeta].padre = b;
        c("un bucle de carpetas no cuelga ni suma de mas (se corta)", std::fabs(nivel(e.pr.mezcla(false)) - 0.6) < 0.004 || nivel(e.pr.mezcla(false)) < 1e-6);
        e.pr.pistas[carpeta].padre = -1;
        // canales de salida
        e.pr.pistas[a].padre = -1; e.pr.pistas[b].padre = -1;
        e.pr.pistas[a].pan = -1;   // toda la voz a la izquierda
        Audio m = e.pr.mezcla(false); double izq = 0, der = 0; for (size_t i = 100; i < 900; i++) { izq += std::fabs(m.d[2 * i]); der += std::fabs(m.d[2 * i + 1]); }
        c("pan a la izquierda: suena la izquierda y no la derecha", izq > 0.3 * 800 && der < 0.25 * 800);
        e.pr.pistas[a].canales = 1;   // solo izquierdo: copia la izquierda a los dos lados
        m = e.pr.mezcla(false); izq = 0; der = 0; for (size_t i = 100; i < 900; i++) { izq += std::fabs(m.d[2 * i]); der += std::fabs(m.d[2 * i + 1]); }
        c("canal solo izquierdo: la derecha recibe la izquierda (iguales a los dos lados)", std::fabs(izq - der) < 1.0 && std::fabs(izq / 800 - 0.7657) < 0.01);
        e.pr.pistas[a].canales = 3; e.pr.pistas[a].pan = 0;
        m = e.pr.mezcla(false); izq = 0; der = 0; for (size_t i = 100; i < 900; i++) { izq += std::fabs(m.d[2 * i]); der += std::fabs(m.d[2 * i + 1]); }
        c("mono sumado con pan al centro no cambia el nivel", std::fabs(izq / 800 - 0.6) < 0.01 && std::fabs(izq - der) < 1.0);
        e.pr.pistas[a].canales = 0;
        // varios compresores por pista: dos compresores con umbral muy bajo bajan dos veces
        e.pr.pistas[a].comps.clear(); e.pr.pistas[a].comps.push_back(Comp()); e.pr.pistas[a].comps.push_back(Comp());
        for (auto& k : e.pr.pistas[a].comps) { k.on = true; k.umbral = -20; k.razon = 2; k.ataque = 0.1; k.lib = 1; k.mezcla = 100; k.seca = 0; k.salida = 0; }
        Audio con2 = e.pr.mezcla(false);
        e.pr.pistas[a].comps.pop_back();
        Audio con1 = e.pr.mezcla(false);
        c("dos compresores bajan mas que uno", nivel(con2) < nivel(con1) - 0.05);
        c("un compresor solo baja algo respecto de la pista sin compresor", nivel(con1) < 0.6 - 0.02);
        e.pr.pistas[a].comps[0].on = false;
        c("compresor apagado no cambia nada", std::fabs(nivel(e.pr.mezcla(false)) - 0.6) < 0.002);
        // guardar y abrir conserva carpetas, canales y compresores
        e.pr.pistas[a].padre = carpeta; e.pr.pistas[a].canales = 2; e.pr.pistas[a].comps.clear(); Comp c3; c3.on = true; c3.umbral = -30; c3.razon = 6; e.pr.pistas[a].comps.push_back(c3);
        std::string er; Proyecto q; bool g = guardar_proyecto(e.pr, ol::ruta_temporal("pcarp"), er) && abrir_proyecto(q, ol::ruta_temporal("pcarp"), er);
        c("guardar y abrir conserva carpeta, canales y compresores", g && q.pistas[a].padre == carpeta && q.pistas[carpeta].es_carpeta && q.pistas[a].canales == 2 &&
          q.pistas[a].comps.size() == 1 && q.pistas[a].comps[0].on && std::fabs(q.pistas[a].comps[0].umbral + 30) < 1e-9 && std::fabs(q.pistas[a].comps[0].razon - 6) < 1e-9 && q.mezcla(false).d == e.pr.mezcla(false).d);
        c("el proyecto sin carpetas ni compresores tambien se guarda y abre", [] { Proyecto p; p.pistas.push_back(Pista()); std::string er; Proyecto q; return guardar_proyecto(p, ol::ruta_temporal("pvacio"), er) && abrir_proyecto(q, ol::ruta_temporal("pvacio"), er) && q.pistas.size() == 1 && q.pistas[0].padre == -1 && q.pistas[0].comps.empty(); }());
    }

    {   // T2: M-Proces y multibanda con deslizadores, por pista
        Editor e; e.pr.sr = 44100; e.pr.limite_master = 20;
        auto tono = [](double f, float v) { auto a = std::make_shared<Audio>(); a->sr = 44100; a->d.resize(2 * 44100); for (int i = 0; i < 44100; i++) a->d[2 * i] = a->d[2 * i + 1] = v * (float)std::sin(2 * M_PI * f * i / 44100.0); return a; };
        auto rms = [](const Audio& m) { double s = 0; size_t n = 0; for (size_t i = 1000; i + 1 < m.d.size(); i += 2) { s += m.d[i] * m.d[i]; n++; } return std::sqrt(s / n); };
        Pista p; p.nombre = "voz"; Clip cl; cl.fuente = tono(300, 0.2f); cl.largo = 44100; p.clips.push_back(cl); e.pr.pistas.push_back(p);
        double sin_fx = rms(e.pr.mezcla(false));
        e.pr.pistas[0].mp = mp_preset("Voz de radio");
        c("M-Proces apagado no toca el audio", std::fabs(rms(e.pr.mezcla(false)) - sin_fx) < 1e-6);
        e.pr.pistas[0].mp.on = true;
        double con = rms(e.pr.mezcla(false));
        c("M-Proces encendido cambia el nivel (compresor y compensacion)", std::fabs(con - sin_fx) > 0.005);
        MProces mas = e.pr.pistas[0].mp; mas.makeup = 12;
        e.pr.pistas[0].mp = mas;
        c("subir la compensacion sube el nivel", rms(e.pr.mezcla(false)) > con + 0.01);
        MProces bajo = mas; bajo.techo = -6; bajo.makeup = 0;
        e.pr.pistas[0].mp = bajo;
        double pico = 0; Audio m1 = e.pr.mezcla(false); for (float x : m1.d) pico = std::max(pico, (double)std::fabs(x));
        c("el tope del limitador respeta el pico", pico <= std::pow(10.0, -6.0 / 20) + 2e-3);
        c("los preajustes de M-Proces son cinco y cargan valores distintos", mp_presets().size() == 5 && mp_preset(mp_presets()[0]).razon != mp_preset(mp_presets()[1]).razon);
        e.pr.pistas[0].mp = MProces(); e.pr.pistas[0].mp.on = false;
        c("multibanda apagado no toca el audio", std::fabs(rms(e.pr.mezcla(false)) - sin_fx) < 1e-6);
        e.pr.pistas[0].mb = mb_preset("Radio FM"); e.pr.pistas[0].mb_on = true;
        double mb = rms(e.pr.mezcla(false));
        c("multibanda encendido cambia el nivel", std::fabs(mb - sin_fx) > 0.005);
        MB mb2 = e.pr.pistas[0].mb; for (int k = 0; k < 5; k++) mb2.banda[k].makeup = 0; mb2.agc_on = false;
        e.pr.pistas[0].mb = mb2;
        c("multibanda sin compensacion ni AGC baja el nivel", rms(e.pr.mezcla(false)) < mb);
        std::string er; Proyecto q; bool g = guardar_proyecto(e.pr, ol::ruta_temporal("pmp"), er) && abrir_proyecto(q, ol::ruta_temporal("pmp"), er);
        c("guardar y abrir conserva M-Proces y multibanda", g && q.pistas[0].mb_on && !q.pistas[0].mb.agc_on && std::fabs(q.pistas[0].mb.banda[2].makeup) < 1e-9 &&
          std::fabs(q.pistas[0].mb.cruce[1] - e.pr.pistas[0].mb.cruce[1]) < 1e-9 && q.mezcla(false).d == e.pr.mezcla(false).d);
    }

    {   // T2: ReaVerb por pista, con módulos y un WAV como impulso
        Proyecto pr; pr.sr = 44100; pr.limite_master = 20;
        auto golpe = std::make_shared<Audio>(); golpe->sr = 44100; golpe->d.assign(2 * 44100, 0.f);
        for (int i = 0; i < 220; i++) golpe->d[2 * i] = golpe->d[2 * i + 1] = 0.5f * (float)std::sin(i * 0.3);
        Pista p; p.nombre = "voz"; Clip cl; cl.fuente = golpe; cl.largo = 44100; p.clips.push_back(cl); pr.pistas.push_back(p);
        auto cola = [](const Audio& m) { double s = 0; for (size_t i = 2 * 5000; i < m.d.size(); i++) s += std::fabs(m.d[i]); return s; };
        double sin_rv = cola(pr.mezcla(false));
        pr.pistas[0].rv = rv_preset("Hall"); pr.pistas[0].rv_on = true;
        double con_rv = cola(pr.mezcla(false));
        c("ReaVerb encendido deja cola después del golpe", con_rv > sin_rv * 5 && sin_rv >= 0);
        pr.pistas[0].rv_on = false;
        c("ReaVerb apagado no deja cola", std::fabs(cola(pr.mezcla(false)) - sin_rv) < 1e-9);
        // un WAV cualquiera como impulso: dos golpes, el segundo a 150 ms y más flojo
        Audio ir; ir.sr = 44100; ir.d.assign(2 * 44100 / 2, 0.f);
        ir.d[0] = ir.d[1] = 1.f; size_t k2 = (size_t)(0.15 * 44100); ir.d[2 * k2] = ir.d[2 * k2 + 1] = 0.5f;
        std::string er; c("se puede escribir el WAV que hace de impulso", escribir_wav(ol::ruta_temporal("impulso.wav"), ir, er));
        pr.pistas[0].rv = RvParams(); RvModulo am; am.tipo = RvTipo::Archivo; am.largo_ms = 5000; pr.pistas[0].rv.modulos = {am};
        pr.pistas[0].rv.wet_db = 0; pr.pistas[0].rv.dry_db = -60;
        auto ir2 = std::make_shared<Audio>(); c("se puede leer el WAV del impulso", leer_audio(ol::ruta_temporal("impulso.wav"), *ir2, er));
        pr.pistas[0].rv_ir = ir2; pr.pistas[0].rv_ir_ruta = ol::ruta_temporal("impulso.wav"); pr.pistas[0].rv_on = true;
        Audio con_ir = pr.mezcla(false);
        double en_eco = 0; size_t pos_eco = (size_t)(0.15 * 44100) + 10; for (size_t i = pos_eco; i < pos_eco + 200; i++) en_eco = std::max(en_eco, (double)std::fabs(con_ir.d[2 * i]));
        c("el eco del WAV aparece a los 150 milisegundos", en_eco > 0.05);
        Proyecto q; bool g = guardar_proyecto(pr, ol::ruta_temporal("prv"), er) && abrir_proyecto(q, ol::ruta_temporal("prv"), er);
        FILE* fi = fopen(ol::ruta_temporal("prv/impulso00.wav").c_str(), "rb"); bool hay_archivo = fi != nullptr; if (fi) fclose(fi);
        c("guardar copia el impulso dentro del proyecto y al abrir se vuelve a cargar", g && hay_archivo && q.pistas[0].rv_ir_ruta == "impulso00.wav" && q.pistas[0].rv_ir && q.pistas[0].rv_ir->frames() == ir2->frames());
        c("el proyecto abierto suena igual que el original", q.mezcla(false).d == pr.mezcla(false).d);
        c("los preajustes de ReaVerb son cinco y distintos", rv_presets().size() == 5 && rv_preset("Hall").modulos[0].largo_ms != rv_preset("Plate").modulos[0].largo_ms);
    }

    {   // T2: pegar varios trozos de una vez y los seis preajustes de voz
        Editor e; e.pr.sr = 1000; e.pr.limite_master = 20;
        auto tono = [](float v) { auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 2000, v); return a; };
        Pista p; p.nombre = "voz";
        Clip c1; c1.fuente = tono(0.3f); c1.largo = 500; c1.inicio = 0; p.clips.push_back(c1);
        Clip c2; c2.fuente = tono(0.3f); c2.largo = 500; c2.inicio = 1000; p.clips.push_back(c2);
        e.pr.pistas.push_back(p);
        e.seleccionar(0, 2000);
        c("copiar una seleccion con dos trozos guarda los dos", e.seleccion_copiar(0) && e.portapapeles.size() == 2);
        c("pegar deja los dos trozos con su separacion", e.pegar(0, 5000) && e.pr.pistas[0].clips.size() == 4);
        {
            auto& cs = e.pr.pistas[0].clips; std::vector<int64_t> ini; for (auto& k : cs) ini.push_back(k.inicio);
            c("los dos trozos pegados caen en 5000 y 6000", ini.size() == 4 && ini[2] == 5000 && ini[3] == 6000);
        }
        c("hay seis preajustes de voz", presets_voz().size() == 6);
        Pista q; aplicar_preset_voz(q, 0);
        c("Voz de radio enciende M-Proces con filtro y compresor", q.mp.on && q.mp.hp_hz == 80 && q.mp.razon == 3.5 && !q.rv_on && !q.mb_on);
        Pista r; aplicar_preset_voz(r, 3);
        c("Voz de locutor con aire ademas enciende ReaVerb", r.mp.on && r.rv_on && !r.rv.modulos.empty() && r.rv.wet_db == -18);
        Pista s; aplicar_preset_voz(s, 5);
        c("Voz para publicidad ademas enciende el multibanda", s.mp.on && s.mb_on && s.mb.banda[0].umbral < -20);
        Pista t2; aplicar_preset_voz(t2, 4);
        c("Voz telefonica corta los graves (filtro en 300 y graves abajo)", t2.mp.hp_hz == 300 && t2.mp.graves < 0);
        Pista a1, a2; aplicar_preset_voz(a1, 0); aplicar_preset_voz(a2, 2);
        c("cada preajuste deja valores distintos", a1.mp.razon != a2.mp.razon && a1.mp.makeup != a2.mp.makeup);
        c("aplicar un preajuste cambia el audio de la pista", [] { Proyecto pr; pr.sr = 1000; auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 2000, 0.f);
            for (int i = 0; i < 2000; i++) a->d[2 * i] = a->d[2 * i + 1] = 0.2f * (float)std::sin(i * 0.2);
            Pista p2; Clip k; k.fuente = a; k.largo = 2000; p2.clips.push_back(k); pr.pistas.push_back(p2);
            Audio antes = pr.mezcla(false); aplicar_preset_voz(pr.pistas[0], 0); Audio despues = pr.mezcla(false);
            return antes.d != despues.d; }());
    }

    {   // T3: medidores por tramo y por pista
        Proyecto pr; pr.sr = 1000; pr.limite_master = 20;
        auto tono = [](float v) { auto a = std::make_shared<Audio>(); a->sr = 1000; a->d.assign(2 * 2000, v); return a; };
        Pista a; a.nombre = "voz"; Clip c1; c1.fuente = tono(0.5f); c1.largo = 1000; a.clips.push_back(c1); pr.pistas.push_back(a);
        Pista b; b.nombre = "musica"; Clip c2; c2.fuente = tono(0.1f); c2.largo = 1000; c2.inicio = 1000; b.clips.push_back(c2); pr.pistas.push_back(b);
        Analisis solo1 = analizar_rango(pr.mezcla(false), 0, 1000);
        Analisis solo2 = analizar_rango(pr.mezcla(false), 1000, 2000);
        c("medir el primer tramo da el nivel de la voz (0.5 = -6 dB)", std::fabs(solo1.pico_db + 6.02) < 0.05);
        c("medir el segundo tramo da el nivel de la musica (0.1 = -20 dB)", std::fabs(solo2.pico_db + 20.0) < 0.05);
        c("un tramo vacio no rompe (pico -96)", analizar_rango(pr.mezcla(false), 5000, 6000).pico_db <= -95);
        Niveles n = medidores(pr, 0, 2000);
        c("los medidores dan el maestro y una entrada por pista", n.pistas.size() == 2 && std::fabs(n.maestro.pico_db + 6.02) < 0.05);
        c("cada pista mide lo suyo, no la mezcla", std::fabs(n.pistas[0].pico_db + 6.02) < 0.05 && std::fabs(n.pistas[1].pico_db + 20.0) < 0.05);
        pr.pistas[0].mute = true;
        Niveles n2 = medidores(pr, 0, 2000);
        c("el medidor de la pista la muestra aunque este en mute", std::fabs(n2.pistas[0].pico_db + 6.02) < 0.05);
        c("y el maestro respeta el mute", n2.maestro.pico_db < solo2.pico_db + 0.1);
        c("los medidores traen la sonoridad en LUFS", n.maestro.lufs < 0 && n.pistas[0].lufs < 0);
    }
    {   // el monitor es de cada pista y se guarda con el proyecto, como en Reaper
        Proyecto pr; pr.sr = 44100;
        Pista a; a.nombre = "voz"; Pista b; b.nombre = "musica"; b.monitor = true;
        pr.pistas = {a, b};
        c("monitor: arranca apagado y solo la pista marcada queda en monitor", !pr.pistas[0].monitor && pr.hay_monitor());
        Pista carpeta; carpeta.nombre = "grupo"; carpeta.es_carpeta = true; carpeta.monitor = true;
        Proyecto sola_carpeta; sola_carpeta.sr = 44100; sola_carpeta.pistas = {carpeta};
        c("monitor: una carpeta en monitor no hace sonar nada", !sola_carpeta.hay_monitor());
        std::string er; Proyecto q;
        c("monitor: se guarda y se abre con el proyecto", guardar_proyecto(pr, ol::ruta_temporal("prmon"), er) && abrir_proyecto(q, ol::ruta_temporal("prmon"), er) && q.pistas.size() == 2 && q.pistas[1].monitor && !q.pistas[0].monitor && q.hay_monitor());
        Proyecto sin; sin.sr = 44100; sin.pistas = {a}; Proyecto q2;
        c("monitor: un proyecto sin monitor no lo enciende", guardar_proyecto(sin, ol::ruta_temporal("prmon2"), er) && abrir_proyecto(q2, ol::ruta_temporal("prmon2"), er) && !q2.hay_monitor());
    }
    printf("RESULTADO: %d ok, %d fallas\n", ok, mal); return mal != 0;
}
