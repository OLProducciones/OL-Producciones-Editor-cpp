// Procesa un archivo de audio con el M-Proces del Editor. Uso: procesar entrada salida [preset] [multibanda]
#include "../core/core.h"
#include <cstdio>
#include <cstring>
using namespace ol;
int main(int argc, char** argv) {
    if (argc < 3) { printf("uso: procesar entrada salida [preset] [multibanda]\n"); return 1; }
    Audio a; std::string err; if (!leer_audio(argv[1], a, err)) { printf("error: %s\n", err.c_str()); return 1; }
    std::string preset = argc > 3 ? argv[3] : "Voz de radio";
    if (argc > 4 && !strcmp(argv[4], "conv")) { Audio ir = ir_generar(a.sr, preset, 1.3, 20, 0.5, 9000, 100); convolucion_aplicar(a, ir, 0.2); }
    else if (argc > 4 && !strcmp(argv[4], "rv")) rv_aplicar(a, rv_preset(preset));
    else if (argc > 4 && !strcmp(argv[4], "multibanda")) mb_aplicar(a, mb_preset(preset)); else mproces(a, preset);
    if (!escribir_wav(argv[2], a, err)) { printf("error: %s\n", err.c_str()); return 1; }
    printf("listo: %zu muestras, %.1f LUFS\n", a.frames(), sonoridad_lufs(a)); return 0;
}
