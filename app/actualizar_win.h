// Actualización automática del Editor: busca la última release en GitHub, baja el .exe, comprueba tamaño y sha256,
// y reemplaza el programa en marcha (renombra el actual a .viejo). Si el nuevo no arranca, vuelve al viejo.
#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include "../core/paquete.h"   // OL_VERSION sale de acá: un solo número en todo el programa
#define OL_REPO_ACT "OLProducciones/OL-Producciones-Editor-cpp"
#define OL_ASSET_SUFIJO "-64bits.exe"
#define WM_ACT (WM_APP + 5)
// ocupado(): true si suena audio, se graba o hay cambios sin guardar (en ese caso no se actualiza). decir(): voz.
void act_iniciar(HWND ventana, std::function<bool()> ocupado, std::function<void(const std::wstring&)> decir, const std::wstring& linea_de_comando);
void act_timer(UINT_PTR id);            // llamar desde WM_TIMER con los ids 2, 3 y 4
void act_mensaje(LPARAM lp);            // llamar desde WM_ACT
void act_buscar_ahora();                // comando manual: dice el resultado aunque no haya nada nuevo
