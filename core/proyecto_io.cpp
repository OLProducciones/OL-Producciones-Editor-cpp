#include "core.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0755)
#endif

namespace ol {
// ---------- JSON minimo ----------
struct J {
    enum T { N, B, Num, S, A, O } t = N;
    bool b = false; double n = 0; std::string s; std::vector<J> a; std::vector<std::pair<std::string, J>> o;
    const J* get(const char* k) const { for (auto& kv : o) if (kv.first == k) return &kv.second; return nullptr; }
    double num(const char* k, double d) const { auto v = get(k); return v && v->t == Num ? v->n : d; }
    bool bol(const char* k, bool d) const { auto v = get(k); return v && v->t == B ? v->b : d; }
    std::string str(const char* k, const std::string& d = "") const { auto v = get(k); return v && v->t == S ? v->s : d; }
};
struct Parser {
    const std::string& s; size_t p = 0; bool ok = true;
    explicit Parser(const std::string& x) : s(x) {}
    void ws() { while (p < s.size() && (s[p] == ' ' || s[p] == '\n' || s[p] == '\r' || s[p] == '\t')) p++; }
    static void utf8(std::string& o, unsigned c) {
        if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | ((c >> 12) & 63)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
    }
    std::string str() {
        std::string o; p++;
        while (p < s.size() && s[p] != '"') {
            if (s[p] == '\\' && p + 1 < s.size()) {
                p++; char c = s[p++];
                if (c == 'n') o += '\n'; else if (c == 't') o += '\t'; else if (c == 'r') o += '\r'; else if (c == 'b') o += '\b'; else if (c == 'f') o += '\f';
                else if (c == 'u' && p + 4 <= s.size()) {
                    unsigned u = (unsigned)strtoul(s.substr(p, 4).c_str(), nullptr, 16); p += 4;
                    if (u >= 0xD800 && u < 0xDC00 && p + 6 <= s.size() && s[p] == '\\' && s[p + 1] == 'u') { unsigned l = (unsigned)strtoul(s.substr(p + 2, 4).c_str(), nullptr, 16); p += 6; u = 0x10000 + ((u - 0xD800) << 10) + (l - 0xDC00); }
                    utf8(o, u);
                } else o += c;
            } else o += s[p++];
        }
        p++; return o;
    }
    J val() {
        ws(); J v; if (p >= s.size()) { ok = false; return v; }
        char c = s[p];
        if (c == '{') { v.t = J::O; p++; ws(); if (s[p] == '}') { p++; return v; } while (ok) { ws(); if (s[p] != '"') { ok = false; break; } std::string k = str(); ws(); if (s[p] != ':') { ok = false; break; } p++; v.o.emplace_back(k, val()); ws(); if (s[p] == ',') { p++; continue; } if (s[p] == '}') { p++; break; } ok = false; } }
        else if (c == '[') { v.t = J::A; p++; ws(); if (s[p] == ']') { p++; return v; } while (ok) { v.a.push_back(val()); ws(); if (s[p] == ',') { p++; continue; } if (s[p] == ']') { p++; break; } ok = false; } }
        else if (c == '"') { v.t = J::S; v.s = str(); }
        else if (!s.compare(p, 4, "true")) { v.t = J::B; v.b = true; p += 4; }
        else if (!s.compare(p, 5, "false")) { v.t = J::B; p += 5; }
        else if (!s.compare(p, 4, "null")) { p += 4; }
        else { char* e; v.n = strtod(s.c_str() + p, &e); if (e == s.c_str() + p) ok = false; p = (size_t)(e - s.c_str()); v.t = J::Num; }
        return v;
    }
};
static std::string esc(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) { if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t"; else if (c < 32) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; } else o += (char)c; }
    return o + "\"";
}
static std::string ser(const J& v) {
    char b[64];
    switch (v.t) {
    case J::N: return "null"; case J::B: return v.b ? "true" : "false"; case J::S: return esc(v.s);
    case J::Num: if (v.n == (double)(int64_t)v.n && std::fabs(v.n) < 1e15) snprintf(b, 64, "%lld", (long long)v.n); else snprintf(b, 64, "%.17g", v.n); return b;
    case J::A: { std::string o = "["; for (size_t i = 0; i < v.a.size(); i++) o += (i ? "," : "") + ser(v.a[i]); return o + "]"; }
    default: { std::string o = "{"; for (size_t i = 0; i < v.o.size(); i++) o += (i ? "," : "") + esc(v.o[i].first) + ":" + ser(v.o[i].second); return o + "}"; }
    }
}
static std::string raw(const J* v, const char* def) { return v ? ser(*v) : def; }
static J parse_raw(const std::string& s) { Parser p(s); return p.val(); }
static bool leer_texto(const std::string& r, std::string& o) { FILE* f = fopen(r.c_str(), "rb"); if (!f) return false; char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) o.append(b, n); fclose(f); return true; }
static J num(double n) { J j; j.t = J::Num; j.n = n; return j; }
static J str(const std::string& s) { J j; j.t = J::S; j.s = s; return j; }
static J bol(bool b) { J j; j.t = J::B; j.b = b; return j; }

static bool escribir_wav_float(const std::string& ruta, const Audio& a) {
    FILE* f = fopen(ruta.c_str(), "wb"); if (!f) return false;
    uint32_t n = (uint32_t)(a.d.size() * 4), sr = (uint32_t)a.sr; unsigned char h[44]; memcpy(h, "RIFF", 4);
    auto w32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = (v >> (8 * i)) & 255; };
    auto w16 = [&](int o, uint16_t v) { h[o] = v & 255; h[o + 1] = v >> 8; };
    w32(4, 36 + n); memcpy(h + 8, "WAVEfmt ", 8); w32(16, 16); w16(20, 3); w16(22, 2); w32(24, sr); w32(28, sr * 8); w16(32, 8); w16(34, 32); memcpy(h + 36, "data", 4); w32(40, n);
    fwrite(h, 1, 44, f); bool ok = fwrite(a.d.data(), 4, a.d.size(), f) == a.d.size(); fclose(f); return ok;
}

