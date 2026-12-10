// Pruebas numericas de la actualizacion automatica: leer la release, comparar versiones, huella y cambio de archivo en el disco.
#include "../core/core.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
using namespace ol;
namespace fs = std::filesystem;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
static void escribir(const fs::path& p, const std::string& s) { std::ofstream f(p, std::ios::binary); f << s; }
static std::string leer(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); return s; }

int main() {
    fs::path base = fs::temp_directory_path() / "ol-act-prueba"; fs::remove_all(base); fs::create_directories(base);

    // 1) comparacion de versiones
    c("version: 0.8.3 es menor que 0.8.10", version_comparar("0.8.3", "0.8.10") < 0);
    c("version: v0.9 igual a 0.9.0", version_comparar("v0.9", "0.9.0") == 0);
    c("version: 1.0 mayor que 0.99.99", version_comparar("1.0", "0.99.99") > 0);
    c("version: la misma da cero", version_comparar("0.8.3", "0.8.3") == 0);

    // 2) leer la respuesta de GitHub: elige el asset del sufijo correcto y toma su huella
    {
        std::string js = R"({"tag_name":"v0.8.4","draft":false,"prerelease":false,"assets":[
            {"name":"ol-producciones-editor-cpp-0.8.4-64bits.exe","browser_download_url":"https://github.com/x/y/releases/download/v0.8.4/a.exe","size":1949184,"digest":"sha256:788abd505b138c638f6ba79e1c4adb52869b971f50bcc0cbfc183d91ccda8cee"},
            {"name":"otra-cosa.zip","browser_download_url":"https://github.com/x/y/releases/download/v0.8.4/b.zip","size":10}]})";
        Release r = release_leer(js, "-64bits.exe");
        c("release: la encuentra", r.ok);
        c("release: toma la version", r.tag == "v0.8.4");
        c("release: toma el archivo correcto", r.nombre.find("64bits.exe") != std::string::npos && r.url.find("a.exe") != std::string::npos);
        c("release: toma el tamano", r.tam == 1949184);
        c("release: saca la huella del digest", r.sha256 == "788abd505b138c638f6ba79e1c4adb52869b971f50bcc0cbfc183d91ccda8cee");
        Release b = release_leer(js, "-32bits.exe");
        c("release: si no hay archivo que sirva, avisa", !b.ok);
        Release d = release_leer(R"({"tag_name":"v1","draft":true,"assets":[]})", "-64bits.exe");
        c("release: ignora los borradores", !d.ok);
        Release e = release_leer("no es json", "-64bits.exe");
        c("release: texto roto no rompe nada", !e.ok);
    }

    // 3) huella de un archivo: la buena pasa, la cambiada no
    {
        fs::path nuevo = base / "nuevo.exe"; escribir(nuevo, std::string(3000, 'N'));
        std::string txt = leer(nuevo); std::string h = sha256_hex((const uint8_t*)txt.data(), txt.size());
        c("huella: coincide con el archivo bajado", h == sha256_hex((const uint8_t*)leer(nuevo).data(), leer(nuevo).size()));
        fs::path malo = base / "malo.exe"; escribir(malo, std::string(3000, 'M'));
        std::string t2 = leer(malo);
        c("huella: un archivo distinto no coincide", sha256_hex((const uint8_t*)t2.data(), t2.size()) != h);
    }

    // 4) cambio de version de punta a punta con archivos de verdad
    {
        fs::path dir = base / "prog"; fs::create_directories(dir);
        fs::path actual = dir / "editor.exe", nuevo = base / "bajado.exe";
        escribir(actual, "VERSION VIEJA"); escribir(nuevo, "VERSION NUEVA");
        std::string err;
        bool bien = actualizar_reemplazar(actual, nuevo, err);
        fs::path viejo = actual; viejo += ".viejo";
        c("actualizar: reemplaza el programa", bien && leer(actual) == "VERSION NUEVA");
        c("actualizar: guarda la version vieja al lado", fs::exists(viejo) && leer(viejo) == "VERSION VIEJA");

        // el nuevo no arranca: se vuelve al viejo
        bool volvio = false;
        c("actualizar: vuelve a la version anterior", actualizar_volver(actual, volvio) && volvio && leer(actual) == "VERSION VIEJA");
        c("actualizar: al volver ya no queda el .viejo", !fs::exists(viejo));

        // y si vuelve a actualizar, el .viejo se puede limpiar
        escribir(nuevo, "VERSION NUEVA 2");
        actualizar_reemplazar(actual, nuevo, err);
        c("actualizar: la segunda vez tambien anda", leer(actual) == "VERSION NUEVA 2" && fs::exists(viejo));
        actualizar_limpiar(actual);
        c("actualizar: limpiar borra el .viejo", !fs::exists(viejo) && leer(actual) == "VERSION NUEVA 2");
        // volver sin .viejo no rompe nada
        bool v2 = true;
        c("actualizar: volver sin copia vieja no rompe", !actualizar_volver(actual, v2) && !v2 && leer(actual) == "VERSION NUEVA 2");
    }

    // 5) si el archivo nuevo no existe, no toca el programa y avisa
    {
        fs::path dir = base / "prog2"; fs::create_directories(dir);
        fs::path actual = dir / "editor.exe"; escribir(actual, "ORIGINAL");
        std::string err;
        bool bien = actualizar_reemplazar(actual, base / "no-existe.exe", err);
        c("actualizar: si falta el archivo nuevo avisa y no rompe", !bien && !err.empty() && leer(actual) == "ORIGINAL");
    }

    fs::remove_all(base);
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
