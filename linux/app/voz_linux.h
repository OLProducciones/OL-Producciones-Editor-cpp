// La voz del editor en Linux: Speech Dispatcher, el mismo canal que usa Orca.
// Igual que en Windows con el cliente de NVDA: el programa dice lo que hace,
// no espera a que el lector adivine la pantalla.
#pragma once
#include <string>

namespace ol {
void voz_iniciar();
void decir(const std::string& texto);
void voz_parar();
void voz_cerrar();
bool voz_disponible();
const char* voz_motor();     // para saber por dónde está hablando: "speech-dispatcher", "spd-say" o "ninguno"
}