static J envios_json(const std::vector<Envio>& v) {
    J a; a.t = J::A; for (auto& e : v) { J o; o.t = J::O; o.o = {{"d", num(e.destino)}, {"n", num(e.nivel_db)}, {"pre", bol(e.pre)}}; a.a.push_back(o); } return a;
}
static J comps_json(const std::vector<Comp>& v) {
    J a; a.t = J::A;
    for (auto& c : v) {
        J f; f.t = J::A; for (int k : c.fuentes) f.a.push_back(num(k));
        std::vector<std::pair<std::string, J>> o; o.push_back({"on", bol(c.on)}); o.push_back({"fuentes", f});
        for (size_t i = 0; i < comp_params().size(); i++) o.push_back({comp_params()[i].id, num(comp_get(c, (int)i))});
        J s; s.t = J::O; s.o = o; a.a.push_back(s);
    }
    return a;
}
static J mp_json(const MProces& m) {
    J o; o.t = J::O; o.o = {{"on", bol(m.on)}, {"hp", num(m.hp_hz)}, {"gr", num(m.graves)}, {"me", num(m.medios)}, {"ag", num(m.agudos)},
                            {"um", num(m.umbral)}, {"rz", num(m.razon)}, {"mk", num(m.makeup)}, {"te", num(m.techo)}};
    return o;
}
static J mb_json(const MB& b, bool on) {
    J o; o.t = J::O; o.o = {{"on", bol(on)}, {"agc", bol(b.agc_on)}, {"agc_obj", num(b.agc_objetivo)}, {"agc_sube", num(b.agc_sube)}, {"agc_baja", num(b.agc_baja)}, {"agc_puerta", num(b.agc_puerta)},
                            {"c0", num(b.cruce[0])}, {"c1", num(b.cruce[1])}, {"c2", num(b.cruce[2])}, {"c3", num(b.cruce[3])}, {"tope", bol(b.tope_on)}, {"techo", num(b.techo)}};
    J bs; bs.t = J::A;
    for (int k = 0; k < 5; k++) { const MBBanda& x = b.banda[k]; J s; s.t = J::O; s.o = {{"on", bol(x.on)}, {"lim", bol(x.limitar)}, {"um", num(x.umbral)}, {"rz", num(x.razon)}, {"at", num(x.ataque)}, {"li", num(x.lib)}, {"mk", num(x.makeup)},
        {"te", num(x.techo)}, {"eu", num(x.exp_umbral)}, {"er", num(x.exp_razon)}, {"ni", num(x.nivel)}}; bs.a.push_back(s); }
    o.o.push_back({"bandas", bs});
    return o;
}
static void mb_leer(const J* s, MB& b, bool& on) {
    if (!s || s->t != J::O) return;
    on = s->bol("on", false); b.agc_on = s->bol("agc", true); b.agc_objetivo = s->num("agc_obj", -20); b.agc_sube = s->num("agc_sube", 9); b.agc_baja = s->num("agc_baja", 9); b.agc_puerta = s->num("agc_puerta", -55);
    b.cruce[0] = s->num("c0", 120); b.cruce[1] = s->num("c1", 500); b.cruce[2] = s->num("c2", 2000); b.cruce[3] = s->num("c3", 7000); b.tope_on = s->bol("tope", true); b.techo = s->num("techo", -1);
    if (auto v = s->get("bandas")) if (v->t == J::A) for (int k = 0; k < 5 && k < (int)v->a.size(); k++) { const J& x = v->a[k]; MBBanda& d = b.banda[k];
        d.on = x.bol("on", true); d.limitar = x.bol("lim", true); d.umbral = x.num("um", -24); d.razon = x.num("rz", 2); d.ataque = x.num("at", 8); d.lib = x.num("li", 150); d.makeup = x.num("mk", 0);
        d.techo = x.num("te", -3); d.exp_umbral = x.num("eu", -70); d.exp_razon = x.num("er", 1); d.nivel = x.num("ni", 0); }
}
static J rv_json(const RvParams& p, bool on, const std::string& ir) {
    J o; o.t = J::O; o.o = {{"on", bol(on)}, {"wet", num(p.wet_db)}, {"dry", num(p.dry_db)}, {"ancho", num(p.ancho)}, {"pan", num(p.pan)}, {"pre", num(p.pre_reverb_ms)}, {"ir", str(ir)}};
    J ms; ms.t = J::A;
    for (const RvModulo& m : p.modulos) {
        J s; s.t = J::O; s.o = {{"tipo", num((double)(int)m.tipo)}, {"ini", num(m.inicio_ms)}, {"lar", num(m.largo_ms)}, {"vol", num(m.vol_db)}, {"tam", num(m.tamano)}, {"amo", num(m.amortig)}, {"anc", num(m.ancho)}, {"pan", num(m.pan)},
            {"esp", num(m.espacio_ms)}, {"err", num(m.error)}, {"erd", num(m.err_dist)}, {"vin", num(m.vol_ini_db)}, {"vfi", num(m.vol_fin_db)}, {"mono", bol(m.mono)}, {"nor", bol(m.normalizar)}, {"ate", bol(m.atenuar)},
            {"lp", num(m.lp_hz)}, {"hp", num(m.hp_hz)}, {"wet", num(m.wet_db)}, {"dry", num(m.dry_db)}, {"est", num(m.estirar)}, {"pre_sil", num(m.pre_silencio_ms)}};
        ms.a.push_back(s);
    }
    o.o.push_back({"modulos", ms});
    return o;
}
static void rv_leer(const J* s, RvParams& p, bool& on, std::string& ir) {
    if (!s || s->t != J::O) return;
    on = s->bol("on", false); p.wet_db = s->num("wet", -14); p.dry_db = s->num("dry", 0); p.ancho = s->num("ancho", 1); p.pan = s->num("pan", 0); p.pre_reverb_ms = s->num("pre", 0);
    if (s->get("ir")) ir = s->str("ir");
    p.modulos.clear();
    if (auto v = s->get("modulos")) if (v->t == J::A) for (auto& x : v->a) { RvModulo m; m.tipo = (RvTipo)(int)x.num("tipo", 0);
        m.inicio_ms = x.num("ini", 0); m.largo_ms = x.num("lar", 1200); m.vol_db = x.num("vol", 0); m.tamano = x.num("tam", 0.3); m.amortig = x.num("amo", 0.4); m.ancho = x.num("anc", 1); m.pan = x.num("pan", 0);
        m.espacio_ms = x.num("esp", 40); m.error = x.num("err", 0); m.err_dist = x.num("erd", 0); m.vol_ini_db = x.num("vin", 0); m.vol_fin_db = x.num("vfi", -30);
        m.mono = x.bol("mono", false); m.normalizar = x.bol("nor", false); m.atenuar = x.bol("ate", false);
        m.lp_hz = x.num("lp", 0); m.hp_hz = x.num("hp", 0); m.wet_db = x.num("wet", 0); m.dry_db = x.num("dry", -150); m.estirar = x.num("est", 1); m.pre_silencio_ms = x.num("pre_sil", 0);
        p.modulos.push_back(m); }
}
static bool copiar_fichero(const std::string& de, const std::string& a) {
    FILE* f = fopen(de.c_str(), "rb"); if (!f) return false;
    FILE* g = fopen(a.c_str(), "wb"); if (!g) { fclose(f); return false; }
    char b[65536]; size_t n; bool ok = true; while ((n = fread(b, 1, sizeof b, f)) > 0) if (fwrite(b, 1, n, g) != n) { ok = false; break; }
    fclose(f); fclose(g); return ok;
}
static J esp_json(const EspacioPista& e) {
    J o; o.t = J::O; const Delay& d = e.delay; const Reverb& r = e.rev;
    o.o = {{"delay_on", bol(e.delay_on)}, {"rev_on", bol(e.rev_on)}, {"d_izq", num(d.izq_ms)}, {"d_der", num(d.der_ms)}, {"d_realim", num(d.realim)}, {"d_lp", num(d.lp_hz)}, {"d_hp", num(d.hp_hz)}, {"d_mezcla", num(d.mezcla)}, {"d_cola", num(d.cola_s)}, {"d_pp", bol(d.pingpong)},
           {"r_tamano", num(r.tamano)}, {"r_rt60", num(r.rt60)}, {"r_amortig", num(r.amortig)}, {"r_pre", num(r.pre_ms)}, {"r_ancho", num(r.ancho)}, {"r_mezcla", num(r.mezcla)}};
    return o;
}
static J sc_json(const Comp& c) {
    J o; o.t = J::O; if (!c.on) { J v; v.t = J::O; v.o = {{"on", bol(false)}}; return v; }
    J f; f.t = J::A; for (int s : c.fuentes) f.a.push_back(num(s));
    o.o = {{"on", bol(true)}, {"fuentes", f}}; for (size_t i = 0; i < comp_params().size(); i++) o.o.push_back({comp_params()[i].id, num(comp_get(c, (int)i))});
    return o;
}
bool guardar_proyecto(const Proyecto& pr, const std::string& carpeta, std::string& error) {
    MKDIR(carpeta.c_str());
    std::map<const Audio*, std::string> ids; J raiz; raiz.t = J::O; J pistas; pistas.t = J::A;
    for (auto& p : pr.pistas) {
        J pm; pm.t = J::O; J clips; clips.t = J::A;
        for (auto& c : p.clips) {
            const Audio* k = c.fuente.get();
            if (!ids.count(k)) { char nm[40]; snprintf(nm, 40, "fuente%03d.wav", (int)ids.size()); ids[k] = nm; if (!escribir_wav_float(carpeta + "/" + nm, *k)) { error = "No se pudo escribir " + std::string(nm); return false; } }
            J tm; tm.t = J::A;
            for (auto& tq : c.tomas) {
                const Audio* kt = tq.first.get();
                if (!ids.count(kt)) { char nm[40]; snprintf(nm, 40, "fuente%03d.wav", (int)ids.size()); ids[kt] = nm; if (!escribir_wav_float(carpeta + "/" + nm, *kt)) { error = "No se pudo escribir " + std::string(nm); return false; } }
                J par; par.t = J::A; par.a = {str(ids[kt]), str(tq.second)}; tm.a.push_back(par);
            }
            J cm; cm.t = J::O;
            cm.o = {{"f", str(ids[k])}, {"ini", num((double)c.inicio)}, {"off", num((double)c.off)}, {"largo", num((double)c.largo)}, {"gan", num(c.gan_db)}, {"fi", num((double)c.fin_in)}, {"fo", num((double)c.fin_out)}, {"ci", num(c.cur_in)}, {"co", num(c.cur_out)}, {"n", str(c.nombre)}, {"t", tm}, {"tan", str(c.toma_nombre)}};
            clips.a.push_back(cm);
        }
        std::string ir_guardar = p.rv_ir_ruta;
        if (!ir_guardar.empty()) {
            FILE* prueba = fopen(ir_guardar.c_str(), "rb");
            if (prueba) { fclose(prueba);   // existe como ruta: se copia dentro del proyecto
                char nm[40]; snprintf(nm, 40, "impulso%02d.wav", (int)(&p - &pr.pistas[0]));
                if (copiar_fichero(ir_guardar, carpeta + "/" + nm)) ir_guardar = nm; }
        }
        auto env = [](const std::vector<Punto>& v) { J a; a.t = J::A; for (auto& q : v) { J t; t.t = J::A; t.a = {num((double)q.first), num(q.second)}; a.a.push_back(t); } return a; };
        pm.o = {{"n", str(p.nombre)}, {"vol", num(p.vol_db)}, {"pan", num(p.pan)}, {"mute", bol(p.mute)}, {"solo", bol(p.solo)}, {"armada", bol(p.armada)}, {"monitor", bol(p.monitor)}, {"fx", parse_raw(p.fx_json)}, {"eq", parse_raw(p.eq_json)}, {"ev", env(p.env_vol)}, {"ep", env(p.env_pan)}, {"dest", p.destino < 0 ? J{} : num(p.destino)}, {"padre", p.padre < 0 ? J{} : num(p.padre)}, {"carpeta", bol(p.es_carpeta)}, {"can", num(p.canales)}, {"mp", mp_json(p.mp)}, {"rv", rv_json(p.rv, p.rv_on, ir_guardar)}, {"mb", mb_json(p.mb, p.mb_on)}, {"comps", comps_json(p.comps)}, {"sc", sc_json(p.sc)}, {"esp", esp_json(p.esp)}, {"envios", envios_json(p.envios)}, {"clips", clips}};
        pistas.a.push_back(pm);
    }
    J marc; marc.t = J::A; for (auto& m : pr.marcadores) { J t; t.t = J::A; t.a = {num((double)m.first), str(m.second)}; marc.a.push_back(t); }
    J reg; reg.t = J::A; for (auto& r : pr.regiones) { J t; t.t = J::A; t.a = {num((double)r.ini), num((double)r.fin), str(r.nombre)}; reg.a.push_back(t); }
    raiz.o = {{"sr", num(pr.sr)}, {"bpm", num(pr.bpm)}, {"pc", num(pr.por_compas)}, {"marc", marc}, {"reg", reg}, {"pistas", pistas}, {"duck", parse_raw(pr.duck_json)}, {"limite_master", num(pr.limite_master)}};
    FILE* f = fopen((carpeta + "/proyecto.json").c_str(), "wb"); if (!f) { error = "No se pudo escribir proyecto.json"; return false; }
    std::string s = ser(raiz); fwrite(s.data(), 1, s.size(), f); fclose(f); return true;
}

