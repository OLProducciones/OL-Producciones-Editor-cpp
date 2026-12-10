// Ventana de deslizadores accesibles: cada parametro es un deslizador (flechas = un paso, Re Pag y Av Pag = paso grande, Inicio y Fin = extremos).
// Cada cambio se dice por voz con el nombre y el valor. Tab pasa de uno a otro. Escape cierra.
#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include <vector>
struct Desl { std::wstring nombre; double min, max, paso, valor; std::function<std::wstring(double)> texto; };
struct Casilla { std::wstring nombre; bool marcada; };
// Muestra la ventana (modal) y vuelve al cerrarla. alcambiar(indice, valor) se llama en cada cambio; alcasilla(indice, marcada) en cada casilla.
void ventana_deslizadores(HWND dueno, const wchar_t* titulo, std::vector<Desl>& d, std::vector<Casilla>& casillas,
                          std::function<void(int, double)> alcambiar, std::function<void(int, bool)> alcasilla);
bool pedir_texto(HWND dueno, const wchar_t* titulo, const wchar_t* etiqueta, std::wstring& valor);
void ventana_lista(HWND dueno, const wchar_t* titulo, const wchar_t* aviso, std::function<std::vector<std::wstring>()> items,
                   std::function<bool(int, bool, bool, int)> tecla, int& sel);
