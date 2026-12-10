// Auto-prueba del programa: revisa por dentro que lo importante sigue funcionando.
#pragma once
#include "core.h"
#include <string>
#include <vector>

namespace ol {

struct PruebaAuto { std::string nombre; bool bien = false; std::string detalle; };
std::vector<PruebaAuto> auto_prueba(const std::string& carpeta_temporal);
std::string auto_prueba_informe(const std::vector<PruebaAuto>& v);

}  // namespace ol