bool abrir_proyecto(Proyecto& pr, const std::string& carpeta, std::string& error) {
    std::string txt; if (!leer_texto(carpeta + "/proyecto.json", txt)) { error = "No se encontró proyecto.json."; return false; }
    Parser ps(txt); J m = ps.val(); if (!ps.ok || m.t != J::O) { error = "proyecto.json está dañado."; return false; }
    pr = Proyecto(); pr.sr = (int)m.num("sr", 44100); pr.bpm = m.num("bpm", 120); pr.por_compas = (int)m.num("pc", 4);
    pr.duck_json = raw(m.get("duck"), "{}");
    pr.limite_master = m.get("limite_master") ? m.num("limite_master", -1.0) : m.num("limite", -1.0);   // el límite del maestro se conserva al abrir
    if (auto v = m.get("marc")) for (auto& x : v->a) if (x.a.size() >= 2) pr.marcadores.emplace_back((int64_t)x.a[0].n, x.a[1].s);
    if (auto v = m.get("reg")) for (auto& x : v->a) if (x.a.size() >= 3) pr.regiones.push_back({(int64_t)x.a[0].n, (int64_t)x.a[1].n, x.a[2].s});
    std::map<std::string, std::shared_ptr<const Audio>> fu;
    if (auto v = m.get("pistas")) for (auto& pm : v->a) {
        Pista p; p.nombre = pm.str("n"); p.vol_db = pm.num("vol", 0); p.pan = pm.num("pan", 0); p.mute = pm.bol("mute", false); p.solo = pm.bol("solo", false); p.armada = pm.bol("armada", false);
        p.fx_json = raw(pm.get("fx"), "{}"); p.eq_json = raw(pm.get("eq"), "[0,0,0]");
        if (auto s = pm.get("sc")) if (s->t == J::O) {
            p.sc.on = s->bol("on", false);
            if (auto f = s->get("fuentes")) if (f->t == J::A) for (auto& q : f->a) p.sc.fuentes.push_back((int)q.n);
            for (size_t i = 0; i < comp_params().size(); i++) if (s->get(comp_params()[i].id)) comp_set(p.sc, (int)i, s->num(comp_params()[i].id, comp_params()[i].def));
        }
        if (auto ev = pm.get("envios")) if (ev->t == J::A) for (auto& q : ev->a) { Envio e; e.destino = (int)q.num("d", -1); e.nivel_db = q.num("n", 0); e.pre = q.bol("pre", false); p.envios.push_back(e); }
        if (auto s = pm.get("esp")) if (s->t == J::O) {
            EspacioPista& e = p.esp; e.delay_on = s->bol("delay_on", false); e.rev_on = s->bol("rev_on", false);
            e.delay.izq_ms = s->num("d_izq", 300); e.delay.der_ms = s->num("d_der", 300); e.delay.realim = s->num("d_realim", 0.4); e.delay.lp_hz = s->num("d_lp", 5000); e.delay.hp_hz = s->num("d_hp", 80); e.delay.mezcla = s->num("d_mezcla", 0.3); e.delay.cola_s = s->num("d_cola", 2); e.delay.pingpong = s->bol("d_pp", false);
            e.rev.tamano = s->num("r_tamano", 0.5); e.rev.rt60 = s->num("r_rt60", 1.2); e.rev.amortig = s->num("r_amortig", 0.4); e.rev.pre_ms = s->num("r_pre", 15); e.rev.ancho = s->num("r_ancho", 1); e.rev.mezcla = s->num("r_mezcla", 0.25);
        }
        if (auto d = pm.get("dest")) p.destino = d->t == J::N ? -1 : (int)d->n;
        if (auto d = pm.get("padre")) p.padre = d->t == J::N ? -1 : (int)d->n;
        p.es_carpeta = pm.bol("carpeta", false);
        p.monitor = pm.bol("monitor", false);
        p.canales = (int)pm.num("can", 0);
        if (auto s = pm.get("mp")) if (s->t == J::O) { MProces& m = p.mp; m.on = s->bol("on", false); m.hp_hz = s->num("hp", 80); m.graves = s->num("gr", 0); m.medios = s->num("me", 0); m.agudos = s->num("ag", 0);
            m.umbral = s->num("um", -22); m.razon = s->num("rz", 3.5); m.makeup = s->num("mk", 5); m.techo = s->num("te", -1); }
        mb_leer(pm.get("mb"), p.mb, p.mb_on);
        rv_leer(pm.get("rv"), p.rv, p.rv_on, p.rv_ir_ruta);
        if (!p.rv_ir_ruta.empty()) {
            auto ir = std::make_shared<Audio>(); std::string e2;
            if (leer_audio(carpeta + "/" + p.rv_ir_ruta, *ir, e2) || leer_audio(p.rv_ir_ruta, *ir, e2)) p.rv_ir = ir; else p.rv_ir_ruta.clear();
        }
        if (auto cv = pm.get("comps")) if (cv->t == J::A) for (auto& s : cv->a) if (s.t == J::O) {
            Comp cc; cc.on = s.bol("on", false);
            if (auto f = s.get("fuentes")) if (f->t == J::A) for (auto& q : f->a) cc.fuentes.push_back((int)q.n);
            for (size_t i = 0; i < comp_params().size(); i++) if (s.get(comp_params()[i].id)) comp_set(cc, (int)i, s.num(comp_params()[i].id, comp_params()[i].def));
            p.comps.push_back(cc);
        }
        for (const char* k : {"ev", "ep"}) if (auto e = pm.get(k)) for (auto& q : e->a) if (q.a.size() >= 2) (k[1] == 'v' ? p.env_vol : p.env_pan).emplace_back((int64_t)q.a[0].n, q.a[1].n);
        if (auto cl = pm.get("clips")) for (auto& cm : cl->a) {
            std::string f = cm.str("f");
            if (!fu.count(f)) { auto a = std::make_shared<Audio>(); if (!leer_wav(carpeta + "/" + f, *a, error)) { error = f + ": " + error; return false; } fu[f] = a; }
            Clip c; c.fuente = fu[f]; c.inicio = (int64_t)cm.num("ini", 0); c.off = (int64_t)cm.num("off", 0); c.largo = (int64_t)cm.num("largo", 0); c.gan_db = cm.num("gan", 0);
            c.fin_in = (int64_t)cm.num("fi", 0); c.fin_out = (int64_t)cm.num("fo", 0); c.cur_in = (int)cm.num("ci", 0); c.cur_out = (int)cm.num("co", 0); c.nombre = cm.str("n");
            if (auto tv = cm.get("t")) for (auto& par : tv->a) if (par.a.size() >= 2 && par.a[0].t == J::S) {
                const std::string& tf = par.a[0].s;
                if (!fu.count(tf)) { auto a = std::make_shared<Audio>(); if (!leer_wav(carpeta + "/" + tf, *a, error)) { error = tf + ": " + error; return false; } fu[tf] = a; }
                c.tomas.push_back({fu[tf], par.a[1].s});
            }
            c.toma_nombre = cm.str("tan", "Toma 1");
            p.clips.push_back(c);
        }
        if (auto f = pm.get("fx")) if (f->t == J::S) p.fx_nombre = f->s;
        if (auto e = pm.get("eq")) for (size_t i = 0; i < 3 && i < e->a.size(); i++) p.eq[i] = e->a[i].n;
        pr.pistas.push_back(p);
    }
    if (auto d = m.get("duck")) {
        pr.duck.on = d->bol("on", false); pr.duck.red = d->num("red", -12); pr.duck.umbral = d->num("umbral", -40); pr.duck.ataque = d->num("ataque", 30); pr.duck.lib = d->num("lib", 500); pr.duck.voz = (int)d->num("voz", 1);
        if (auto mu = d->get("musica")) if (mu->t == J::A) { pr.duck.tiene_musica = true; for (auto& q : mu->a) pr.duck.musica.push_back((int)q.n); }
    }
    migrar_duck(pr);
    return true;
}

