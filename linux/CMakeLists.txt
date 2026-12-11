# ol producciones editor de audio - versión para Linux.
# Comparte el núcleo con la versión de Windows: los mismos archivos de core/.
cmake_minimum_required(VERSION 3.20)
project(OLProduccionesEditorLinux C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CORE ../core/core.cpp ../core/proyecto_io.cpp ../core/efectos.cpp ../core/radio.cpp
         ../core/decodificar.cpp ../core/multibanda.cpp ../core/espacio.cpp ../core/convolucion.cpp
         ../core/reaverb.cpp ../core/actualizar.cpp ../core/mp3.cpp ../core/lame_datos.cpp
         ../core/ruido.cpp ../core/voces.cpp ../core/paquete.cpp ../core/instalador.cpp
         ../core/stb_vorbis_impl.c)

add_library(olcore_linux STATIC ${CORE})
target_include_directories(olcore_linux PUBLIC ..)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4)

add_executable(ol-editor-linux app/main_linux.cpp app/controlador.cpp app/voz_linux.cpp app/salida_linux.cpp)
target_link_libraries(ol-editor-linux olcore_linux PkgConfig::GTK4 ${CMAKE_DL_LIBS} pthread)

enable_testing()
add_executable(test_controlador tests/test_controlador.cpp app/controlador.cpp)
target_link_libraries(test_controlador olcore_linux ${CMAKE_DL_LIBS})
add_test(NAME controlador COMMAND test_controlador)
add_executable(test_voz tests/test_voz.cpp app/voz_linux.cpp)
target_link_libraries(test_voz ${CMAKE_DL_LIBS})
add_test(NAME voz COMMAND test_voz)
