// Pruebas numericas de la configuracion del programa (ida y vuelta del texto, y valores fuera de rango).
#include "../core/core.h"
#include <cstdio>
using namespace ol;
static int ok = 0, mal = 0;
static void c(const char* n, bool v) { printf("%s %s\n", v ? "OK  " : "FALLA", n); v ? ok++ : mal++; }
int main() {
    // 1) ida y vuelta: todo lo que se guarda vuelve igual
    Config a; a.paso_s = 0.25; a.hueco_s = 12.5; a.limite_master = -6.0; a.intervalo_min = 90; a.modo_teclas = 1;
    a.teclas = {{3, 'R'}, {7, 'S' + 1000}, {11, 116 + 3000}};
    Config b; bool leido = config_leer(config_serializar(a), b);
    c("config: el texto se lee", leido);
    c("config: paso vuelve igual", b.paso_s == 0.25);
    c("config: hueco vuelve igual", b.hueco_s == 12.5);
    c("config: limite maestro vuelve igual", b.limite_master == -6.0);
    c("config: intervalo de actualizacion vuelve igual", b.intervalo_min == 90);
    c("config: modo de teclas vuelve igual", b.modo_teclas == 1);
    c("config: las tres teclas propias vuelven iguales", b.teclas.size() == 3 && b.teclas[0] == std::make_pair(3, (int)'R') &&
        b.teclas[1] == std::make_pair(7, (int)'S' + 1000) && b.teclas[2] == std::make_pair(11, 116 + 3000));
    c("config: la segunda vuelta da el mismo texto", config_serializar(a) == config_serializar(b));

    // 2) valores fuera de rango se descartan y queda el valor por defecto
    Config d;
    c("config: paso negativo no entra", (config_leer("paso=-1\n", d), d.paso_s == 0.1));
    c("config: paso enorme no entra", (config_leer("paso=50\n", d), d.paso_s == 0.1));
    c("config: hueco de 600 no entra", (config_leer("hueco=600\n", d), d.hueco_s == 5.0));
    c("config: limite positivo no entra", (config_leer("limite=3\n", d), d.limite_master == -1.0));
    c("config: limite de -200 no entra", (config_leer("limite=-200\n", d), d.limite_master == -1.0));
    c("config: intervalo de 2 minutos no entra", (config_leer("intervalo=2\n", d), d.intervalo_min == 60));
    c("config: intervalo de 5000 no entra", (config_leer("intervalo=5000\n", d), d.intervalo_min == 60));
    c("config: modo 2 no entra", (config_leer("modo=2\n", d), d.modo_teclas == 0));

    // 3) un valor bueno junto a uno malo: entra el bueno y el malo queda por defecto
    Config e;
    config_leer("paso=0.5\nhueco=9999\nintervalo=120\n", e);
    c("config: lo bueno entra aunque otro dato sea malo", e.paso_s == 0.5 && e.intervalo_min == 120 && e.hueco_s == 5.0);

    // 4) archivo vacio, basura o cortado a la mitad no rompen nada
    Config f; f.paso_s = 0.3;
    c("config: texto vacio devuelve falso", config_leer("", f) == false);
    c("config: texto vacio deja todo por defecto", f.paso_s == 0.1 && f.hueco_s == 5.0 && f.teclas.empty());
    c("config: basura devuelve falso", config_leer("esto no es nada\nni=esto\n", f) == false);
    c("config: linea cortada se ignora", (config_leer("paso=0.4\nhuec", f), f.paso_s == 0.4 && f.hueco_s == 5.0));
    c("config: tecla sin dos puntos se ignora", (config_leer("tecla=7\n", f), f.teclas.empty()));
    c("config: comas decimales tambien se leen", (config_leer("paso=0.75\n", f), f.paso_s == 0.75));

    // 5) valores al borde exacto entran
    Config g;
    config_leer("paso=0.01\nhueco=0\nlimite=-96\nintervalo=5\nmodo=1\n", g);
    c("config: los bordes validos entran", g.paso_s == 0.01 && g.hueco_s == 0.0 && g.limite_master == -96.0 && g.intervalo_min == 5 && g.modo_teclas == 1);
    config_leer("paso=9.99\nhueco=599\nlimite=0\nintervalo=1440\n", g);
    c("config: los bordes altos validos entran", g.paso_s > 9.98 && g.hueco_s == 599 && g.limite_master == 0.0 && g.intervalo_min == 1440);

    // aviso hablado del tiempo al reproducir
    {
        Config a; a.aviso_s = 30;
        Config b; config_leer(config_serializar(a), b);
        c("config: el aviso del tiempo vuelve igual", b.aviso_s == 30);
        Config d; config_leer("cfg=2\naviso=0\n", d);
        c("config: el aviso se puede apagar", d.aviso_s == 0);
        Config e; config_leer("cfg=2\naviso=601\n", e);
        c("config: un aviso de 601 segundos no entra", e.aviso_s == 30);
        c("aviso: dice minutos y segundos", ol::aviso_tiempo(80, 200) == L"Van 1 minuto 20 segundos. Quedan 2 minutos.");
        c("aviso: con segundos sueltos", ol::aviso_tiempo(30, 45) == L"Van 30 segundos. Quedan 15 segundos.");
        c("aviso: al final avisa que terminó", ol::aviso_tiempo(120, 120) == L"Van 2 minutos. Se terminó.");
        c("aviso: cero no rompe", ol::aviso_tiempo(0, 0) == L"Van 0 segundos. Se terminó.");
    }
    // el aviso hablado del tiempo queda encendido de fabrica, cada 30 segundos
    {
        Config d;
        c("config: el aviso del tiempo viene encendido cada 30 segundos", d.aviso_s == 30);
        Config viejo; config_leer("paso=0.1\naviso=0\n", viejo);      // archivo de antes, sin la marca de version
        c("config: un archivo viejo estrena el aviso encendido", viejo.aviso_s == 30 && viejo.cfg_ver == 2);
        Config nuevo; config_leer("cfg=2\naviso=0\n", nuevo);         // ya migrado: se respeta lo que eligio despues
        c("config: si ya lo apago a mano, se respeta", nuevo.aviso_s == 0);
        Config guardado; config_leer(config_serializar(nuevo), guardado);
        c("config: la marca de version se guarda y se lee", guardado.cfg_ver == 2 && guardado.aviso_s == 0);
        Config treinta; config_leer("cfg=2\naviso=30\n", treinta);
        c("config: el aviso de 30 segundos se lee bien", treinta.aviso_s == 30);
    }
    {   // primer arranque en una maquina limpia: sin archivo de configuracion quedan los valores de fabrica
        Config vacia; bool algo = config_leer("", vacia);
        c("primer arranque: sin configuracion quedan los valores de fabrica", !algo && vacia.aviso_s == 30 && vacia.paso_s == 0.1 && vacia.intervalo_min > 0 && vacia.teclas.empty());
        Config ida; config_leer(config_serializar(Config()), ida);
        c("primer arranque: lo de fabrica se guarda y vuelve igual", ida.aviso_s == 30 && ida.paso_s == 0.1 && ida.cfg_ver == 2);
    }
    printf("\n%d bien, %d mal\n", ok, mal);
    return mal ? 1 : 0;
}