// ---------- plantillas de pista ----------
bool guardar_plantilla(const Pista& p, const std::string& nombre, const std::string& ruta, std::string& error) {
    std::map<std::string, Pista> todas; cargar_plantillas(ruta, todas);
    todas[nombre] = p; todas[nombre].clips.clear();
    J raiz; raiz.t = J::O;
    auto env = [](const std::vector<Punto>& v) { J a; a.t = J::A; for (auto& q : v) { J t; t.t = J::A; t.a = {num((double)q.first), num(q.second)}; a.a.push_back(t); } return a; };
    for (auto& kv : todas) {
        J pm; pm.t = J::O;
        pm.o = {{"vol", num(kv.second.vol_db)}, {"pan", num(kv.second.pan)}, {"fx", kv.second.fx_nombre.empty() ? J() : str(kv.second.fx_nombre)},
                {"eq", [&] { J a; a.t = J::A; for (int i = 0; i < 3; i++) a.a.push_back(num(kv.second.eq[i])); return a; }()},
                {"ev", env(kv.second.env_vol)}, {"ep", env(kv.second.env_pan)}};
        raiz.o.push_back({kv.first, pm});
    }
    FILE* f = fopen(ruta.c_str(), "wb"); if (!f) { error = "No se pudo escribir " + ruta; return false; }
    std::string s = ser(raiz); fwrite(s.data(), 1, s.size(), f); fclose(f); return true;
}
bool cargar_plantillas(const std::string& ruta, std::map<std::string, Pista>& out) {
    std::string txt; if (!leer_texto(ruta, txt)) return false;
    Parser ps(txt); J m = ps.val(); if (!ps.ok || m.t != J::O) return false;
    for (auto& kv : m.o) {
        Pista p; p.nombre = kv.first; p.vol_db = kv.second.num("vol", 0); p.pan = kv.second.num("pan", 0);
        if (auto fx = kv.second.get("fx")) if (fx->t == J::S) p.fx_nombre = fx->s;
        if (auto e = kv.second.get("eq")) for (size_t i = 0; i < 3 && i < e->a.size(); i++) p.eq[i] = e->a[i].n;
        if (auto ev = kv.second.get("ev")) for (auto& q : ev->a) if (q.a.size() >= 2) p.env_vol.emplace_back((int64_t)q.a[0].n, q.a[1].n);
        if (auto ep = kv.second.get("ep")) for (auto& q : ep->a) if (q.a.size() >= 2) p.env_pan.emplace_back((int64_t)q.a[0].n, q.a[1].n);
        out[kv.first] = p;
    }
    return true;
}

