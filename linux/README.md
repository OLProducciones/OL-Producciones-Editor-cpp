# ol producciones editor de audio - versión para Linux

El mismo editor de audio, en C++ desde el principio, para Linux. Creado por Osvaldo Luis Ortiz Martínez.

Comparte el núcleo con la versión de Windows: `core/` es el mismo código, así que los proyectos se abren igual en las dos (proyecto.json más las fuentes de audio), y los efectos, la mezcla, el deshacer y los formatos son los mismos archivos.

## Qué hace esta primera etapa

- Ventana con la lista de pistas y la de clips.
- Importar audio (WAV, MP3, FLAC, OGG) en el cursor.
- Reproducir y detener, con el cursor.
- Cortar en el cursor, borrar, copiar, cortar y pegar clips, deshacer y rehacer.
- Guardar y abrir el proyecto.
- Exportar a WAV de 16 bits.
- Habla por Speech Dispatcher, el mismo canal que usa Orca, igual que en Windows el programa habla por el cliente de NVDA. La ventana además expone su estructura por AT-SPI, así que el lector puede recorrerla.

## Teclas de esta etapa

| Tecla | Qué hace |
| --- | --- |
| Alt I | Importar audio |
| Espacio | Reproducir o detener (al detener, el cursor vuelve a donde arrancó) |
| Control Espacio | Pausa donde está sonando |
| Flechas | Mueven el cursor; con Control, diez segundos; con Control Mayúsculas, una décima |
| Mayúsculas y flechas | Selección de tiempo |
| Escape | Quita la selección |
| Tab | Cambia entre la lista de pistas y la de clips |
| Flecha arriba y abajo | Eligen en la lista que esté activa |
| Control T | Nueva pista |
| S | Divide el clip en el cursor |
| Suprimir | Borra el clip elegido |
| Control Z / Control Y | Deshacer y rehacer (devuelven también el cursor) |
| Control C / X / V | Copiar, cortar y pegar el clip |
| Control S | Guardar el proyecto |
| Control Mayúsculas O | Abrir un proyecto |
| Control Alt R | Exportar a WAV |
| Control Mayúsculas T | Dice dónde estás y cuánto queda |
| Control Mayúsculas J | Dice la duración del proyecto |
| F12 | Dice todas las teclas de esta versión |

## Cómo se compila

Hace falta GTK 4 para la ventana. La voz y el sonido se cargan en tiempo de ejecución, así que no hacen falta sus bibliotecas para compilar:

```
sudo apt install build-essential cmake libgtk-4-dev
cmake -B build -S linux
cmake --build build -j
./build/ol-editor-linux
```

Las pruebas no necesitan ventana ni sonido:

```
cd build && ctest --output-on-failure
```

## Lo que todavía no está

Esto es la primera etapa. Falta, en orden:

1. Todo lo demás de la edición: marcadores, regiones, bucle, rejilla, imán, mover y recortar clips con el teclado, tomas, congelar.
2. El mezclador, el ruteo, las envolventes y los deslizadores de efectos (el núcleo ya los tiene: hay que conectarlos a la ventana).
3. Grabar y monitorear por pista.
4. Exportar MP3 (necesita la biblioteca LAME del sistema), 24 y 32 bits, por regiones y por pistas.
5. La auto-prueba, la actualización automática y el paquete de instalación.

## Lo que está probado y lo que no

- Probado con números en Linux: el núcleo compila y pasan sus pruebas, y el controlador pasa 49 comprobaciones (importar, mover el cursor, dividir, borrar, deshacer y rehacer, guardar, abrir, exportar, reproducir, listas, selección, tiempos).
- La ventana compila contra GTK 4.6.
- Sin probar todavía en un escritorio real con Orca: acá no hay escritorio ni lector, así que falta verlo abrir, escucharlo hablar y revisar cómo lo lee Orca.
- La reproducción usa la biblioteca de sonido del sistema (PipeWire o PulseAudio, por la API simple de Pulse). Si no está, el programa arranca igual y lo dice al empezar.
