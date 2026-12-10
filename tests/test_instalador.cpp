// Pruebas numericas del instalador (paquete, carpeta, textos) y de la auto-prueba completa.
#include "../core/instalador.h"
#include "../core/paquete.h"
#include <cstdio>
#include <filesystem>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
int main() {
    // 1) la LICENCIA y los creditos dicen lo que tienen que decir
    const std::string& L = licencia_texto();
    c("licencia: dice la versión del programa", L.find(OL_VERSION) != std::string::npos);
    c("creditos: dicen la versión del programa", creditos_texto().find(OL_VERSION) != std::string::npos);
    c("licencia: nombra al autor", L.find("Osvaldo Luis Ortiz Mart") != std::string::npos);
    c("licencia: dice que es gratis", L.find("gratis") != std::string::npos);
    c("licencia: avisa que no es Reaper", L.find("no es Reaper") != std::string::npos);
    c("licencia: nombra la LGPL de LAME", L.find("LGPL") != std::string::npos);
    c("creditos: nombran LAME y stb_vorbis", creditos_texto().find("LAME") != std::string::npos && creditos_texto().find("stb_vorbis") != std::string::npos);

    // 2) el paquete: ida y vuelta con tamanos distintos
    for (size_t ti : {1024u, 100000u, 1949184u}) for (size_t tp : {1024u, 50000u, 1949184u}) {
        std::vector<uint8_t> inst(ti, 0x11), prog(tp, 0x22);
        std::vector<uint8_t> paq = paquete_unir(inst, prog);
        size_t ini = 0, largo = 0; std::string err;
        bool bien = paquete_separar(paq, ini, largo, err) && ini == ti && largo == tp && paq[ini] == 0x22 && paq.size() == ti + tp + PAQUETE_PIE;
        if (!bien) printf("  (fallo con %zu y %zu)\n", ti, tp);
        c("paquete: se arma y se separa", bien);
    }

    // 3) paquetes rotos se rechazan
    {
        std::vector<uint8_t> inst(2000, 1), prog(1500, 2); std::vector<uint8_t> paq = paquete_unir(inst, prog);
        size_t ini = 0, largo = 0; std::string err;
        std::vector<uint8_t> sin_marca = paq; sin_marca.back() = 'X';
        c("paquete: sin la marca no entra", !paquete_separar(sin_marca, ini, largo, err));
        std::vector<uint8_t> corto(paq.begin(), paq.begin() + 10);
        c("paquete: archivo corto no entra", !paquete_separar(corto, ini, largo, err));
        std::vector<uint8_t> mentiroso = paq;
        // largo absurdo: 0 y gigante
        for (int k = 0; k < 8; k++) mentiroso[mentiroso.size() - 16 + k] = (k == 0 ? 0xFF : 0xFF);
        c("paquete: largo imposible no entra", !paquete_separar(mentiroso, ini, largo, err));
        std::vector<uint8_t> chico(64, 0); for (int k = 0; k < 8; k++) chico[chico.size() - 8 + k] = "OLPKG1\0\0"[k];
        c("paquete: programa de menos de un KB no entra", !paquete_separar(chico, ini, largo, err));
    }

    // 4) carpeta destino
    c("carpeta: arma bien la ruta", carpeta_destino("C:/Users/x/AppData/Local") == "C:/Users/x/AppData/Local/Programs/ol producciones editor de audio");
    c("carpeta: aguanta la barra final", carpeta_destino("C:/Users/x/AppData/Local/") == "C:/Users/x/AppData/Local/Programs/ol producciones editor de audio");
    c("carpeta: aguanta la barra invertida de Windows", carpeta_destino("C:\\Users\\x\\AppData\\Local") == "C:\\Users\\x\\AppData\\Local/Programs/ol producciones editor de audio");

    // 5) la auto-prueba completa, en una carpeta temporal
    std::string tmp = std::filesystem::temp_directory_path().string();
    std::vector<PruebaAuto> v = auto_prueba(tmp);
    c("auto-prueba: revisa 15 cosas o mas", v.size() >= 15);
    int fallas = 0; for (auto& p : v) if (!p.bien) { fallas++; printf("  fallo: %s %s\n", p.nombre.c_str(), p.detalle.c_str()); }
    c("auto-prueba: todo en verde", fallas == 0);
    std::string inf = auto_prueba_informe(v);
    c("auto-prueba: el informe dice cuantas son", inf.find("Auto-prueba: " + std::to_string(v.size()) + " bien de " + std::to_string(v.size())) != std::string::npos);
    c("auto-prueba: el informe deja la carpeta limpia", !std::filesystem::exists(std::filesystem::path(tmp) / "ol-autoprueba"));

    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