// ---------- edicion ----------
void Editor::guardar_estado() { deshacer.push_back({pr, sel_ini, sel_fin, cursor}); if (deshacer.size() > 100) deshacer.erase(deshacer.begin()); rehacer.clear(); modificado = true; pasos++; }
void Editor::descartar_ultimo_paso() {
    if (deshacer.empty()) return;
    deshacer.pop_back(); pasos--; modificado = (pasos != pasos_guardados);
}
bool Editor::undo() {
    if (deshacer.empty()) return false;
    rehacer.push_back({pr, sel_ini, sel_fin, cursor});
    pr = deshacer.back().pr; sel_ini = deshacer.back().sel_ini; sel_fin = deshacer.back().sel_fin;
    if (deshacer.back().cursor >= 0) cursor = deshacer.back().cursor;
    deshacer.pop_back(); pasos--; modificado = (pasos != pasos_guardados); return true;
}
bool Editor::redo() {
    if (rehacer.empty()) return false;
    deshacer.push_back({pr, sel_ini, sel_fin, cursor});
    pr = rehacer.back().pr; sel_ini = rehacer.back().sel_ini; sel_fin = rehacer.back().sel_fin;
    if (rehacer.back().cursor >= 0) cursor = rehacer.back().cursor;
    rehacer.pop_back(); pasos++; modificado = (pasos != pasos_guardados); return true;
}
static bool ok_idx(const Editor& e, int p, int c = 0) { return p >= 0 && p < (int)e.pr.pistas.size() && c >= 0 && (c == 0 || c < (int)e.pr.pistas[p].clips.size()); }
bool Editor::dividir(int pi, int64_t pos) {
    if (!ok_idx(*this, pi)) return false;
    auto& cl = pr.pistas[pi].clips;
    for (size_t i = 0; i < cl.size(); i++) {
        Clip c = cl[i];
        if (pos > c.inicio && pos < c.fin()) {
            guardar_estado(); auto& cs = pr.pistas[pi].clips; int64_t d = pos - c.inicio;
            Clip a = c, b = c; a.largo = d; a.fin_out = 0; b.inicio = pos; b.off = c.off + d; b.largo = c.largo - d; b.fin_in = 0;
            cs[i] = a; cs.insert(cs.begin() + i + 1, b); return true;
        }
    }
    return false;
}
void Editor::cascada_desplazar(const std::vector<int>& pistas, int64_t desde, int64_t delta) {
    for (int pi : pistas) {
        if (pi < 0 || pi >= (int)pr.pistas.size()) continue;
        auto& cs = pr.pistas[pi].clips;
        for (auto& c : cs) if (c.inicio >= desde) { c.inicio += delta; if (c.inicio < 0) c.inicio = 0; }
        std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; });
    }
}
int Editor::insertar_hueco(int pi, int64_t pos, int64_t gap) {
    if (gap <= 0 || pr.pistas.empty()) return 0;
    std::vector<int> pis;
    if (cascada == 2) { for (size_t i = 0; i < pr.pistas.size(); i++) pis.push_back((int)i); }
    else { if (!ok_idx(*this, pi)) return 0; pis.push_back(pi); }
    guardar_estado();
    int mov = 0;
    for (int k : pis) {
        auto& cs = pr.pistas[k].clips;
        std::vector<Clip> nc; nc.reserve(cs.size() + 4);
        for (auto& c : cs) {
            if (c.inicio >= pos) { Clip m = c; m.inicio += gap; nc.push_back(m); mov++; }
            else if (pos > c.inicio && pos < c.fin()) {
                int64_t d = pos - c.inicio;
                Clip a = c, b = c; a.largo = d; a.fin_out = 0; b.inicio = pos + gap; b.off = c.off + d; b.largo = c.largo - d; b.fin_in = 0;
                nc.push_back(a); nc.push_back(b); mov++;
            } else nc.push_back(c);
        }
        cs.swap(nc);
        std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; });
    }
    if (!mov) { deshacer.pop_back(); return 0; }
    if (cascada == 2) {
        for (auto& m : pr.marcadores) if (m.first >= pos) m.first += gap;
        for (auto& r : pr.regiones) {
            if (r.ini >= pos) { r.ini += gap; r.fin += gap; }
            else if (r.ini < pos && pos < r.fin) r.fin += gap;
        }
    }
    modificado = true;
    return mov;
}
bool Editor::borrar_clip(int pi, int ci) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false;
    guardar_estado(); auto& c = pr.pistas[pi].clips;
    int64_t ini = c[ci].inicio, lar = c[ci].largo;
    c.erase(c.begin() + ci);
    if (cascada == 1) cascada_desplazar({pi}, ini, -lar);
    else if (cascada == 2) { std::vector<int> todas; for (size_t i = 0; i < pr.pistas.size(); i++) todas.push_back((int)i); cascada_desplazar(todas, ini, -lar); }
    return true;
}
bool Editor::copiar_clip(int pi, int ci) { if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false; portapapeles = {pr.pistas[pi].clips[ci]}; return true; }
bool Editor::cortar_clip(int pi, int ci) { return copiar_clip(pi, ci) && borrar_clip(pi, ci); }
bool Editor::pegar(int pi, int64_t pos) {
    if (!ok_idx(*this, pi) || portapapeles.empty()) return false; guardar_estado();
    if (cascada) {
        int64_t ancho = 0; for (auto& pc : portapapeles) ancho = std::max(ancho, pc.largo);
        if (cascada == 1) cascada_desplazar({pi}, pos, ancho);
        else { std::vector<int> todas; for (size_t i = 0; i < pr.pistas.size(); i++) todas.push_back((int)i); cascada_desplazar(todas, pos, ancho); }
    }
    int64_t primero = portapapeles[0].inicio; for (auto& pc : portapapeles) primero = std::min(primero, pc.inicio);
    auto& cs = pr.pistas[pi].clips;
    for (auto& pc : portapapeles) { Clip c = pc; c.inicio = std::max<int64_t>(0, pos + (pc.inicio - primero)); cs.push_back(c); }   // todos los trozos, con su separación
    std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; }); return true;
}
bool Editor::duplicar_clip(int pi, int ci) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size()) return false;
    guardar_estado();
    Clip n = v[ci]; n.inicio = v[ci].fin(); n.nombre = v[ci].nombre; v.insert(v.begin() + ci + 1, n);
    return true;
}

bool Editor::recortar_clip(int pi, int ci, int64_t pos, bool desde_inicio) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size()) return false;
    Clip& c = v[ci];
    if (desde_inicio) {
        if (pos <= c.inicio || pos >= c.fin()) return false;
        guardar_estado();
        int64_t d = pos - c.inicio; c.inicio = pos; c.off += d; c.largo -= d;
        if (c.fin_in > c.largo) c.fin_in = c.largo;
    } else {
        if (pos <= c.inicio || pos >= c.fin()) return false;
        guardar_estado(); c.largo = pos - c.inicio;
        if (c.fin_out > c.largo) c.fin_out = c.largo;
    }
    return true;
}

int Editor::repetir_clip(int pi, int ci, int veces) {
    if (pi < 0 || pi >= (int)pr.pistas.size() || veces < 1) return 0;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size()) return 0;
    guardar_estado();
    Clip base = v[ci]; int64_t p = base.fin(); int hechos = 0;
    for (int k = 0; k < veces; k++) { Clip n = base; n.inicio = p; p += base.largo; v.push_back(n); hechos++; }
    return hechos;
}

int Editor::unir_clips(int pi) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return 0;
    Pista& p = pr.pistas[pi];
    if (p.clips.size() < 2) return 0;
    guardar_estado();
    int64_t ini = p.clips[0].inicio, fin = 0;
    for (auto& c : p.clips) { ini = std::min(ini, c.inicio); fin = std::max(fin, c.fin()); }
    int n = (int)(fin - ini);
    // se arma la pista sola, sin los efectos de pista, para no aplicarlos dos veces
    Pista copia = p; copia.mp.on = false; copia.mb_on = false; copia.rv_on = false; copia.esp.delay_on = false; copia.esp.rev_on = false;
    copia.sc.on = false; copia.comps.clear();
    Audio a = pr.pista_audio(copia, (size_t)std::max<int64_t>(0, n), nullptr);
    if (ini > 0 && a.frames() > (size_t)ini) a = audio_recortar(a, ini, (int64_t)a.frames());
    auto fuente = std::make_shared<const Audio>(a);
    Clip u; u.fuente = fuente; u.inicio = ini; u.off = 0; u.largo = (int64_t)a.frames();
    u.nombre = p.nombre; u.toma_nombre = "Unido";
    int cuantos = (int)p.clips.size();
    p.clips.clear(); p.clips.push_back(u);
    return cuantos;
}

bool Editor::clip_transformar(int pi, int ci, const std::function<void(Audio&)>& f) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size() || !v[ci].fuente) return false;
    guardar_estado();
    Clip& c = v[ci];
    Audio a = audio_recortar(*c.fuente, c.off, c.off + c.largo);
    f(a);
    if (a.frames() == 0) return false;
    c.fuente = std::make_shared<const Audio>(a);
    c.off = 0; c.largo = (int64_t)a.frames();
    if (c.fin_in > c.largo) c.fin_in = c.largo;
    if (c.fin_out > c.largo) c.fin_out = c.largo;
    return true;
}

bool Editor::clip_ganancia(int pi, int ci, double db) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size()) return false;
    guardar_estado(); v[ci].gan_db = db; return true;
}

bool Editor::clip_normalizar(int pi, int ci, double objetivo_lufs, double techo_db) {
    return clip_transformar(pi, ci, [&](Audio& a) { normalizar_lufs(a, objetivo_lufs, techo_db); });
}

// ---- silencios: detectar tramos callados, partir el clip en ellos y recortar los bordes ----
namespace {
struct Tramo { int64_t ini, fin; };
// tramos por debajo del umbral, con el mínimo pedido; se mira el canal más fuerte de los dos
std::vector<Tramo> buscar_silencios(const Audio& a, double umbral_db, double min_ms) {
    std::vector<Tramo> v; if (a.frames() == 0) return v;
    double u = std::pow(10.0, umbral_db / 20.0);
    int64_t min_m = std::max<int64_t>(1, (int64_t)(min_ms / 1000.0 * a.sr));
    int64_t ini = -1;
    for (size_t i = 0; i < a.frames(); i++) {
        double m = std::max(std::fabs((double)a.d[2 * i]), std::fabs((double)a.d[2 * i + 1]));
        bool callado = m <= u;
        if (callado && ini < 0) ini = (int64_t)i;
        else if (!callado && ini >= 0) { if ((int64_t)i - ini >= min_m) v.push_back({ini, (int64_t)i}); ini = -1; }
    }
    if (ini >= 0 && (int64_t)a.frames() - ini >= min_m) v.push_back({ini, (int64_t)a.frames()});
    return v;
}
}

