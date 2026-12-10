// Voz: NVDA directo (nvdaControllerClient64.dll, sin complementos) y SAPI de respaldo.
#pragma once
#include <string>
namespace ol { void voz_iniciar(); void decir(const std::wstring& t); void voz_parar(); void voz_cerrar(); }
