// Instalador: textos de la licencia y los créditos, armado del paquete y carpeta de instalación (sin Windows).
#include "paquete.h"
#include <cstring>

namespace ol {

const std::string& licencia_texto() {
    static const std::string t =
        "ol producciones editor de audio\n"
        "versión " OL_VERSION "\n"
        "creado por Osvaldo Luis Ortiz Martínez\n"
        "\n"
        "Este programa es gratis. No se vende y no tiene pantallas de licencia ni claves.\n"
        "\n"
        "Podés usarlo para tu trabajo, copiarlo y dárselo a otros, siempre que no lo vendas ni lo "
        "presentes como si fuera tuyo, y que se mantenga el nombre y el crédito a Osvaldo Luis Ortiz Martínez.\n"
        "\n"
        "El programa se entrega tal como está, sin garantía de ningún tipo. Antes de publicar un trabajo, "
        "escuchá siempre el resultado. Guardá copias de tus proyectos.\n"
        "\n"
        "Incluye piezas de otras personas, con su permiso:\n"
        "- LAME, para exportar MP3 (licencia LGPL). Los créditos completos van en CREDITOS-LAME.txt, junto al programa.\n"
        "- stb_vorbis, dr_mp3 y dr_flac, para leer OGG, MP3 y FLAC (dominio público).\n"
        "- La idea y el orden de las funciones siguen a Reaper, de Cockos. Este programa no es Reaper ni tiene "
        "relación con Cockos.\n"
        "\n"
        "Los proyectos y los archivos de audio son tuyos.\n";
    return t;
}

const std::string& creditos_texto() {
    static const std::string t =
        "ol producciones editor de audio - créditos\n"
        "versión " OL_VERSION "\n"
        "creado por Osvaldo Luis Ortiz Martínez\n"
        "\n"
        "LAME 3.100, codificador de MP3. Licencia LGPL. El código fuente de LAME está en https://lame.sourceforge.io/ "
        "y en https://downloads.sourceforge.net/project/lame/lame/3.100/lame-3.100.tar.gz. La DLL va dentro del "
        "programa y se saca a la carpeta de datos la primera vez que se exporta un MP3.\n"
        "\n"
        "dr_mp3, dr_flac y stb_vorbis: decodificadores de dominio público (mackron y Sean Barrett).\n"
        "\n"
        "Reaper es una marca de Cockos Incorporated. Este programa no es Reaper, no usa su código y no tiene "
        "relación con Cockos; sigue su forma de trabajar porque es la que Osvaldo usa a diario.\n";
    return t;
}

static const char MARCA[8] = {'O', 'L', 'P', 'K', 'G', '1', 0, 0};

std::vector<uint8_t> paquete_unir(const std::vector<uint8_t>& instalador, const std::vector<uint8_t>& programa) {
    std::vector<uint8_t> r = instalador;
    r.insert(r.end(), programa.begin(), programa.end());
    uint64_t n = programa.size();
    for (int i = 0; i < 8; i++) r.push_back((uint8_t)(n >> (8 * i)));
    r.insert(r.end(), MARCA, MARCA + 8);
    return r;
}

bool paquete_separar(const std::vector<uint8_t>& datos, size_t& ini_programa, size_t& largo_programa, std::string& error) {
    ini_programa = largo_programa = 0;
    if (datos.size() < PAQUETE_PIE + 2) { error = "El archivo del instalador está incompleto."; return false; }
    const uint8_t* pie = datos.data() + datos.size() - 8;
    if (memcmp(pie, MARCA, 8) != 0) { error = "Este archivo no es el instalador del editor."; return false; }
    uint64_t n = 0; for (int i = 7; i >= 0; i--) n = (n << 8) | datos[datos.size() - 16 + i];
    if (n < 1024 || n > datos.size() - PAQUETE_PIE) { error = "El programa que trae el instalador está dañado."; return false; }
    largo_programa = (size_t)n;
    ini_programa = datos.size() - PAQUETE_PIE - largo_programa;
    return true;
}

std::string carpeta_destino(const std::string& localappdata) {
    std::string b = localappdata;
    while (!b.empty() && (b.back() == '/' || b.back() == '\\')) b.pop_back();
    return b + "/Programs/ol producciones editor de audio";
}

}  // namespace ol