int Editor::clip_partir_silencios(int pi, int ci, double umbral_db, double min_ms, bool quitar, bool guardar) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return 0;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size() || !v[ci].fuente) return 0;
    Clip base = v[ci];
    Audio a = audio_recortar(*base.fuente, base.off, base.off + base.largo);
    auto sil = buscar_silencios(a, umbral_db, min_ms);
    if (sil.empty()) return 0;
    if (guardar) guardar_estado();
    int64_t total = (int64_t)a.frames();
    // se arman los tramos que suenan (o todos, si solo se quiere partir)
    std::vector<std::pair<int64_t, int64_t>> tramos; int64_t pos = 0;
    for (auto& s : sil) { if (s.ini > pos) tramos.push_back({pos, s.ini}); if (!quitar) tramos.push_back({s.ini, s.fin}); pos = s.fin; }
    if (pos < total) tramos.push_back({pos, total});
    if (quitar) { std::vector<std::pair<int64_t, int64_t>> solo; for (auto& t : tramos) if (t.second - t.first > 0) solo.push_back(t); tramos = solo; }
    if (tramos.empty()) { if (guardar) undo(); return 0; }
    // 5 milisegundos de fundido en cada corte, para que no chasquee; los bordes originales quedan como estaban
    const int64_t fade = 220;
    std::vector<Clip> nuevos;
    int64_t cursor = base.inicio;   // al quitar, los trozos se pegan uno detras del otro, sin dejar hueco
    for (size_t i = 0; i < tramos.size(); i++) {
        auto& t = tramos[i];
        Clip c = base;
        c.off = base.off + t.first;
        c.inicio = quitar ? cursor : base.inicio + t.first;
        c.largo = t.second - t.first;
        if (quitar) cursor += c.largo;
        bool corte_izq = (t.first > 0), corte_der = (t.second < total);
        c.fin_in = corte_izq ? (quitar ? std::min(fade, c.largo) : 0) : std::min(base.fin_in, c.largo);
        c.fin_out = corte_der ? (quitar ? std::min(fade, c.largo) : 0) : std::min(base.fin_out, c.largo);
        if (c.fin_in > c.largo) c.fin_in = c.largo;
        if (c.fin_out > c.largo) c.fin_out = c.largo;
        nuevos.push_back(c);
    }
    v.erase(v.begin() + ci);
    v.insert(v.begin() + ci, nuevos.begin(), nuevos.end());
    return (int)nuevos.size();
}
// Saca el silencio que sobra al principio y al final del clip. El audio no se mueve de su lugar.
bool Editor::clip_recortar_bordes(int pi, int ci, double umbral_db) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size() || !v[ci].fuente) return false;
    Clip& c = v[ci];
    Audio a = audio_recortar(*c.fuente, c.off, c.off + c.largo);
    auto sil = buscar_silencios(a, umbral_db, 10);
    int64_t ini = 0, fin = (int64_t)a.frames();
    for (auto& s : sil) {
        if (s.ini <= ini) ini = s.fin;          // silencio pegado al principio
        else if (s.fin >= fin) fin = s.ini;     // silencio pegado al final
    }
    if (ini == 0 && fin == (int64_t)a.frames()) return false;
    if (fin - ini <= 0) return false;
    guardar_estado();
    c.inicio += ini; c.off += ini; c.largo = fin - ini;
    if (c.fin_in > c.largo) c.fin_in = c.largo;
    if (c.fin_out > c.largo) c.fin_out = c.largo;
    return true;
}
int Editor::pista_quitar_silencios(int pi, double umbral_db, double min_ms, bool quitar) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return 0;
    guardar_estado();
    int total = 0;
    for (int ci = (int)pr.pistas[pi].clips.size() - 1; ci >= 0; ci--) total += clip_partir_silencios(pi, ci, umbral_db, min_ms, quitar, false);
    if (!total) descartar_ultimo_paso();
    return total;
}


bool Editor::ajustar_clip_a_pulsos(int pi, int ci) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    auto& v = pr.pistas[pi].clips; if (ci < 0 || ci >= (int)v.size()) return false;
    int64_t p = pulso_cercano(v[ci].inicio);
    if (p == v[ci].inicio) return false;
    guardar_estado(); v[ci].inicio = p; return true;
}

int64_t Editor::pulso_cercano(int64_t pos) const {
    if (pr.bpm <= 0) return pos;
    double paso = pr.sr * 60.0 / pr.bpm;
    if (paso < 1) return pos;
    return (int64_t)(std::llround(pos / paso) * paso);
}

bool Editor::borrar_pista(int pi) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return false;
    guardar_estado();
    pr.pistas.erase(pr.pistas.begin() + pi);
    auto arreglar = [&](int& v) { if (v == pi) v = -1; else if (v > pi) v--; };
    for (auto& p : pr.pistas) {
        arreglar(p.padre); arreglar(p.destino);
        for (auto& e : p.envios) arreglar(e.destino);
        for (auto& f : p.sc.fuentes) arreglar(f);
        for (auto& c : p.comps) for (auto& f : c.fuentes) arreglar(f);
        if (auto cg = p.congelada) { (void)cg; }
    }
    for (auto& f : pr.duck.musica) arreglar(f);
    arreglar(pr.duck.voz);
    // los envíos que quedaron sin destino no se usan
    for (auto& p : pr.pistas) { std::vector<Envio> keep; for (auto& e : p.envios) if (e.destino >= 0) keep.push_back(e); p.envios = keep; }
    return true;
}

