// Instalador: textos de la licencia y los créditos, armado del paquete y carpeta de instalación (sin Windows).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ol {

// Versión del programa. Tiene que coincidir con el nombre del archivo que se entrega.
#define OL_VERSION "0.8.32"

const std::string& licencia_texto();     // la LICENCIA que se muestra al instalar y queda junto al programa
const std::string& creditos_texto();     // créditos de las piezas de otras personas

// El .exe del editor va pegado al final del instalador: marca "OLPKG1" y el largo del programa en 8 bytes (little endian).
constexpr size_t PAQUETE_PIE = 16;
std::vector<uint8_t> paquete_unir(const std::vector<uint8_t>& instalador, const std::vector<uint8_t>& programa);
bool paquete_separar(const std::vector<uint8_t>& datos, size_t& ini_programa, size_t& largo_programa, std::string& error);

std::string carpeta_destino(const std::string& localappdata);   // .../Programs/ol producciones editor de audio

}  // namespace ol
