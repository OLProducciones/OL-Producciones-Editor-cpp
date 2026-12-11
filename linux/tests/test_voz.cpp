// Prueba de la voz: que arranque, hable y cierre sin caerse, con o sin Speech Dispatcher.
#include <cstdio>
#include "../app/voz_linux.h"

int main() {
    ol::voz_iniciar();
    std::printf("motor: %s\n", ol::voz_motor());
    ol::decir("ol producciones editor de audio, prueba de voz");
    ol::decir("segunda frase, para ver que no se traba");
    ol::voz_parar();
    ol::voz_cerrar();
    std::printf("OK   la voz arrancó, habló y cerró sin caerse (motor: %s)\n", ol::voz_motor());
    return 0;
}