bool Editor::toma_ciclar(int pi, int ci, int dir) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false;
    if (pr.pistas[pi].clips[ci].tomas.empty()) return false;
    guardar_estado(); auto& k = pr.pistas[pi].clips[ci];
    std::pair<std::shared_ptr<const Audio>, std::string> nueva;
    if (dir > 0) { nueva = k.tomas.front(); k.tomas.erase(k.tomas.begin()); k.tomas.push_back({k.fuente, k.toma_nombre}); }
    else { nueva = k.tomas.back(); k.tomas.pop_back(); k.tomas.insert(k.tomas.begin(), {k.fuente, k.toma_nombre}); }
    k.fuente = nueva.first; k.toma_nombre = nueva.second;
    if (k.off >= (int64_t)k.fuente->frames()) k.off = 0;
    if (k.largo > (int64_t)k.fuente->frames() - k.off) k.largo = (int64_t)k.fuente->frames() - k.off;
    return true;
}
bool Editor::toma_agregar(int pi, int ci, std::shared_ptr<const Audio> a, const std::string& nombre) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty() || !a) return false;
    guardar_estado(); pr.pistas[pi].clips[ci].tomas.push_back({a, nombre}); return true;
}
bool Editor::toma_borrar(int pi, int ci) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false;
    if (pr.pistas[pi].clips[ci].tomas.empty()) return false;
    guardar_estado(); auto& k = pr.pistas[pi].clips[ci];
    k.fuente = k.tomas.front().first; k.toma_nombre = k.tomas.front().second; k.tomas.erase(k.tomas.begin());
    if (k.off >= (int64_t)k.fuente->frames()) k.off = 0;
    if (k.largo > (int64_t)k.fuente->frames() - k.off) k.largo = (int64_t)k.fuente->frames() - k.off;
    return true;
}
bool Editor::toma_original(int pi, int ci) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false;
    if (pr.pistas[pi].clips[ci].toma_nombre == "Toma 1") return false;
    int vueltas = (int)pr.pistas[pi].clips[ci].tomas.size() + 1;
    for (int k = 0; k < vueltas; k++) {
        if (!toma_ciclar(pi, ci, 1)) return false;
        if (pr.pistas[pi].clips[ci].toma_nombre == "Toma 1") return true;
    }
    return false;
}
bool Editor::empujar_clip(int pi, int ci, int64_t delta) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false; guardar_estado();
    auto& cs = pr.pistas[pi].clips; cs[ci].inicio = std::max<int64_t>(0, cs[ci].inicio + delta);
    std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; }); return true;
}
bool Editor::deslizar_clip(int pi, int ci, int64_t delta) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false;
    auto& c = pr.pistas[pi].clips[ci];
    if (!c.fuente) return false;
    int64_t maxoff = (int64_t)c.fuente->frames() - c.largo;
    int64_t nuevo = std::min<int64_t>(std::max<int64_t>(0, c.off + delta), maxoff);
    if (nuevo == c.off) return false;
    guardar_estado(); pr.pistas[pi].clips[ci].off = nuevo; modificado = true; return true;
}
int Editor::dividir_en_marcadores(int pi) {
    if (!ok_idx(*this, pi) || pr.marcadores.empty()) return 0;
    std::vector<int64_t> pos;
    for (auto& m : pr.marcadores) pos.push_back(m.first);
    std::sort(pos.begin(), pos.end());
    int cortes = 0;
    for (int64_t p : pos) {
        auto& cl = pr.pistas[pi].clips;
        for (size_t i = 0; i < cl.size(); i++) {
            Clip c = cl[i];
            if (p > c.inicio && p < c.fin()) {
                if (cortes == 0) guardar_estado();
                auto& cs = pr.pistas[pi].clips; int64_t d = p - c.inicio;
                Clip a = c, b = c; a.largo = d; a.fin_out = 0; b.inicio = p; b.off = c.off + d; b.largo = c.largo - d; b.fin_in = 0;
                cs[i] = a; cs.insert(cs.begin() + i + 1, b); cortes++; break;
            }
        }
    }
    if (cortes) modificado = true;
    return cortes;
}
bool Editor::fundido_cruzado(int pi, int ci, int64_t muestras) {
    if (!ok_idx(*this, pi) || ci < 0) return false;
    auto& cs = pr.pistas[pi].clips;
    std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; });
    if (ci < 0 || ci + 1 >= (int)cs.size()) return false;
    Clip& a = cs[ci]; Clip& b = cs[ci + 1];
    int64_t n = std::min({muestras, a.largo, b.largo});
    if (n <= 0) return false;
    guardar_estado();
    // el de atrás se adelanta lo justo para que se pisen n muestras; si hay un hueco mayor, primero se junta
    b.inicio = a.fin() - n;
    if (b.inicio < 0) b.inicio = 0;
    a.fin_out = n; b.fin_in = n;
    std::sort(cs.begin(), cs.end(), [](const Clip& x, const Clip& y) { return x.inicio < y.inicio; });
    return true;
}
int Editor::mezclar_todo() {
    if (pr.pistas.empty()) return -1;
    Audio m = pr.mezcla();
    if (m.frames() == 0) return -1;
    guardar_estado();
    auto s = std::make_shared<Audio>(m);
    Pista p; p.nombre = "Mezcla";
    Clip c; c.fuente = s; c.largo = (int64_t)s->frames(); c.nombre = "Mezcla";
    p.clips.push_back(c);
    for (auto& q : pr.pistas) q.mute = true;
    pr.pistas.push_back(p);
    return (int)pr.pistas.size() - 1;
}
int Editor::marcar_alternar(int pi, int ci) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return -1;
    if (ci < 0 || ci >= (int)pr.pistas[pi].clips.size()) return -1;
    for (size_t i = 0; i < marcados.size(); i++)
        if (marcados[i].first == pi && marcados[i].second == ci) { marcados.erase(marcados.begin() + i); return 0; }
    marcados.push_back({pi, ci});
    return 1;
}
bool Editor::esta_marcado(int pi, int ci) const {
    for (auto& m : marcados) if (m.first == pi && m.second == ci) return true;
    return false;
}
int Editor::marcar_clip_en(int pi, int64_t pos_pos) {
    if (pi < 0 || pi >= (int)pr.pistas.size()) return -1;
    auto& cs = pr.pistas[pi].clips;
    for (size_t i = 0; i < cs.size(); i++)
        if (pos_pos >= cs[i].inicio && pos_pos < cs[i].fin()) return marcar_alternar(pi, (int)i);
    return 0;
}
int Editor::marcados_validos() {
    std::vector<std::pair<int, int>> keep;
    for (auto& m : marcados)
        if (m.first >= 0 && m.first < (int)pr.pistas.size() && m.second >= 0 && m.second < (int)pr.pistas[m.first].clips.size()) keep.push_back(m);
    marcados = keep;
    return (int)marcados.size();
}
void Editor::marcar_limpiar() { marcados.clear(); }
bool Editor::marcar_siguiente(int& pi, int& ci, int dir) const {
    std::vector<std::pair<int, int>> v = marcados;
    std::sort(v.begin(), v.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        if (a.first != b.first) return a.first < b.first; return a.second < b.second; });
    if (v.empty()) return false;
    if (dir > 0) { for (auto& m : v) if (m.first > pi || (m.first == pi && m.second > ci)) { pi = m.first; ci = m.second; return true; } pi = v.front().first; ci = v.front().second; return true; }
    for (size_t i = v.size(); i-- > 0;) if (v[i].first < pi || (v[i].first == pi && v[i].second < ci)) { pi = v[i].first; ci = v[i].second; return true; }
    pi = v.back().first; ci = v.back().second; return true;
}
bool Editor::ajustar_a_marcador(int pi, int ci) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty() || pr.marcadores.empty()) return false;
    guardar_estado(); auto& cs = pr.pistas[pi].clips;
    auto m = std::min_element(pr.marcadores.begin(), pr.marcadores.end(), [&](const std::pair<int64_t, std::string>& a, const std::pair<int64_t, std::string>& b) { return std::llabs(a.first - cs[ci].inicio) < std::llabs(b.first - cs[ci].inicio); });
    cs[ci].inicio = m->first;
    std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; }); return true;
}
int64_t Editor::siguiente_borde(int64_t pos, int dir) const {
    int64_t marg = pr.sr / 100, mejor = -1;
    for (auto& p : pr.pistas) for (auto& c : p.clips) for (int64_t b : {c.inicio, c.fin()}) {
        if (dir > 0 && b > pos + marg && (mejor < 0 || b < mejor)) mejor = b;
        if (dir < 0 && b < pos - marg && (mejor < 0 || b > mejor)) mejor = b;
    }
    return mejor;
}
bool Editor::duplicar_pista(int pi) {
    if (!ok_idx(*this, pi)) return false;
    guardar_estado();
    Pista q = pr.pistas[pi];               // copia: los clips comparten la fuente
    q.nombre += " (copia)"; q.solo = false; q.congelada.reset();
    pr.pistas.insert(pr.pistas.begin() + pi + 1, q);
    modificado = true; return true;
}
int Editor::cerrar_huecos(int pi) {
    if (pr.pistas.empty()) return 0;
    std::vector<int> pis;
    if (cascada == 2) { for (size_t i = 0; i < pr.pistas.size(); i++) pis.push_back((int)i); }
    else { if (!ok_idx(*this, pi)) return 0; pis.push_back(pi); }
    guardar_estado();
    int mov = 0;
    for (int k : pis) {
        auto& cs = pr.pistas[k].clips;
        std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; });
        int64_t borde = -1;
        for (auto& c : cs) {
            if (borde < 0) { borde = c.fin(); continue; }
            if (c.inicio > borde) { c.inicio = borde; mov++; }
            borde = std::max(borde, c.fin());
        }
    }
    if (!mov) { deshacer.pop_back(); return 0; }
    modificado = true; return mov;
}
bool Editor::congelar_pista(int pi) {
    if (!ok_idx(*this, pi) || pr.pistas[pi].clips.empty()) return false;
    auto& p = pr.pistas[pi];
    if (p.congelada) return false;
    if (p.fx_nombre.empty() && p.eq[0] == 0 && p.eq[1] == 0 && p.eq[2] == 0) return false;
    int64_t ini = p.clips.front().inicio, fin = 0;
    for (auto& c : p.clips) { ini = std::min(ini, c.inicio); fin = std::max(fin, c.fin()); }
    Pista tmp = p; tmp.vol_db = 0; tmp.pan = 0; tmp.env_vol.clear(); tmp.env_pan.clear();
    Audio buf = pr.pista_audio(tmp, (size_t)fin);
    Audio rec; rec.sr = buf.sr; rec.d.assign(buf.d.begin() + ini * 2, buf.d.end());
    guardar_estado();
    auto cong = std::make_shared<Pista::Congelada>(); cong->clips = p.clips; cong->fx_nombre = p.fx_nombre;
    for (int i = 0; i < 3; i++) cong->eq[i] = p.eq[i];
    Clip nuevo; nuevo.fuente = std::make_shared<Audio>(rec); nuevo.inicio = ini; nuevo.largo = (int64_t)rec.frames(); nuevo.nombre = "Congelada: " + p.nombre;
    p.clips = {nuevo}; p.fx_nombre.clear(); p.eq[0] = p.eq[1] = p.eq[2] = 0; p.congelada = cong;
    return true;
}
bool Editor::descongelar_pista(int pi) {
    if (!ok_idx(*this, pi)) return false;
    auto& p = pr.pistas[pi];
    if (!p.congelada) return false;
    guardar_estado();
    p.clips = p.congelada->clips; p.fx_nombre = p.congelada->fx_nombre;
    for (int i = 0; i < 3; i++) p.eq[i] = p.congelada->eq[i];
    p.congelada.reset();
    return true;
}
bool Editor::mover_clip(int pi, int ci, int64_t ni) {
    if (!ok_idx(*this, pi, ci) || pr.pistas[pi].clips.empty()) return false; guardar_estado();
    auto& cs = pr.pistas[pi].clips; cs[ci].inicio = std::max<int64_t>(0, ni);
    std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; }); return true;
}
}  // namespace ol

