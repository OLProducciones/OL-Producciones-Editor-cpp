# ol producciones editor de audio

Editor de audio para radio, pensado para usarse con lector de pantalla: todo lo que hace lo dice por voz, sin ventanas que haya que mirar. Es para Windows de 64 bits y es gratis.

## Cómo se instala

1. Entra a la sección **Releases** de este repositorio y baja el archivo que termina en `-instalador-....exe` de la última versión.
2. Ábrelo y sigue los pasos. Windows puede mostrar el aviso de "Windows protegió tu PC" porque el programa todavía no está firmado: elige **Más información** y después **Ejecutar de todas formas**.
3. Abre el Editor desde el menú Inicio. Con **F1** escuchas las teclas y con **F12** la lista de comandos y atajos, que también se puede buscar y ejecutar desde ahí.

Si prefieres no instalar nada, el archivo que termina en `-64bits.exe` es el programa solo: se abre y funciona.

## Actualizaciones

El Editor busca versiones nuevas solo cada hora y media, y también con **Control Alt U**. Cuando hay una, la baja, comprueba que llegó entera, se reemplaza y se vuelve a abrir. Si la versión nueva no arranca, vuelve sola a la anterior. Nunca se actualiza mientras estás grabando, reproduciendo o con cambios sin guardar.

## Qué trae

Pistas y clips con tomas, fundidos y fundidos cruzados, marcadores y regiones, bucle, grabación con monitoreo, mezclador, ruteo con envíos, y una cadena de efectos por pista: ecualizador, compresores, M-Proces, multibanda, delay, reverb y ReaVerb. Sobre el clip: normalizar, reducir ruido, quitar la voz, separar voces, ajustar a una duración exacta, y más. Análisis por voz del clip y de la mezcla entera, informe de frecuencias, normas de emisión, y exportación a WAV y MP3 con sonoridad y techo de pico.

El código está en C++ con interfaz Win32 nativa. Los comandos se manejan con el teclado y cada tecla se puede reasignar.

## Créditos y licencia

Creado por Osvaldo Luis Ortiz Martínez (OL Producciones, Ecuador). Los términos de uso están en [LICENCIA.txt](LICENCIA.txt).
