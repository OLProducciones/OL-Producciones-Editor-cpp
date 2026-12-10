// ol producciones editor de audio (C++, Win32 nativo). Creado por Osvaldo Luis Ortiz Martinez.
// Fase 1: ventana, menus, lista de pistas y clips, voz por NVDA, abrir WAV, reproducir con waveOut.
#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <string>
#include "../core/core.h"
#include "../core/instalador.h"
#include "voz.h"
#include "deslizadores.h"
#include "actualizar_win.h"

using namespace ol;
enum { ID_PISTAS = 101, ID_CLIPS = 102, M_IMPORTAR = 201, M_REPRODUCIR, M_DETENER, M_SALIR, M_NUEVA_PISTA, M_AYUDA, M_UNDO, M_REDO, M_COPIAR, M_CORTAR, M_PEGAR, M_BORRAR, M_GUARDAR, M_ABRIR, M_DIVIDIR, M_CASCADA, M_TOMA, M_COMP, M_AJUSTES, M_NUEVO, M_GUARDAR_COMO, M_RENOMBRAR, M_BUS, M_HUECO, M_DUPISTA, M_CERRAR, M_DELPISTA, M_CONGELAR, M_DESCONGELAR, M_PLANTILLA_GUARDAR, M_PLANTILLA_NUEVA, M_INFORME, M_EMITIR, M_MOVER_CLIP, M_CLIP_MPROC, M_CLIP_EQ, M_CLIP_ECO, M_CLIP_REV, M_CLIP_GAN, M_CLIP_NORM, M_REPETIR, M_EMPUJE, M_CLIP_SILENCIOS, M_CLIP_BORDES, M_CLIP_PUERTA, M_PISTA_SILENCIOS, M_TEMPO, M_CLIP_PULSOS, M_CURSOR_PULSO, M_CLIP_DURACION, M_CLIP_RUIDO, M_CLIP_SEPARAR_VOCES, M_CLIP_QUITAR_VOZ, M_PISTA_RUIDO, M_CLIP_MARCADORES, M_CLIP_CRUZADO, M_CLIP_A_MARCADOR, M_MEZCLAR_TODO, M_TONO, M_TOMA_ARCHIVO, M_TOMA_DUPLICAR, M_TOMA_BORRAR, M_ACERCA, M_ARMAR, M_WIPE, M_WIPE_CARPETA, M_TOMA_ORIGINAL, M_REPETIR_EFECTO, M_PROGRAMA, M_ANALIZAR_CLIP, M_CLIP_MONO, M_TOMA_ELEGIR, M_EFECTOS_PISTA, M_NORMA, M_IGUALAR, M_BUCLE_INI, M_BUCLE_FIN, M_ANALIZAR_MEZCLA, M_COLCHON, M_CLIP_SAT, M_CLIP_CORO, M_CLIP_EXCITER , M_COMPARAR_PROGRAMA };

static HWND g_win, g_lp, g_lc;
static Editor g_ed;
static Proyecto& g_pr = g_ed.pr;
static std::string g_carpeta;
static int64_t g_ancla = 0; static bool g_snap = false;
static int64_t g_corte_ini = -1, g_bucle_ini = -1; static int g_ultima_grab_pista = -1, g_ultima_grab_clip = -1;
static std::function<void(Audio&)> g_ult_efecto; static std::wstring g_ult_efecto_nombre;
static Config g_cfg; static void config_guardar();
static int64_t g_cur = 0;      // cursor en muestras
static double g_paso = 1.0;   // segundos por flecha
static int64_t g_inicio_rep = 0; static int64_t g_aviso_ult = 0;
static HWAVEOUT g_wo; static WAVEHDR g_hdr; static std::vector<int16_t> g_buf; static bool g_toca;
static const wchar_t* NOMBRE = L"ol producciones editor de audio";

static std::wstring w(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0); std::wstring o(n ? n - 1 : 0, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &o[0], n); return o; }
static std::string u8(const std::wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr); std::string o(n ? n - 1 : 0, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, &o[0], n, nullptr, nullptr); return o; }

static std::wstring tiempo(double s) { wchar_t b[64]; swprintf(b, 64, L"%d minutos %.1f segundos", (int)(s / 60), s - 60 * (int)(s / 60)); return b; }

static std::wstring pos_txt(int64_t m) { return tiempo((double)m / g_pr.sr); }
static bool nombre_auto(const std::string& n) { if (n.size() < 7 || n.compare(0, 6, "Pista ") != 0) return false; for (size_t k = 6; k < n.size(); k++) if (n[k] < '0' || n[k] > '9') return false; return true; }
static void refrescar() {
    SendMessageW(g_lp, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < g_pr.pistas.size(); i++) {
        auto& p = g_pr.pistas[i]; wchar_t b[256];
        if (nombre_auto(p.nombre)) p.nombre = "Pista " + std::to_string(i + 1);   // como Reaper: sin nombre propio, el número de posición
        wcsncpy(b, w(etiqueta_pista((int)i + 1, p.nombre, p.clips.size()) + (p.es_carpeta ? ", carpeta" : "") + (p.armada ? ", armada para grabar" : "")).c_str(), 255); b[255] = 0;
        SendMessageW(g_lp, LB_ADDSTRING, 0, (LPARAM)b);
    }
    if (!g_pr.pistas.empty()) SendMessageW(g_lp, LB_SETCURSEL, 0, 0);
}
static Pista* pista_sel() { int i = (int)SendMessageW(g_lp, LB_GETCURSEL, 0, 0); return i >= 0 && i < (int)g_pr.pistas.size() ? &g_pr.pistas[i] : nullptr; }
static void refrescar_clips() {
    SendMessageW(g_lc, LB_RESETCONTENT, 0, 0);
    Pista* p = pista_sel(); if (!p) return;
    int pi_m = (int)SendMessageW(g_lp, LB_GETCURSEL, 0, 0);
    for (size_t k = 0; k < p->clips.size(); k++) { auto& c = p->clips[k]; wchar_t b[256];
        swprintf(b, 256, L"%ls%ls, empieza en %.1f segundos, dura %.1f segundos", g_ed.esta_marcado(pi_m, (int)k) ? L"marcado, " : L"", w(c.nombre).c_str(), (double)c.inicio / g_pr.sr, (double)c.largo / g_pr.sr);
        SendMessageW(g_lc, LB_ADDSTRING, 0, (LPARAM)b); }
    if (!p->clips.empty()) SendMessageW(g_lc, LB_SETCURSEL, 0, 0);
}

static bool g_en_bucle = false;
static void detener(bool avisar) {
    if (!g_wo) return;
    waveOutReset(g_wo); waveOutUnprepareHeader(g_wo, &g_hdr, sizeof g_hdr); waveOutClose(g_wo); g_wo = nullptr; g_toca = false;
    if (avisar) decir(L"Detenido.");
}

static void reproducir(int64_t fin_pedido = -1) {
    detener(false);
    Audio m = g_pr.mezcla();
    if (m.frames() == 0) { decir(L"No hay audio. Alt I para importar."); return; }
    size_t ini = (size_t)std::max<int64_t>(0, std::min<int64_t>(g_cur, (int64_t)m.frames() - 1)); size_t fin = m.frames();
    if (fin_pedido > (int64_t)ini) fin = (size_t)std::min<int64_t>(fin_pedido, (int64_t)m.frames());
    if (g_ed.bucle && g_ed.hay_seleccion()) { ini = (size_t)std::min<int64_t>(g_ed.sel_ini, (int64_t)m.frames() - 1); fin = (size_t)std::min<int64_t>(g_ed.sel_fin, (int64_t)m.frames()); if (fin <= ini) fin = m.frames(); }
    g_inicio_rep = (int64_t)ini; g_aviso_ult = 0;
    g_buf.resize((fin - ini) * 2);
    for (size_t i = 0; i < g_buf.size(); i++) { float v = m.d[ini * 2 + i]; v = v < -1.f ? -1.f : v > 1.f ? 1.f : v; g_buf[i] = (int16_t)(v * 32767.f); }
    WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = m.sr; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = m.sr * 4;
    if (waveOutOpen(&g_wo, WAVE_MAPPER, &f, (DWORD_PTR)g_win, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) { g_wo = nullptr; decir(L"No se pudo abrir la salida de audio."); return; }
    g_hdr = WAVEHDR{}; g_hdr.lpData = (LPSTR)g_buf.data(); g_hdr.dwBufferLength = (DWORD)(g_buf.size() * 2);
    waveOutPrepareHeader(g_wo, &g_hdr, sizeof g_hdr); waveOutWrite(g_wo, &g_hdr, sizeof g_hdr); g_toca = true;
    if (!g_en_bucle) decir(g_ed.bucle && g_ed.hay_seleccion() ? L"Reproduciendo la selección en bucle." : L"Reproduciendo.");
}

static void importar() {
    static wchar_t ruta[32768]; ruta[0] = 0;
    OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = L"Audio (WAV, MP3, FLAC, OGG)\0*.wav;*.mp3;*.flac;*.ogg\0Todos\0*.*\0\0"; o.lpstrFile = ruta; o.nMaxFile = 32768;
    o.lpstrTitle = L"Importar audio, cada archivo va en su pista nueva"; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    if (!GetOpenFileNameW(&o)) { decir(L"Importar cancelado."); return; }
    std::vector<std::wstring> rs; std::wstring dir = ruta; const wchar_t* p = ruta + dir.size() + 1;
    if (*p == 0) rs.push_back(dir); else while (*p) { std::wstring f = p; rs.push_back(dir + L"\\" + f); p += f.size() + 1; }
    decir(L"Procesando.");
    g_ed.guardar_estado(); int hechas = 0; std::wstring ultimo;
    for (auto& r : rs) {
        auto a = std::make_shared<Audio>(); std::string err;
        if (!leer_audio(u8(r), *a, err)) { decir(L"No se pudo abrir " + r.substr(r.find_last_of(L"\\/") + 1) + L": " + w(err)); continue; }
        if (g_pr.pistas.empty()) g_pr.sr = a->sr;
        if (a->sr != g_pr.sr) { *a = remuestrear(*a, g_pr.sr); }
        std::wstring nom = r; size_t k = nom.find_last_of(L"\\/"); nom = nom.substr(k == std::wstring::npos ? 0 : k + 1); k = nom.find_last_of(L'.'); if (k != std::wstring::npos) nom = nom.substr(0, k);
        Pista pi; pi.nombre = u8(nom); Clip c; c.fuente = a; c.largo = (int64_t)a->frames(); c.nombre = u8(nom); c.inicio = std::max<int64_t>(0, g_cur); pi.clips.push_back(c);
        g_pr.pistas.push_back(pi); hechas++; ultimo = nom;
    }
    if (!hechas) { g_ed.descartar_ultimo_paso(); return; }
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, g_pr.pistas.size() - 1, 0); refrescar_clips();
    decir(hechas == 1 ? L"Importado " + ultimo + L", pista " + std::to_wstring(g_pr.pistas.size()) + L"." : std::to_wstring(hechas) + L" archivos importados, cada uno en su pista.");
}

static void nueva_pista() {
    Pista p; p.nombre = "Pista " + std::to_string(g_pr.pistas.size() + 1);
    std::wstring n = w(p.nombre);
    if (!pedir_texto(g_win, L"Pista nueva", L"Nombre de la pista, Intro la crea, Escape cancela:", n)) { decir(L"Cancelado, no se creó la pista."); return; }
    if (!n.empty()) p.nombre = u8(n);
    g_ed.guardar_estado(); g_pr.pistas.push_back(p); refrescar(); SendMessageW(g_lp, LB_SETCURSEL, g_pr.pistas.size() - 1, 0); refrescar_clips();
    decir(L"Pista " + std::to_wstring(g_pr.pistas.size()) + L" creada, " + w(g_pr.pistas.back().nombre) + L".");
}

