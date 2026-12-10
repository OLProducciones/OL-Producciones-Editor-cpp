// Auto-prueba del programa: revisa por dentro que lo importante sigue funcionando.
#include "instalador.h"
#include <chrono>
#include <thread>
#include "paquete.h"
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace ol {

// ---------- auto-prueba ----------

static Audio tono(double seg, double amp, double hz, int sr) {
    Audio a; a.sr = sr; size_t n = (size_t)(seg * sr); a.d.assign(n * 2, 0.f);
    for (size_t i = 0; i < n; i++) { float v = (float)(amp * std::sin(2 * M_PI * hz * i / sr)); a.d[2 * i] = a.d[2 * i + 1] = v; }
    return a;
}

static bool cerca(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

static void agregar(std::vector<PruebaAuto>& v, const std::string& nombre, bool bien, const std::string& detalle = "") {
    v.push_back({nombre, bien, detalle});
}

std::vector<PruebaAuto> auto_prueba(const std::string& carpeta_temporal) {
    std::vector<PruebaAuto> v;
    std::error_code ec;
    std::filesystem::path base = std::filesystem::path(carpeta_temporal) / "ol-autoprueba";
    std::filesystem::remove_all(base, ec); std::filesystem::create_directories(base, ec);

    // 1) huella sha256 contra un valor conocido
    {
        const char* t = "abc";
        agregar(v, "Huella de verificación (sha256)",
                sha256_hex((const uint8_t*)t, 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    }
    // 2) comparación de versiones
    agregar(v, "Comparación de versiones", version_comparar("0.8.3", "0.8.10") < 0 && version_comparar("v0.9", "0.9.0") == 0 &&
            version_comparar("1.0", "0.9.9") > 0);
    // 3) configuración: se guarda y se vuelve a leer igual
    {
        Config c; c.paso_s = 0.05; c.hueco_s = 3.5; c.limite_master = -3; c.intervalo_min = 45; c.modo_teclas = 1; c.teclas = {{2, 'R'}};
        Config d; bool ok = config_leer(config_serializar(c), d);
        agregar(v, "Configuración: se guarda y se lee igual", ok && d.paso_s == 0.05 && d.hueco_s == 3.5 && d.limite_master == -3 &&
                d.intervalo_min == 45 && d.modo_teclas == 1 && d.teclas.size() == 1);
    }
    // 4) WAV: se escribe y se vuelve a leer con las mismas muestras
    {
        Audio a = tono(0.5, 0.5, 440, 44100);
        std::string err, ruta = (base / "prueba.wav").string();
        bool ok = escribir_wav(ruta, a, err);
        Audio b; bool ok2 = ok && leer_wav(ruta, b, err);
        double dif = 0;
        if (ok2 && b.frames() == a.frames()) for (size_t i = 0; i < a.d.size(); i++) dif = std::max(dif, (double)std::fabs(a.d[i] - b.d[i]));
        agregar(v, "WAV: se escribe y se lee igual", ok2 && b.sr == a.sr && b.frames() == a.frames() && dif < 1e-4,
                dif >= 1e-4 ? "diferencia " + std::to_string(dif) : "");
    }
    // 5) exportar en 24 bits y volver a leer
    {
        Audio a = tono(0.3, 0.4, 300, 44100);
        std::string err, ruta = (base / "prueba24.wav").string();
        bool ok = exportar_wav(ruta, a, 24, err);
        Audio b; bool ok2 = ok && leer_wav(ruta, b, err);
        agregar(v, "Exportar WAV de 24 bits", ok2 && b.frames() == a.frames() && b.sr == 44100);
    }
    // 6) proyecto: se guarda y se vuelve a abrir con lo mismo
    {
        Proyecto p; p.sr = 44100;
        Pista t1; t1.nombre = "Voz"; auto src = std::make_shared<Audio>(tono(1.0, 0.3, 220, 44100));
        Clip c; c.fuente = src; c.inicio = 0; c.largo = src->frames(); c.gan_db = -3; c.nombre = "voz.wav";
        t1.clips.push_back(c); t1.vol_db = -2; t1.pan = 0.2; t1.mb_on = true;
        Pista t2; t2.nombre = "Música"; t2.padre = -1; t2.canales = 1;
        p.pistas = {t1, t2};
        p.marcadores = {{4410, "entrada"}}; p.regiones = {{0, 22050, "bloque"}}; p.limite_master = -1.5;
        std::string err; bool ok = guardar_proyecto(p, (base / "proyecto").string(), err);
        Proyecto q; bool ok2 = ok && abrir_proyecto(q, (base / "proyecto").string(), err);
        bool igual = ok2 && q.pistas.size() == 2 && q.pistas[0].clips.size() == 1 && q.pistas[0].nombre == "Voz" &&
                     cerca(q.pistas[0].vol_db, -2, 1e-6) && cerca(q.pistas[0].pan, 0.2, 1e-6) && q.pistas[1].canales == 1 &&
                     q.marcadores.size() == 1 && q.regiones.size() == 1 && cerca(q.limite_master, -1.5, 1e-6) &&
                     q.pistas[0].clips[0].largo == t1.clips[0].largo && q.pistas[0].mb_on;
        agregar(v, "Proyecto: se guarda y se vuelve a abrir", igual, igual ? "" : ("error: " + err));
    }
    // 7) la mezcla respeta el mute y el solo
    {
        Proyecto p; p.sr = 44100; p.fx_on = false;
        Pista a; auto s1 = std::make_shared<Audio>(tono(0.2, 0.25, 500, 44100));
        Clip c1; c1.fuente = s1; c1.largo = s1->frames(); a.clips.push_back(c1);
        Pista b; auto s2 = std::make_shared<Audio>(tono(0.2, 0.25, 700, 44100));
        Clip c2; c2.fuente = s2; c2.largo = s2->frames(); b.clips.push_back(c2);
        p.pistas = {a, b};
        Audio m1 = p.mezcla();
        p.pistas[1].mute = true; Audio m2 = p.mezcla();
        p.pistas[1].mute = false; p.pistas[1].solo = true; Audio m3 = p.mezcla();
        auto pico = [](const Audio& x) { double m = 0; for (float f : x.d) m = std::max(m, (double)std::fabs(f)); return m; };
        agregar(v, "Mezcla: respeta mute y solo", pico(m1) > 0.4 && cerca(pico(m2), 0.25, 0.02) && cerca(pico(m3), 0.25, 0.02));
    }
    // 8) el limitador maestro no deja pasar el techo
    {
        Proyecto p; p.sr = 44100; p.fx_on = true; p.limite_master = -6;
        Pista a; auto s = std::make_shared<Audio>(tono(0.4, 0.9, 200, 44100));
        Clip c; c.fuente = s; c.largo = s->frames(); a.clips.push_back(c); p.pistas = {a};
        Audio m = p.mezcla();
        double pico = 0; for (float f : m.d) pico = std::max(pico, (double)std::fabs(f));
        double db = 20 * std::log10(pico + 1e-12);
        agregar(v, "Limitador maestro: no pasa el techo", db <= -5.5, "quedó en " + std::to_string(db) + " dB");
    }
    // 9) medidores: el pico de una señal de 0,5 es -6 dB
    {
        Audio a = tono(0.5, 0.5, 1000, 44100);
        Analisis an = analizar(a);
        agregar(v, "Medidores: pico de una señal de medio", cerca(an.pico_db, -6.02, 0.1), "dio " + std::to_string(an.pico_db) + " dB");
    }
    // 10) sonoridad: un tono de 1 kHz a 0,5 en los dos canales ronda -6,7 LUFS
    {
        Audio a = tono(3.0, 0.5, 1000, 44100);
        double l = sonoridad_lufs(a);
        agregar(v, "Sonoridad (LUFS) de un tono conocido", cerca(l, -6.7, 1.0), "dio " + std::to_string(l) + " LUFS");
    }
    // 11) compresor con sidechain: la pista disparada baja
    {
        Comp c; c.on = true; c.umbral = -30; c.razon = 8; c.ataque = 1; c.lib = 50;
        Audio det = tono(1.0, 0.5, 300, 44100);
        std::vector<float> g = comp_ganancia(det, c);
        double min_g = 1; for (float f : g) min_g = std::min(min_g, (double)f);
        agregar(v, "Compresor: reduce cuando pasa el umbral", min_g < 0.5, "mínima ganancia " + std::to_string(min_g));
    }
    // 12) multibanda: las cinco bandas suman la señal original
    {
        Audio a = tono(0.2, 0.3, 800, 44100);
        double cruces[4] = {120, 500, 2000, 7000};
        std::vector<Audio> b = mb_separar(a, cruces);
        // se compara en dB sobre el tramo estable (los filtros tardan unas muestras en acomodarse)
        double sum2 = 0, ori2 = 0; size_t desde = a.frames() / 4, hasta = a.frames() - a.frames() / 4;
        if (b.size() == 5 && b[0].frames() == a.frames())
            for (size_t i = desde; i < hasta; i++) { double s = 0; for (int k = 0; k < 5; k++) s += b[k].d[2 * i]; sum2 += s * s; ori2 += (double)a.d[2 * i] * a.d[2 * i]; }
        double db = (sum2 > 0 && ori2 > 0) ? 10 * std::log10(sum2 / ori2) : -99;
        agregar(v, "Multibanda: las cinco bandas suman la señal", b.size() == 5 && std::fabs(db) < 0.5, "diferencia " + std::to_string(db) + " dB");
    }
    // 13) ReaVerb arma la reverb pedida
    {
        RvModulo r; r.tipo = RvTipo::Reverb; r.largo_ms = 1200; r.tamano = 0.4;
        Audio ir = rv_construir_ir(44100, {r});
        agregar(v, "ReaVerb: arma la reverb", ir.frames() > 44100 / 2, "impulso de " + std::to_string(ir.frames()) + " muestras");
    }
    // 14) el MP3 puede exportarse: la DLL de LAME está adentro del programa
    {
        std::string err, ruta = (base / "libmp3lame.dll").string();
        bool ok = extraer_lame(ruta);
        bool igual = false;
        if (ok) {
            FILE* f = fopen(ruta.c_str(), "rb"); if (f) { std::vector<uint8_t> d; uint8_t b[4096]; size_t n;
                while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n); fclose(f);
                igual = d.size() == 431104 && sha256_hex(d.data(), d.size()) == "788abd505b138c638f6ba79e1c4adb52869b971f50bcc0cbfc183d91ccda8cee"; }
        }
        agregar(v, "MP3: la DLL de LAME que va adentro está sana", igual, igual ? "" : "no pude sacar o comparar la DLL");
#ifdef _WIN32
        if (ok) { Audio a = tono(0.5, 0.3, 440, 44100); std::string r2 = (base / "prueba.mp3").string();
            if (mp3_cargar(ruta)) { bool e = exportar_mp3(r2, a, 128, err);
                FILE* g = fopen(r2.c_str(), "rb"); long tam = 0; if (g) { fseek(g, 0, SEEK_END); tam = ftell(g); fclose(g); }
                agregar(v, "MP3: exporta un archivo", e && tam > 1000, "tamaño " + std::to_string(tam) + " bytes"); }
            else agregar(v, "MP3: exporta un archivo", false, "no pude cargar la DLL");
            mp3_soltar(); }   // se suelta la DLL: en Windows no se puede borrar un archivo cargado
#endif
    }
    // 15) el paquete del instalador se arma y se separa bien
    {
        std::vector<uint8_t> inst(5000, 0x4d), prog(2000, 0x5a);
        std::vector<uint8_t> paq = paquete_unir(inst, prog);
        size_t ini = 0, largo = 0; std::string err;
        bool ok = paquete_separar(paq, ini, largo, err) && ini == 5000 && largo == 2000 && paq[ini] == 0x5a;
        std::vector<uint8_t> roto(paq.begin(), paq.end() - 4);
        size_t i2 = 0, l2 = 0; std::string err2;
        bool rechaza = !paquete_separar(roto, i2, l2, err2);
        agregar(v, "Instalador: el paquete se arma y se separa", ok && rechaza);
    }
    // 16) la carpeta de instalación queda donde debe
    agregar(v, "Instalador: carpeta de instalación",
            carpeta_destino("C:/Users/Osvaldo/AppData/Local") == "C:/Users/Osvaldo/AppData/Local/Programs/ol producciones editor de audio" &&
            carpeta_destino("C:/Users/Osvaldo/AppData/Local/") == "C:/Users/Osvaldo/AppData/Local/Programs/ol producciones editor de audio");

    // En Windows un archivo recien cerrado puede tardar un instante en soltarse: se intenta tres veces
    for (int intento = 0; intento < 3 && std::filesystem::exists(base, ec); intento++) {
        std::filesystem::remove_all(base, ec);
        if (std::filesystem::exists(base, ec)) std::this_thread::sleep_for(std::chrono::milliseconds(80));
    }
    return v;
}

std::string auto_prueba_informe(const std::vector<PruebaAuto>& v) {
    int bien = 0; for (auto& p : v) if (p.bien) bien++;
    std::string s = "Auto-prueba: " + std::to_string(bien) + " bien de " + std::to_string(v.size()) + ".\n\n";
    for (auto& p : v) {
        s += (p.bien ? "Bien  " : "FALLA ") + p.nombre;
        if (!p.detalle.empty()) s += " (" + p.detalle + ")";
        s += "\n";
    }
    return s;
}

}  // namespace ol
