# ol producciones editor de audio - versión para Linux

El mismo editor de audio, en C++ desde el principio, para Linux. Creado por Osvaldo Luis Ortiz Martínez.

Comparte el núcleo con la versión de Windows: `core/` es el mismo código, así que los proyectos se abren igual en las dos (proyecto.json más las fuentes de audio), y los efectos, la mezcla, el deshacer y los formatos son los mismos archivos.

## Qué hace hoy

- Ventana con la lista de pistas y la de clips.
- Importar audio (WAV, MP3, FLAC, OGG) en el cursor.
- Reproducir y detener, reproducir un clip solo, y bucle.
- Toda la edición de clips: cortar, borrar, copiar, cortar y pegar, duplicar, unir, mover al cursor, empujar y deslizar el audio adentro, recortar hasta el cursor.
- Marcadores y regiones, selección de tiempo, imán a la rejilla, saltar entre bordes de clip, pegar el cursor al pulso.
- Tomas: cambiar entre las tomas de un clip.
- Deshacer y rehacer, que devuelven también el cursor.
- Guardar y abrir el proyecto, y exportar a WAV de 16 bits.
- Habla por Speech Dispatcher, el mismo canal que usa Orca, igual que en Windows el programa habla por el cliente de NVDA. La ventana además expone su estructura por AT-SPI, así que el lector puede recorrerla.

## Qué hay que instalar

En Ubuntu o Debian:

```
sudo apt install build-essential cmake libgtk-4-dev
```

Para que hable: `sudo apt install speech-dispatcher espeak-ng` (si ya usás Orca, esto ya está instalado).
Para el sonido: la biblioteca de Pulse, que en Ubuntu viene con el sistema (`libpulse-simple`). Si usás PipeWire, también sirve, porque atiende la misma API.

En Fedora:

```
sudo dnf install gcc-c++ cmake gtk4-devel
sudo dnf install speech-dispatcher espeak-ng
```

El sonido en Fedora va por PipeWire, que ya atiende la API de Pulse. Si falta, `sudo dnf install pulseaudio-libs`.

## Cómo se compila y se corre

```
cmake -B build -S linux
cmake --build build -j
./build/ol-editor-linux
```

Las pruebas no necesitan ventana ni sonido:

```
cd build && ctest --output-on-failure
```

## Teclas

| Tecla | Qué hace |
| --- | --- |
| Alt I | Importar audio |
| Espacio | Reproducir o detener (al detener, el cursor vuelve a donde arrancó) |
| Control Espacio | Pausa donde está sonando; sin reproducir, marca o desmarca el clip elegido |
| Control Mayúsculas Espacio | Quita todas las marcas de clips |
| F6 | Reproduce el clip elegido |
| Flechas | Mueven el cursor; con Control, diez segundos; con Control Mayúsculas, una décima |
| Mayúsculas y flechas | Selección de tiempo |
| Escape | Quita la selección |
| Inicio y Fin | Van al principio y al final del proyecto |
| Tab | Cambia entre la lista de pistas y la de clips |
| Flecha arriba y abajo | Eligen en la lista que esté activa |
| Control T | Nueva pista |
| Control Mayúsculas Suprimir | Borra la pista elegida |
| F7 | Arma la pista para grabar |
| S | Divide el clip en el cursor |
| Suprimir | Borra el clip elegido |
| Control D | Duplica el clip a continuación |
| Control Mayúsculas U | Une los clips de la pista en uno solo |
| Control Mayúsculas M | Mezcla todas las pistas en una nueva y silencia las demás |
| Control Alt Mayúsculas M | Mueve el clip elegido al cursor |
| Control C / X / V | Copiar, cortar y pegar el clip |
| Control Z / Control Y | Deshacer y rehacer (devuelven también el cursor) |
| Control A | Selecciona todo |
| Control corchete izquierdo | Recorta el principio del clip hasta el cursor |
| Control corchete derecho | Recorta el final del clip hasta el cursor |
| Alt flecha izquierda o derecha | Empuja el clip diez milisegundos |
| Alt Mayúsculas flecha | Corre el audio dentro del clip, sin mover el clip |
| M | Pone un marcador en el cursor |
| Mayúsculas M | Quita el marcador más cercano |
| Corchetes | Saltan al marcador siguiente o anterior |
| Mayúsculas R | Crea una región con la selección |
| I y O | Marcan el inicio y el final del bucle |
| L | Prende o apaga el bucle |
| Alt S | Prende o apaga el imán a la rejilla |
| Control B | Pega el cursor al pulso más cercano |
| Coma y punto | Saltan al borde de clip anterior o siguiente |
| T | Cambia a la toma siguiente; con Mayúsculas, a la anterior |
| A | Marca o desmarca el clip que está en el cursor |
| Control Alt flecha izquierda o derecha | Recorre los clips marcados |
| Control S | Guardar el proyecto |
| Control Mayúsculas O | Abrir un proyecto |
| Control Alt R | Exportar a WAV |
| Control Mayúsculas T | Dice dónde estás y cuánto queda |
| Control Mayúsculas J | Dice la duración del proyecto |
| F12 | Dice todas las teclas |

## Lo que todavía no está

1. El mezclador, el ruteo, las envolventes y los deslizadores de efectos (el núcleo ya los tiene: hay que conectarlos a la ventana).
2. La ventana de marcadores y regiones para recorrerlos con el teclado, como en Windows.
3. Grabar y monitorear por pista.
4. Exportar MP3 (necesita la biblioteca LAME del sistema), 24 y 32 bits, por regiones y por pistas.
5. La auto-prueba, la actualización automática y el paquete de instalación.

## Lo que está probado y lo que no

- Probado con números en Linux: el núcleo compila y pasan sus pruebas, y el controlador pasa 82 comprobaciones (importar, cursor y sus pasos, imán, dividir, duplicar, unir, recortar, empujar, deslizar, borrar, deshacer y rehacer con el cursor, marcadores, regiones, bucle, selección, tomas, marcas de clips, mezclar todo, borrar pista, guardar, abrir, exportar, reproducir, listas y tiempos).
- La compilación automática del repositorio compila y enlaza el programa entero en un Ubuntu real, y corre las pruebas.
- Sin probar todavía en un escritorio real con Orca: falta verlo abrir, escucharlo hablar y revisar cómo lo lee Orca.
- La reproducción usa la biblioteca de sonido del sistema. Si no está, el programa arranca igual y lo dice al empezar.
