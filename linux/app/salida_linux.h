// Salida de audio del sistema (PipeWire o PulseAudio, por la biblioteca simple de Pulse).
#pragma once
#include <string>
#include "reproductor.h"

namespace ol {
Reproductor* reproductor_crear(std::string& error);   // nullptr y el motivo si no hay salida
}