// ---------- hito 2 ----------
namespace ol {
void Editor::seleccionar(int64_t a, int64_t b) { if (a == b) { sel_ini = sel_fin = -1; return; } sel_ini = std::max<int64_t>(0, std::min(a, b)); sel_fin = std::max(a, b); }
static std::vector<Clip> recortar(const std::vector<Clip>& cs, int64_t a, int64_t b, std::vector<Clip>* dentro) {
    std::vector<Clip> resto;
    for (const Clip& c : cs) {
        if (c.fin() <= a || c.inicio >= b) { resto.push_back(c); continue; }
        if (c.inicio < a) { Clip x = c; x.largo = a - c.inicio; x.fin_out = 0; resto.push_back(x); }
        if (c.fin() > b) { Clip x = c; int64_t d = b - c.inicio; if (d < 0) d = 0; x.inicio = b; x.off = c.off + d; x.largo = c.fin() - b; x.fin_in = 0; resto.push_back(x); }
        if (dentro) { Clip x = c; int64_t i0 = std::max(a, c.inicio), i1 = std::min(b, c.fin()); x.inicio = i0; x.off = c.off + (i0 - c.inicio); x.largo = i1 - i0; if (i0 > c.inicio) x.fin_in = 0; if (i1 < c.fin()) x.fin_out = 0; dentro->push_back(x); }
    }
    return resto;
}
bool Editor::seleccion_copiar(int pi) {
    if (!hay_seleccion() || pi < 0 || pi >= (int)pr.pistas.size()) return false;
    std::vector<Clip> d; recortar(pr.pistas[pi].clips, sel_ini, sel_fin, &d);
    if (d.empty()) return false; portapapeles = d; return true;   // se copian todos los trozos que caen en la selección
}
int Editor::seleccion_quitar(int pi, bool copiar) {
    if (!hay_seleccion()) return 0;
    std::vector<int> pis; if (pi < 0) { for (size_t i = 0; i < pr.pistas.size(); i++) pis.push_back((int)i); } else if (pi < (int)pr.pistas.size()) pis.push_back(pi);
    if (pis.empty()) return 0;
    if (copiar && pi >= 0) seleccion_copiar(pi);
    int n = 0; std::vector<std::vector<Clip>> nuevo;
    for (int p : pis) { std::vector<Clip> d; nuevo.push_back(recortar(pr.pistas[p].clips, sel_ini, sel_fin, &d)); n += (int)d.size(); }
    if (n == 0) return 0;
    guardar_estado(); int64_t ancho = sel_fin - sel_ini;
    for (size_t k = 0; k < pis.size(); k++) {
        auto cs = nuevo[k];
        if (cascada) for (auto& c : cs) if (c.inicio >= sel_fin) c.inicio -= ancho;
        std::sort(cs.begin(), cs.end(), [](const Clip& a, const Clip& b) { return a.inicio < b.inicio; });
        pr.pistas[pis[k]].clips = cs;
    }
    if (cascada == 2) {
        for (auto& m : pr.marcadores) if (m.first >= sel_fin) m.first -= ancho;
        for (auto& r : pr.regiones) { if (r.ini >= sel_fin) r.ini -= ancho; if (r.fin >= sel_fin) r.fin -= ancho; }
    }
    sel_ini = sel_fin = -1; return n;
}
int Editor::marcador_agregar(int64_t pos, const std::string& nombre) {
    pos = std::max<int64_t>(0, pos);
    for (size_t i = 0; i < pr.marcadores.size(); i++) if (pr.marcadores[i].first == pos) return (int)i;
    guardar_estado();
    std::string n = nombre.empty() ? "Marcador " + std::to_string(pr.marcadores.size() + 1) : nombre;
    pr.marcadores.push_back({pos, n});
    std::sort(pr.marcadores.begin(), pr.marcadores.end(), [](const std::pair<int64_t, std::string>& a, const std::pair<int64_t, std::string>& b) { return a.first < b.first; });
    for (size_t i = 0; i < pr.marcadores.size(); i++) if (pr.marcadores[i].first == pos) return (int)i;
    return -1;
}
bool Editor::marcador_quitar_cerca(int64_t pos) {
    if (pr.marcadores.empty()) return false; guardar_estado();
    auto m = std::min_element(pr.marcadores.begin(), pr.marcadores.end(), [&](const std::pair<int64_t, std::string>& a, const std::pair<int64_t, std::string>& b) { return std::llabs(a.first - pos) < std::llabs(b.first - pos); });
    pr.marcadores.erase(m); return true;
}
int64_t Editor::marcador_siguiente(int64_t pos, int dir) const {
    int64_t marg = pr.sr / 100, mejor = -1;
    for (auto& m : pr.marcadores) {
        if (dir > 0 && m.first > pos + marg && (mejor < 0 || m.first < mejor)) mejor = m.first;
        if (dir < 0 && m.first < pos - marg && (mejor < 0 || m.first > mejor)) mejor = m.first;
    }
    return mejor;
}
int Editor::region_desde_seleccion(const std::string& nombre) {
    if (!hay_seleccion()) return -1; guardar_estado();
    pr.regiones.push_back({sel_ini, sel_fin, nombre.empty() ? "Región " + std::to_string(pr.regiones.size() + 1) : nombre});
    return (int)pr.regiones.size() - 1;
}
int64_t Editor::ajustar_rejilla(int64_t pos, int64_t paso) const {
    if (paso <= 0) return pos;
    int64_t mejor = ((pos + paso / 2) / paso) * paso, dm = std::llabs(mejor - pos);
    auto prueba = [&](int64_t b) { int64_t d = std::llabs(b - pos); if (d < paso / 2 && d < dm) { mejor = b; dm = d; } };
    for (auto& m : pr.marcadores) prueba(m.first);
    for (auto& p : pr.pistas) for (auto& c : p.clips) { prueba(c.inicio); prueba(c.fin()); }
    return mejor;
}
}  // namespace ol

namespace ol {
Release release_leer(const std::string& json, const std::string& sufijo) {
    Release r; Parser ps(json); J v = ps.val(); if (!ps.ok || v.t != J::O) return r;
    if (v.bol("draft", false) || v.bol("prerelease", false)) return r;
    r.tag = v.str("tag_name"); if (r.tag.empty()) return r;
    auto as = v.get("assets"); if (!as || as->t != J::A) return r;
    for (auto& a : as->a) {
        std::string n = a.str("name"); if (n.size() < sufijo.size() || n.compare(n.size() - sufijo.size(), sufijo.size(), sufijo) != 0) continue;
        r.nombre = n; r.url = a.str("browser_download_url"); r.tam = (int64_t)a.num("size", 0);
        std::string d = a.str("digest"); if (d.compare(0, 7, "sha256:") == 0) r.sha256 = d.substr(7);
        r.ok = !r.url.empty() && r.tam > 0 && r.url.compare(0, 8, "https://") == 0; return r;
    }
    return r;
}
}  // namespace ol
