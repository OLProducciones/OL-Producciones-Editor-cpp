// Quién reproduce el audio. La ventana usa la salida del sistema; las pruebas usan uno falso.
#pragma once
#include <cstdint>
#include "core/core.h"

namespace ol {
class Reproductor {
public:
    virtual ~Reproductor() {}
    virtual bool iniciar(const Audio& audio, int64_t desde) = 0;   // empieza a sonar desde esa muestra
    virtual void parar() = 0;
    virtual bool sonando() const = 0;
    virtual int64_t posicion() const = 0;                          // muestra que está sonando ahora
};
}  // namespace ol