static int clip_sel() { return (int)SendMessageW(g_lc, LB_GETCURSEL, 0, 0); }
static int pista_i() { return (int)SendMessageW(g_lp, LB_GETCURSEL, 0, 0); }
static void tras_editar(const wchar_t* msg) { int i = pista_i(), c = clip_sel(); refrescar(); if (i >= 0) SendMessageW(g_lp, LB_SETCURSEL, std::min<int>(i, (int)g_pr.pistas.size() - 1), 0); refrescar_clips(); if (c >= 0 && SendMessageW(g_lc, LB_GETCOUNT, 0, 0) > 0) SendMessageW(g_lc, LB_SETCURSEL, std::min<int>(c, (int)SendMessageW(g_lc, LB_GETCOUNT, 0, 0) - 1), 0); decir(msg); }
static void cmd_undo() {
    g_ed.cursor = g_cur;
    if (!g_ed.undo()) { decir(L"No hay nada que deshacer."); return; }
    g_cur = std::max<int64_t>(0, std::min(g_ed.cursor, (int64_t)g_pr.largo()));
    tras_editar(g_ed.hay_seleccion() ? (L"Deshecho. Selección de " + pos_txt(g_ed.sel_ini) + L" a " + pos_txt(g_ed.sel_fin) + L".").c_str() : L"Deshecho.");
}
static void cmd_redo() {
    g_ed.cursor = g_cur;
    if (!g_ed.redo()) { decir(L"No hay nada que rehacer."); return; }
    g_cur = std::max<int64_t>(0, std::min(g_ed.cursor, (int64_t)g_pr.largo()));
    tras_editar(g_ed.hay_seleccion() ? (L"Rehecho. Selección de " + pos_txt(g_ed.sel_ini) + L" a " + pos_txt(g_ed.sel_fin) + L".").c_str() : L"Rehecho.");
}
static void cmd_copiar() { if (g_ed.hay_seleccion()) { decir(g_ed.seleccion_copiar(pista_i()) ? L"Selección copiada." : L"No hay audio en la selección de esta pista."); return; } if (g_ed.copiar_clip(pista_i(), clip_sel())) decir(L"Clip copiado."); else decir(L"No hay clip elegido."); }
static void cmd_cortar() { if (g_ed.hay_seleccion()) { tras_editar(g_ed.seleccion_quitar(pista_i(), true) ? L"Selección cortada." : L"No hay audio en la selección de esta pista."); return; } if (g_ed.cortar_clip(pista_i(), clip_sel())) tras_editar(L"Clip cortado."); else decir(L"No hay clip elegido."); }
static void cmd_borrar() { if (g_ed.hay_seleccion()) { tras_editar(g_ed.seleccion_quitar(pista_i(), false) ? L"Selección eliminada." : L"No hay audio en la selección de esta pista."); return; } if (g_ed.borrar_clip(pista_i(), clip_sel())) tras_editar(L"Clip eliminado."); else decir(L"No hay clip elegido."); }
static void cmd_pegar() { if (g_ed.pegar(pista_i(), g_cur)) tras_editar((L"Clip pegado en " + pos_txt(g_cur) + L".").c_str()); else decir(L"No hay nada copiado."); }
// El deshacer guarda un paso solo cuando la ventana cambia algo de verdad:
// abrir una ventana y cerrarla sin tocar nada no gasta pasos del deshacer.
struct GuardaPaso {
    bool hecho = false;
    void toca() { if (!hecho) { g_ed.guardar_estado(); hecho = true; } }
};
static void cmd_bus() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    // recorre: directamente a la mezcla, luego cada pista libre como bus (nunca una pista que ya envía)
    std::vector<int> cand;
    for (int k = 0; k < (int)g_pr.pistas.size(); k++) if (k != pi && g_pr.pistas[k].destino < 0) cand.push_back(k);
    int d = g_pr.pistas[pi].destino, pos = -1;
    for (size_t k = 0; k < cand.size(); k++) if (cand[k] == d) { pos = (int)k; break; }
    if (cand.empty() && d < 0) { decir(L"No hay otra pista libre para usar de bus."); return; }
    g_ed.guardar_estado();
    if (cand.empty() || pos == (int)cand.size() - 1) { g_pr.pistas[pi].destino = -1; decir(L"La pista " + w(g_pr.pistas[pi].nombre) + L" va directamente a la mezcla."); }
    else { g_pr.pistas[pi].destino = cand[pos + 1]; decir(L"La pista " + w(g_pr.pistas[pi].nombre) + L" envía a " + w(g_pr.pistas[cand[pos + 1]].nombre) + L". El bus la procesa con sus efectos y su volumen."); }
    if (cand.empty()) g_pr.pistas[pi].destino = -1;
}
static std::wstring fmt(const wchar_t* f, double v) { wchar_t b[96]; swprintf(b, 96, f, v); return b; }
static double g_hueco_s = 5;
static std::wstring fmt_s(double v) { wchar_t b[64]; swprintf(b, 64, L"%.2f segundos", v); return b; }
static void cmd_movimiento() {   // Control Alt G: paso de las flechas y largo del hueco, con deslizadores
    std::vector<Desl> d = {{L"Paso de las flechas del cursor", 0.05, 30, 0.05, g_paso, fmt_s}, {L"Largo del hueco que se abre", 0.5, 60, 0.5, g_hueco_s, fmt_s}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Movimiento del cursor y huecos", d, cs, [&](int i, double v) { if (i == 0) g_paso = v; else g_hueco_s = v; }, [](int, bool) {});
    decir(L"Paso de " + fmt_s(g_paso) + L", hueco de " + fmt_s(g_hueco_s) + L".");
}
static void cmd_hueco() {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    int mov = g_ed.insertar_hueco(pi, g_cur, (int64_t)(g_hueco_s * g_pr.sr));   // el largo se elige con Control Alt G, con deslizador
    if (mov) tras_editar((L"Hueco de " + fmt_s(g_hueco_s) + L" abierto. Control Z lo deshace.").c_str());
    else decir(L"No hay clips en el cursor ni después de él.");
}
static void cmd_dupista() {
    int pi = pista_i();
    if (pi >= 0 && g_ed.duplicar_pista(pi)) { tras_editar((L"Pista duplicada como " + w(g_pr.pistas[pi + 1].nombre) + L".").c_str()); SendMessageW(g_lp, LB_SETCURSEL, pi + 1, 0); }
    else decir(L"No hay pista elegida.");
}
static void cmd_cerrar() {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    int mov = g_ed.cerrar_huecos(pi);
    if (mov) tras_editar(L"Clips juntados, sin huecos. Control Z lo deshace.");
    else decir(L"No hay huecos que cerrar.");
}

// Compresor con sidechain (como ReaComp): deslizadores para todos los parametros. Control Alt D (reemplaza al auto duck).
static void cmd_compresor(int idx = 0) {   // idx 0 = primer compresor (sc); 1 y siguientes = compresores adicionales de la cadena
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    int total = 1 + (int)g_pr.pistas[pi].comps.size();
    if (idx < 0) idx = 0; if (idx >= total) idx = total - 1;
    GuardaPaso gp;
    auto comp = [&](int j) -> Comp& { return j == 0 ? g_pr.pistas[pi].sc : g_pr.pistas[pi].comps[j - 1]; };
    Comp& k = comp(idx);
    std::vector<Desl> d;
    for (size_t i = 0; i < comp_params().size(); i++) {
        auto& p = comp_params()[i];
        d.push_back({w(p.nombre), p.min, p.max, p.paso, comp_get(k, (int)i), [i](double v) { return w(comp_decir_valor((int)i, v)); }});
    }
    std::vector<Casilla> cs;
    std::wstring nom = L"Compresor " + std::to_wstring(idx + 1) + L" de " + std::to_wstring(total) + L", pista " + std::to_wstring(pi + 1) + L", " + w(g_pr.pistas[pi].nombre);
    cs.push_back({nom + L": encendido", k.on});
    cs.push_back({L"Detectar en la propia pista, sin sidechain", k.fuentes.empty()});
    for (size_t j = 0; j < g_pr.pistas.size(); j++) if ((int)j != pi) cs.push_back({L"Sidechain: la pista " + std::to_wstring(j + 1) + L", " + w(g_pr.pistas[j].nombre) + L", hace bajar a este compresor", std::find(k.fuentes.begin(), k.fuentes.end(), (int)j) != k.fuentes.end()});
    ventana_deslizadores(g_win, nom.c_str(), d, cs,
        [&, idx](int i, double v) { gp.toca(); comp_set(comp(idx), i, v); },
        [&, idx](int i, bool on) {
            gp.toca();
            Comp& q = comp(idx);
            if (i == 0) q.on = on;
            else if (i == 1) { if (on) q.fuentes.clear(); }
            else { int pistaj = 0, c = 2; for (size_t j = 0; j < g_pr.pistas.size(); j++) if ((int)j != pi) { if (c == i) pistaj = (int)j; c++; }
                   auto it = std::find(q.fuentes.begin(), q.fuentes.end(), pistaj); if (on && it == q.fuentes.end()) q.fuentes.push_back(pistaj); if (!on && it != q.fuentes.end()) q.fuentes.erase(it); }
        });
    Comp& q = comp(idx);
    decir(q.on ? (q.fuentes.empty() ? L"Compresor encendido, detecta en la propia pista." : L"Compresor encendido con sidechain.") : L"Compresor apagado. Control Z lo deshace.");
}

static std::wstring db_txt(double v) { wchar_t b[64]; swprintf(b, 64, L"%ls%.1f decibelios", v < 0 ? L"menos " : L"", std::fabs(v)); std::wstring s = b; for (auto& c : s) if (c == L'.') c = L','; return s; }
// Ajustes de la pista con deslizadores: volumen, panorama, ecualizador de 3 bandas y límite maestro. Control Alt E.
static void cmd_ajustes() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp;
    Pista& p0 = g_pr.pistas[pi];
    auto pan_txt = [](double v) -> std::wstring { if (std::fabs(v) < 0.5) return L"centro"; wchar_t b[48]; swprintf(b, 48, L"%.0f por ciento a la %ls", std::fabs(v), v < 0 ? L"izquierda" : L"derecha"); return b; };
    std::vector<Desl> d = {
        {L"Volumen de la pista", -60, 12, 0.5, p0.vol_db, db_txt},
        {L"Panorama", -100, 100, 1, p0.pan * 100, pan_txt},
        {L"Graves", -12, 12, 0.5, p0.eq[0], db_txt},
        {L"Medios", -12, 12, 0.5, p0.eq[1], db_txt},
        {L"Agudos", -12, 12, 0.5, p0.eq[2], db_txt},
        {L"Límite del maestro", -12, 0, 0.5, g_pr.limite_master, db_txt}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, (L"Ajustes de la pista " + w(p0.nombre)).c_str(), d, cs,
        [&](int i, double v) {
            gp.toca();
            Pista& p = g_pr.pistas[pi];
            switch (i) { case 0: p.vol_db = v; break; case 1: p.pan = v / 100.0; break; case 2: case 3: case 4: p.eq[i - 2] = v;
                p.eq_json = "[" + std::to_string(p.eq[0]) + "," + std::to_string(p.eq[1]) + "," + std::to_string(p.eq[2]) + "]"; break;
                case 5: g_pr.limite_master = v; break; }
        }, nullptr);
    decir(L"Ajustes guardados en la pista. Control Z los deshace.");
}
static void cmd_toma(int dir) {
    int pi = pista_i(), ci = clip_sel();
    if (g_ed.toma_ciclar(pi, ci, dir)) { auto& c = g_ed.pr.pistas[pi].clips[ci]; decir(L"Toma activa: " + w(c.toma_nombre) + L"."); }
    else decir(L"Este clip no tiene tomas alternativas.");
}
static void mover_cursor(int64_t nuevo, const wchar_t* pref = L"") {
    int64_t fin = (int64_t)g_pr.largo(); g_cur = std::max<int64_t>(0, std::min(nuevo, fin)); g_ed.cursor = g_cur;
    if (g_toca) { reproducir(); return; }
    decir(std::wstring(pref) + pos_txt(g_cur));
}
static void cmd_dividir() {
    if (g_ed.dividir(pista_i(), g_cur)) tras_editar((L"Clip dividido en " + pos_txt(g_cur) + L".").c_str());
    else decir(L"No hay clip en esa posición.");
}
static void cmd_gestor() {   // Alt Mayús R: gestor de marcadores y regiones, como Reaper
    int sel = 0; bool ir = false;
    auto lista = [&]() { std::vector<std::pair<int64_t, int>> o; for (size_t i = 0; i < g_ed.pr.marcadores.size(); i++) o.push_back({g_ed.pr.marcadores[i].first, (int)i});
        for (size_t i = 0; i < g_ed.pr.regiones.size(); i++) o.push_back({g_ed.pr.regiones[i].ini, 1000 + (int)i}); std::sort(o.begin(), o.end()); return o; };
    auto items = [&]() { std::vector<std::wstring> v; for (auto& e : lista()) {
        if (e.second < 1000) v.push_back(L"Marcador " + w(g_ed.pr.marcadores[e.second].second) + L" en " + pos_txt(e.first));
        else { auto& r = g_ed.pr.regiones[e.second - 1000]; v.push_back(L"Región " + w(r.nombre) + L", de " + pos_txt(r.ini) + L" a " + pos_txt(r.fin)); } }
        if (v.empty()) v.push_back(L"No hay marcadores ni regiones."); return v; };
    auto tecla = [&](int vk, bool, bool, int i) -> bool {
        auto l = lista(); if (i < 0 || i >= (int)l.size()) return false; int id = l[i].second;
        if (vk == VK_RETURN) { if (id < 1000) { g_cur = g_ed.pr.marcadores[id].first; g_ed.seleccionar(0, 0); } else { auto& r = g_ed.pr.regiones[id - 1000]; g_cur = r.ini; g_ed.seleccionar(r.ini, r.fin); } ir = true; PostMessageW(GetActiveWindow(), WM_APP, 0, 0); return true; }
        if (vk == VK_DELETE) { g_ed.guardar_estado(); if (id < 1000) g_ed.pr.marcadores.erase(g_ed.pr.marcadores.begin() + id); else g_ed.pr.regiones.erase(g_ed.pr.regiones.begin() + (id - 1000)); decir(L"Eliminado."); return true; }
        if (vk == 'B' && id >= 1000) { auto& r = g_ed.pr.regiones[id - 1000]; g_ed.seleccionar(r.ini, r.fin); g_ed.bucle = true; g_cur = r.ini; decir(L"Bucle encendido sobre la región " + w(r.nombre) + L"."); return true; }
        if (vk == 'P' && id >= 1000) { auto& r = g_ed.pr.regiones[id - 1000]; g_ed.seleccionar(r.ini, r.fin); g_ed.bucle = false; g_cur = r.ini; decir(L"Reproduciendo la región " + w(r.nombre) + L"."); return true; }
        if (vk == VK_F2) { std::wstring n = w(id < 1000 ? g_ed.pr.marcadores[id].second : g_ed.pr.regiones[id - 1000].nombre);
            if (pedir_texto(GetActiveWindow(), L"Renombrar", L"Nombre nuevo, Intro acepta, Escape cancela:", n)) { g_ed.guardar_estado(); (id < 1000 ? g_ed.pr.marcadores[id].second : g_ed.pr.regiones[id - 1000].nombre) = u8(n); decir(L"Renombrado."); } else decir(L"Cancelado."); return true; }
        return false; };
    ventana_lista(g_win, L"Marcadores y regiones", L"Marcadores y regiones. Flechas eligen, Intro va ahí, B pone el bucle en la región, P reproduce la región, F2 renombra, Suprimir elimina, Escape cierra.", items, tecla, sel);
    if (ir) decir(L"En " + pos_txt(g_cur) + (g_ed.hay_seleccion() ? L", región seleccionada." : L"."));
}
[[maybe_unused]] static std::wstring ruta_exe_dir() { wchar_t b[MAX_PATH * 2]; DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH * 2); std::wstring s(b, n); size_t k = s.find_last_of(L"\\/"); return k == std::wstring::npos ? L"" : s.substr(0, k + 1); }
static double g_ex_fmt = 0, g_ex_que = 0, g_ex_lufs = -31, g_ex_techo = -1;
static void cmd_exportar() {   // Control Alt R: renderizar a archivo, como Reaper
    if (g_pr.pistas.empty() || g_pr.largo() == 0) { decir(L"No hay audio que exportar."); return; }
    std::vector<Desl> d = {
        {L"Formato", 0, 5, 1, g_ex_fmt, [](double v) { static const wchar_t* t[] = {L"WAV de 16 bits", L"WAV de 24 bits", L"WAV de 32 bits decimales", L"MP3 a 128 kilobits", L"MP3 a 192 kilobits", L"MP3 a 320 kilobits"}; int n = (int)(v + 0.5); return std::wstring(t[n < 0 ? 0 : n > 5 ? 5 : n]); }},
        {L"Qué exportar", 0, 4, 1, g_ex_que, [](double v) { int n = (int)(v + 0.5);
            return std::wstring(n == 0 ? L"toda la mezcla" : n == 1 ? L"la selección de tiempo" : n == 2 ? L"cada región en su archivo"
                                       : n == 3 ? L"cada pista en su archivo" : L"solo la pista elegida"); }},
        {L"Sonoridad objetivo", -31, -6, 1, g_ex_lufs, [](double v) { return v <= -30.5 ? std::wstring(L"sin normalizar") : fmt(L"%.0f LUFS", v); }},
        {L"Techo del pico", -6, 0, 0.5, g_ex_techo, [](double v) { return fmt(L"%.1f decibelios", v); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Exportar audio", d, cs, [&](int i, double v) { if (i == 0) g_ex_fmt = v; else if (i == 1) g_ex_que = v; else if (i == 2) g_ex_lufs = v; else g_ex_techo = v; }, [](int, bool) {});
    int fm = (int)(g_ex_fmt + 0.5), bits = fm == 0 ? 16 : fm == 1 ? 24 : 32, kbps = fm == 3 ? 128 : fm == 4 ? 192 : 320, que = (int)(g_ex_que + 0.5); bool mp3 = fm >= 3; const char* ext = mp3 ? ".mp3" : ".wav";
    if (mp3 && !mp3_disponible() && !mp3_asegurar()) { decir(L"No se pudo preparar el codificador de MP3. Mientras tanto exporta en WAV."); return; }
    if (que == 1 && !g_ed.hay_seleccion()) { decir(L"No hay selección de tiempo. Hazla con Mayús y flechas."); return; }
    if (que == 4 && (pista_i() < 0 || pista_i() >= (int)g_pr.pistas.size())) { decir(L"No hay pista elegida."); return; }
    if (que == 2 && g_pr.regiones.empty()) { decir(L"No hay regiones. Crea una con Mayús R."); return; }
    wchar_t ruta[MAX_PATH]; wcscpy(ruta, mp3 ? L"mezcla.mp3" : L"mezcla.wav"); OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = mp3 ? L"MP3\0*.mp3\0\0" : L"WAV\0*.wav\0\0"; o.lpstrFile = ruta; o.nMaxFile = MAX_PATH; o.lpstrDefExt = mp3 ? L"mp3" : L"wav";
    o.lpstrTitle = que == 2 ? L"Exportar: elige carpeta y nombre base, cada región añade su nombre" : L"Exportar: elige carpeta y nombre"; o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&o)) { decir(L"Exportar cancelado."); return; }
    std::string base = u8(ruta); if (base.size() > 4 && (base.compare(base.size() - 4, 4, ".wav") == 0 || base.compare(base.size() - 4, 4, ".mp3") == 0)) base.resize(base.size() - 4);
    decir(L"Exportando, espera.");
    Audio mezcla = g_pr.mezcla(); std::vector<std::pair<std::string, Audio>> sal;
    if (que == 0) sal.push_back({base + ext, mezcla});
    else if (que == 1) sal.push_back({base + ext, audio_recortar(mezcla, g_ed.sel_ini, g_ed.sel_fin)});
    else if (que == 3 || que == 4) {
        std::vector<std::pair<std::string, Audio>> pistas;
        if (que == 4) {
            int pi = pista_i();
            if (!g_pr.pistas[pi].clips.empty()) pistas.push_back({g_pr.pistas[pi].nombre, g_pr.pista_audio(g_pr.pistas[pi], g_pr.largo(), nullptr)});
        } else pistas = renderizar_pistas(g_pr);
        if (pistas.empty()) { decir(L"No hay pistas con audio para exportar."); return; }
        for (auto& s : pistas) {
            std::string nom = s.first.empty() ? std::string("pista") : s.first;
            for (auto& ch : nom) if (strchr("\\/:*?\"<>|", ch)) ch = '_';
            sal.push_back({base + " " + nom + ext, s.second});
        }
    }
    else for (auto& r : g_pr.regiones) { std::string nom = r.nombre; for (auto& ch : nom) if (strchr("\\/:*?\"<>|", ch)) ch = '_'; sal.push_back({base + " " + nom + ext, audio_recortar(mezcla, r.ini, r.fin)}); }
    int hechos = 0; std::string err; double lu = 0, pico = 0;
    for (auto& s : sal) {
        if (g_ex_lufs > -30.5) normalizar_lufs(s.second, g_ex_lufs, g_ex_techo);
        else limitador(s.second, g_ex_techo);
        if (mp3 ? exportar_mp3(s.first, s.second, kbps, err) : exportar_wav(s.first, s.second, bits, err)) { hechos++; lu = sonoridad_lufs(s.second); for (float x : s.second.d) pico = std::max(pico, (double)std::fabs(x)); } else break;
    }
    if (hechos == (int)sal.size()) decir(std::to_wstring(hechos) + (hechos == 1 ? L" archivo exportado. " : L" archivos exportados. ") + fmt(L"Sonoridad %.1f LUFS, ", lu) + fmt(L"pico %.1f decibelios.", 20 * std::log10(std::max(pico, 1e-9))));
    else decir(L"Error al exportar: " + w(err) + (hechos ? L". Se exportaron " + std::to_wstring(hechos) + L" de " + std::to_wstring((int)sal.size()) + L" archivos." : L"."));
}
// ---- entrada de audio (Control Alt I): canal del micrófono con el que se graba ----
static int g_entrada_canales = 0;   // 0 estéreo, 1 solo izquierdo, 2 solo derecho, 3 mono sumado
static int g_entrada_disp = 0;      // micrófono elegido: 0 es el predeterminado de Windows
static bool g_monitor = false;      // escuchar el micrófono por los parlantes mientras se graba
static HWAVEOUT g_mon_wo = nullptr; static WAVEHDR g_mon_h[4]; static std::vector<int16_t> g_mon_b[4];
static void monitor_cerrar();
static void monitor_entrada_cerrar();
static bool monitor_entrada_abrir();
static bool monitor_poner(bool on);
static int pistas_en_monitor();
static void aplicar_monitor();
static void cmd_monitor();
static void monitor_abrir(int sr) {
    monitor_cerrar();
    WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = sr; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = sr * 4;
    if (waveOutOpen(&g_mon_wo, WAVE_MAPPER, &f, (DWORD_PTR)g_win, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) { g_mon_wo = nullptr; decir(L"No se pudo abrir la salida para el monitoreo."); return; }
    for (int i = 0; i < 4; i++) { g_mon_b[i].assign((size_t)sr / 2 * 2, 0); g_mon_h[i] = WAVEHDR{}; g_mon_h[i].lpData = (LPSTR)g_mon_b[i].data(); g_mon_h[i].dwBufferLength = (DWORD)(g_mon_b[i].size() * 2); waveOutPrepareHeader(g_mon_wo, &g_mon_h[i], sizeof(WAVEHDR)); g_mon_h[i].dwFlags |= WHDR_DONE; }
}
static void monitor_cerrar() {
    if (!g_mon_wo) return;
    waveOutReset(g_mon_wo);
    for (int i = 0; i < 4; i++) waveOutUnprepareHeader(g_mon_wo, &g_mon_h[i], sizeof(WAVEHDR));
    waveOutClose(g_mon_wo); g_mon_wo = nullptr;
}
static void monitor_escribir(const int16_t* p, size_t n) {   // si no hay un búfer libre se saltea, para no acumular retraso
    if (!g_mon_wo) return;
    for (int i = 0; i < 4; i++) if (g_mon_h[i].dwFlags & WHDR_DONE) {
        size_t m = std::min(n, g_mon_b[i].size() / 2); std::copy(p, p + m, g_mon_b[i].begin());
        g_mon_h[i].dwBufferLength = (DWORD)(m * 2); g_mon_h[i].dwFlags &= ~WHDR_DONE;
        if (waveOutWrite(g_mon_wo, &g_mon_h[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) g_mon_h[i].dwFlags |= WHDR_DONE;
        return;
    }
}
static std::vector<std::wstring> microfonos() {
    std::vector<std::wstring> v; v.push_back(L"el micrófono predeterminado de Windows");
    UINT n = waveInGetNumDevs();
    for (UINT i = 0; i < n; i++) { WAVEINCAPSW c{}; if (waveInGetDevCapsW(i, &c, sizeof c) == MMSYSERR_NOERROR) v.push_back(c.szPname); }
    return v;
}
static const wchar_t* canales_txt(int n) { static const wchar_t* t[] = {L"estéreo", L"solo el canal izquierdo", L"solo el canal derecho", L"mono sumado"}; return t[n < 0 ? 0 : n > 3 ? 3 : n]; }
// Control Alt M: medidores. Dice pico, RMS y sonoridad del maestro y de cada pista en la selección (o en 10 segundos desde el cursor).
static std::wstring nivel_txt(const Analisis& a) { wchar_t b[200]; swprintf(b, 200, L"pico %.1f, RMS %.1f decibelios, %.1f LUFS", a.pico_db, a.rms_db, a.lufs); std::wstring s = b; for (auto& c : s) if (c == L'.') c = L','; return s; }
static void cmd_niveles() {
    if (g_pr.pistas.empty()) { decir(L"No hay nada que medir."); return; }
    int64_t d = 0, h = 0;
    if (g_ed.hay_seleccion()) { d = g_ed.sel_ini; h = g_ed.sel_fin; } else { d = g_cur; h = std::min<int64_t>((int64_t)g_pr.largo(), g_cur + (int64_t)(10 * g_pr.sr)); }
    if (h <= d) { decir(L"No hay audio para medir en ese tramo."); return; }
    Niveles n = medidores(g_pr, d, h);
    std::wstring s = L"En " + tiempo((double)(h - d) / g_pr.sr) + L". Maestro: " + nivel_txt(n.maestro) + L". ";
    for (size_t k = 0; k < n.pistas.size(); k++) s += L"Pista " + std::to_wstring(k + 1) + L", " + w(g_pr.pistas[k].nombre) + L": " + nivel_txt(n.pistas[k]) + L". ";
    decir(s);
}
static void cmd_entrada() {
    std::vector<std::wstring> ms = microfonos();
    if (g_entrada_disp >= (int)ms.size()) g_entrada_disp = 0;
    std::vector<Desl> d = {{L"Micrófono", 0, (double)(ms.size() - 1), 1, (double)g_entrada_disp, [ms](double v) { int n = (int)(v + 0.5); return ms[n < 0 ? 0 : n >= (int)ms.size() ? (int)ms.size() - 1 : n]; }},
                           {L"Canal de entrada para grabar", 0, 3, 1, (double)g_entrada_canales, [](double v) { return std::wstring(canales_txt((int)(v + 0.5))); }}};
    int pi = pista_i();
    bool en_monitor = pi >= 0 && pi < (int)g_pr.pistas.size() && g_pr.pistas[pi].monitor;
    std::vector<Casilla> cs; cs.push_back({L"Monitor de la pista elegida: escuchar el micrófono por los parlantes, con auriculares para que no acople (igual que F8)", en_monitor});
    ventana_deslizadores(g_win, L"Entrada de audio", d, cs, [](int i, double v) { if (i == 0) g_entrada_disp = (int)(v + 0.5); else g_entrada_canales = (int)(v + 0.5); },
                         [](int, bool on) { bool ahora = pistas_en_monitor() > 0; if (on != ahora) cmd_monitor(); });
    std::vector<std::wstring> ms2 = microfonos();
    decir(L"Micrófono: " + ms2[g_entrada_disp < (int)ms2.size() ? g_entrada_disp : 0] + L". Canal: " + canales_txt(g_entrada_canales) + (pistas_en_monitor() ? L". Hay " + std::to_wstring(pistas_en_monitor()) + L" en monitor." : L". Ninguna pista en monitor."));
}
// ---- grabar (R o Control R): micrófono por defecto, 16 bits estéreo; al parar crea una pista con la toma en el cursor ----
static HWAVEIN g_wi; static WAVEHDR g_hr[4]; static std::vector<int16_t> g_hrbuf[4]; static std::vector<int16_t> g_rec; static bool g_grab = false; static int64_t g_rec_ini = 0; static int g_rec_sr = 44100;
static void grabar_parar() {
    if (!g_grab) return; g_grab = false;
    waveInStop(g_wi); waveInReset(g_wi); for (int i = 0; i < 4; i++) waveInUnprepareHeader(g_wi, &g_hr[i], sizeof(WAVEHDR)); waveInClose(g_wi); g_wi = nullptr;
    monitor_cerrar();
    if (g_rec.size() < 2) { decir(L"No se grabó nada."); if (g_monitor) monitor_entrada_abrir(); return; }
    auto a = std::make_shared<Audio>(); a->sr = g_rec_sr; a->d.resize(g_rec.size()); double pico = 0;
    for (size_t i = 0; i < g_rec.size(); i++) { a->d[i] = g_rec[i] / 32768.f; }
    if (g_entrada_canales == 1) { for (size_t i = 0; i + 1 < a->d.size(); i += 2) a->d[i + 1] = a->d[i]; }
    else if (g_entrada_canales == 2) { for (size_t i = 0; i + 1 < a->d.size(); i += 2) a->d[i] = a->d[i + 1]; }
    else if (g_entrada_canales == 3) { for (size_t i = 0; i + 1 < a->d.size(); i += 2) { float v = 0.5f * (a->d[i] + a->d[i + 1]); a->d[i] = a->d[i + 1] = v; } }
    for (size_t i = 0; i < a->d.size(); i++) pico = std::max(pico, (double)std::fabs(a->d[i]));
    g_rec.clear(); g_ed.guardar_estado();
    if (g_pr.pistas.empty()) g_pr.sr = g_rec_sr;
    int armada = -1;
    for (size_t i = 0; i < g_pr.pistas.size(); i++) if (g_pr.pistas[i].armada) { armada = (int)i; break; }
    Clip c; c.fuente = a; c.largo = (int64_t)a->frames(); c.inicio = g_rec_ini;
    int destino = armada;
    if (armada >= 0) {
        c.nombre = "Grabación " + std::to_string(g_pr.pistas[armada].clips.size() + 1);
        g_pr.pistas[armada].clips.push_back(c);
        auto& cs = g_pr.pistas[armada].clips;
        std::sort(cs.begin(), cs.end(), [](const Clip& x, const Clip& y) { return x.inicio < y.inicio; });
        for (size_t k = 0; k < cs.size(); k++) if (cs[k].inicio == g_rec_ini && cs[k].fuente == a) { g_ultima_grab_clip = (int)k; break; }
    } else {
        Pista np; np.nombre = "Grabación " + std::to_string(g_pr.pistas.size() + 1); c.nombre = np.nombre; np.clips.push_back(c);
        g_pr.pistas.push_back(np); destino = (int)g_pr.pistas.size() - 1; g_ultima_grab_clip = 0;
    }
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, destino, 0); refrescar_clips();
    g_ultima_grab_pista = destino;
    std::wstring donde = armada >= 0 ? L" en la pista armada, la " + std::to_wstring(destino + 1) + L"." : L" en una pista nueva.";
    decir(L"Grabación terminada, " + tiempo((double)a->frames() / a->sr) + fmt(L", pico %.1f decibelios.", 20 * std::log10(std::max(pico, 1e-9))) + donde);
    if (g_monitor) monitor_entrada_abrir();   // el monitoreo sigue como en Reaper, ahora escuchando sin grabar
}
static void grabar_empezar() {
    if (g_toca) detener(false);
    g_rec_sr = g_pr.pistas.empty() ? 44100 : g_pr.sr; g_rec_ini = g_cur; g_rec.clear();
    WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = g_rec_sr; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = g_rec_sr * 4;
    UINT disp = g_entrada_disp <= 0 ? WAVE_MAPPER : (UINT)(g_entrada_disp - 1);
    monitor_entrada_cerrar();   // el micrófono lo abre la grabación
    if (waveInOpen(&g_wi, disp, &f, (DWORD_PTR)g_win, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) { g_wi = nullptr; decir(L"No se pudo abrir el micrófono. Revisa que esté conectado y permitido en Windows."); return; }
    for (int i = 0; i < 4; i++) { g_hrbuf[i].assign(g_rec_sr / 2 * 2, 0); g_hr[i] = WAVEHDR{}; g_hr[i].lpData = (LPSTR)g_hrbuf[i].data(); g_hr[i].dwBufferLength = (DWORD)(g_hrbuf[i].size() * 2); waveInPrepareHeader(g_wi, &g_hr[i], sizeof(WAVEHDR)); waveInAddBuffer(g_wi, &g_hr[i], sizeof(WAVEHDR)); }
    if (g_monitor) monitor_abrir(g_rec_sr);
    g_grab = true; waveInStart(g_wi); decir(g_monitor ? L"Grabando, con monitoreo. R o espacio para parar." : L"Grabando. R o espacio para parar.");
}
static void grabar_datos(WAVEHDR* h) {
    if (!g_grab) return; size_t n = h->dwBytesRecorded / 2; int16_t* p = (int16_t*)h->lpData; g_rec.insert(g_rec.end(), p, p + n);
    {   // aviso de nivel: si hace dos segundos que graba muy bajo o saturado, lo dice una vez
        static DWORD ultimo = 0; static int aviso = 0; DWORD ahora = GetTickCount();
        if (ahora - ultimo > 2000) {
            ultimo = ahora; double pico = 0; for (size_t i = 0; i < n; i++) pico = std::max(pico, std::fabs((double)p[i]) / 32768.0);
            double db = 20 * std::log10(std::max(pico, 1e-9)); int nuevo = db < -45 ? 1 : db > -1 ? 2 : 0;
            if (nuevo != aviso) { aviso = nuevo; if (nuevo == 1) decir(L"Aviso: se está grabando muy bajo."); else if (nuevo == 2) decir(L"Aviso: la grabación está saturando."); else decir(L"Nivel de grabación normal."); }
        }
    }
    if (g_monitor && n) monitor_escribir(p, n);
    waveInAddBuffer(g_wi, h, sizeof(WAVEHDR));
}

// ---- F8: escuchar el micrófono por los parlantes, grabando o no, como el monitoreo de Reaper ----
static HWAVEIN g_mwi = nullptr; static WAVEHDR g_mh[4]; static std::vector<int16_t> g_mbuf[4];
static void monitor_entrada_cerrar() {
    if (!g_mwi) return;
    waveInStop(g_mwi); waveInReset(g_mwi);
    for (int i = 0; i < 4; i++) waveInUnprepareHeader(g_mwi, &g_mh[i], sizeof(WAVEHDR));
    waveInClose(g_mwi); g_mwi = nullptr;
}
static bool monitor_entrada_abrir() {   // abre el micrófono solo para escucharlo, sin grabar
    monitor_entrada_cerrar();
    int sr = g_pr.pistas.empty() ? 44100 : g_pr.sr;
    WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = sr; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = sr * 4;
    UINT disp = g_entrada_disp <= 0 ? WAVE_MAPPER : (UINT)(g_entrada_disp - 1);
    if (waveInOpen(&g_mwi, disp, &f, (DWORD_PTR)g_win, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) {
        g_mwi = nullptr; decir(L"No se pudo abrir el micrófono para monitorear. Revisa que esté conectado y que ningún otro programa lo esté usando."); return false;
    }
    for (int i = 0; i < 4; i++) {
        g_mbuf[i].assign((size_t)sr / 2 * 2, 0); g_mh[i] = WAVEHDR{}; g_mh[i].lpData = (LPSTR)g_mbuf[i].data(); g_mh[i].dwBufferLength = (DWORD)(g_mbuf[i].size() * 2);
        g_mh[i].dwUser = 1; waveInPrepareHeader(g_mwi, &g_mh[i], sizeof(WAVEHDR)); waveInAddBuffer(g_mwi, &g_mh[i], sizeof(WAVEHDR));
    }
    monitor_abrir(sr); waveInStart(g_mwi); return true;
}
static void monitor_datos(WAVEHDR* h) {   // llega audio del micrófono cuando solo se está monitoreando
    size_t n = h->dwBytesRecorded / 2; if (n && g_monitor) monitor_escribir((int16_t*)h->lpData, n);
    if (g_mwi) waveInAddBuffer(g_mwi, h, sizeof(WAVEHDR));
}
static bool monitor_poner(bool on) {   // abre o cierra el audio del monitoreo; el aviso por voz lo da el comando
    if (on) {
        if (g_grab) monitor_abrir(g_rec_sr);
        else if (!monitor_entrada_abrir()) { g_monitor = false; return false; }
        g_monitor = true;
    } else {
        g_monitor = false; monitor_entrada_cerrar(); monitor_cerrar();
    }
    return true;
}
static int pistas_en_monitor() { int n = 0; for (auto& q : g_pr.pistas) if (q.monitor && !q.es_carpeta) n++; return n; }
static void aplicar_monitor() {   // suena si alguna pista tiene el monitor encendido, como Reaper
    bool quiere = g_pr.hay_monitor();
    if (quiere && !g_monitor) monitor_poner(true);
    else if (!quiere && g_monitor) monitor_poner(false);
}
static void cmd_monitor() {   // F8: prende o apaga el monitor de la pista elegida
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    Pista& p = g_pr.pistas[pi];
    if (p.es_carpeta) { decir(L"Esa es una carpeta, no una pista con entrada."); return; }
    p.monitor = !p.monitor;
    aplicar_monitor(); bool sono = g_monitor;
    int n = pistas_en_monitor();
    std::wstring s = L"Monitor de la pista " + w(p.nombre) + (p.monitor ? L" encendido." : L" apagado.");
    if (p.monitor && !sono) s += L" No pude abrir la entrada de audio.";
    if (n == 0) s += L" Ninguna pista queda en monitor.";
    else if (n == 1) s += L" Hay 1 pista en monitor.";
    else s += L" Hay " + std::to_wstring(n) + L" pistas en monitor.";
    decir(s);
}
static void cmd_duracion() { decir(L"El proyecto dura " + tiempo((double)g_pr.largo() / g_pr.sr) + L"."); }
static void cmd_queda() { decir(L"Estás en " + pos_txt(g_cur) + L". Quedan " + tiempo((double)std::max<int64_t>(0, (int64_t)g_pr.largo() - g_cur) / g_pr.sr) + L"."); }
static void cmd_guardar() {
    if (g_pr.pistas.empty()) { decir(L"No hay nada que guardar."); return; }
    if (g_carpeta.empty()) {
        wchar_t ruta[MAX_PATH] = L"proyecto"; OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = L"Proyecto\0proyecto.json\0\0"; o.lpstrFile = ruta; o.nMaxFile = MAX_PATH;
        o.lpstrTitle = L"Guardar proyecto: elige la carpeta y el nombre"; o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameW(&o)) { decir(L"Guardar cancelado."); return; }
        g_carpeta = u8(ruta);
    }
    std::string err; if (guardar_proyecto(g_pr, g_carpeta, err)) { g_ed.modificado = false; g_ed.pasos_guardados = g_ed.pasos; decir(L"Proyecto guardado."); } else decir(L"Error: " + w(err));
}
static void cmd_abrir() {
    wchar_t ruta[MAX_PATH] = L""; OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = L"Proyecto\0proyecto.json\0\0"; o.lpstrFile = ruta; o.nMaxFile = MAX_PATH;
    o.lpstrTitle = L"Abrir proyecto (elige proyecto.json)"; o.Flags = OFN_FILEMUSTEXIST;
    if (!GetOpenFileNameW(&o)) { decir(L"Abrir cancelado."); return; }
    std::string d = u8(ruta); size_t k = d.find_last_of("\\/"); d = k == std::string::npos ? "." : d.substr(0, k);
    Proyecto p; std::string err; if (!abrir_proyecto(p, d, err)) { decir(L"Error: " + w(err)); return; }
    g_ed = Editor(); g_ed.pr = p; g_carpeta = d; refrescar(); refrescar_clips(); aplicar_monitor(); decir(L"Proyecto abierto, " + std::to_wstring(g_pr.pistas.size()) + L" pistas.");
}


static bool seguro_continuar() {
    if (!g_ed.modificado || g_pr.pistas.empty()) return true;
    return MessageBoxW(g_win, L"Hay cambios sin guardar. ¿Continuar?", L"Cambios sin guardar", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES;
}
static void cmd_nuevo() {
    if (!seguro_continuar()) return;
    detener(false); g_ed = Editor(); g_carpeta.clear(); g_cur = 0; refrescar(); refrescar_clips(); aplicar_monitor(); decir(L"Proyecto nuevo.");
}
static void cmd_guardar_como() { std::string v = g_carpeta; g_carpeta.clear(); std::string antes = v; cmd_guardar(); if (g_carpeta.empty()) g_carpeta = antes; }
static void cmd_renombrar() {
    int pi = pista_i(); if (pi < 0) { decir(L"No hay pista elegida."); return; }
    std::wstring n = w(g_pr.pistas[pi].nombre);
    if (!pedir_texto(g_win, L"Renombrar pista", L"Nombre de la pista:", n) || n.empty()) { decir(L"Cancelado."); return; }
    g_ed.guardar_estado(); g_pr.pistas[pi].nombre = u8(n); tras_editar((L"Pista renombrada a " + n + L".").c_str());
}

static void cmd_delay_pista(int pi) {
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp; EspacioPista& e = g_pr.pistas[pi].esp; Delay& d = e.delay;
    std::vector<Desl> v = {
        {L"Tiempo izquierdo", 1, 2000, 5, d.izq_ms, [](double x) { return fmt(L"%.0f milisegundos", x); }},
        {L"Tiempo derecho", 1, 2000, 5, d.der_ms, [](double x) { return fmt(L"%.0f milisegundos", x); }},
        {L"Realimentación", 0, 95, 1, d.realim * 100, [](double x) { return fmt(L"%.0f por ciento", x); }},
        {L"Filtro de agudos, pasa bajos", 500, 20000, 100, d.lp_hz, [](double x) { return fmt(L"%.0f hertzios", x); }},
        {L"Filtro de graves, pasa altos", 20, 2000, 10, d.hp_hz, [](double x) { return fmt(L"%.0f hertzios", x); }},
        {L"Mezcla del eco", 0, 100, 1, d.mezcla * 100, [](double x) { return fmt(L"%.0f por ciento", x); }},
        {L"Cola máxima", 0, 10, 0.5, d.cola_s, [](double x) { return fmt(L"%.1f segundos", x); }}};
    std::vector<Casilla> cs = {{L"Delay encendido", e.delay_on}, {L"Ping pong, rebota entre izquierda y derecha", d.pingpong}};
    ventana_deslizadores(g_win, L"Delay de la pista", v, cs,
        [&](int i, double x) { gp.toca(); Delay& q = g_pr.pistas[pi].esp.delay; if (i == 0) q.izq_ms = x; else if (i == 1) q.der_ms = x; else if (i == 2) q.realim = x / 100; else if (i == 3) q.lp_hz = x; else if (i == 4) q.hp_hz = x; else if (i == 5) q.mezcla = x / 100; else if (i == 6) q.cola_s = x; },
        [&](int i, bool on) { gp.toca(); if (i == 0) g_pr.pistas[pi].esp.delay_on = on; else g_pr.pistas[pi].esp.delay.pingpong = on; });
    tras_editar(L"Delay guardado. Control Z lo deshace.");
}
static void cmd_reverb_pista(int pi) {
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp; EspacioPista& e = g_pr.pistas[pi].esp; Reverb& r = e.rev;
    std::vector<Desl> v = {
        {L"Tamaño de la sala", 0, 100, 1, r.tamano * 100, [](double x) { return fmt(L"%.0f por ciento", x); }},
        {L"Duración de la cola, RT60", 0.2, 8, 0.1, r.rt60, [](double x) { return fmt(L"%.1f segundos", x); }},
        {L"Amortiguación de agudos", 0, 100, 1, r.amortig * 100, [](double x) { return fmt(L"%.0f por ciento", x); }},
        {L"Pre reverb", 0, 200, 1, r.pre_ms, [](double x) { return fmt(L"%.0f milisegundos", x); }},
        {L"Ancho estéreo", 0, 100, 1, r.ancho * 100, [](double x) { return fmt(L"%.0f por ciento", x); }},
        {L"Mezcla de la reverb", 0, 100, 1, r.mezcla * 100, [](double x) { return fmt(L"%.0f por ciento", x); }}};
    std::vector<Casilla> cs = {{L"Reverb encendida", e.rev_on}};
    ventana_deslizadores(g_win, L"Reverb de la pista", v, cs,
        [&](int i, double x) { gp.toca(); Reverb& q = g_pr.pistas[pi].esp.rev; if (i == 0) q.tamano = x / 100; else if (i == 1) q.rt60 = x; else if (i == 2) q.amortig = x / 100; else if (i == 3) q.pre_ms = x; else if (i == 4) q.ancho = x / 100; else if (i == 5) q.mezcla = x / 100; },
        [&](int, bool on) { gp.toca(); g_pr.pistas[pi].esp.rev_on = on; });
    tras_editar(L"Reverb guardada. Control Z la deshace.");
}
// F: cadena de efectos de la pista, como en Reaper. Lista con el estado de cada efecto.
// M-Proces de la pista con deslizadores: filtro, ecualizador, compresor y limitador, con preajustes que cargan los valores.
static std::wstring hz_txt(double v) { wchar_t b[64]; swprintf(b, 64, L"%d hercios", (int)(v + 0.5)); return b; }
static void cmd_mproces() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp;
    MProces& k = g_pr.pistas[pi].mp;
    std::vector<Desl> d;
    d.push_back({L"Preajuste de M-Proces", 0, (double)mp_presets().size(), 1, 0, [](double v) { int n = (int)(v + 0.5); return n <= 0 ? std::wstring(L"ninguno, usa los deslizadores") : w(mp_presets()[n - 1]); }});
    d.push_back({L"Filtro paso alto", 20, 300, 5, k.hp_hz, hz_txt});
    d.push_back({L"Graves", -12, 12, 0.5, k.graves, db_txt});
    d.push_back({L"Medios", -12, 12, 0.5, k.medios, db_txt});
    d.push_back({L"Agudos", -12, 12, 0.5, k.agudos, db_txt});
    d.push_back({L"Umbral del compresor", -60, 0, 0.5, k.umbral, db_txt});
    d.push_back({L"Razón del compresor", 1, 20, 0.5, k.razon, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%.1f a 1", v); return std::wstring(b); }});
    d.push_back({L"Ganancia de compensación", 0, 24, 0.5, k.makeup, db_txt});
    d.push_back({L"Tope del limitador", -12, 0, 0.5, k.techo, db_txt});
    std::vector<Casilla> cs; cs.push_back({L"M-Proces encendido en la pista " + w(g_pr.pistas[pi].nombre), k.on});
    ventana_deslizadores(g_win, L"M-Proces de la pista", d, cs,
        [&](int i, double v) {
            gp.toca();
            MProces& q = g_pr.pistas[pi].mp;
            if (i == 0) { int n = (int)(v + 0.5); if (n <= 0) return; bool on = q.on; q = mp_preset(mp_presets()[n - 1]); q.on = on;
                decir(L"Preajuste " + w(mp_presets()[n - 1]) + L" cargado en los deslizadores. Si cambias otro deslizador, cambia ese valor."); return; }
            switch (i) { case 1: q.hp_hz = v; break; case 2: q.graves = v; break; case 3: q.medios = v; break; case 4: q.agudos = v; break;
                         case 5: q.umbral = v; break; case 6: q.razon = v; break; case 7: q.makeup = v; break; case 8: q.techo = v; break; } },
        [&](int i, bool on) { gp.toca(); if (i == 0) g_pr.pistas[pi].mp.on = on; });
    decir(g_pr.pistas[pi].mp.on ? L"M-Proces encendido." : L"M-Proces apagado. Control Z lo deshace.");
}

// Multibanda de la pista con deslizadores: AGC, cuatro cruces, tope final y por banda compresor, expansor y limitador.
static void cmd_multibanda() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp;
    MB& b = g_pr.pistas[pi].mb;
    std::vector<double*> ptr; std::vector<Desl> d;
    auto db_sl = [](const std::wstring& nom, double min, double max, double paso, double v) { return Desl{nom, min, max, paso, v, [](double x) { return db_txt(x); }}; };
    d.push_back({L"Preajuste del multibanda", 0, (double)mb_presets().size(), 1, 0, [](double v) { int n = (int)(v + 0.5); return n <= 0 ? std::wstring(L"ninguno, usa los deslizadores") : w(mb_presets()[n - 1]); }});
    d.push_back(db_sl(L"AGC, nivel objetivo", -40, 0, 0.5, b.agc_objetivo)); ptr.push_back(&b.agc_objetivo);
    d.push_back(db_sl(L"AGC, cuánto puede subir", 0, 24, 0.5, b.agc_sube)); ptr.push_back(&b.agc_sube);
    d.push_back(db_sl(L"AGC, cuánto puede bajar", 0, 24, 0.5, b.agc_baja)); ptr.push_back(&b.agc_baja);
    d.push_back(db_sl(L"AGC, puerta de silencio", -90, -20, 1, b.agc_puerta)); ptr.push_back(&b.agc_puerta);
    const wchar_t* cruces[4] = {L"Cruce 1, entre graves y medios graves", L"Cruce 2, entre medios graves y medios", L"Cruce 3, entre medios y medios agudos", L"Cruce 4, entre medios agudos y agudos"};
    for (int i = 0; i < 4; i++) { d.push_back({cruces[i], 40, 14000, 10, b.cruce[i], hz_txt}); ptr.push_back(&b.cruce[i]); }
    d.push_back(db_sl(L"Tope final de la pista", -12, 0, 0.5, b.techo)); ptr.push_back(&b.techo);
    for (int k = 0; k < 5; k++) {
        std::wstring pre = L"Banda " + std::to_wstring(k + 1) + L", ";
        MBBanda& x = b.banda[k];
        d.push_back(db_sl(pre + L"umbral del compresor", -60, 0, 0.5, x.umbral)); ptr.push_back(&x.umbral);
        d.push_back({pre + L"razón", 1, 20, 0.5, x.razon, [](double v) { wchar_t t[64]; swprintf(t, 64, L"%.1f a 1", v); return std::wstring(t); }}); ptr.push_back(&x.razon);
        d.push_back({pre + L"ataque", 0.1, 200, 0.5, x.ataque, [](double v) { wchar_t t[64]; swprintf(t, 64, L"%.1f milisegundos", v); return std::wstring(t); }}); ptr.push_back(&x.ataque);
        d.push_back({pre + L"liberación", 5, 2000, 5, x.lib, [](double v) { wchar_t t[64]; swprintf(t, 64, L"%d milisegundos", (int)(v + 0.5)); return std::wstring(t); }}); ptr.push_back(&x.lib);
        d.push_back(db_sl(pre + L"compensación", 0, 24, 0.5, x.makeup)); ptr.push_back(&x.makeup);
        d.push_back(db_sl(pre + L"tope", -12, 0, 0.5, x.techo)); ptr.push_back(&x.techo);
        d.push_back(db_sl(pre + L"expansor, umbral", -90, -20, 1, x.exp_umbral)); ptr.push_back(&x.exp_umbral);
        d.push_back({pre + L"expansor, razón", 1, 6, 0.1, x.exp_razon, [](double v) { wchar_t t[64]; swprintf(t, 64, L"%.1f a 1", v); return std::wstring(t); }}); ptr.push_back(&x.exp_razon);
        d.push_back(db_sl(pre + L"nivel", -12, 12, 0.5, x.nivel)); ptr.push_back(&x.nivel);
    }
    std::vector<Casilla> cs;
    cs.push_back({L"Multibanda encendido en la pista " + w(g_pr.pistas[pi].nombre), g_pr.pistas[pi].mb_on});
    cs.push_back({L"AGC encendido", b.agc_on});
    cs.push_back({L"Tope final encendido", b.tope_on});
    for (int k = 0; k < 5; k++) { cs.push_back({L"Banda " + std::to_wstring(k + 1) + L" encendida", b.banda[k].on}); cs.push_back({L"Banda " + std::to_wstring(k + 1) + L" con limitador", b.banda[k].limitar}); }
    ventana_deslizadores(g_win, L"Multibanda de la pista", d, cs,
        [&, pi](int i, double v) {
            gp.toca();
            MB& q = g_pr.pistas[pi].mb;
            if (i == 0) { int n = (int)(v + 0.5); if (n <= 0) return; bool on = g_pr.pistas[pi].mb_on; q = mb_preset(mb_presets()[n - 1]); g_pr.pistas[pi].mb_on = on;
                decir(L"Preajuste " + w(mb_presets()[n - 1]) + L" cargado en los deslizadores. Si cambias otro deslizador, cambia ese valor."); return; }
            if (i - 1 < (int)ptr.size()) *ptr[i - 1] = v; },
        [&, pi](int i, bool on) {
            gp.toca();
            MB& q = g_pr.pistas[pi].mb;
            if (i == 0) { g_pr.pistas[pi].mb_on = on; return; }
            if (i == 1) { q.agc_on = on; return; }
            if (i == 2) { q.tope_on = on; return; }
            int k = (i - 3) / 2, cual = (i - 3) % 2; if (k < 0 || k > 4) return;
            if (cual == 0) q.banda[k].on = on; else q.banda[k].limitar = on; });
    decir(g_pr.pistas[pi].mb_on ? L"Multibanda encendido." : L"Multibanda apagado. Control Z lo deshace.");
}

// ReaVerb de la pista, con la estructura de ReaVerb de Reaper: módulos en cadena y un WAV cualquiera como impulso.
static const wchar_t* rv_tipo_txt(int t) { static const wchar_t* n[] = {L"Reverb", L"Eco", L"Archivo", L"Filtro", L"Normalizar", L"Invertir", L"Tiempo"}; return n[t < 0 ? 0 : t > 6 ? 6 : t]; }
static void rv_generales(int pi) {
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp;
    RvParams& p = g_pr.pistas[pi].rv;
    std::vector<Desl> d = {{L"Húmedo", -60, 12, 0.5, p.wet_db, [](double v) { return db_txt(v); }},
                           {L"Seco", -60, 12, 0.5, p.dry_db, [](double v) { return db_txt(v); }},
                           {L"Ancho estéreo", 0, 2, 0.05, p.ancho, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%.2f", v); return std::wstring(b); }},
                           {L"Panorama", -1, 1, 0.05, p.pan, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%.2f", v); return std::wstring(b); }},
                           {L"Pre-delay", 0, 200, 1, p.pre_reverb_ms, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%d milisegundos", (int)(v + 0.5)); return std::wstring(b); }}};
    std::vector<Casilla> cs; cs.push_back({L"ReaVerb encendido en esta pista", g_pr.pistas[pi].rv_on});
    ventana_deslizadores(g_win, L"ReaVerb, ajustes generales", d, cs,
        [&, pi](int i, double v) { gp.toca(); RvParams& q = g_pr.pistas[pi].rv; if (i == 0) q.wet_db = v; else if (i == 1) q.dry_db = v; else if (i == 2) q.ancho = v; else if (i == 3) q.pan = v; else q.pre_reverb_ms = v; },
        [&, pi](int i, bool on) { gp.toca(); if (i == 0) g_pr.pistas[pi].rv_on = on; });
    tras_editar(L"Ajustes generales de ReaVerb guardados. Control Z los deshace.");
}
static void rv_modulo(int pi, int mi) {
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) return;
    if (mi < 0 || mi >= (int)g_pr.pistas[pi].rv.modulos.size()) return;
    GuardaPaso gp;
    RvModulo& k = g_pr.pistas[pi].rv.modulos[mi];
    std::vector<Desl> d; std::vector<double*> ptr;
    d.push_back({L"Tipo de módulo", 0, 6, 1, (double)(int)k.tipo, [](double v) { return std::wstring(rv_tipo_txt((int)(v + 0.5))); }});
    auto ms = [](const std::wstring& n, double min, double max, double v) { return Desl{n, min, max, 1, v, [](double x) { wchar_t b[64]; swprintf(b, 64, L"%d milisegundos", (int)(x + 0.5)); return std::wstring(b); }}; };
    auto db = [](const std::wstring& n, double min, double max, double v) { return Desl{n, min, max, 0.5, v, [](double x) { return db_txt(x); }}; };
    auto uni = [](const std::wstring& n, double min, double max, double v) { return Desl{n, min, max, 0.05, v, [](double x) { wchar_t b[64]; swprintf(b, 64, L"%.2f", x); return std::wstring(b); }}; };
    auto hz = [](const std::wstring& n, double min, double max, double v) { return Desl{n, min, max, 10, v, [](double x) { wchar_t b[64]; swprintf(b, 64, L"%d hercios", (int)(x + 0.5)); return std::wstring(b); }}; };
    switch (k.tipo) {
    case RvTipo::Reverb:
        d.push_back(ms(L"Inicio", 0, 500, k.inicio_ms)); ptr.push_back(&k.inicio_ms);
        d.push_back(ms(L"Longitud", 50, 8000, k.largo_ms)); ptr.push_back(&k.largo_ms);
        d.push_back(db(L"Volumen", -60, 12, k.vol_db)); ptr.push_back(&k.vol_db);
        d.push_back(uni(L"Tamaño de la sala", 0, 1, k.tamano)); ptr.push_back(&k.tamano);
        d.push_back(uni(L"Amortiguación", 0, 1, k.amortig)); ptr.push_back(&k.amortig);
        d.push_back(uni(L"Ancho", 0, 2, k.ancho)); ptr.push_back(&k.ancho);
        d.push_back(uni(L"Panorama", -1, 1, k.pan)); ptr.push_back(&k.pan);
        break;
    case RvTipo::Eco:
        d.push_back(ms(L"Espaciado", 1, 2000, k.espacio_ms)); ptr.push_back(&k.espacio_ms);
        d.push_back(ms(L"Error, desviación del espaciado", 0, 200, k.error)); ptr.push_back(&k.error);
        d.push_back(ms(L"Distancia del error", 0, 5000, k.err_dist)); ptr.push_back(&k.err_dist);
        d.push_back(db(L"Volumen inicial", -60, 12, k.vol_ini_db)); ptr.push_back(&k.vol_ini_db);
        d.push_back(db(L"Volumen final", -60, 12, k.vol_fin_db)); ptr.push_back(&k.vol_fin_db);
        d.push_back(ms(L"Longitud", 50, 8000, k.largo_ms)); ptr.push_back(&k.largo_ms);
        break;
    case RvTipo::Filtro:
        d.push_back(hz(L"Filtro paso bajo, 0 es apagado", 0, 20000, k.lp_hz)); ptr.push_back(&k.lp_hz);
        d.push_back(hz(L"Filtro paso alto, 0 es apagado", 0, 20000, k.hp_hz)); ptr.push_back(&k.hp_hz);
        break;
    case RvTipo::Normalizar:
        d.push_back(db(L"Nivel al que normaliza", -60, 12, k.vol_db)); ptr.push_back(&k.vol_db);
        break;
    case RvTipo::Invertir:
        d.push_back(db(L"Volumen de la parte con reverb", -60, 12, k.wet_db)); ptr.push_back(&k.wet_db);
        d.push_back(db(L"Volumen de la parte seca", -60, 12, k.dry_db)); ptr.push_back(&k.dry_db);
        break;
    case RvTipo::Tiempo:
        d.push_back(uni(L"Estirar, 1 es igual", 0.25, 4, k.estirar)); ptr.push_back(&k.estirar);
        d.push_back(ms(L"Silencio antes", 0, 2000, k.pre_silencio_ms)); ptr.push_back(&k.pre_silencio_ms);
        d.push_back(db(L"Volumen", -60, 12, k.vol_db)); ptr.push_back(&k.vol_db);
        break;
    default:   // Archivo: el WAV cargado como impulso
        d.push_back(ms(L"Inicio dentro del archivo", 0, 5000, k.inicio_ms)); ptr.push_back(&k.inicio_ms);
        d.push_back(ms(L"Longitud usada", 50, 20000, k.largo_ms)); ptr.push_back(&k.largo_ms);
        d.push_back(db(L"Volumen", -60, 12, k.vol_db)); ptr.push_back(&k.vol_db);
        d.push_back(uni(L"Ancho", 0, 2, k.ancho)); ptr.push_back(&k.ancho);
        d.push_back(uni(L"Panorama", -1, 1, k.pan)); ptr.push_back(&k.pan);
        break;
    }
    std::vector<Casilla> cs;
    if (k.tipo == RvTipo::Archivo) { cs.push_back({L"Tomar solo un canal del archivo", k.mono}); cs.push_back({L"Normalizar el archivo", k.normalizar}); cs.push_back({L"Atenuar el archivo", k.atenuar}); }
    std::wstring tit = L"Módulo " + std::to_wstring(mi + 1) + L", " + rv_tipo_txt((int)k.tipo);
    ventana_deslizadores(g_win, tit.c_str(), d, cs,
        [&, pi, mi](int i, double v) {
            if (mi >= (int)g_pr.pistas[pi].rv.modulos.size()) return;
            gp.toca();
            RvModulo& q = g_pr.pistas[pi].rv.modulos[mi];
            if (i == 0) { RvTipo antes = q.tipo; q.tipo = (RvTipo)(int)(v + 0.5); if (q.tipo != antes) decir(L"Tipo cambiado a " + std::wstring(rv_tipo_txt((int)q.tipo)) + L". Cierra y vuelve a abrir para ver sus deslizadores."); return; }
            if (i - 1 < (int)ptr.size()) *ptr[i - 1] = v; },
        [&, pi, mi](int i, bool on) {
            if (mi >= (int)g_pr.pistas[pi].rv.modulos.size()) return;
            gp.toca();
            RvModulo& q = g_pr.pistas[pi].rv.modulos[mi];
            if (i == 0) q.mono = on; else if (i == 1) q.normalizar = on; else if (i == 2) q.atenuar = on; });
}
static void cmd_reaverb() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    int sel = 0;
    struct It { int tipo, idx; };   // 0 encendido, 1 generales, 2 módulo, 3 cargar WAV, 4 preajuste, 5 agregar módulo
    auto lista = [&]() {
        std::vector<It> v; v.push_back({0, 0}); v.push_back({1, 0});
        for (size_t i = 0; i < g_pr.pistas[pi].rv.modulos.size(); i++) v.push_back({2, (int)i});
        v.push_back({3, 0}); v.push_back({4, 0}); v.push_back({5, 0}); return v;
    };
    auto items = [&]() {
        Pista& p = g_pr.pistas[pi]; std::vector<It> L = lista(); std::vector<std::wstring> v;
        for (size_t i = 0; i < L.size(); i++) {
            const It& t = L[i]; std::wstring n = std::to_wstring(i + 1) + L": ";
            if (t.tipo == 0) v.push_back(n + (p.rv_on ? L"ReaVerb encendido" : L"ReaVerb apagado"));
            else if (t.tipo == 1) v.push_back(n + L"Ajustes generales, húmedo, seco, ancho, pan y pre-delay");
            else if (t.tipo == 2) v.push_back(n + L"Módulo " + std::to_wstring(t.idx + 1) + L", " + rv_tipo_txt((int)p.rv.modulos[t.idx].tipo));
            else if (t.tipo == 3) v.push_back(n + (p.rv_ir_ruta.empty() ? std::wstring(L"Cargar un WAV como impulso") : L"Impulso cargado: " + w(p.rv_ir_ruta) + L", Intro para cambiarlo"));
            else if (t.tipo == 4) v.push_back(n + L"Cargar un preajuste de ReaVerb");
            else v.push_back(n + L"Agregar un módulo");
        }
        return v;
    };
    auto tecla = [&](int vk, bool ctrl, bool alt, int i) -> bool {
        Pista& p = g_pr.pistas[pi]; std::vector<It> L = lista();
        if (i < 0 || i >= (int)L.size()) return false;
        It t = L[i];
        if (ctrl && vk == 'B' && t.tipo == 0) { g_ed.guardar_estado(); p.rv_on = !p.rv_on; decir(p.rv_on ? L"ReaVerb encendido." : L"ReaVerb apagado."); return true; }
        if (vk == VK_DELETE && t.tipo == 2) { g_ed.guardar_estado(); p.rv.modulos.erase(p.rv.modulos.begin() + t.idx); decir(L"Módulo quitado. Quedan " + std::to_wstring(p.rv.modulos.size()) + L"."); return true; }
        if (vk == VK_INSERT) { g_ed.guardar_estado(); RvModulo r; r.tipo = RvTipo::Reverb; p.rv.modulos.push_back(r); decir(L"Módulo agregado. Ahora hay " + std::to_wstring(p.rv.modulos.size()) + L"."); return true; }
        if (vk != VK_RETURN && !(alt && vk == 'P')) return false;
        if (t.tipo == 0) { g_ed.guardar_estado(); p.rv_on = !p.rv_on; decir(p.rv_on ? L"ReaVerb encendido." : L"ReaVerb apagado."); }
        else if (t.tipo == 1) rv_generales(pi);
        else if (t.tipo == 2) rv_modulo(pi, t.idx);
        else if (t.tipo == 3) {
            static wchar_t ruta[32768]; ruta[0] = 0;
            OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = L"Impulso (WAV)\0*.wav\0Todos\0*.*\0\0"; o.lpstrFile = ruta; o.nMaxFile = 32768;
            o.lpstrTitle = L"Elegir el WAV que se usa como impulso"; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (!GetOpenFileNameW(&o)) { decir(L"Cancelado."); return true; }
            auto ir = std::make_shared<Audio>(); std::string er;
            if (!leer_audio(u8(std::wstring(ruta)), *ir, er)) { decir(L"No se pudo abrir el WAV: " + w(er)); return true; }
            g_ed.guardar_estado(); p.rv_ir = ir; p.rv_ir_ruta = u8(std::wstring(ruta)); p.rv_on = true;
            bool hay = false; for (auto& m : p.rv.modulos) if (m.tipo == RvTipo::Archivo) hay = true;
            if (!hay) { RvModulo r; r.tipo = RvTipo::Archivo; r.largo_ms = 5000; p.rv.modulos.push_back(r); }
            decir(L"Impulso cargado: " + std::wstring(ruta) + L". ReaVerb encendido.");
        } else if (t.tipo == 4) {
            std::vector<Desl> d; d.push_back({L"Preajuste", 0, (double)rv_presets().size(), 1, 0, [](double v) { int n = (int)(v + 0.5); return n <= 0 ? std::wstring(L"ninguno") : w(rv_presets()[n - 1]); }});
            std::vector<Casilla> cs;
            ventana_deslizadores(g_win, L"Preajustes de ReaVerb", d, cs,
                [&, pi](int, double v) { int n = (int)(v + 0.5); if (n <= 0) return; g_ed.guardar_estado(); bool on = g_pr.pistas[pi].rv_on; g_pr.pistas[pi].rv = rv_preset(rv_presets()[n - 1]); g_pr.pistas[pi].rv_on = on; decir(L"Preajuste " + w(rv_presets()[n - 1]) + L" cargado."); }, nullptr);
        } else { g_ed.guardar_estado(); RvModulo r; r.tipo = RvTipo::Reverb; p.rv.modulos.push_back(r); decir(L"Módulo agregado. Ahora hay " + std::to_wstring(p.rv.modulos.size()) + L"."); }
        return true;
    };
    ventana_lista(g_win, L"ReaVerb de la pista", L"ReaVerb. Flechas eligen, Intro abre, Control B enciende o apaga, Insert agrega un módulo y Suprimir lo quita. Escape cierra.", items, tecla, sel);
    refrescar_clips();
    decir(L"ReaVerb cerrado.");
}

// Control Alt V: preajustes de cadena de voz. Se aplican a la pista elegida.
static void cmd_presets_voz() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    int sel = 0;
    auto items = [&]() { std::vector<std::wstring> v; for (size_t i = 0; i < presets_voz().size(); i++) v.push_back(std::to_wstring(i + 1) + L": " + w(presets_voz()[i])); return v; };
    auto tecla = [&](int vk, bool, bool alt, int i) -> bool {
        if (vk != VK_RETURN && !(alt && vk == 'P')) return false;
        if (i < 0 || i >= (int)presets_voz().size()) return false;
        g_ed.guardar_estado(); aplicar_preset_voz(g_pr.pistas[pi], i);
        decir(L"Preajuste " + w(presets_voz()[i]) + L" aplicado a la pista " + w(g_pr.pistas[pi].nombre) + L". Control Z lo deshace.");
        return true;
    };
    ventana_lista(g_win, L"Preajustes de voz", L"Preajustes de cadena de voz. Flechas eligen, Intro aplica a la pista elegida. Escape cierra.", items, tecla, sel);
    refrescar_clips();
}
// Control M: mezclador. Una línea por pista con volumen, panorama, mute, solo, canales y salida, y la mezcla principal.
static void cmd_mezclador() {
    int sel = 0;
    auto items = [&]() {
        std::vector<std::wstring> v;
        for (size_t k = 0; k < g_pr.pistas.size(); k++) {
            const Pista& p = g_pr.pistas[k];
            wchar_t b[400];
            swprintf(b, 400, L"Pista %d, %ls: volumen %+.1f decibelios, panorama %.2f, %ls, %ls, canales %ls, sale por %ls",
                     (int)k + 1, w(p.nombre).c_str(), p.vol_db, p.pan, p.mute ? L"en mute" : L"sin mute", p.solo ? L"en solo" : L"sin solo",
                     canales_txt(p.canales), p.destino >= 0 ? (L"la pista " + std::to_wstring(p.destino + 1)).c_str() : L"la mezcla");
            v.push_back(b);
        }
        wchar_t b[200]; swprintf(b, 200, L"Mezcla principal: límite maestro %ls", g_pr.limite_master <= -60 ? L"apagado" : db_txt(g_pr.limite_master).c_str());
        v.push_back(b);
        return v;
    };
    GuardaPaso gp;   // toda la sesion del mezclador es un solo paso de deshacer, como una sola mano en Reaper
    auto tecla = [&](int vk, bool ctrl, bool alt, int i) -> bool {
        bool maestro = i >= (int)g_pr.pistas.size();
        if (vk == VK_RETURN || (alt && vk == 'P')) { if (maestro) cmd_ajustes(); else { SendMessageW(g_lp, LB_SETCURSEL, i, 0); cmd_ajustes(); } return true; }
        if (maestro) return false;
        Pista& p = g_pr.pistas[i];
        if (vk == 'M' && !ctrl && !alt) { gp.toca(); p.mute = !p.mute; decir(L"Pista " + w(p.nombre) + (p.mute ? L" en mute." : L" sin mute.")); return true; }
        if (vk == 'S' && !ctrl && !alt) { gp.toca(); p.solo = !p.solo; decir(L"Pista " + w(p.nombre) + (p.solo ? L" en solo." : L" sin solo.")); return true; }
        if (vk == VK_UP || vk == VK_DOWN) {   // sube o baja el volumen de a un decibelio sin abrir la ventana
            gp.toca(); p.vol_db = std::max(-60.0, std::min(12.0, p.vol_db + (vk == VK_UP ? 1.0 : -1.0)));
            decir(L"Pista " + w(p.nombre) + L", volumen " + db_txt(p.vol_db) + L"."); return true;
        }
        return false;
    };
    ventana_lista(g_win, L"Mezclador", L"Mezclador. Flechas recorren las pistas, flecha arriba y abajo cambian el volumen, M pone o quita el mute, S el solo, Intro abre los ajustes de la pista. Escape cierra.", items, tecla, sel);
    refrescar();
    decir(L"Mezclador cerrado.");
}

// F12: lista de todos los comandos con su tecla. Intro ejecuta el comando elegido.
static void cmd_cadena(); static void cmd_ruteo(); static void ayuda(); // ---- hito 8 y 9: borrar pista, congelar, plantillas, informe de frecuencias y listo para emitir ----
static std::string carpeta_datos();
static void cmd_del_pista() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    std::wstring nombre = w(g_pr.pistas[pi].nombre);
    if (!g_ed.borrar_pista(pi)) { decir(L"No pude borrar la pista."); return; }
    refrescar(); aplicar_monitor();
    decir(L"Pista " + nombre + L" eliminada. Quedan " + std::to_wstring((int)g_pr.pistas.size()) + L". Control Z la devuelve.");
}
static void cmd_congelar(bool congelar) {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    bool ok = congelar ? g_ed.congelar_pista(pi) : g_ed.descongelar_pista(pi);
    refrescar();
    if (!ok) decir(congelar ? L"No se puede congelar: la pista ya está congelada o no tiene audio." : L"Esa pista no está congelada.");
    else decir(congelar ? L"Pista congelada: los efectos quedan fijos en el audio. El volumen y el panorama siguen vivos." : L"Pista descongelada: volvieron los clips y los efectos.");
}
static std::string ruta_plantillas() { return carpeta_datos() + "\\plantillas.json"; }
static void cmd_plantilla_guardar() {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    std::wstring nombre = w(g_pr.pistas[pi].nombre);
    if (!pedir_texto(g_win, L"Guardar la pista como plantilla", L"Nombre de la plantilla, Intro acepta, Escape cancela:", nombre)) { decir(L"Cancelado, no se guardó la plantilla."); return; }
    std::string error;
    if (guardar_plantilla(g_pr.pistas[pi], u8(nombre), ruta_plantillas(), error)) decir(L"Plantilla " + nombre + L" guardada.");
    else decir(L"No pude guardar la plantilla. " + w(error));
}
static void cmd_plantilla_nueva() {
    std::map<std::string, Pista> pl;
    cargar_plantillas(ruta_plantillas(), pl);
    if (pl.empty()) { decir(L"Todavía no hay plantillas guardadas. Elegí una pista y guardala como plantilla."); return; }
    int sel = 0;
    auto items = [&]() { std::vector<std::wstring> v; for (auto& p : pl) v.push_back(w(p.first)); return v; };
    auto tecla = [&](int vk, bool, bool, int i) -> bool {
        if (vk != VK_RETURN) return false;
        auto it = pl.begin(); std::advance(it, i);
        g_ed.guardar_estado();
        Pista p = it->second; p.clips.clear(); p.congelada.reset();
        g_pr.pistas.push_back(p); refrescar();
        decir(L"Pista nueva desde la plantilla " + w(it->first) + L". Tiene los ajustes; ahora importá el audio con Alt I.");
        return true;
    };
    ventana_lista(g_win, L"Nueva pista desde una plantilla", L"Plantillas guardadas. Flechas eligen, Intro crea la pista. Escape cierra.", items, tecla, sel);
    refrescar();
}
static void cmd_informe_frec() {
    Audio a; std::wstring de;
    int pi = pista_i(), ci = clip_sel();
    if (pi >= 0 && ci >= 0 && ci < (int)g_pr.pistas[pi].clips.size()) { a = g_pr.pistas[pi].clips[ci].audio(); de = L"del clip elegido"; }
    else if (g_pr.largo() > 0) { a = g_pr.mezcla(); de = L"de la mezcla"; }
    else { decir(L"No hay audio para analizar."); return; }
    InformeFrec inf = informe_frecuencias(a);
    std::vector<std::wstring> items;
    for (auto& b : inf.bandas) items.push_back(w(b.first) + L": " + db_txt(b.second) + L" respecto a la banda más fuerte");
    if (!inf.fuerte.empty()) items.push_back(L"Banda más fuerte: " + w(inf.fuerte));
    if (inf.picos.size() >= 1) { std::wstring s = L"Picos: "; for (size_t i = 0; i < inf.picos.size(); i++) { wchar_t b[40]; swprintf(b, 40, L"%.0f", inf.picos[i]); s += std::wstring(b) + L" hercios"; if (i + 1 < inf.picos.size()) s += L", "; } items.push_back(s); }
    items.push_back(inf.zumbido_f0 > 0 ? L"Zumbido eléctrico en la frecuencia de " + std::to_wstring((int)inf.zumbido_f0) + L" hercios" : L"Sin zumbido eléctrico");
    std::wstring resumen = L"Informe de frecuencias " + de + L". " + (inf.fuerte.empty() ? L"" : L"Lo más fuerte es " + w(inf.fuerte) + L". ") +
        (inf.zumbido_f0 > 0 ? L"Hay zumbido eléctrico en " + std::to_wstring((int)inf.zumbido_f0) + L" hercios." : L"No hay zumbido eléctrico.");
    decir(resumen);
    int sel = 0;
    std::wstring aviso = resumen + L" Flechas para leer la lista. Escape cierra.";
    ventana_lista(g_win, L"Informe de frecuencias", aviso.c_str(), [&]() { return items; }, [](int, bool, bool, int) { return false; }, sel);
}
static void cmd_emitir() {
    if (g_pr.largo() == 0) { decir(L"No hay audio para revisar."); return; }
    const Norma* ns = normas();
    int sel = 0;
    auto items = [&]() { std::vector<std::wstring> v; for (int i = 0; i < 3; i++) v.push_back(w(ns[i].nombre) + L", sonoridad " + std::to_wstring((int)ns[i].lufs) + L" LUFS y techo " + db_txt(ns[i].techo_db)); return v; };
    auto tecla = [&](int vk, bool, bool, int i) -> bool {
        if (vk != VK_RETURN) return false;
        decir(L"Revisando la mezcla.");
        Audio m = g_pr.mezcla();
        Veredicto vd = listo_emitir(m, ns[i]);
        if (vd.problemas.empty()) { decir(L"Listo para emitir con la norma " + w(ns[i].nombre) + L". No encontré nada para corregir."); return true; }
        std::vector<std::wstring> p; for (auto& s : vd.problemas) p.push_back(w(s));
        std::wstring aviso = L"Con la norma " + w(ns[i].nombre) + L" hay " + std::to_wstring((int)p.size()) + L" cosas para corregir. Flechas para leerlas.";
        decir(aviso);
        int s2 = 0;
        ventana_lista(g_win, L"Listo para emitir", aviso.c_str(), [&]() { return p; }, [](int, bool, bool, int) { return false; }, s2);
        return true;
    };
    ventana_lista(g_win, L"¿Listo para emitir? Elegí la norma", L"Normas de emisión. Flechas eligen, Intro revisa la mezcla. Escape cierra.", items, tecla, sel);
}
// ---- hito 9: efectos sobre el clip solo, repetir y empujar ----
static void cmd_clip_mproces() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    auto& pr = mp_presets(); int sel = 0;
    auto items = [&]() { std::vector<std::wstring> v; for (auto& s : pr) v.push_back(w(s)); return v; };
    auto tecla = [&](int vk, bool, bool, int i) -> bool {
        if (vk != VK_RETURN) return false;
        std::string nombre = pr[i];
        if (g_ed.clip_transformar(pi, ci, [&](Audio& a) { MProces mp = mp_preset(nombre); mp.on = true; mproces_aplicar(a, mp); })) tras_editar(L"M-Proces aplicado al clip.");
        else decir(L"No pude aplicarlo al clip.");
        return true;
    };
    ventana_lista(g_win, L"M-Proces sobre el clip", L"Preajustes de M-Proces. Flechas eligen, Intro aplica al clip elegido. Escape cierra.", items, tecla, sel);
}
static void cmd_clip_eq() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double g = 0, me = 0, ag = 0;
    std::vector<Desl> d = {
        {L"Graves", -18, 18, 0.5, g, [](double v) { return db_txt(v); }},
        {L"Medios", -18, 18, 0.5, me, [](double v) { return db_txt(v); }},
        {L"Agudos", -18, 18, 0.5, ag, [](double v) { return db_txt(v); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Ecualizador sobre el clip", d, cs,
        [&](int i, double v) { if (i == 0) g = v; else if (i == 1) me = v; else ag = v; }, nullptr);
    if (g == 0 && me == 0 && ag == 0) { decir(L"Sin cambios."); return; }
    if (g_ed.clip_transformar(pi, ci, [&](Audio& a) { ecualizar(a, g, me, ag); })) tras_editar(L"Ecualizador aplicado al clip.");
    else decir(L"No pude aplicarlo al clip.");
}
static void cmd_clip_eco() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    Delay dl;
    std::vector<Desl> d = {
        {L"Tiempo del eco", 20, 1500, 10, dl.izq_ms, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }},
        {L"Repeticiones", 0, 90, 5, dl.realim * 100, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" por ciento"; }},
        {L"Mezcla", 0, 100, 5, dl.mezcla * 100, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" por ciento"; }},
        {L"Cola", 0.2, 5, 0.1, dl.cola_s, [](double v) { return std::to_wstring((int)(v * 10 + 0.5) / 10) + L" segundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Eco sobre el clip", d, cs, [&](int i, double v) {
        if (i == 0) { dl.izq_ms = dl.der_ms = v; } else if (i == 1) dl.realim = v / 100; else if (i == 2) dl.mezcla = v / 100; else dl.cola_s = v; }, nullptr);
    if (g_ed.clip_transformar(pi, ci, [&](Audio& a) { delay_aplicar(a, dl); })) tras_editar(L"Eco aplicado al clip.");
    else decir(L"No pude aplicarlo al clip.");
}
static void cmd_clip_reverb() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    Reverb rv;
    std::vector<Desl> d = {
        {L"Tamaño de la sala", 0, 1, 0.05, rv.tamano, [](double v) { return std::to_wstring((int)(v * 100 + 0.5)) + L" por ciento"; }},
        {L"Duración de la reverb", 0.2, 5, 0.1, rv.rt60, [](double v) { return std::to_wstring((int)(v * 10 + 0.5) / 10) + L" segundos"; }},
        {L"Mezcla", 0, 100, 5, rv.mezcla * 100, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" por ciento"; }},
        {L"Amortiguación", 0, 1, 0.05, rv.amortig, [](double v) { return std::to_wstring((int)(v * 100 + 0.5)) + L" por ciento"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Reverberación sobre el clip", d, cs, [&](int i, double v) {
        if (i == 0) rv.tamano = v; else if (i == 1) rv.rt60 = v; else if (i == 2) rv.mezcla = v / 100; else rv.amortig = v; }, nullptr);
    if (g_ed.clip_transformar(pi, ci, [&](Audio& a) { reverb_aplicar(a, rv); })) tras_editar(L"Reverberación aplicada al clip.");
    else decir(L"No pude aplicarlo al clip.");
}
static void cmd_clip_ganancia() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double g = g_pr.pistas[pi].clips[ci].gan_db;
    std::vector<Desl> d = {{L"Ganancia del clip", -30, 12, 0.5, g, [](double v) { return db_txt(v); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Ganancia del clip", d, cs, [&](int, double v) { g = v; }, nullptr);
    if (g_ed.clip_ganancia(pi, ci, g)) tras_editar(L"Ganancia del clip cambiada.");
    else decir(L"No hay clip elegido.");
}
static void cmd_clip_normalizar() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double objetivo = -16, techo = -1;
    std::vector<Desl> d = {
        {L"Sonoridad objetivo", -31, -6, 1, objetivo, [](double v) { return v <= -30.5 ? std::wstring(L"sin normalizar") : std::to_wstring((int)(v + 0.5)) + L" LUFS"; }},
        {L"Techo del pico", -6, 0, 0.5, techo, [](double v) { return db_txt(v); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Normalizar el clip", d, cs, [&](int i, double v) { if (i == 0) objetivo = v; else techo = v; }, nullptr);
    if (objetivo <= -30.5) { decir(L"Sin cambios."); return; }
    if (g_ed.clip_normalizar(pi, ci, objetivo, techo)) { std::wstring m2 = L"Clip normalizado a " + std::to_wstring((int)(objetivo + 0.5)) + L" LUFS."; tras_editar(m2.c_str()); }
    else decir(L"No pude normalizar el clip.");
}
static void cmd_repetir_clip() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double veces = 1;
    std::vector<Desl> d = {{L"Cuántas copias", 1, 20, 1, veces, [](double v) { int n = (int)(v + 0.5); return std::to_wstring(n) + (n == 1 ? L" copia" : L" copias"); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Repetir el clip", d, cs, [&](int, double v) { veces = v; }, nullptr);
    int n = g_ed.repetir_clip(pi, ci, (int)(veces + 0.5));
    if (n > 0) { std::wstring m2 = L"Clip repetido " + std::to_wstring(n) + L" veces."; tras_editar(m2.c_str()); }
    else decir(L"No hay clip elegido.");
}
static void cmd_empuje() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double ms = 10;
    std::vector<Desl> d = {{L"Cuánto empujar", 1, 2000, 1, ms, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Empujar el clip", d, cs, [&](int, double v) { ms = v; }, nullptr);
    int64_t d2 = (int64_t)(ms / 1000.0 * g_pr.sr);
    if (g_ed.empujar_clip(pi, ci, d2)) { std::wstring m2 = L"Clip empujado " + std::to_wstring((int)(ms + 0.5)) + L" milisegundos."; tras_editar(m2.c_str()); }
    else decir(L"No hay clip elegido.");
}
static void cmd_clip_silencios() {
    int pi = pista_i(), ci = clip_sel();
    bool marcados = !g_ed.marcados.empty();     // si hay clips marcados, se hace en todos de una vez, como en Reaper
    if (!marcados && (pi < 0 || ci < 0)) { decir(L"No hay clip elegido."); return; }
    double umbral = -40, minimo = 300; bool solo_partir = false;
    std::vector<Desl> d = {
        {L"Qué cuenta como silencio", -70, -20, 1, umbral, [](double v) { return db_txt(v) + L" o menos"; }},
        {L"Cuánto tiene que durar", 50, 3000, 50, minimo, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }}};
    std::vector<Casilla> cs = {{L"Solo partir en los silencios, sin quitar nada", false}};
    ventana_deslizadores(g_win, marcados ? L"Silencios de los clips marcados" : L"Silencios del clip", d, cs,
        [&](int i, double v) { if (i == 0) umbral = v; else minimo = v; },
        [&](int, bool marcada) { solo_partir = marcada; });
    int n = 0, cuantos = 0;
    if (marcados) {
        auto ms = g_ed.marcados;
        std::sort(ms.begin(), ms.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
            return a.first != b.first ? a.first > b.first : a.second > b.second; });   // de atras para adelante: partir un clip mueve los indices de los que siguen
        g_ed.guardar_estado();
        for (auto& m : ms) { int k = g_ed.clip_partir_silencios(m.first, m.second, umbral, minimo, !solo_partir, false); if (k) { n += k; cuantos++; } }
        if (!n) g_ed.descartar_ultimo_paso();
    } else {
        n = g_ed.clip_partir_silencios(pi, ci, umbral, minimo, !solo_partir);
        if (n) cuantos = 1;
    }
    if (n == 0) { decir(L"No encontré silencios con ese ajuste. Probá con un umbral más alto."); return; }
    std::wstring msg;
    if (cuantos > 1) msg = std::to_wstring(cuantos) + L" clips marcados: " + (solo_partir ? L"quedaron en " + std::to_wstring(n) + L" trozos en total." : L"silencios quitados, quedaron " + std::to_wstring(n) + L" trozos en total.");
    else msg = solo_partir ? L"Clip partido en " + std::to_wstring(n) + L" trozos." : L"Silencios quitados: el clip quedó en " + std::to_wstring(n) + L" trozos.";
    tras_editar(msg.c_str());
}
static void cmd_clip_bordes() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    if (g_ed.clip_recortar_bordes(pi, ci, -40)) tras_editar(L"Silencio de los bordes recortado.");
    else decir(L"Ese clip no tiene silencio en los bordes.");
}
static void cmd_clip_puerta() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double umbral = -45, reduccion = 18, ataque = 1, lib = 120;
    std::vector<Desl> d = {
        {L"Debajo de cuánto baja", -70, -20, 1, umbral, [](double v) { return db_txt(v) + L" o menos"; }},
        {L"Cuánto baja", 3, 60, 1, reduccion, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" decibelios"; }},
        {L"Cuánto tarda en abrir", 0.5, 50, 0.5, ataque, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }},
        {L"Cuánto tarda en cerrar", 10, 1000, 10, lib, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Puerta de ruido del clip", d, cs, [&](int i, double v) {
        if (i == 0) umbral = v; else if (i == 1) reduccion = v; else if (i == 2) ataque = v; else lib = v; }, nullptr);
    g_ult_efecto = [umbral, reduccion, ataque, lib](Audio& a) { puerta_ruido(a, umbral, reduccion, ataque, lib); }; g_ult_efecto_nombre = L"puerta de ruido";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Puerta de ruido aplicada al clip.");
    else decir(L"No pude aplicarla al clip.");
}
static void cmd_clip_ruido() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double reduccion = 18, suavizado = 0.6;
    std::vector<Desl> d = {
        {L"Cuánto baja el ruido", 3, 40, 1, reduccion, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" decibelios"; }},
        {L"Suavizado, para que el fondo no respire", 0, 100, 5, suavizado * 100, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" por ciento"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Reducir el ruido del clip", d, cs, [&](int i, double v) {
        if (i == 0) reduccion = v; else suavizado = v / 100.0; }, nullptr);
    g_ult_efecto = [reduccion, suavizado](Audio& a) { reducir_ruido(a, reduccion, suavizado); }; g_ult_efecto_nombre = L"reducir el ruido";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Ruido reducido en el clip.");
    else decir(L"No pude reducirle el ruido al clip.");
}
static std::wstring porc(double v) { return std::to_wstring((int)(v + 0.5)) + L" por ciento"; }
static void cmd_clip_separar_voces() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double fuerza = 100, limpiar = 70;
    std::vector<Desl> d = {
        {L"Cuánto se refuerza la voz en su pista", 50, 200, 5, fuerza, porc},
        {L"Cuánto se saca de la pista de voz lo que está a los lados", 0, 100, 5, limpiar, porc}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Separar la voz del fondo", d, cs, [&](int i, double v) {
        if (i == 0) fuerza = v; else limpiar = v; }, nullptr);
    Clip c = g_pr.pistas[pi].clips[ci];
    Audio a = c.audio(), voz, fondo;
    separar_voces(a, voz, fondo, fuerza / 100.0);
    if (limpiar > 0) limpiar_voz(voz, fondo, limpiar / 100.0);
    g_ed.guardar_estado();
    std::string base = c.nombre.empty() ? std::string("clip") : c.nombre;
    auto armar = [&](const Audio& x, const std::string& nom) {
        auto s = std::make_shared<Audio>(x);
        Pista p; p.nombre = nom;
        Clip k; k.fuente = s; k.largo = (int64_t)s->frames(); k.inicio = c.inicio; k.nombre = nom;
        p.clips.push_back(k);
        g_pr.pistas.push_back(p);
        return (int)g_pr.pistas.size() - 1;
    };
    int iv = armar(voz, base + ", voz");
    int ifo = armar(fondo, base + ", fondo");
    g_pr.pistas[pi].mute = true;
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, iv, 0); refrescar_clips();
    decir(L"Separado: " + w(g_pr.pistas[iv].nombre) + L" en la pista " + std::to_wstring(iv + 1) + L", y " + w(g_pr.pistas[ifo].nombre) + L" en la pista " + std::to_wstring(ifo + 1) + L". La pista original quedó silenciada. Control Z lo deshace.");
}
static void cmd_clip_quitar_voz() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double fuerza = 100;
    std::vector<Desl> d = {{L"Cuánta voz se saca", 0, 120, 5, fuerza, porc}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Quitar la voz principal del clip", d, cs, [&](int, double v) { fuerza = v; }, nullptr);
    if (fuerza <= 0) { decir(L"Sin cambios."); return; }
    g_ult_efecto = [fuerza](Audio& a) { quitar_voz(a, fuerza / 100.0); }; g_ult_efecto_nombre = L"quitar la voz principal";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Voz principal quitada del clip. Funciona con la voz al centro; si está corrida a un lado, no la saca.");
    else decir(L"No pude quitarla.");
}
static void cmd_clip_marcadores() {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    if (g_pr.marcadores.empty()) { decir(L"No hay marcadores. Control M pone uno en el cursor."); return; }
    int n = g_ed.dividir_en_marcadores(pi);
    if (n) tras_editar((L"Clip partido en " + std::to_wstring(n) + (n == 1 ? L" marcador." : L" marcadores.")).c_str());
    else decir(L"Ningún marcador cae dentro de un clip de esta pista.");
}
static void cmd_clip_cruzado() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double ms = 500;
    std::vector<Desl> d = {{L"Largo del fundido cruzado", 10, 5000, 10, ms, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Fundido cruzado con el clip siguiente", d, cs, [&](int, double v) { ms = v; }, nullptr);
    if (g_ed.fundido_cruzado(pi, ci, (int64_t)(ms / 1000.0 * g_pr.sr))) tras_editar(L"Fundido cruzado hecho con el clip siguiente.");
    else decir(L"Ese clip no tiene otro clip después en la pista.");
}
static void cmd_clip_a_marcador() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    if (g_pr.marcadores.empty()) { decir(L"No hay marcadores."); return; }
    if (g_ed.ajustar_a_marcador(pi, ci)) tras_editar(L"Clip pegado al marcador más cercano.");
    else decir(L"No pude moverlo al marcador.");
}
static void cmd_mezclar_todo() {
    if (g_pr.pistas.empty()) { decir(L"No hay pistas."); return; }
    int nv = g_ed.mezclar_todo();
    if (nv < 0) { decir(L"No hay audio para mezclar."); return; }
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, nv, 0); refrescar_clips();
    decir(L"Mezcla hecha en la pista " + std::to_wstring(nv + 1) + L". Las demás pistas quedaron silenciadas. Control Z lo deshace.");
}
static void cmd_tono_prueba() {
    double hz = 1000, seg = 3, nivel = -18;
    std::vector<Desl> d = {
        {L"Frecuencia", 20, 20000, 10, hz, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" hercios"; }},
        {L"Duración", 0.5, 60, 0.5, seg, [](double v) { return std::to_wstring((int)(v * 10 + 0.5) / 10) + L" segundos"; }},
        {L"Nivel", -60, 0, 1, nivel, [](double v) { return db_txt(v); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Insertar un tono de prueba", d, cs, [&](int i, double v) {
        if (i == 0) hz = v; else if (i == 1) seg = v; else nivel = v; }, nullptr);
    if (g_pr.pistas.empty()) g_pr.sr = 44100;
    Audio t = tono_prueba(g_pr.sr, seg, hz, nivel);
    if (t.frames() == 0) { decir(L"No se pudo armar el tono."); return; }
    g_ed.guardar_estado();
    auto s = std::make_shared<Audio>(t);
    Pista p; p.nombre = "Tono " + std::to_string((int)(hz + 0.5));
    Clip c; c.fuente = s; c.largo = (int64_t)s->frames(); c.inicio = std::max<int64_t>(0, g_cur); c.nombre = p.nombre;
    p.clips.push_back(c);
    g_pr.pistas.push_back(p);
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, g_pr.pistas.size() - 1, 0); refrescar_clips();
    decir(L"Tono de " + std::to_wstring((int)(hz + 0.5)) + L" hercios insertado en la pista " + std::to_wstring(g_pr.pistas.size()) + L".");
}
static void cmd_toma_archivo() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    static wchar_t ruta[32768]; ruta[0] = 0;
    OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = L"Audio (WAV, MP3, FLAC, OGG)\0*.wav;*.mp3;*.flac;*.ogg\0Todos\0*.*\0\0"; o.lpstrFile = ruta; o.nMaxFile = 32768;
    o.lpstrTitle = L"Elegir el archivo que se agrega como toma"; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&o)) { decir(L"Cancelado."); return; }
    auto a = std::make_shared<Audio>(); std::string err;
    if (!leer_audio(u8(std::wstring(ruta)), *a, err)) { decir(L"No se pudo abrir: " + w(err)); return; }
    if (a->sr != g_pr.sr) *a = remuestrear(*a, g_pr.sr);
    std::wstring nom = ruta; size_t k = nom.find_last_of(L"\\/"); nom = nom.substr(k == std::wstring::npos ? 0 : k + 1);
    if (g_ed.toma_agregar(pi, ci, a, u8(nom))) tras_editar((L"Toma agregada: " + nom + L". La tecla T cambia de toma.").c_str());
    else decir(L"No pude agregar la toma.");
}
static void cmd_toma_duplicar() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    auto copia = std::make_shared<Audio>(g_pr.pistas[pi].clips[ci].audio());
    if (g_ed.toma_agregar(pi, ci, copia, "Copia de la toma")) tras_editar(L"El audio actual quedó agregado como toma alternativa.");
    else decir(L"No pude duplicarlo.");
}
static void cmd_toma_borrar() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    if (g_ed.toma_borrar(pi, ci)) tras_editar(L"Toma borrada. Queda la siguiente.");
    else decir(L"Este clip no tiene tomas alternativas.");
}
static void cmd_clip_saturacion() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double cant = 12, mez = 100;
    std::vector<Desl> d = {
        {L"Cuánto empuja la saturación", 0, 24, 1, cant, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" decibelios"; }},
        {L"Cuánta saturación se mezcla", 0, 100, 5, mez, porc}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Saturación del clip", d, cs, [&](int i, double v) { if (i == 0) cant = v; else mez = v; }, nullptr);
    if (mez <= 0) { decir(L"Sin cambios."); return; }
    g_ult_efecto = [cant, mez](Audio& a) { saturacion(a, cant, mez / 100.0); }; g_ult_efecto_nombre = L"saturación";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Saturación aplicada al clip.");
    else decir(L"No pude aplicarla.");
}
static void cmd_clip_coro() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double prof = 3, vel = 1.5, mez = 50;
    std::vector<Desl> d = {
        {L"Cuánto se mueve el coro", 0.5, 10, 0.5, prof, [](double v) { return std::to_wstring((int)(v * 10 + 0.5) / 10) + L" milisegundos"; }},
        {L"Velocidad del movimiento", 0.1, 5, 0.1, vel, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%.1f por segundo", v); return std::wstring(b); }},
        {L"Cuánto coro se mezcla", 0, 100, 5, mez, porc}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Coro del clip", d, cs, [&](int i, double v) { if (i == 0) prof = v; else if (i == 1) vel = v; else mez = v; }, nullptr);
    if (mez <= 0) { decir(L"Sin cambios."); return; }
    g_ult_efecto = [prof, vel, mez](Audio& a) { coro(a, prof, vel, mez / 100.0); }; g_ult_efecto_nombre = L"coro";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Coro aplicado al clip.");
    else decir(L"No pude aplicarlo.");
}
static void cmd_clip_exciter() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    double cant = 9;
    std::vector<Desl> d = {{L"Cuánto levanta los agudos", 0, 18, 1, cant, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" decibelios"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Exciter de agudos del clip", d, cs, [&](int, double v) { cant = v; }, nullptr);
    if (cant <= 0) { decir(L"Sin cambios."); return; }
    g_ult_efecto = [cant](Audio& a) { exciter(a, cant); }; g_ult_efecto_nombre = L"exciter de agudos";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Exciter aplicado al clip.");
    else decir(L"No pude aplicarlo.");
}
static void cmd_colchon() {
    if (g_pr.pistas.size() < 2) { decir(L"Hacen falta al menos dos pistas: la voz y la música."); return; }
    int voz = 0; double red = 12, umbral = -40, ataque = 30, lib = 300;
    std::vector<Desl> d = {
        {L"Pista de la voz", 1, (double)g_pr.pistas.size(), 1, 1, [&](double v) {
            int k = std::min((int)g_pr.pistas.size(), std::max(1, (int)(v + 0.5))) - 1;
            return std::to_wstring(k + 1) + L", " + w(g_pr.pistas[k].nombre); }},
        {L"Cuánto baja la música", 3, 30, 1, red, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" decibelios"; }},
        {L"Debajo de qué nivel de voz no baja", -60, -10, 1, umbral, [](double v) { return db_txt(v) + L" o más"; }},
        {L"Cuánto tarda en bajar", 5, 100, 1, ataque, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }},
        {L"Cuánto tarda en volver", 30, 1000, 10, lib, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Poner la música de fondo bajo la voz", d, cs, [&](int i, double v) {
        if (i == 0) voz = std::min((int)g_pr.pistas.size(), std::max(1, (int)(v + 0.5))) - 1;
        else if (i == 1) red = v; else if (i == 2) umbral = v; else if (i == 3) ataque = v; else lib = v; }, nullptr);
    std::vector<int> musica;
    for (int k = 0; k < (int)g_pr.pistas.size(); k++) if (k != voz) musica.push_back(k);
    g_ed.guardar_estado();
    int hechas = colchon_musica(g_ed.pr, voz, musica, red, umbral, ataque, lib);
    if (hechas > 0) tras_editar((L"Colchón puesto: la música baja cuando habla la voz de la pista " + std::to_wstring(voz + 1) + L". " + std::to_wstring(hechas) + (hechas == 1 ? L" pista queda con sidechain." : L" pistas quedan con sidechain.")).c_str());
    else decir(L"No pude ponerlo.");
}
static void cmd_bucle_inicio() {
    g_bucle_ini = g_cur;
    decir(L"Inicio del bucle en " + pos_txt(g_cur) + L". Movete y marcá el final con la letra O.");
}
static void cmd_bucle_fin() {
    if (g_bucle_ini < 0) { decir(L"Primero marcá el inicio del bucle con la letra I."); return; }
    g_ed.seleccionar(g_bucle_ini, g_cur);
    if (!g_ed.hay_seleccion()) { decir(L"El final quedó antes que el inicio. Probá de nuevo."); return; }
    g_ed.bucle = true;
    decir(L"Bucle de " + pos_txt(g_ed.sel_ini) + L" a " + pos_txt(g_ed.sel_fin) + L", dura " + tiempo((double)(g_ed.sel_fin - g_ed.sel_ini) / g_pr.sr) + L". Se repite al reproducir.");
}
static void cmd_efectos_pista() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    Pista& p = g_pr.pistas[pi];
    bool encender = !(p.mp.on || p.mb_on || p.rv_on || p.sc.on || p.esp.delay_on || p.esp.rev_on);
    g_ed.guardar_estado();
    p.mp.on = encender; p.mb_on = encender; p.rv_on = encender; p.sc.on = encender; p.esp.delay_on = encender; p.esp.rev_on = encender;
    refrescar();
    decir(encender ? L"Todos los efectos de la pista encendidos." : L"Todos los efectos de la pista apagados. Control Z lo deshace.");
}
static void cmd_analizar_clip() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    Audio a = g_pr.pistas[pi].clips[ci].audio();
    if (a.frames() == 0) { decir(L"Ese clip está vacío."); return; }
    Analisis n = analizar(a);
    std::wstring s = L"Clip " + w(g_pr.pistas[pi].clips[ci].nombre) + L". Dura " + tiempo((double)a.frames() / a.sr) +
                     fmt(L". Pico %.1f decibelios", n.pico_db) + fmt(L", promedio %.1f", n.rms_db) + fmt(L", sonoridad %.1f LUFS", n.lufs) +
                     fmt(L". Silencio el %.0f por ciento", n.silencio_pct);
    if (n.recortes > 0) s += L". Ojo: hay " + std::to_wstring((int)n.recortes) + L" muestras recortadas.";
    else s += L". No recorta.";
    decir(s);
}
static void cmd_analizar_mezcla() {
    Audio a = g_pr.mezcla();
    if (a.frames() == 0) { decir(L"No hay audio en el proyecto."); return; }
    Analisis n = analizar(a);
    std::wstring s = L"Mezcla completa. Dura " + tiempo((double)a.frames() / a.sr) + fmt(L". Pico %.1f decibelios", n.pico_db) +
                     fmt(L", promedio %.1f", n.rms_db) + fmt(L", sonoridad %.1f LUFS", n.lufs) + fmt(L". Silencio el %.0f por ciento", n.silencio_pct) +
                     (n.recortes > 0 ? L". Ojo: recorta en " + std::to_wstring((int)n.recortes) + L" muestras." : L". No recorta.");
    decir(s);
}
static void cmd_igualar_sonoridad() {
    if (g_pr.pistas.empty()) { decir(L"No hay pistas."); return; }
    const Norma* ns = normas();
    int n = std::min(2, std::max(0, g_cfg.norma));
    double objetivo = ns[n].lufs, techo = ns[n].techo_db;
    std::vector<Desl> d = {{L"Norma", 0, 2, 1, (double)n, [&](double v) { int k = std::min(2, std::max(0, (int)(v + 0.5))); wchar_t b[128]; swprintf(b, 128, L"%ls, %.0f LUFS y techo %.0f", w(ns[k].nombre).c_str(), ns[k].lufs, ns[k].techo_db); return std::wstring(b); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Igualar la sonoridad de los clips", d, cs, [&](int, double v) {
        int k = std::min(2, std::max(0, (int)(v + 0.5))); objetivo = ns[k].lufs; techo = ns[k].techo_db; g_cfg.norma = k; }, nullptr);
    config_guardar();
    int saltados = 0;
    int hechos = igualar_sonoridad(g_ed.pr, objetivo, &saltados);
    if (hechos > 0) tras_editar((L"Sonoridad igualada en " + std::to_wstring(hechos) + (hechos == 1 ? L" clip." : L" clips.") + (saltados ? L" " + std::to_wstring(saltados) + L" quedaron sin tocar." : L"")).c_str());
    else decir(L"No hubo ningún clip para igualar.");
}
static void cmd_norma() {
    const Norma* ns = normas();
    int n = std::min(2, std::max(0, g_cfg.norma));
    std::vector<Desl> d = {{L"Norma de emisión", 0, 2, 1, (double)n, [&](double v) { int k = std::min(2, std::max(0, (int)(v + 0.5))); wchar_t b[128]; swprintf(b, 128, L"%ls, %.0f LUFS y techo %.0f", w(ns[k].nombre).c_str(), ns[k].lufs, ns[k].techo_db); return std::wstring(b); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Norma de emisión", d, cs, [&](int, double v) { g_cfg.norma = std::min(2, std::max(0, (int)(v + 0.5))); }, nullptr);
    config_guardar();
    int k = std::min(2, std::max(0, g_cfg.norma));
    decir(L"Norma de emisión: " + w(ns[k].nombre) + fmt(L", %.0f LUFS", ns[k].lufs) + fmt(L" con techo de %.0f decibelios.", ns[k].techo_db) + L" Se usa al igualar la sonoridad y queda guardada.");
}
static void cmd_toma_elegir() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    Clip& c = g_pr.pistas[pi].clips[ci];
    std::vector<std::wstring> items;
    items.push_back(L"1: " + w(c.toma_nombre) + L", la que está sonando");
    for (size_t k = 0; k < c.tomas.size(); k++) items.push_back(std::to_wstring(k + 2) + L": " + w(c.tomas[k].second));
    int sel = 0;
    auto tecla = [&](int vk, bool, bool, int i) -> bool {
        if (vk != VK_RETURN) return false;
        if (i <= 0) { decir(L"Sigue sonando " + w(g_pr.pistas[pi].clips[ci].toma_nombre) + L"."); return true; }
        std::wstring quiero = w(g_pr.pistas[pi].clips[ci].tomas[i - 1].second);
        for (int vueltas = 0; vueltas < (int)g_pr.pistas[pi].clips[ci].tomas.size() + 1; vueltas++) {
            if (w(g_pr.pistas[pi].clips[ci].toma_nombre) == quiero) break;
            if (!g_ed.toma_ciclar(pi, ci, 1)) break;
        }
        tras_editar((L"Toma activa: " + w(g_pr.pistas[pi].clips[ci].toma_nombre) + L".").c_str());
        return true;
    };
    ventana_lista(g_win, L"Tomas del clip", L"Tomas del clip. Flechas eligen, Intro pone esa toma a sonar, Escape cierra.", [&]() { return items; }, tecla, sel);
}
static void cmd_convertir_mono() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    g_ult_efecto = [](Audio& a) { convertir_mono(a); }; g_ult_efecto_nombre = L"convertir a mono";
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar(L"Clip convertido a mono: los dos canales suenan igual.");
    else decir(L"No pude convertirlo.");
}
static void cmd_repetir_efecto() {
    if (!g_ult_efecto) { decir(L"Todavía no aplicaste ningún efecto a un clip en esta sesión."); return; }
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    if (g_ed.clip_transformar(pi, ci, g_ult_efecto)) tras_editar((L"Repetido en el clip: " + g_ult_efecto_nombre + L".").c_str());
    else decir(L"No pude repetirlo en este clip.");
}
static void cmd_comparar_programa() {
    double min = g_cfg.programa_s > 0 ? g_cfg.programa_s / 60.0 : 30;
    std::vector<Desl> d = {{L"Duración del programa", 1, 240, 0.5, min, [](double v) {
        int t = (int)(v * 60 + 0.5);
        return std::to_wstring(t / 60) + L" minutos " + std::to_wstring(t % 60) + L" segundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Duración del programa para comparar", d, cs, [&](int, double v) { min = v; }, nullptr);
    g_cfg.programa_s = (int)(min * 60 + 0.5);
    config_guardar();
    double largo = (double)g_pr.largo() / std::max(1, g_pr.sr), meta = (double)g_cfg.programa_s;
    std::wstring s = L"El programa es de " + tiempo(meta) + L". El proyecto dura " + tiempo(largo) + L". ";
    if (std::fabs(largo - meta) < 1.0) s += L"Está justo.";
    else if (largo < meta) s += L"Faltan " + tiempo(meta - largo) + L".";
    else s += L"Sobran " + tiempo(largo - meta) + L".";
    decir(s);
}
static void cmd_insertar_wipe() {
    double seg = 0.8, desde = 400, hasta = 6000;
    std::vector<Desl> d = {
        {L"Duración del wipe", 0.2, 5, 0.1, seg, [](double v) { return std::to_wstring((int)(v * 10 + 0.5) / 10) + L" segundos"; }},
        {L"Frecuencia donde empieza", 100, 12000, 50, desde, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" hercios"; }},
        {L"Frecuencia donde termina", 100, 12000, 50, hasta, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" hercios"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Insertar un wipe", d, cs, [&](int i, double v) {
        if (i == 0) seg = v; else if (i == 1) desde = v; else hasta = v; }, nullptr);
    if (g_pr.pistas.empty()) g_pr.sr = 44100;
    Audio w = wipe_generar(g_pr.sr, seg, desde, hasta);
    if (w.frames() == 0) { decir(L"No se pudo armar el wipe."); return; }
    g_ed.guardar_estado();
    auto s = std::make_shared<Audio>(w);
    Pista p; p.nombre = "Wipe";
    Clip c; c.fuente = s; c.largo = (int64_t)s->frames(); c.inicio = std::max<int64_t>(0, g_cur); c.nombre = "Wipe";
    p.clips.push_back(c); g_pr.pistas.push_back(p);
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, g_pr.pistas.size() - 1, 0); refrescar_clips();
    decir(L"Wipe insertado en la pista " + std::to_wstring(g_pr.pistas.size()) + L", de " + std::to_wstring((int)(seg * 10 + 0.5) / 10) + L" segundos.");
}
static void cmd_carpeta_wipes() {
    std::string dir = carpeta_datos() + "\\wipes";
    std::filesystem::create_directories(dir);
    int n = 0;
    for (auto& e : std::filesystem::directory_iterator(dir)) {
        std::string ext = e.path().extension().string();
        for (auto& ch : ext) ch = (char)tolower((unsigned char)ch);
        if (ext == ".wav" || ext == ".mp3" || ext == ".ogg" || ext == ".flac") n++;
    }
    std::wstring cmd = L"explorer.exe \"" + w(dir) + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    decir(L"Abrí la carpeta de wipes: " + w(dir) + (n == 0 ? std::wstring(L". Todavía no hay archivos adentro; el menú Clip inserta un wipe generado.") : L". Hay " + std::to_wstring(n) + L" archivos para usar."));
}
static void cmd_toma_original() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    if (g_ed.toma_original(pi, ci)) tras_editar(L"De vuelta en el audio original del clip.");
    else decir(L"El clip ya está en su audio original.");
}
static void cmd_armar_pista() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    g_ed.guardar_estado();
    g_pr.pistas[pi].armada = !g_pr.pistas[pi].armada;
    refrescar(); SendMessageW(g_lp, LB_SETCURSEL, pi, 0); refrescar_clips();
    decir(g_pr.pistas[pi].armada ? L"Pista armada para grabar: lo que grabes entra en esta pista." : L"Pista desarmada.");
}
static void cmd_marcar_clip() {
    int pi = pista_i(), ci = clip_sel();
    int r = g_ed.marcar_alternar(pi, ci);
    if (r < 0) { decir(L"No hay clip elegido."); return; }
    int c = g_ed.marcados_validos();
    refrescar_clips(); SendMessageW(g_lc, LB_SETCURSEL, ci, 0);
    decir((r ? L"Clip marcado. " : L"Clip desmarcado. ") + (c == 0 ? std::wstring(L"No queda ninguno marcado.") : c == 1 ? std::wstring(L"Hay 1 marcado.") : L"Hay " + std::to_wstring(c) + L" marcados."));
}
static void cmd_marcar_en_cursor() {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    int r = g_ed.marcar_clip_en(pi, g_cur);
    if (r == 0) { decir(L"El cursor no está sobre un clip de esta pista."); return; }
    if (r < 0) { decir(L"No pude marcar."); return; }
    int c = g_ed.marcados_validos();
    refrescar_clips();
    decir(L"Clip del cursor marcado. " + (c == 1 ? std::wstring(L"Hay 1 marcado.") : L"Hay " + std::to_wstring(c) + L" marcados."));
}
static void cmd_quitar_marcas() {
    g_ed.marcar_limpiar(); refrescar_clips();
    decir(L"Marcas quitadas. No queda ningún clip marcado.");
}
static void cmd_marca_siguiente(int dir) {
    if (g_ed.marcados_validos() == 0) { decir(L"No hay clips marcados. Control Espacio marca el clip elegido y A el que está en el cursor."); return; }
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0) pi = 0;
    if (!g_ed.marcar_siguiente(pi, ci, dir)) { decir(L"No pude recorrer las marcas."); return; }
    SendMessageW(g_lp, LB_SETCURSEL, pi, 0); refrescar_clips(); SendMessageW(g_lc, LB_SETCURSEL, ci, 0);
    auto& c = g_pr.pistas[pi].clips[ci];
    g_cur = c.inicio; mover_cursor(g_cur);
    decir(L"Clip marcado " + w(c.nombre) + L", en la pista " + std::to_wstring(pi + 1) + L", empieza en " + pos_txt(c.inicio) + L", dura " + tiempo((double)c.largo / g_pr.sr) + L".");
}
static void cmd_item_cursor() {
    for (int pi = 0; pi < (int)g_pr.pistas.size(); pi++) {
        auto& cs = g_pr.pistas[pi].clips;
        for (size_t k = 0; k < cs.size(); k++) {
            if (g_cur >= cs[k].inicio && g_cur < cs[k].fin()) {
                SendMessageW(g_lp, LB_SETCURSEL, pi, 0); refrescar_clips(); SendMessageW(g_lc, LB_SETCURSEL, (int)k, 0);
                decir(L"Elegido el clip " + w(cs[k].nombre) + L" de la pista " + std::to_wstring(pi + 1) + L".");
                return;
            }
        }
    }
    decir(L"El cursor no está sobre ningún clip.");
}
static void cmd_corte_inicio() {
    g_corte_ini = g_cur;
    decir(L"Inicio del corte en " + pos_txt(g_cur) + L". Movete y marcá el final con la tecla 2.");
}
static void cmd_corte_fin() {
    if (g_corte_ini < 0) { decir(L"Primero marcá el inicio del corte con la tecla 1."); return; }
    g_ed.seleccionar(g_corte_ini, g_cur);
    if (!g_ed.hay_seleccion()) { decir(L"El final quedó antes que el inicio. Probá de nuevo."); return; }
    decir(L"Corte de " + pos_txt(g_ed.sel_ini) + L" a " + pos_txt(g_ed.sel_fin) + L", dura " + tiempo((double)(g_ed.sel_fin - g_ed.sel_ini) / g_pr.sr) + L".");
}
static void cmd_reproducir_clip() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    auto& c = g_pr.pistas[pi].clips[ci];
    g_cur = c.inicio; g_ed.bucle = false;
    reproducir(c.fin());
    decir(L"Reproduciendo solo el clip " + w(c.nombre) + L".");
}
static void cmd_ver_todo() {
    size_t clips = 0;
    for (auto& p : g_pr.pistas) clips += p.clips.size();
    std::wstring s = L"Proyecto: " + std::to_wstring(g_pr.pistas.size()) + (g_pr.pistas.size() == 1 ? L" pista, " : L" pistas, ") +
                     std::to_wstring(clips) + (clips == 1 ? L" clip, " : L" clips, ") + L"dura " + tiempo((double)g_pr.largo() / std::max(1, g_pr.sr)) +
                     L". Cursor en " + pos_txt(g_cur) + L".";
    if (g_ed.marcados_validos() > 0) s += L" Hay " + std::to_wstring(g_ed.marcados_validos()) + L" clips marcados.";
    if (g_ed.hay_seleccion()) s += L" Selección de " + pos_txt(g_ed.sel_ini) + L" a " + pos_txt(g_ed.sel_fin) + L".";
    decir(s);
}
static void cmd_ir_grabacion() {
    if (g_ultima_grab_pista < 0 || g_ultima_grab_pista >= (int)g_pr.pistas.size()) { decir(L"Todavía no grabaste nada en esta sesión."); return; }
    int pi = g_ultima_grab_pista; int ci = std::min(g_ultima_grab_clip, (int)g_pr.pistas[pi].clips.size() - 1);
    if (ci < 0) { decir(L"La última grabación ya no está."); return; }
    SendMessageW(g_lp, LB_SETCURSEL, pi, 0); refrescar_clips(); SendMessageW(g_lc, LB_SETCURSEL, ci, 0);
    g_cur = g_pr.pistas[pi].clips[ci].inicio; mover_cursor(g_cur);
    decir(L"En la última grabación: pista " + std::to_wstring(pi + 1) + L", " + pos_txt(g_cur) + L".");
}
static void cmd_acerca() {
    decir(std::wstring(L"ol producciones editor de audio, versión ") + w(std::string(OL_VERSION)) + L". Creado por Osvaldo Luis Ortiz Martínez. Es gratis, sin pantallas de licencia.");
}
static void cmd_pista_ruido() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    if (g_pr.pistas[pi].clips.empty()) { decir(L"Esa pista no tiene clips."); return; }
    double reduccion = 18, suavizado = 60;
    std::vector<Desl> d = {
        {L"Cuánto baja el ruido", 3, 40, 1, reduccion, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" decibelios"; }},
        {L"Suavizado, para que el fondo no respire", 0, 100, 5, suavizado, porc}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Reducir el ruido de toda la pista", d, cs, [&](int i, double v) {
        if (i == 0) reduccion = v; else suavizado = v; }, nullptr);
    int hechos = 0;
    for (int ci = 0; ci < (int)g_pr.pistas[pi].clips.size(); ci++)
        if (g_ed.clip_transformar(pi, ci, [&](Audio& a) { reducir_ruido(a, reduccion, suavizado / 100.0); })) hechos++;
    if (hechos) tras_editar((L"Ruido reducido en " + std::to_wstring(hechos) + (hechos == 1 ? L" clip de la pista." : L" clips de la pista.")).c_str());
    else decir(L"No pude reducir el ruido de la pista.");
}
static void cmd_pista_silencios() {
    int pi = pista_i();
    if (pi < 0) { decir(L"No hay pista elegida."); return; }
    double umbral = -40, minimo = 300;
    std::vector<Desl> d = {
        {L"Qué cuenta como silencio", -70, -20, 1, umbral, [](double v) { return db_txt(v) + L" o menos"; }},
        {L"Cuánto tiene que durar", 50, 3000, 50, minimo, [](double v) { return std::to_wstring((int)(v + 0.5)) + L" milisegundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Silencios de toda la pista", d, cs,
        [&](int i, double v) { if (i == 0) umbral = v; else minimo = v; }, nullptr);
    int n = g_ed.pista_quitar_silencios(pi, umbral, minimo, true);
    if (n == 0) { decir(L"No encontré silencios en esa pista con ese ajuste."); return; }
    std::wstring msg = L"Silencios quitados en toda la pista: quedaron " + std::to_wstring((int)g_pr.pistas[pi].clips.size()) + L" trozos.";
    tras_editar(msg.c_str());
}
static void cmd_tempo() {
    double bpm = g_pr.bpm, pc = g_pr.por_compas;
    bool guardado = false;   // un solo paso de deshacer por vez que se abre la ventana
    std::vector<Desl> d = {
        {L"Pulsos por minuto", 40, 240, 1, bpm, [](double v) { return std::to_wstring((int)(v + 0.5)); }},
        {L"Pulsos por compás", 1, 12, 1, pc, [](double v) { return std::to_wstring((int)(v + 0.5)); }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Tempo del proyecto", d, cs, [&](int i, double v) {
        if (!guardado) { g_ed.guardar_estado(); guardado = true; }
        if (i == 0) g_pr.bpm = v; else g_pr.por_compas = (int)(v + 0.5); }, nullptr);
    decir(L"Tempo en " + std::to_wstring((int)(g_pr.bpm + 0.5)) + L" pulsos por minuto, " + std::to_wstring(g_pr.por_compas) + L" por compás.");
}
static void cmd_cursor_pulso() {
    int64_t p = g_ed.pulso_cercano(g_cur);
    g_cur = p; decir(L"En el pulso más cercano: " + pos_txt(p) + L".");
}
static void cmd_clip_pulsos() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    if (g_ed.ajustar_clip_a_pulsos(pi, ci)) tras_editar(L"Clip pegado al pulso más cercano.");
    else decir(L"El clip ya está en el pulso.");
}
static void cmd_clip_duracion() {
    int pi = pista_i(), ci = clip_sel();
    if (pi < 0 || ci < 0) { decir(L"No hay clip elegido."); return; }
    Clip& c = g_pr.pistas[pi].clips[ci];
    double actual = (double)c.largo / g_pr.sr;
    if (actual <= 0.01) { decir(L"Ese clip es demasiado corto."); return; }
    double objetivo = actual;
    std::vector<Desl> d = {
        {L"Duración del clip", 0.1, std::max(600.0, actual * 4), 0.1, objetivo,
         [](double v) { return std::to_wstring((int)(v * 10 + 0.5) / 10) + L" segundos"; }}};
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Ajustar la duración del clip", d, cs, [&](int, double v) { objetivo = v; }, nullptr);
    if (std::fabs(objetivo - actual) < 0.05) { decir(L"Sin cambios."); return; }
    double factor = objetivo / actual;
    if (g_ed.clip_transformar(pi, ci, [&](Audio& a) { a = estirar_tiempo(a, factor); })) {
        std::wstring msg = L"Clip ajustado a " + std::to_wstring((int)(objetivo * 10 + 0.5) / 10) + L" segundos, sin cambiar el tono.";
        tras_editar(msg.c_str());
    } else decir(L"No pude ajustar la duración del clip.");
}
static void cmd_autoprueba();
struct Accion { std::wstring nombre; std::wstring tecla; std::function<void()> hacer; };
static std::vector<Accion> acciones() {
    std::vector<Accion> a = {
        {L"Reproducir o detener", L"Espacio", [] { if (g_toca) detener(false); else reproducir(); }},
        {L"Grabar", L"R", [] { if (g_grab) grabar_parar(); else grabar_empezar(); }},
        {L"Importar audio", L"Alt I", [] { importar(); }},
        {L"Deshacer", L"Control Z", [] { cmd_undo(); }},
        {L"Rehacer", L"Control Y", [] { cmd_redo(); }},
        {L"Copiar", L"Control C", [] { cmd_copiar(); }},
        {L"Cortar", L"Control X", [] { cmd_cortar(); }},
        {L"Pegar", L"Control V", [] { cmd_pegar(); }},
        {L"Eliminar", L"Suprimir", [] { cmd_borrar(); }},
        {L"Dividir el clip en el cursor", L"S", [] { cmd_dividir(); }},
        {L"Nueva pista", L"Control T", [] { nueva_pista(); }},
        {L"Renombrar la pista", L"Control Mayúsculas R", [] { cmd_renombrar(); }},
        {L"Duplicar la pista", L"menú Pistas", [] { cmd_dupista(); }},
        {L"Insertar un hueco", L"menú Edición", [] { cmd_hueco(); }},
        {L"Cerrar los huecos", L"menú Edición", [] { cmd_cerrar(); }},
        {L"Enviar la pista a otra pista", L"menú Pistas", [] { cmd_bus(); }},
        {L"Guardar el proyecto", L"Control S", [] { cmd_guardar(); }},
        {L"Abrir un proyecto", L"Control Mayúsculas O", [] { cmd_abrir(); }},
        {L"Nuevo proyecto", L"Control N", [] { cmd_nuevo(); }},
        {L"Exportar a archivo", L"Control Alt R", [] { cmd_exportar(); }},
        {L"Medidores del maestro y de las pistas", L"Control Alt M", [] { cmd_niveles(); }},
        {L"Entrada de audio, micrófono, canal y monitoreo", L"Control Alt I", [] { cmd_entrada(); }},
        {L"Preajustes de voz", L"Control Alt V", [] { cmd_presets_voz(); }},
        {L"Cadena de efectos de la pista", L"F", [] { cmd_cadena(); }},
        {L"Ruteo de la pista", L"Control I", [] { cmd_ruteo(); }},
        {L"Ajustes de la pista", L"Control Alt E", [] { cmd_ajustes(); }},
        {L"Compresor con sidechain", L"Alt P", [] { cmd_compresor(0); }},
        {L"M-Proces de la pista", L"cadena de efectos", [] { cmd_mproces(); }},
        {L"Multibanda de la pista", L"cadena de efectos", [] { cmd_multibanda(); }},
        {L"ReaVerb de la pista", L"cadena de efectos", [] { cmd_reaverb(); }},
        {L"Delay de la pista", L"cadena de efectos", [] { cmd_delay_pista(pista_i()); }},
        {L"Reverb de la pista", L"cadena de efectos", [] { cmd_reverb_pista(pista_i()); }},
        {L"Gestor de marcadores y regiones", L"Alt Mayúsculas R", [] { cmd_gestor(); }},
        {L"Paso de las flechas y largo del hueco", L"Control Alt G", [] { cmd_movimiento(); }},
        {L"Buscar actualizaciones ahora", L"Control Alt U", [] { act_buscar_ahora(); }},
        {L"Mezclador", L"Control M", [] { cmd_mezclador(); }},
        {L"Auto-prueba del programa", L"Control Alt P", [] { cmd_autoprueba(); }},
        {L"Duplicar el clip a continuación", L"Control D", [] { int i = pista_i(), c = clip_sel(); if (g_ed.duplicar_clip(i, c)) tras_editar(L"Clip duplicado a continuación."); else decir(L"No hay clip elegido."); }},
        {L"Recortar el inicio del clip hasta el cursor", L"Control Corchete izquierdo", [] { int i = pista_i(), c = clip_sel(); if (g_ed.recortar_clip(i, c, g_cur, true)) tras_editar(L"Inicio del clip recortado."); else decir(L"El cursor tiene que estar dentro del clip."); }},
        {L"Recortar el final del clip desde el cursor", L"Control Corchete derecho", [] { int i = pista_i(), c = clip_sel(); if (g_ed.recortar_clip(i, c, g_cur, false)) tras_editar(L"Final del clip recortado."); else decir(L"El cursor tiene que estar dentro del clip."); }},
        {L"Seleccionar todo el proyecto", L"Control A", [] { g_ed.seleccionar(0, (int64_t)g_pr.largo()); decir(L"Todo seleccionado, " + tiempo((double)g_pr.largo() / g_pr.sr) + L"."); }},
        {L"Mover el clip al cursor", L"Control Alt Mayúsculas M", [] { int i = pista_i(), c = clip_sel(); if (g_ed.mover_clip(i, c, g_cur)) tras_editar(L"Clip movido al cursor."); else decir(L"No hay clip elegido."); }},
        {L"Unir los clips de la pista en uno solo", L"Control Mayúsculas U", [] { int n = g_ed.unir_clips(pista_i()); if (n > 1) tras_editar(L"Clips unidos."); else decir(L"Esa pista no tiene dos clips para unir."); }},
        {L"Eliminar la pista", L"Control Mayúsculas Suprimir", [] { cmd_del_pista(); }},
        {L"Congelar la pista", L"menú Pistas", [] { cmd_congelar(true); }},
        {L"Descongelar la pista", L"menú Pistas", [] { cmd_congelar(false); }},
        {L"Guardar la pista como plantilla", L"menú Pistas", [] { cmd_plantilla_guardar(); }},
        {L"Nueva pista desde una plantilla", L"menú Pistas", [] { cmd_plantilla_nueva(); }},
        {L"M-Proces sobre el clip", L"menú Clip", [] { cmd_clip_mproces(); }},
        {L"Ecualizador sobre el clip", L"menú Clip", [] { cmd_clip_eq(); }},
        {L"Eco sobre el clip", L"menú Clip", [] { cmd_clip_eco(); }},
        {L"Reverberación sobre el clip", L"menú Clip", [] { cmd_clip_reverb(); }},
        {L"Ganancia del clip", L"menú Clip", [] { cmd_clip_ganancia(); }},
        {L"Normalizar el clip a una sonoridad", L"menú Clip", [] { cmd_clip_normalizar(); }},
        {L"Repetir el clip varias veces", L"menú Clip", [] { cmd_repetir_clip(); }},
        {L"Empujar el clip: cantidad en milisegundos", L"menú Clip", [] { cmd_empuje(); }},
        {L"Silencios del clip: quitarlos o solo partir", L"menú Clip", [] { cmd_clip_silencios(); }},
        {L"Recortar el silencio de los bordes del clip", L"menú Clip", [] { cmd_clip_bordes(); }},
        {L"Puerta de ruido del clip", L"menú Clip", [] { cmd_clip_puerta(); }},
        {L"Ajustar el clip a la rejilla de pulsos", L"menú Clip", [] { cmd_clip_pulsos(); }},
        {L"Ajustar la duración del clip sin cambiar el tono", L"menú Clip", [] { cmd_clip_duracion(); }},
        {L"Reducir el ruido del clip", L"menú Clip", [] { cmd_clip_ruido(); }},
        {L"Separar la voz del fondo en dos pistas", L"menú Clip", [] { cmd_clip_separar_voces(); }},
        {L"Reducir el ruido de toda la pista", L"menú Pistas", [] { cmd_pista_ruido(); }},
        {L"Dividir el clip en los marcadores", L"menú Clip", [] { cmd_clip_marcadores(); }},
        {L"Fundido cruzado con el clip siguiente", L"menú Clip", [] { cmd_clip_cruzado(); }},
        {L"Ajustar el clip al marcador más cercano", L"menú Clip", [] { cmd_clip_a_marcador(); }},
        {L"Insertar un tono de prueba", L"menú Clip", [] { cmd_tono_prueba(); }},
        {L"Tomas: agregar un archivo como alternativa", L"menú Clip", [] { cmd_toma_archivo(); }},
        {L"Tomas: duplicar el audio actual como alternativa", L"menú Clip", [] { cmd_toma_duplicar(); }},
        {L"Tomas: borrar la toma activa", L"menú Clip", [] { cmd_toma_borrar(); }},
        {L"Mezclar todas las pistas en una nueva", L"Control Mayúsculas M", [] { cmd_mezclar_todo(); }},
        {L"Marcar o desmarcar el clip elegido", L"Control Espacio", [] { cmd_marcar_clip(); }},
        {L"Marcar el clip que está en el cursor", L"A", [] { cmd_marcar_en_cursor(); }},
        {L"Quitar todas las marcas de clips", L"Control Mayúsculas Espacio", [] { cmd_quitar_marcas(); }},
        {L"Ir al siguiente clip marcado", L"Control Alt Derecha", [] { cmd_marca_siguiente(1); }},
        {L"Ir al clip marcado anterior", L"Control Alt Izquierda", [] { cmd_marca_siguiente(-1); }},
        {L"Elegir el clip que está en el cursor", L"D", [] { cmd_item_cursor(); }},
        {L"Marcar el inicio del corte en el cursor", L"1", [] { cmd_corte_inicio(); }},
        {L"Marcar el final del corte en el cursor", L"2", [] { cmd_corte_fin(); }},
        {L"Reproducir solo el clip elegido", L"F6", [] { cmd_reproducir_clip(); }},
        {L"Decir todo el proyecto de un vistazo", L"Control 0", [] { cmd_ver_todo(); }},
        {L"Ir a la última grabación", L"W", [] { cmd_ir_grabacion(); }},
        {L"Armar o desarmar la pista para grabar", L"F7", [] { cmd_armar_pista(); }},
        {L"Monitor de la pista elegida, prender o apagar", L"F8", [] { cmd_monitor(); }},
        {L"Repetir el último efecto en el clip elegido", L"Control F", [] { cmd_repetir_efecto(); }},
        {L"Insertar un wipe", L"menú Clip", [] { cmd_insertar_wipe(); }},
        {L"Abrir la carpeta de wipes", L"menú Clip", [] { cmd_carpeta_wipes(); }},
        {L"Volver al audio original del clip", L"menú Clip", [] { cmd_toma_original(); }},
        {L"Comparar con la duración del programa", L"menú Pistas", [] { cmd_comparar_programa(); }},
        {L"Analizar el clip: pico, promedio y sonoridad", L"Control Mayúsculas A", [] { cmd_analizar_clip(); }},
        {L"Analizar la mezcla completa", L"menú Pistas", [] { cmd_analizar_mezcla(); }},
        {L"Poner la música de fondo bajo la voz (colchón)", L"menú Pistas", [] { cmd_colchon(); }},
        {L"Convertir el clip a mono", L"menú Clip", [] { cmd_convertir_mono(); }},
        {L"Saturación del clip", L"menú Clip", [] { cmd_clip_saturacion(); }},
        {L"Coro del clip", L"menú Clip", [] { cmd_clip_coro(); }},
        {L"Exciter de agudos del clip", L"menú Clip", [] { cmd_clip_exciter(); }},
        {L"Tomas: elegir la toma activa", L"menú Clip", [] { cmd_toma_elegir(); }},
        {L"Encender o apagar todos los efectos de la pista", L"B", [] { cmd_efectos_pista(); }},
        {L"Elegir la norma de emisión", L"menú Pistas", [] { cmd_norma(); }},
        {L"Igualar la sonoridad de los clips a la norma", L"menú Pistas", [] { cmd_igualar_sonoridad(); }},
        {L"Marcar el inicio del bucle en el cursor", L"I", [] { cmd_bucle_inicio(); }},
        {L"Marcar el final del bucle en el cursor", L"O", [] { cmd_bucle_fin(); }},
        {L"Acerca de", L"menú Ayuda", [] { cmd_acerca(); }},
        {L"Quitar la voz principal del clip", L"menú Clip", [] { cmd_clip_quitar_voz(); }},
        {L"Quitar los silencios de toda la pista", L"menú Pistas", [] { cmd_pista_silencios(); }},
        {L"Tempo del proyecto: pulsos por minuto y por compás", L"Control Alt T", [] { cmd_tempo(); }},
        {L"Ajustar el cursor al pulso más cercano", L"Control B", [] { cmd_cursor_pulso(); }},
        {L"Informe de frecuencias", L"Control Alt F", [] { cmd_informe_frec(); }},
        {L"¿Listo para emitir?", L"Control Alt B", [] { cmd_emitir(); }},
        {L"Decir la duración", L"Control Mayúsculas J", [] { cmd_duracion(); }},
        {L"Decir dónde estás y cuánto queda", L"Control Mayúsculas T", [] { cmd_queda(); }},
        {L"Teclas", L"menú Ayuda", [] { ayuda(); }},
    };
    return a;
}
static void cmd_comandos() {
    int sel = 0;
    auto items = [&]() { std::vector<std::wstring> v; auto a = acciones(); for (size_t i = 0; i < a.size(); i++) v.push_back(std::to_wstring(i + 1) + L": " + a[i].nombre + L", tecla " + a[i].tecla); return v; };
    auto tecla = [&](int vk, bool, bool alt, int i) -> bool {
        if (vk != VK_RETURN && !(alt && vk == 'P')) return false;
        auto a = acciones(); if (i < 0 || i >= (int)a.size()) return false;
        a[i].hacer(); return true;
    };
    ventana_lista(g_win, L"Comandos", L"Lista de comandos. Flechas eligen, Intro ejecuta el comando elegido. Escape cierra.", items, tecla, sel);
    refrescar();
}
// ---- configuración del programa y teclas reasignadas (se guardan en la carpeta de datos) ----
static std::map<int, int> g_teclas; static int g_captura = -1;
static std::string carpeta_datos() {
    wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH);
    std::wstring s = (n == 0 || n >= MAX_PATH) ? std::wstring(L".") : std::wstring(b, n);
    s += L"\\ol producciones editor de audio";
    CreateDirectoryW(s.c_str(), nullptr);
    return u8(s);
}
static bool leer_archivo_texto(const std::string& ruta, std::string& out) {
    FILE* f = fopen(ruta.c_str(), "rb"); if (!f) return false;
    char b[4096]; size_t n; out.clear(); while ((n = fread(b, 1, sizeof b, f)) > 0) out.append(b, n);
    fclose(f); return true;
}
static void config_cargar() {
    std::string txt; bool migrar = false;
    if (leer_archivo_texto(carpeta_datos() + "\\config.txt", txt)) { config_leer(txt, g_cfg); migrar = txt.find("cfg=") == std::string::npos; }
    g_paso = g_cfg.paso_s; g_hueco_s = g_cfg.hueco_s;
    g_teclas.clear(); for (auto& t : g_cfg.teclas) g_teclas[t.first] = t.second;
    if (migrar) config_guardar();   // se guarda ya con el aviso del tiempo encendido, para que la migración pase una sola vez
}
static void config_guardar() {
    g_cfg.paso_s = g_paso; g_cfg.hueco_s = g_hueco_s;
    g_cfg.teclas.clear(); for (auto& t : g_teclas) g_cfg.teclas.push_back({t.first, t.second});
    FILE* f = fopen((carpeta_datos() + "\\config.txt").c_str(), "wb");
    if (!f) return; std::string s = config_serializar(g_cfg); fwrite(s.data(), 1, s.size(), f); fclose(f);
}
static std::wstring tecla_txt(int combo) {
    if (combo <= 0) return L"sin tecla propia";
    int vk = combo % 1000, mods = combo / 1000; std::wstring s;
    if (mods & 1) s += L"Control ";
    if (mods & 2) s += L"Alt ";
    if (vk >= 'A' && vk <= 'Z') s += (wchar_t)vk;
    else if (vk >= '0' && vk <= '9') s += (wchar_t)vk;
    else if (vk >= VK_F1 && vk <= VK_F12) s += L"F" + std::to_wstring(vk - VK_F1 + 1);
    else { wchar_t b[40]; swprintf(b, 40, L"tecla %d", vk); s += b; }
    return s;
}
// Control Alt K: elegir un comando y darle una tecla propia. Intro empieza a escuchar, la próxima combinación se guarda, Suprimir la quita.
static void cmd_teclas() {
    int sel = 0;
    auto items = [&]() {
        std::vector<std::wstring> v; auto a = acciones();
        for (size_t i = 0; i < a.size(); i++) {
            std::wstring extra = g_teclas.count((int)i) ? L", además " + tecla_txt(g_teclas[(int)i]) : L"";
            v.push_back(std::to_wstring(i + 1) + L": " + a[i].nombre + L", de fábrica " + a[i].tecla + extra);
        }
        return v;
    };
    auto tecla = [&](int vk, bool ctrl, bool alt, int i) -> bool {
        auto a = acciones(); if (i < 0 || i >= (int)a.size()) return false;
        if (g_captura >= 0) {   // estábamos esperando la combinación nueva
            int accion = g_captura; g_captura = -1;
            if (vk == VK_ESCAPE) { decir(L"Sin cambios."); return true; }
            int mods = (ctrl ? 1 : 0) + (alt ? 2 : 0);
            if (mods == 0 && vk < VK_F1) { decir(L"Esa tecla sola no sirve para un comando; usá Control, Alt o una tecla de función."); return true; }
            g_teclas[accion] = vk + 1000 * mods; config_guardar();
            decir(L"Listo: " + a[accion].nombre + L" queda también con " + tecla_txt(g_teclas[accion]) + L".");
            return true;
        }
        if (vk == VK_RETURN || (alt && vk == 'P')) { g_captura = i; decir(L"Presioná la combinación nueva para " + a[i].nombre + L". Escape cancela."); return true; }
        if (vk == VK_DELETE) { if (g_teclas.erase(i)) { config_guardar(); decir(L"Tecla propia quitada de " + a[i].nombre + L"."); } else decir(L"Ese comando no tiene tecla propia."); return true; }
        return false;
    };
    ventana_lista(g_win, L"Teclas de los comandos", L"Teclas de los comandos. Flechas eligen, Intro empieza a escuchar la combinación nueva, Suprimir quita la tecla propia. La tecla de fábrica sigue funcionando. Escape cierra.", items, tecla, sel);
    g_captura = -1;
    refrescar();
}
// Control Alt C: configuración del programa con deslizadores.
static void cmd_config() {
    std::vector<Desl> d = {
        {L"Paso de las flechas", 0.01, 2, 0.01, g_paso, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%.2f segundos", v); std::wstring s = b; for (auto& c : s) if (c == L'.') c = L','; return s; }},
        {L"Largo del hueco", 0.5, 60, 0.5, g_hueco_s, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%.1f segundos", v); std::wstring s = b; for (auto& c : s) if (c == L'.') c = L','; return s; }},
        {L"Límite maestro para los proyectos nuevos", -60, 0, 0.5, g_cfg.limite_master, [](double v) { return v <= -59.5 ? std::wstring(L"apagado") : db_txt(v); }},
        {L"Cada cuánto busca actualizaciones", 5, 1440, 5, (double)g_cfg.intervalo_min, [](double v) { wchar_t b[64]; swprintf(b, 64, L"%d minutos", (int)(v + 0.5)); return std::wstring(b); }},
        {L"Modo de teclas", 0, 1, 1, (double)g_cfg.modo_teclas, [](double v) { return (int)(v + 0.5) == 0 ? std::wstring(L"estilo Reaper") : std::wstring(L"clásico"); }},
        {L"Aviso hablado del tiempo al reproducir", 0, 300, 5, (double)g_cfg.aviso_s, [](double v) { int n = (int)(v + 0.5); return n == 0 ? std::wstring(L"apagado") : L"cada " + std::to_wstring(n) + L" segundos"; }},
    };
    std::vector<Casilla> cs;
    ventana_deslizadores(g_win, L"Configuración", d, cs,
        [&](int i, double v) {
            if (i == 0) g_paso = v; else if (i == 1) g_hueco_s = v; else if (i == 2) g_cfg.limite_master = v;
            else if (i == 3) g_cfg.intervalo_min = (int)(v + 0.5); else if (i == 4) g_cfg.modo_teclas = (int)(v + 0.5);
            else g_cfg.aviso_s = (int)(v + 0.5);
            config_guardar(); },
        nullptr);
    decir(L"Configuración guardada.");
}
// Control Alt P: auto-prueba del programa. Revisa por dentro que todo lo importante sigue funcionando.
static void cmd_autoprueba() {
    wchar_t b[MAX_PATH + 2]; DWORD n = GetTempPathW(MAX_PATH, b); std::wstring tmp(b, n);
    auto v = ol::auto_prueba(u8(tmp));
    int bien = 0; std::vector<std::wstring> items; std::wstring fallas;
    for (auto& p : v) {
        if (p.bien) bien++; else fallas += L" " + w(p.nombre) + L".";
        items.push_back((p.bien ? L"Bien: " : L"Falla: ") + w(p.nombre) + (p.detalle.empty() ? L"" : L" (" + w(p.detalle) + L")"));
    }
    std::wstring resumen = L"Auto-prueba: " + std::to_wstring(bien) + L" bien de " + std::to_wstring((int)v.size()) + L"." + (fallas.empty() ? L" Todo bien." : L" Fallaron:" + fallas);
    decir(resumen);
    FILE* f = fopen((carpeta_datos() + "\\auto-prueba.txt").c_str(), "wb");
    if (f) { std::string s = ol::auto_prueba_informe(v); fwrite(s.data(), 1, s.size(), f); fclose(f); }
    int sel = 0;
    std::wstring aviso = resumen + L" Flechas para leer la lista de a una. Escape cierra.";
    ventana_lista(g_win, L"Auto-prueba del programa", aviso.c_str(),
        [&]() { return items; }, [](int, bool, bool, int) { return false; }, sel);
    refrescar();
}
static void cmd_cadena() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    int sel = 0;
    struct It { int tipo, idx; };   // 0 ecualizador, 1 compresor, 2 M-Proces, 3 multibanda, 4 delay, 5 reverb
    auto lista = [&]() {
        std::vector<It> v; v.push_back({0, 0});
        int n = 1 + (int)g_pr.pistas[pi].comps.size();
        for (int j = 0; j < n; j++) v.push_back({1, j});
        v.push_back({2, 0}); v.push_back({3, 0}); v.push_back({4, 0}); v.push_back({5, 0}); v.push_back({6, 0});
        return v;
    };
    auto items = [&]() {
        Pista& p = g_pr.pistas[pi]; std::vector<It> L = lista(); std::vector<std::wstring> v; wchar_t b[240];
        for (size_t i = 0; i < L.size(); i++) {
            const It& t = L[i]; std::wstring num = std::to_wstring(i + 1) + L": ";
            if (t.tipo == 0) { swprintf(b, 240, L"Ecualizador de 3 bandas, graves %+.1f, medios %+.1f, agudos %+.1f decibelios", p.eq[0], p.eq[1], p.eq[2]); v.push_back(num + b); }
            else if (t.tipo == 1) { const Comp& c = t.idx == 0 ? p.sc : p.comps[t.idx - 1]; int n = 1 + (int)p.comps.size();
                v.push_back(num + L"Compresor " + std::to_wstring(t.idx + 1) + L" de " + std::to_wstring(n) + L", " + (c.on ? L"activo" : L"desactivado")); }
            else if (t.tipo == 2) v.push_back(num + L"M-Proces, " + (p.mp.on ? L"encendido" : L"apagado"));
            else if (t.tipo == 3) v.push_back(num + L"Multibanda, " + (p.mb_on ? L"encendido" : L"apagado"));
            else if (t.tipo == 4) v.push_back(num + L"Delay, " + (p.esp.delay_on ? L"activo" : L"desactivado"));
            else if (t.tipo == 5) v.push_back(num + L"Reverb, " + (p.esp.rev_on ? L"activa" : L"desactivada"));
            else v.push_back(num + L"ReaVerb, " + (p.rv_on ? L"encendido" : L"apagado"));
        }
        return v;
    };
    auto tecla = [&](int vk, bool ctrl, bool alt, int i) -> bool {
        Pista& p = g_pr.pistas[pi]; std::vector<It> L = lista();
        if (i < 0 || i >= (int)L.size()) return false;
        It t = L[i]; int n = 1 + (int)p.comps.size();
        auto comp = [&](int j) -> Comp& { return j == 0 ? p.sc : p.comps[j - 1]; };
        if (vk == VK_RETURN || (alt && vk == 'P')) {
            if (t.tipo == 0) cmd_ajustes(); else if (t.tipo == 1) cmd_compresor(t.idx);
            else if (t.tipo == 2) cmd_mproces(); else if (t.tipo == 3) cmd_multibanda();
            else if (t.tipo == 4) cmd_delay_pista(pi); else if (t.tipo == 5) cmd_reverb_pista(pi); else cmd_reaverb();
            return true;
        }
        if (ctrl && vk == 'B') {
            if (t.tipo == 0) { decir(L"El ecualizador todavía no se puede desactivar."); return true; }
            g_ed.guardar_estado();
            if (t.tipo == 1) { Comp& c = comp(t.idx); c.on = !c.on; decir(c.on ? L"Compresor activo." : L"Compresor desactivado."); }
            else if (t.tipo == 2) { p.mp.on = !p.mp.on; decir(p.mp.on ? L"M-Proces encendido." : L"M-Proces apagado."); }
            else if (t.tipo == 3) { p.mb_on = !p.mb_on; decir(p.mb_on ? L"Multibanda encendido." : L"Multibanda apagado."); }
            else if (t.tipo == 4) { p.esp.delay_on = !p.esp.delay_on; decir(p.esp.delay_on ? L"Delay activo." : L"Delay desactivado."); }
            else if (t.tipo == 5) { p.esp.rev_on = !p.esp.rev_on; decir(p.esp.rev_on ? L"Reverb activa." : L"Reverb desactivada."); }
            else { p.rv_on = !p.rv_on; decir(p.rv_on ? L"ReaVerb encendido." : L"ReaVerb apagado."); }
            return true;
        }
        if (vk == VK_INSERT) {
            g_ed.guardar_estado(); p.comps.push_back(Comp());
            decir(L"Compresor añadido a la cadena. Ahora la pista tiene " + std::to_wstring(n + 1) + L" compresores. Intro lo abre.");
            return true;
        }
        if (vk == VK_DELETE) {
            if (t.tipo == 1) {
                if (t.idx == 0) { decir(L"El primer compresor no se puede quitar; desactívalo con Control B."); return true; }
                g_ed.guardar_estado(); p.comps.erase(p.comps.begin() + (t.idx - 1));
                decir(L"Compresor quitado. Quedan " + std::to_wstring(n - 1) + L" compresores en la pista.");
                return true;
            }
            decir(L"El ecualizador, M-Proces, el multibanda, el delay, la reverb y el ReaVerb no se quitan de la cadena; desactívalos con Control B."); return true;
        }
        return false;
    };
    ventana_lista(g_win, L"Cadena de efectos de la pista", L"Cadena de efectos. Flechas eligen, Intro o Alt P abren los parámetros, Control B activa o desactiva, Insert añade un compresor y Suprimir quita el compresor elegido. Escape cierra.", items, tecla, sel);
    refrescar_clips();
    decir(L"Cadena cerrada.");
}

// I: ruteo de la pista, como en Reaper. Salida (mezcla o bus) y sidechain (qué pistas disparan su compresor).
static void cmd_ruteo() {
    int pi = pista_i();
    if (pi < 0 || pi >= (int)g_pr.pistas.size()) { decir(L"No hay pista elegida."); return; }
    GuardaPaso gp;
    Pista& p0 = g_pr.pistas[pi];
    auto alcanza = [&](int desde, int hasta) { int x = desde, pasos = 0; while (x >= 0 && pasos++ <= (int)g_pr.pistas.size()) { if (x == hasta) return true; const Pista& q = g_pr.pistas[x]; x = q.destino >= 0 ? q.destino : q.padre; } return false; };
    std::vector<int> cand;   // a dónde puede ir su audio: otra pista que no dependa de esta
    for (int k = 0; k < (int)g_pr.pistas.size(); k++) if (k != pi && !alcanza(k, pi)) cand.push_back(k);
    double pos0 = 0; for (size_t k = 0; k < cand.size(); k++) if (cand[k] == p0.destino) pos0 = (double)k + 1;
    auto dest_txt = [cand](double v) -> std::wstring {
        int n = (int)(v + 0.5); if (n <= 0 || n > (int)cand.size()) return L"mezcla principal";
        return L"pista " + std::to_wstring(cand[n - 1] + 1) + L", " + w(g_pr.pistas[cand[n - 1]].nombre); };
    std::vector<int> padres = cand;   // carpeta: cualquier pista que no dependa de esta
    double posp = 0; for (size_t k = 0; k < padres.size(); k++) if (padres[k] == p0.padre) posp = (double)k + 1;
    auto carp_txt = [padres](double v) -> std::wstring {
        int n = (int)(v + 0.5); if (n <= 0 || n > (int)padres.size()) return L"sin carpeta";
        return L"pista " + std::to_wstring(padres[n - 1] + 1) + L", " + w(g_pr.pistas[padres[n - 1]].nombre) + L", como carpeta"; };
    static const wchar_t* can_t[] = {L"estéreo", L"solo el canal izquierdo", L"solo el canal derecho", L"mono sumado"};
    std::vector<Desl> d = {{L"Salida de la pista, a dónde envía su audio", 0, (double)cand.size(), 1, pos0, dest_txt},
                           {L"Carpeta de esta pista", 0, (double)padres.size(), 1, posp, carp_txt},
                           {L"Canales de salida de esta pista", 0, 3, 1, (double)p0.canales, [](double v) { int n = (int)(v + 0.5); return std::wstring(can_t[n < 0 ? 0 : n > 3 ? 3 : n]); }}};
    std::vector<int> aux;   // destinos de envío auxiliar: otras pistas que no envían ni tienen salida a un bus
    for (int k = 0; k < (int)g_pr.pistas.size(); k++) if (k != pi && g_pr.pistas[k].destino < 0 && g_pr.pistas[k].envios.empty()) aux.push_back(k);
    auto env_de = [&](int k) -> Envio* { for (auto& e : g_pr.pistas[pi].envios) if (e.destino == k) return &e; return nullptr; };
    for (int k : aux) { Envio* e = env_de(k); d.push_back({L"Envío a la pista " + std::to_wstring(k + 1) + L", " + w(g_pr.pistas[k].nombre), -60, 6, 1, e ? e->nivel_db : -60, [](double v) { return v <= -59.5 ? std::wstring(L"apagado") : db_txt(v); }}); }
    std::vector<Casilla> cs; std::vector<int> pistas_sc;
    for (int k : aux) { Envio* e = env_de(k); cs.push_back({L"Envío a la pista " + std::to_wstring(k + 1) + L" antes del volumen de esta pista", e ? e->pre : false}); }
    size_t n_aux = aux.size(); std::vector<char> pre_loc; for (int k : aux) { Envio* e = env_de(k); pre_loc.push_back(e && e->pre); }
    for (int k = 0; k < (int)g_pr.pistas.size(); k++) if (k != pi) {
        pistas_sc.push_back(k);
        bool on = std::find(p0.sc.fuentes.begin(), p0.sc.fuentes.end(), k) != p0.sc.fuentes.end();
        cs.push_back({L"Sidechain: el compresor de esta pista escucha a la pista " + std::to_wstring(k + 1) + L", " + w(g_pr.pistas[k].nombre), on});
    }
    ventana_deslizadores(g_win, (L"Ruteo de la pista " + std::to_wstring(pi + 1) + L", " + w(p0.nombre)).c_str(), d, cs,
        [&](int i, double v) {
            gp.toca();
            if (i == 0) { int n = (int)(v + 0.5); g_pr.pistas[pi].destino = (n <= 0 || n > (int)cand.size()) ? -1 : cand[n - 1]; return; }
            if (i == 1) { int n = (int)(v + 0.5); int k = (n <= 0 || n > (int)padres.size()) ? -1 : padres[n - 1]; g_pr.pistas[pi].padre = k; if (k >= 0) g_pr.pistas[k].es_carpeta = true; return; }
            if (i == 2) { g_pr.pistas[pi].canales = (int)(v + 0.5); return; }
            int k = aux[i - 3]; auto& ev = g_pr.pistas[pi].envios; Envio* e = nullptr; for (auto& x : ev) if (x.destino == k) e = &x;
            if (v <= -59.5) { if (e) ev.erase(ev.begin() + (e - &ev[0])); return; }
            if (!e) { ev.push_back({k, v, pre_loc[i - 3] != 0}); } else e->nivel_db = v; },
        [&](int i, bool on) {
            gp.toca();
            if (i < (int)n_aux) { int k = aux[i]; pre_loc[i] = on; for (auto& x : g_pr.pistas[pi].envios) if (x.destino == k) x.pre = on; return; }
            i -= (int)n_aux; auto& f = g_pr.pistas[pi].sc.fuentes; int k = pistas_sc[i];
            f.erase(std::remove(f.begin(), f.end(), k), f.end()); if (on) f.push_back(k); });
    Pista& q = g_pr.pistas[pi];
    std::wstring res = L"Ruteo guardado. ";
    res += q.destino >= 0 ? L"Sale por la pista " + std::to_wstring(q.destino + 1) + L". " : L"Sale por la mezcla principal. ";
    res += q.padre >= 0 ? L"Está en la carpeta " + std::to_wstring(q.padre + 1) + L". " : L"Sin carpeta. ";
    res += std::wstring(L"Canales: ") + can_t[q.canales < 0 ? 0 : q.canales > 3 ? 3 : q.canales] + L". ";
    if (!q.envios.empty()) res += std::to_wstring(q.envios.size()) + L" envíos. ";
    decir(res + L"Control Z lo deshace.");
}
static void ayuda() { decir(L"Control Alt U busca actualizaciones ahora; el programa también las busca solo cada una hora a una hora y media y se actualiza cuando no estás trabajando. Mayús con flechas selecciona tiempo, L activa el bucle, I y O marcan el inicio y el final del bucle, M pone un marcador, corchetes saltan entre marcadores, Mayús R crea una región, R graba,  Alt Mayús R abre marcadores y regiones, Control Alt R exporta, Control Alt I elige el micrófono y el canal de entrada para grabar, Control Alt M dice los medidores del maestro y de cada pista, Control M abre el mezclador, F12 lista todos los comandos con su tecla, Control Alt K le da una tecla propia a cualquier comando, Control Alt C abre la configuración con deslizadores, Control Alt P hace la auto-prueba del programa, Control D duplica el clip, Control con corchetes recorta el clip hasta el cursor, Control A selecciona todo, Control Mayúsculas M mueve el clip al cursor, Control Mayúsculas U une los clips de la pista, Control Mayúsculas Suprimir borra la pista, el menú Clip procesa el clip solo, con M-Proces, ecualizador, eco, reverberación, ganancia y normalizar, y también lo repite, lo empuja la cantidad que elijas y le quita los silencios o el silencio de los bordes y le pone la puerta de ruido, Control Alt T cambia el tempo, el menú Clip ajusta la duración del clip sin cambiar el tono y Control B pega el cursor al pulso, Control Alt F da el informe de frecuencias y Control Alt B revisa si está listo para emitir, Alt S activa el imán, Escape quita la selección. Alt I importa audio. Barra espaciadora reproduce o detiene. Control T crea una pista. Control Z deshace, Control Y rehace. Control C, X y V copian, cortan y pegan el clip. Suprimir lo elimina. Control S guarda y Control Shift O abre un proyecto. Flechas mueven el cursor, con Control diez segundos y con Mayúsculas una décima. S divide el clip en el cursor. Control Mayúsculas J dice la duración y Control Mayúsculas T dónde estás y cuánto queda. Control I abre el ruteo de la pista, con carpeta y canales. F abre la cadena de efectos. Control Alt V aplica un preajuste de voz a la pista. Alt con flechas empuja el clip y Alt Mayúsculas con flechas corre el audio dentro del clip. Alt T abre el menú Pistas, y Alt A, Alt E, Alt C y Alt Y abren los menús Archivo, Edición, Clip y Ayuda. Tab cambia entre pistas y clips. Alt F4 sale."); }

static void abrir_menu(int indice) {   // Alt con la letra del menú: abre el menú para usarlo con el teclado
    HMENU mb = GetMenu(g_win); if (!mb) return;
    HMENU sub = GetSubMenu(mb, indice); if (!sub) return;
    RECT r{}; GetWindowRect(g_win, &r);
    SetForegroundWindow(g_win);
    int cmd = (int)TrackPopupMenu(sub, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, r.left + 40, r.top + 60, 0, g_win, nullptr);
    if (cmd > 0) PostMessageW(g_win, WM_COMMAND, (WPARAM)cmd, 0);
}
static WNDPROC g_viejo_lp, g_viejo_lc;
static LRESULT CALLBACK sub_lista(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    UINT m_orig = m; if (m == WM_SYSKEYDOWN) m = WM_KEYDOWN;   // las teclas con Alt llegan como SYSKEYDOWN; se tratan igual
    WNDPROC viejo = h == g_lp ? g_viejo_lp : g_viejo_lc;
    if (m == WM_KEYDOWN) g_ed.cursor = g_cur;   // el deshacer guarda el cursor junto con cada paso
    if (m == WM_KEYDOWN && !g_teclas.empty()) {   // primero las teclas que el usuario reasignó
        int mods = (GetKeyState(VK_CONTROL) & 0x8000 ? 1 : 0) + (GetKeyState(VK_MENU) & 0x8000 ? 2 : 0);
        int combo = (int)wp + 1000 * mods;
        for (auto& t : g_teclas) if (t.second == combo) { auto ac = acciones(); if (t.first >= 0 && t.first < (int)ac.size()) { ac[t.first].hacer(); return 0; } }
    }
    if (m == WM_KEYDOWN && wp == VK_SPACE && g_grab) { grabar_parar(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_SPACE) {
        bool ctrl = GetKeyState(VK_CONTROL) & 0x8000, sh = GetKeyState(VK_SHIFT) & 0x8000;
        if (g_toca && ctrl) { detener(false); decir(L"Pausa en " + pos_txt(g_cur) + L"."); }           // Control Espacio: pausa donde estás, para cortar
        else if (g_toca) { g_cur = g_inicio_rep; detener(false); decir(L"Detenido. Cursor en " + pos_txt(g_cur) + L"."); }   // Espacio: detiene y vuelve a donde empezó, como Reaper
        else if (ctrl && sh) cmd_quitar_marcas();     // Control Mayúsculas Espacio: quitar todas las marcas
        else if (ctrl) cmd_marcar_clip();             // Control Espacio: marcar o desmarcar el clip elegido
        else reproducir();
        return 0;
    }
    if (m == WM_KEYDOWN && (GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) {   // Alt y la letra del menú: Archivo, Edición, Clip, Pistas, Ayuda
        if (wp == 'A') { abrir_menu(0); return 0; }
        if (wp == 'E') { abrir_menu(1); return 0; }
        if (wp == 'C') { abrir_menu(2); return 0; }
        if (wp == 'T') { abrir_menu(3); return 0; }
        if (wp == 'Y') { abrir_menu(4); return 0; }
    }
    if (m == WM_CHAR && (wp == VK_SPACE || wp == 'a' || wp == 'A' || wp == 'd' || wp == 'D' || wp == 'w' || wp == 'W' || wp == '1' || wp == '2' || wp == 'i' || wp == 'I' || wp == 'o' || wp == 'O' || wp == 'b' || wp == 'B')) return 0;
    if (m == WM_KEYDOWN && (wp == VK_LEFT || wp == VK_RIGHT) && (GetKeyState(VK_MENU) & 0x8000)) {
        int pi = pista_i(), ci = clip_sel(); int64_t d = (int64_t)(0.010 * g_pr.sr);
        if (GetKeyState(VK_SHIFT) & 0x8000) {   // Alt+Mayús+flecha: desliza el audio dentro del clip
            if (g_ed.deslizar_clip(pi, ci, wp == VK_LEFT ? d : -d)) tras_editar(L"Contenido deslizado, sin mover el clip.");
            else decir(L"No se puede deslizar más: el clip ya llegó al borde de su audio.");
        } else if (g_ed.empujar_clip(pi, ci, wp == VK_LEFT ? -d : d)) { tras_editar(L"Clip empujado."); } else decir(L"No hay clip elegido.");
        return 0;
    }
    if (m == WM_KEYDOWN && (wp == VK_LEFT || wp == VK_RIGHT) && !(GetKeyState(VK_MENU) & 0x8000)) {
        bool ctrl = GetKeyState(VK_CONTROL) & 0x8000, sh = GetKeyState(VK_SHIFT) & 0x8000;
        if (sh && !ctrl) {   // Mayús+flecha: extiende la selección de tiempo, como Reaper
            if (!g_ed.hay_seleccion()) g_ancla = g_cur;
            int64_t n = std::max<int64_t>(0, std::min<int64_t>(g_cur + (int64_t)((wp == VK_LEFT ? -g_paso : g_paso) * g_pr.sr), (int64_t)g_pr.largo()));
            if (g_snap) n = g_ed.ajustar_rejilla(n, (int64_t)(g_paso * g_pr.sr));
            g_cur = n; g_ed.seleccionar(g_ancla, g_cur);
            decir(g_ed.hay_seleccion() ? L"Selección de " + pos_txt(g_ed.sel_ini) + L" a " + pos_txt(g_ed.sel_fin) + L", dura " + tiempo((double)(g_ed.sel_fin - g_ed.sel_ini) / g_pr.sr) + L"." : L"Sin selección, en " + pos_txt(g_cur) + L".");
            return 0;
        }
        double p = ctrl && !sh ? 10.0 : ctrl && sh ? 0.1 : g_paso;
        int64_t n = g_cur + (int64_t)((wp == VK_LEFT ? -p : p) * g_pr.sr); if (g_snap) n = g_ed.ajustar_rejilla(std::max<int64_t>(0, n), (int64_t)(g_paso * g_pr.sr));
        mover_cursor(n); return 0;
    }
    if (m == WM_KEYDOWN && wp == 'R' && !(GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { if (g_grab) grabar_parar(); else grabar_empezar(); return 0; }   // R y Control R graban (provisional)
    if (m == WM_KEYDOWN && wp == 'I' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_bucle_inicio(); return 0; }
    if (m == WM_KEYDOWN && wp == 'O' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_bucle_fin(); return 0; }
    if (m == WM_KEYDOWN && wp == 'B' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { cmd_efectos_pista(); return 0; }
    if (m == WM_KEYDOWN && wp == 'A' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) { cmd_analizar_clip(); return 0; }
    if (m == WM_KEYDOWN && wp == 'L' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { g_ed.bucle = !g_ed.bucle; decir(g_ed.bucle ? (g_ed.hay_seleccion() ? L"Bucle activado, repite la selección." : L"Bucle activado. Haz una selección con Mayús y flechas.") : L"Bucle desactivado."); return 0; }
    if (m == WM_KEYDOWN && wp == 'S' && (GetKeyState(VK_MENU) & 0x8000)) { g_snap = !g_snap; decir(g_snap ? L"Imán a la rejilla activado, paso de " + std::to_wstring((int)(g_paso * 1000)) + L" milisegundos." : L"Imán desactivado."); return 0; }
    if (m == WM_KEYDOWN && wp == 'M' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) {
        if (GetKeyState(VK_SHIFT) & 0x8000) { if (g_ed.marcador_quitar_cerca(g_cur)) decir(L"Marcador más cercano eliminado."); else decir(L"No hay marcadores."); return 0; }
        int i = g_ed.marcador_agregar(g_cur); decir(L"Marcador " + w(g_ed.pr.marcadores[i].second) + L" en " + pos_txt(g_cur) + L"."); return 0; }
    if (m == WM_KEYDOWN && (wp == VK_OEM_4 || wp == VK_OEM_6) && !(GetKeyState(VK_CONTROL) & 0x8000)) {
        int64_t b = g_ed.marcador_siguiente(g_cur, wp == VK_OEM_6 ? 1 : -1);
        if (b < 0) decir(wp == VK_OEM_6 ? L"No hay más marcadores hacia adelante." : L"No hay más marcadores hacia atrás."); else { for (auto& mk : g_ed.pr.marcadores) if (mk.first == b) { mover_cursor(b, (w(mk.second) + L", ").c_str()); break; } }
        return 0; }
    if (m == WM_KEYDOWN && wp == 'R' && (GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { int i = g_ed.region_desde_seleccion(""); decir(i < 0 ? L"Primero haz una selección con Mayús y flechas." : L"Región " + w(g_ed.pr.regiones[i].nombre) + L" creada con la selección."); return 0; }
    if (m == WM_KEYDOWN && wp == VK_ESCAPE) { if (g_ed.hay_seleccion()) { g_ed.seleccionar(0, 0); decir(L"Selección quitada."); } return 0; }
    if (m == WM_KEYDOWN && wp == 'U' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { act_buscar_ahora(); return 0; }
    if (m == WM_KEYDOWN && wp == 'G' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_movimiento(); return 0; }
    if (m == WM_KEYDOWN && wp == 'I' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_entrada(); return 0; }
    if (m == WM_KEYDOWN && wp == 'V' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_presets_voz(); return 0; }
    if (m == WM_KEYDOWN && wp == 'M' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_niveles(); return 0; }
    if (m == WM_KEYDOWN && wp == 'M' && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { cmd_mezclador(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_F12) { cmd_comandos(); return 0; }
    if (m == WM_KEYDOWN && wp == 'K' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_teclas(); return 0; }
    if (m == WM_KEYDOWN && wp == 'C' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_config(); return 0; }
    if (m == WM_KEYDOWN && wp == 'P' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_autoprueba(); return 0; }
    if (m == WM_KEYDOWN && wp == 'X' && (GetKeyState(VK_CONTROL) & 0x8000) && h == g_lp) { cmd_del_pista(); return 0; }
    if (m == WM_KEYDOWN && wp == 'A' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { cmd_marcar_en_cursor(); return 0; }
    if (m == WM_KEYDOWN && wp == 'D' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { cmd_item_cursor(); return 0; }
    if (m == WM_KEYDOWN && wp == '1' && !(GetKeyState(VK_CONTROL) & 0x8000)) { cmd_corte_inicio(); return 0; }
    if (m == WM_KEYDOWN && wp == '2' && !(GetKeyState(VK_CONTROL) & 0x8000)) { cmd_corte_fin(); return 0; }
    if (m == WM_KEYDOWN && wp == 'W' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_ir_grabacion(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_F6) { cmd_reproducir_clip(); return 0; }
    if (m == WM_KEYDOWN && wp == '0' && (GetKeyState(VK_CONTROL) & 0x8000)) { cmd_ver_todo(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_F7) { cmd_armar_pista(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_F8) { cmd_monitor(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_RIGHT && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_marca_siguiente(1); return 0; }
    if (m == WM_KEYDOWN && wp == VK_LEFT && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_marca_siguiente(-1); return 0; }
    if (m == WM_KEYDOWN && wp == 'D' && (GetKeyState(VK_CONTROL) & 0x8000)) { int i = pista_i(), c = clip_sel(); if (g_ed.duplicar_clip(i, c)) tras_editar(L"Clip duplicado a continuación."); else decir(L"No hay clip elegido."); return 0; }
    if (m == WM_KEYDOWN && (wp == VK_OEM_4 || wp == VK_OEM_6) && (GetKeyState(VK_CONTROL) & 0x8000)) {
        int i = pista_i(), c = clip_sel(); bool ini = wp == VK_OEM_4;
        if (g_ed.recortar_clip(i, c, g_cur, ini)) tras_editar(ini ? L"Inicio del clip recortado." : L"Final del clip recortado.");
        else decir(L"El cursor tiene que estar dentro del clip."); return 0; }
    if (m == WM_KEYDOWN && wp == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) { g_ed.seleccionar(0, (int64_t)g_pr.largo()); decir(L"Todo seleccionado, " + tiempo((double)g_pr.largo() / g_pr.sr) + L"."); return 0; }
    if (m == WM_KEYDOWN && wp == 'M' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_mezclar_todo(); return 0; }
    if (m == WM_KEYDOWN && wp == 'M' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { int i = pista_i(), c = clip_sel(); if (g_ed.mover_clip(i, c, g_cur)) tras_editar(L"Clip movido al cursor."); else decir(L"No hay clip elegido."); return 0; }
    if (m == WM_KEYDOWN && wp == 'U' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { int n = g_ed.unir_clips(pista_i()); if (n > 1) tras_editar(L"Clips unidos en uno solo."); else decir(L"Esa pista no tiene dos clips para unir."); return 0; }
    if (m == WM_KEYDOWN && wp == VK_DELETE && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) { cmd_del_pista(); return 0; }
    if (m == WM_KEYDOWN && wp == 'F' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_informe_frec(); return 0; }
    if (m == WM_KEYDOWN && wp == 'F' && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { cmd_repetir_efecto(); return 0; }
    if (m == WM_KEYDOWN && wp == 'B' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_emitir(); return 0; }
    if (m == WM_KEYDOWN && wp == 'T' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_tempo(); return 0; }
    if (m == WM_KEYDOWN && wp == 'B' && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { cmd_cursor_pulso(); return 0; }
    if (m == WM_KEYDOWN && wp == 'R' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000)) { cmd_exportar(); return 0; }
    if (m == WM_KEYDOWN && wp == 'R' && (GetKeyState(VK_SHIFT) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000) && !(GetKeyState(VK_CONTROL) & 0x8000)) { cmd_gestor(); return 0; }
    if (m == WM_KEYDOWN && wp == VK_HOME) { mover_cursor(0, L"Inicio. "); return 0; }
    if (m == WM_KEYDOWN && wp == VK_END) { mover_cursor((int64_t)g_pr.largo(), L"Final. "); return 0; }
    if (m == WM_KEYDOWN && wp == 'F' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_cadena(); return 0; }   // F: cadena de efectos de la pista
    if (m == WM_KEYDOWN && wp == 'I' && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_ruteo(); return 0; }   // Control I: ruteo de la pista; la I sola queda para el bucle
    if (m == WM_KEYDOWN && wp == 'S' && !(GetKeyState(VK_CONTROL) & 0x8000)) { cmd_dividir(); return 0; }
    if (m == WM_KEYDOWN && (wp == VK_OEM_COMMA || wp == VK_OEM_PERIOD) && !(GetKeyState(VK_CONTROL) & 0x8000)) {
        int64_t b = g_ed.siguiente_borde(g_cur, wp == VK_OEM_PERIOD ? 1 : -1);
        if (b < 0) decir(wp == VK_OEM_PERIOD ? L"No hay más bordes de clip hacia adelante." : L"No hay más bordes de clip hacia atrás.");
        else mover_cursor(b, L"Borde en ");
        return 0;
    }
    if (m == WM_KEYDOWN && wp == 'T' && !(GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) { cmd_toma((GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1); return 0; }
    if (m == WM_KEYDOWN && wp == 'J' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) { cmd_duracion(); return 0; }
    if (m == WM_KEYDOWN && wp == 'T' && (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) { cmd_queda(); return 0; }
    if (m == WM_KEYDOWN && wp == 'T' && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_SHIFT) & 0x8000)) { nueva_pista(); return 0; }
    LRESULT r = CallWindowProcW(viejo, h, m_orig, wp, lp);
    if (h == g_lp && (m == WM_KEYUP || m == WM_LBUTTONUP) ) refrescar_clips();
    return r;
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_SIZE: { RECT r; GetClientRect(h, &r); int hh = (r.bottom - 30) / 2; MoveWindow(g_lp, 10, 10, r.right - 20, hh, TRUE); MoveWindow(g_lc, 10, 20 + hh, r.right - 20, hh, TRUE); return 0; }
    case WM_COMMAND: g_ed.cursor = g_cur;
        switch (LOWORD(wp)) {
        case M_COLCHON: cmd_colchon(); break;
        case M_NORMA: cmd_norma(); break;
        case M_IGUALAR: cmd_igualar_sonoridad(); break;
        case M_ANALIZAR_MEZCLA: cmd_analizar_mezcla(); break;
        case M_COMPARAR_PROGRAMA: cmd_comparar_programa(); break;
        // items de menu que existian pero no hacian nada al elegirlos
        case M_ANALIZAR_CLIP: cmd_analizar_clip(); break;
        case M_BUCLE_INI: cmd_bucle_inicio(); break;
        case M_BUCLE_FIN: cmd_bucle_fin(); break;
        case M_CLIP_CORO: cmd_clip_coro(); break;
        case M_CLIP_EXCITER: cmd_clip_exciter(); break;
        case M_CLIP_MONO: cmd_convertir_mono(); break;
        case M_CLIP_SAT: cmd_clip_saturacion(); break;
        case M_REPETIR_EFECTO: cmd_repetir_efecto(); break;
        case M_TOMA_ELEGIR: cmd_toma_elegir(); break;
        case M_TOMA_ORIGINAL: cmd_toma_original(); break;
        case M_WIPE: cmd_insertar_wipe(); break;
        case M_WIPE_CARPETA: cmd_carpeta_wipes(); break;
        case M_IMPORTAR: importar(); break; case M_REPRODUCIR: reproducir(); break; case M_DETENER: detener(true); break;
        case M_NUEVA_PISTA: nueva_pista(); break;
        case M_DELPISTA: cmd_del_pista(); break; case M_CONGELAR: cmd_congelar(true); break; case M_DESCONGELAR: cmd_congelar(false); break;
        case M_PLANTILLA_GUARDAR: cmd_plantilla_guardar(); break; case M_PLANTILLA_NUEVA: cmd_plantilla_nueva(); break;
        case M_CLIP_MPROC: cmd_clip_mproces(); break; case M_CLIP_EQ: cmd_clip_eq(); break; case M_CLIP_ECO: cmd_clip_eco(); break;
        case M_CLIP_REV: cmd_clip_reverb(); break; case M_CLIP_GAN: cmd_clip_ganancia(); break; case M_CLIP_NORM: cmd_clip_normalizar(); break;
        case M_REPETIR: cmd_repetir_clip(); break; case M_EMPUJE: cmd_empuje(); break;
        case M_CLIP_SILENCIOS: cmd_clip_silencios(); break; case M_CLIP_BORDES: cmd_clip_bordes(); break;
        case M_CLIP_PUERTA: cmd_clip_puerta(); break; case M_CLIP_PULSOS: cmd_clip_pulsos(); break;
        case M_CLIP_DURACION: cmd_clip_duracion(); break;
        case M_CLIP_RUIDO: cmd_clip_ruido(); break;
        case M_CLIP_SEPARAR_VOCES: cmd_clip_separar_voces(); break; case M_CLIP_QUITAR_VOZ: cmd_clip_quitar_voz(); break;
        case M_PISTA_RUIDO: cmd_pista_ruido(); break;
        case M_CLIP_MARCADORES: cmd_clip_marcadores(); break; case M_CLIP_CRUZADO: cmd_clip_cruzado(); break;
        case M_CLIP_A_MARCADOR: cmd_clip_a_marcador(); break; case M_MEZCLAR_TODO: cmd_mezclar_todo(); break;
        case M_TONO: cmd_tono_prueba(); break; case M_ACERCA: cmd_acerca(); break; case M_ARMAR: cmd_armar_pista(); break; case M_TOMA_ARCHIVO: cmd_toma_archivo(); break;
        case M_TOMA_DUPLICAR: cmd_toma_duplicar(); break; case M_TOMA_BORRAR: cmd_toma_borrar(); break;
        case M_PISTA_SILENCIOS: cmd_pista_silencios(); break; case M_TEMPO: cmd_tempo(); break; case M_CURSOR_PULSO: cmd_cursor_pulso(); break; case M_DIVIDIR: cmd_dividir(); break; case M_UNDO: cmd_undo(); break; case M_REDO: cmd_redo(); break; case M_COPIAR: cmd_copiar(); break; case M_CORTAR: cmd_cortar(); break; case M_PEGAR: cmd_pegar(); break; case M_BORRAR: cmd_borrar(); break; case M_GUARDAR: cmd_guardar(); break; case M_ABRIR: cmd_abrir(); break; case M_AYUDA: ayuda(); break; case M_SALIR: DestroyWindow(h); break;
        case M_CASCADA: g_ed.cascada = (g_ed.cascada + 1) % 3; decir(L"Edición en cascada: " + std::wstring(g_ed.cascada == 0 ? L"apagada." : g_ed.cascada == 1 ? L"una pista." : L"todas las pistas.")); break;
        case M_TOMA: cmd_toma(1); break;
        case M_COMP: cmd_compresor(); break;
        case M_AJUSTES: cmd_ajustes(); break;
        case M_NUEVO: cmd_nuevo(); break; case M_GUARDAR_COMO: cmd_guardar_como(); break; case M_RENOMBRAR: cmd_renombrar(); break;
        case M_BUS: cmd_bus(); break;
        case M_HUECO: cmd_hueco(); break;
        case M_DUPISTA: cmd_dupista(); break;
        case M_CERRAR: cmd_cerrar(); break;
        case ID_PISTAS: if (HIWORD(wp) == LBN_SELCHANGE) { refrescar_clips(); int i = (int)SendMessageW(g_lp, LB_GETCURSEL, 0, 0); if (i >= 0) decir(L"Pista " + std::to_wstring(i + 1)); } break;
        }
        return 0;
    case MM_WOM_DONE: if (g_ed.bucle && g_ed.hay_seleccion()) { g_cur = g_ed.sel_ini; g_en_bucle = true; reproducir(); g_en_bucle = false; return 0; } g_cur = (int64_t)g_pr.largo(); detener(false); decir(L"Fin."); return 0;
    case WM_SETFOCUS: SetFocus(g_lp); return 0;
    case WM_CLOSE: if (seguro_continuar()) DestroyWindow(h); return 0;
    case WM_ACT: act_mensaje(lp); return 0;
    case MM_WIM_DATA: { WAVEHDR* hh = (WAVEHDR*)lp; if (hh->dwUser == 1) monitor_datos(hh); else grabar_datos(hh); return 0; }
    case WM_TIMER:
        if (wp >= 2 && wp <= 4) { act_timer(wp); return 0; }
        if (g_toca && g_wo) { MMTIME t{}; t.wType = TIME_SAMPLES; if (waveOutGetPosition(g_wo, &t, sizeof t) == MMSYSERR_NOERROR && t.wType == TIME_SAMPLES) g_cur = g_inicio_rep + (int64_t)t.u.sample; }
        if (g_toca && g_cfg.aviso_s > 0) {
            int64_t seg = (g_cur - g_inicio_rep) / std::max(1, g_pr.sr);
            if (seg >= g_aviso_ult + g_cfg.aviso_s) {
                g_aviso_ult = seg;
                decir(ol::aviso_tiempo((double)seg, (double)g_pr.largo() / std::max(1, g_pr.sr)));
            }
        }
        return 0;
    case WM_DESTROY: grabar_parar(); monitor_entrada_cerrar(); monitor_cerrar(); detener(false); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int sw) {
    voz_iniciar();
    config_cargar();
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = L"OLEditor"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    HMENU mb = CreateMenu(), a = CreatePopupMenu(), p = CreatePopupMenu(), y = CreatePopupMenu(), e = CreatePopupMenu(), cl = CreatePopupMenu();
    AppendMenuW(a, MF_STRING, M_NUEVO, L"&Nuevo proyecto\tCtrl+N"); AppendMenuW(a, MF_STRING, M_GUARDAR_COMO, L"Guardar proyecto &como...\tCtrl+Alt+S"); AppendMenuW(a, MF_STRING, M_IMPORTAR, L"&Importar audio\tAlt+I"); AppendMenuW(a, MF_STRING, M_ABRIR, L"&Abrir proyecto...\tCtrl+Shift+O"); AppendMenuW(a, MF_STRING, M_GUARDAR, L"&Guardar proyecto\tCtrl+S"); AppendMenuW(a, MF_STRING, M_SALIR, L"&Salir\tAlt+F4");
    AppendMenuW(p, MF_STRING, M_RENOMBRAR, L"&Renombrar la pista...\tCtrl+Shift+R"); AppendMenuW(p, MF_STRING, M_AJUSTES, L"&Ajustes de la pista con deslizadores: volumen, panorama y ecualizador...\tCtrl+Alt+E"); AppendMenuW(p, MF_STRING, M_COMP, L"&Compresor con sidechain, bajar la música cuando habla la voz...\tAlt+P"); AppendMenuW(p, MF_STRING, M_NUEVA_PISTA, L"&Nueva pista\tCtrl+T"); AppendMenuW(p, MF_STRING, M_BUS, L"&Enviar esta pista a otra pista (bus), recorre las opciones"); AppendMenuW(p, MF_STRING, M_DUPISTA, L"Du&plicar esta pista con sus clips y ajustes"); AppendMenuW(p, MF_STRING, M_REPRODUCIR, L"&Reproducir\tEspacio"); AppendMenuW(p, MF_STRING, M_DETENER, L"&Detener");
    // comandos de pista que la lista de comandos ya anunciaba como menú Pistas
    AppendMenuW(p, MF_STRING, M_CONGELAR, L"Congelar la pista con los efectos aplicados");
    AppendMenuW(p, MF_STRING, M_DESCONGELAR, L"Descongelar la pista");
    AppendMenuW(p, MF_STRING, M_PLANTILLA_GUARDAR, L"Guardar esta pista como plantilla");
    AppendMenuW(p, MF_STRING, M_PLANTILLA_NUEVA, L"Nueva pista desde una plantilla");
    AppendMenuW(p, MF_STRING, M_PISTA_RUIDO, L"Reducir el ruido de toda la pista");
    AppendMenuW(p, MF_STRING, M_PISTA_SILENCIOS, L"Quitar los silencios de toda la pista");
    AppendMenuW(p, MF_STRING, M_MEZCLAR_TODO, L"Mezclar todas las pistas en una nueva\tCtrl+Shift+M");
    AppendMenuW(p, MF_STRING, M_COLCHON, L"Poner la música de fondo bajo la voz (colchón)");
    AppendMenuW(p, MF_STRING, M_NORMA, L"Elegir la norma de emisión");
    AppendMenuW(p, MF_STRING, M_IGUALAR, L"Igualar la sonoridad de los clips a la norma");
    AppendMenuW(p, MF_STRING, M_ANALIZAR_MEZCLA, L"Analizar la mezcla completa");
    AppendMenuW(p, MF_STRING, M_COMPARAR_PROGRAMA, L"Comparar con la duración del programa");
    AppendMenuW(e, MF_STRING, M_BUCLE_INI, L"Marcar el &inicio del bucle en el cursor\tI"); AppendMenuW(e, MF_STRING, M_BUCLE_FIN, L"Marcar el &final del bucle en el cursor\tO"); AppendMenuW(e, MF_STRING, M_DIVIDIR, L"&Dividir el clip en el cursor\tS"); AppendMenuW(e, MF_STRING, M_UNDO, L"&Deshacer\tCtrl+Z"); AppendMenuW(e, MF_STRING, M_REDO, L"&Rehacer\tCtrl+Y"); AppendMenuW(e, MF_STRING, M_CORTAR, L"Cor&tar clip\tCtrl+X"); AppendMenuW(e, MF_STRING, M_COPIAR, L"&Copiar clip\tCtrl+C"); AppendMenuW(e, MF_STRING, M_PEGAR, L"&Pegar clip\tCtrl+V"); AppendMenuW(e, MF_STRING, M_BORRAR, L"&Eliminar clip\tSuprimir"); AppendMenuW(e, MF_STRING, M_CASCADA, L"Edición en cas&cada (borrar o pegar mueve los clips de atrás)"); AppendMenuW(e, MF_STRING, M_TOMA, L"&Toma siguiente del clip\tT"); AppendMenuW(e, MF_STRING, M_HUECO, L"Insertar un &hueco de 5 segundos en el cursor"); AppendMenuW(e, MF_STRING, M_CERRAR, L"Cerrar los huecos de la pista (juntar los clips)");
    AppendMenuW(y, MF_STRING, M_AYUDA, L"&Teclas"); AppendMenuW(y, MF_STRING, M_ACERCA, L"&Acerca de");
    AppendMenuW(cl, MF_STRING, M_CLIP_MPROC, L"&M-Proces sobre el clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_EQ, L"&Ecualizador sobre el clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_ECO, L"&Eco sobre el clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_REV, L"&Reverberación sobre el clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_GAN, L"&Ganancia del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_NORM, L"&Normalizar el clip a una sonoridad...");
    AppendMenuW(cl, MF_STRING, M_REPETIR, L"Repetir el clip &varias veces...");
    AppendMenuW(cl, MF_STRING, M_EMPUJE, L"&Empujar: cantidad en milisegundos...");
    AppendMenuW(cl, MF_STRING, M_CLIP_SILENCIOS, L"&Silencios del clip: quitarlos o solo partir...");
    AppendMenuW(cl, MF_STRING, M_CLIP_BORDES, L"Recortar el silencio de los &bordes del clip");
    AppendMenuW(cl, MF_STRING, M_CLIP_PUERTA, L"&Puerta de ruido del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_PULSOS, L"Ajustar el clip a la rejilla de &pulsos");
    AppendMenuW(cl, MF_STRING, M_CLIP_DURACION, L"Ajustar la &duración del clip sin cambiar el tono...");
    AppendMenuW(cl, MF_STRING, M_CLIP_RUIDO, L"&Reducir el ruido del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_SEPARAR_VOCES, L"Sep&arar la voz del fondo en dos pistas...");
    AppendMenuW(cl, MF_STRING, M_CLIP_QUITAR_VOZ, L"&Quitar la voz principal del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_MARCADORES, L"Dividir el clip en los &marcadores");
    AppendMenuW(cl, MF_STRING, M_CLIP_CRUZADO, L"Fundido &cruzado con el clip siguiente...");
    AppendMenuW(cl, MF_STRING, M_CLIP_A_MARCADOR, L"Ajustar el clip al &marcador más cercano");
    AppendMenuW(cl, MF_STRING, M_TONO, L"Insertar un &tono de prueba...");
    AppendMenuW(cl, MF_STRING, M_WIPE, L"Insertar un &wipe...");
    AppendMenuW(cl, MF_STRING, M_WIPE_CARPETA, L"Abrir la carpeta de &wipes");
    AppendMenuW(cl, MF_STRING, M_TOMA_ORIGINAL, L"Volver al audio &original del clip");
    AppendMenuW(cl, MF_STRING, M_ANALIZAR_CLIP, L"&Analizar el clip: pico, promedio y sonoridad\tCtrl+Mayús+A");
    AppendMenuW(cl, MF_STRING, M_CLIP_SAT, L"&Saturación del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_CORO, L"&Coro del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_EXCITER, L"&Exciter de agudos del clip...");
    AppendMenuW(cl, MF_STRING, M_CLIP_MONO, L"Convertir el clip a &mono");
    AppendMenuW(cl, MF_STRING, M_TOMA_ELEGIR, L"Tomas: &elegir la toma activa...");
    AppendMenuW(cl, MF_STRING, M_REPETIR_EFECTO, L"Repetir el último efecto en este clip\tCtrl+F");
    AppendMenuW(cl, MF_STRING, M_TOMA_ARCHIVO, L"Tomas: agregar un &archivo como alternativa...");
    AppendMenuW(cl, MF_STRING, M_TOMA_DUPLICAR, L"Tomas: duplicar el audio actual como alternativa");
    AppendMenuW(cl, MF_STRING, M_TOMA_BORRAR, L"Tomas: &borrar la toma activa");
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)a, L"&Archivo"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)e, L"&Edición"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)cl, L"&Clip"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)p, L"Pis&tas"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)y, L"A&yuda");
    g_win = CreateWindowExW(0, L"OLEditor", NOMBRE, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 900, 600, nullptr, mb, hi, nullptr);
    g_lp = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"Pistas", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY, 0, 0, 10, 10, g_win, (HMENU)ID_PISTAS, hi, nullptr);
    g_lc = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"Clips de la pista", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY, 0, 0, 10, 10, g_win, (HMENU)ID_CLIPS, hi, nullptr);
    g_viejo_lp = (WNDPROC)SetWindowLongPtrW(g_lp, GWLP_WNDPROC, (LONG_PTR)sub_lista); g_viejo_lc = (WNDPROC)SetWindowLongPtrW(g_lc, GWLP_WNDPROC, (LONG_PTR)sub_lista);
    ACCEL ac[] = {{FCONTROL | FVIRTKEY, 'T', M_NUEVA_PISTA}, {FALT | FVIRTKEY, 'P', M_COMP}, {FCONTROL | FVIRTKEY, 'N', M_NUEVO}, {FCONTROL | FALT | FVIRTKEY, 'S', M_GUARDAR_COMO}, {FCONTROL | FSHIFT | FVIRTKEY, 'R', M_RENOMBRAR}, {FCONTROL | FALT | FVIRTKEY, 'E', M_AJUSTES}, {FCONTROL | FALT | FVIRTKEY, 'D', M_COMP}, {FALT | FVIRTKEY, 'I', M_IMPORTAR}, {FCONTROL | FVIRTKEY, 'Z', M_UNDO}, {FCONTROL | FVIRTKEY, 'Y', M_REDO}, {FCONTROL | FVIRTKEY, 'C', M_COPIAR}, {FCONTROL | FVIRTKEY, 'X', M_CORTAR}, {FCONTROL | FVIRTKEY, 'V', M_PEGAR}, {FVIRTKEY, VK_DELETE, M_BORRAR}, {FCONTROL | FVIRTKEY, 'S', M_GUARDAR}, {FCONTROL | FSHIFT | FVIRTKEY, 'O', M_ABRIR}};
    HACCEL ha = CreateAcceleratorTableW(ac, 16);
    SetTimer(g_win, 1, 100, nullptr);
    act_iniciar(g_win, []() { return g_toca || g_grab || g_ed.modificado; }, [](const std::wstring& t) { decir(t); }, GetCommandLineW());
    ShowWindow(g_win, sw); SendMessageW(g_win, WM_SIZE, 0, 0); SetFocus(g_lp);
    decir(L"OL Producciones Editor. Alt I para importar audio. F1 para ayuda.");
    MSG ms;
    while (GetMessageW(&ms, nullptr, 0, 0)) {
        if (ms.message == WM_KEYDOWN && ms.wParam == VK_F1) { ayuda(); continue; }
        if (TranslateAcceleratorW(g_win, ha, &ms)) continue;
        if (IsDialogMessageW(g_win, &ms)) continue;
        TranslateMessage(&ms); DispatchMessageW(&ms);
    }
    voz_cerrar();
    return 0;
}
