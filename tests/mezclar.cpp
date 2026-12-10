// Herramienta de prueba: abre un proyecto del Editor, lo mezcla y escribe un WAV de 32 bits float. Uso: mezclar carpeta salida.wav [carpeta_guardado]
#include "../core/core.h"
#include <cstdio>
#include <cstring>
using namespace ol;
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    Proyecto p; std::string e;
    if (!abrir_proyecto(p, argv[1], e)) { printf("ERROR abrir: %s\n", e.c_str()); return 1; }
    if (argc > 3 && !guardar_proyecto(p, argv[3], e)) { printf("ERROR guardar: %s\n", e.c_str()); return 1; }
    Audio m = p.mezcla(argc > 4); FILE* f = fopen(argv[2], "wb"); fwrite(&m.sr, 4, 1, f); uint64_t n = m.d.size(); fwrite(&n, 8, 1, f); fwrite(m.d.data(), 4, m.d.size(), f); fclose(f);
    printf("OK %zu pistas, %zu frames\n", p.pistas.size(), m.frames()); return 0;
}
