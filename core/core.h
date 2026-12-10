// ol producciones editor de audio - nucleo en C++ (Fase 0). Creado por Osvaldo Luis Ortiz Martinez.
// Nucleo sin interfaz: modelo de proyecto, mezcla y analisis. Mismo comportamiento que el Editor en Python.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <memory>
#include <utility>
#include <filesystem>
#include <functional>

namespace ol {

// Carpeta temporal del sistema: las pruebas guardan ahi sus archivos, y asi funcionan en Windows y en Linux.
inline std::string ruta_temporal(const std::string& nombre) {
    std::error_code ec; auto dir = std::filesystem::temp_directory_path(ec);
    if (ec || dir.empty()) return nombre;
    return (dir / nombre).string();
}

struct Audio {                    // estereo entrelazado en float, sr muestras por segundo
    int sr = 44100;
    std::vector<float> d;         // L,R,L,R...
    size_t frames() const { return d.size() / 2; }
};

bool leer_wav(const std::string& ruta, Audio& a, std::string& error);          // PCM 8/16/24/32 y float32; mono pasa a estereo
bool escribir_wav(const std::string& ruta, const Audio& a, std::string& error); // PCM 16 bits
// Lee WAV, MP3, FLAC u OGG Vorbis segun la extension (decodificadores de dominio publico: dr_mp3, dr_flac, stb_vorbis). Siempre estereo.
bool leer_audio(const std::string& ruta, Audio& a, std::string& error);
Audio remuestrear(const Audio& a, int sr_nuevo);   // interpolacion cubica; igual si ya tiene esa frecuencia

// Curvas de fundido: 0 lineal, 1 rapida, 2 lenta, 3 en S
std::vector<float> rampa(size_t n, int curva);

struct Clip {
    std::shared_ptr<const Audio> fuente;
    int64_t inicio = 0, off = 0, largo = 0;
    double gan_db = 0;
    int64_t fin_in = 0, fin_out = 0;
    int cur_in = 0, cur_out = 0;
    std::string nombre;
    std::vector<std::pair<std::shared_ptr<const Audio>, std::string>> tomas;  // alternativas; la activa es 'fuente'
    std::string toma_nombre = "Toma 1";
    int64_t fin() const { return inicio + largo; }
    Audio audio() const;          // recortado, con ganancia y fundidos
};

using Punto = std::pair<int64_t, double>;   // (muestra, valor)

// Compresor con sidechain: parametros como ReaComp de Reaper. fuentes vacio = detecta en la propia pista.
struct Comp {
    bool on = false;
    std::vector<int> fuentes;       // pistas cuya señal dispara la compresion (la voz); las demás pistas no
    double umbral = -24, razon = 4, ataque = 3, lib = 100, rodilla = 0, rms = 0, previo = 0, hp = 20, lp = 20000,
           mezcla = 100, seca = 0, salida = 0, tope = 60;
    bool auto_gan = false;
};
struct ParamComp { const char* id; const char* nombre; const char* unidad; double min, max, paso, def; };
const std::vector<ParamComp>& comp_params();
double comp_get(const Comp& c, int i);
void comp_set(Comp& c, int i, double v);                    // limita al rango
std::string comp_decir(const Comp& c, int i);               // "Umbral, menos 24 decibelios"
std::string comp_decir_valor(int i, double v);
std::vector<float> comp_ganancia(const Audio& det, const Comp& c);   // ganancia lineal por muestra (solo reducción)
void comp_aplicar(Audio& x, const std::vector<float>& g, const Comp& c);  // seca + húmeda * salida
void migrar_duck(struct Proyecto& pr);                       // pasa un auto duck antiguo a compresores con sidechain
int colchon_musica(Proyecto& pr, int voz, const std::vector<int>& musica, double red_db, double umbral_db, double ataque_ms, double lib_ms);   // deja la música baja cuando habla la voz; devuelve cuántas pistas tocó

struct Delay { double izq_ms = 300, der_ms = 300, realim = 0.4, lp_hz = 5000, hp_hz = 80, mezcla = 0.3, cola_s = 2.0; bool pingpong = false; };
struct Tap { double ms = 250, db = -6, pan = 0, lp_hz = 8000; };   // un tap del delay multi-tap, como ReaDelay: tiempo, volumen, pan y filtro
struct Reverb { double tamano = 0.5, rt60 = 1.2, amortig = 0.4, pre_ms = 15, ancho = 1.0, mezcla = 0.25; };
struct Envio { int destino = -1; double nivel_db = 0; bool pre = false; };   // envío auxiliar: copia de la pista a otra pista (bus), antes (pre) o después del volumen
struct EspacioPista { bool delay_on = false, rev_on = false; Delay delay; Reverb rev; };   // delay y reverb de la pista, en la cadena de efectos
inline std::string etiqueta_pista(int pos, const std::string& nombre, size_t clips) { return "Pista " + std::to_string(pos) + ": " + nombre + (clips == 0 ? ", vacía" : ", " + std::to_string(clips) + (clips == 1 ? " clip" : " clips")); }
// ---- procesador multibanda de radio (M-Proces completo y modo masterizar) ----
struct MBBanda { bool on = true, limitar = true; double umbral = -24, razon = 2, ataque = 8, lib = 150, makeup = 0, techo = -3, exp_umbral = -70, exp_razon = 1, nivel = 0; };
struct MB {
    bool agc_on = true; double agc_objetivo = -20, agc_sube = 9, agc_baja = 9, agc_puerta = -55;
    double cruce[4] = {120, 500, 2000, 7000};
    MBBanda banda[5];
    bool tope_on = true; double techo = -1;
};
std::vector<Audio> mb_separar(const Audio& x, const double f[4]);   // 5 bandas Linkwitz-Riley alineadas en fase; su suma es plana
void mb_aplicar(Audio& x, const MB& p);
const std::vector<std::string>& mb_presets();
MB mb_preset(const std::string& nombre);

// ---- reverb de modulos con la estructura de ReaVerb (Reaper) ----
enum class RvTipo { Reverb, Eco, Archivo, Filtro, Normalizar, Invertir, Tiempo };
struct RvModulo {
    RvTipo tipo = RvTipo::Reverb;
    double inicio_ms = 0, largo_ms = 1200, vol_db = 0, tamano = 0.3, amortig = 0.4, ancho = 1, pan = 0;      // Reverb: inicio, longitud (decaimiento), volumen, tamano de sala, amortiguacion, ancho
    double espacio_ms = 40, error = 0, err_dist = 0, vol_ini_db = 0, vol_fin_db = -30;                         // Eco: espaciado, error, ErrDist, volumen inicial y final
    bool mono = false, normalizar = false, atenuar = false;                                                  // Archivo
    double lp_hz = 0, hp_hz = 0;                                                                              // Filtro
    double wet_db = 0, dry_db = -150;                                                                         // Invertir
    double estirar = 1.0, pre_silencio_ms = 0;                                                                // Tiempo/Ganancia/Estirar (usa inicio_ms, largo_ms como longitud maxima, vol_db, ancho, pan)
};
struct RvParams { double wet_db = -14, dry_db = 0, ancho = 1, pan = 0, pre_reverb_ms = 0; std::vector<RvModulo> modulos; };
Audio rv_construir_ir(int sr, const std::vector<RvModulo>& mods, const Audio* archivo = nullptr);
void rv_aplicar(Audio& x, const RvParams& p, const Audio* archivo = nullptr);   // alarga el audio con la cola
RvParams rv_preset(const std::string& nombre);
const std::vector<std::string>& rv_presets();

struct MProces { bool on = false; double hp_hz = 80, graves = 0, medios = 0, agudos = 0, umbral = -22, razon = 3.5, makeup = 5, techo = -1; };  // M-Proces con deslizadores
void mproces_aplicar(Audio& x, const MProces& p);
const std::vector<std::string>& mp_presets();
MProces mp_preset(const std::string& nombre);

struct Pista {
    std::string nombre;
    double vol_db = 0, pan = 0;
    bool mute = false, solo = false, armada = false;   // armada: la grabación entra en esta pista
    bool monitor = false;                             // escucha su entrada por los parlantes, como el monitor de pista de Reaper
    std::vector<Clip> clips;
    std::vector<Punto> env_vol;   // dB
    std::vector<Punto> env_pan;   // -1..1
    std::string fx_json = "{}";  // se conserva tal cual para abrir y guardar proyectos del Editor Python
    std::string eq_json = "[0,0,0]";
    std::string fx_nombre;        // preajuste de voz ("Voz de radio"...), vacío si no hay
    double eq[3] = {0, 0, 0};
     // graves, medios, agudos en dB
    struct Congelada { std::vector<Clip> clips; std::string fx_nombre; double eq[3]; };  // originales mientras está congelada
    std::shared_ptr<Congelada> congelada;
    int padre = -1;                 // carpeta a la que pertenece (otra pista); -1 = ninguna. Si no tiene destino, su audio va a la carpeta
    bool es_carpeta = false;        // solo marca: la carpeta es una pista que recibe a sus hijas
    int destino = -1;               // índice de la pista bus a la que envía; -1 = directamente a la mezcla
    std::vector<Envio> envios;      // envíos auxiliares a buses; además de la salida principal (destino)
    EspacioPista esp;               // delay y reverb propios de la pista
    Comp sc;                        // compresor con sidechain, como ReaComp (reemplaza al auto duck)
    std::vector<Comp> comps;        // más compresores de la cadena, después del primero (sc)
    int canales = 0;                // salida de la pista: 0 estéreo, 1 solo izquierdo, 2 solo derecho, 3 mono sumado
    MProces mp;                     // M-Proces propio de la pista, con sus deslizadores
    MB mb; bool mb_on = false;      // procesador multibanda propio de la pista
    RvParams rv; bool rv_on = false;                     // ReaVerb propio de la pista, con sus módulos
    std::string rv_ir_ruta;                              // WAV usado como impulso (ruta o nombre dentro del proyecto)
    std::shared_ptr<const Audio> rv_ir;                  // el impulso ya cargado
};

struct Proyecto {
    int sr = 44100;
    std::vector<Pista> pistas;
    std::vector<std::pair<int64_t, std::string>> marcadores;
    struct Region { int64_t ini, fin; std::string nombre; };
    std::vector<Region> regiones;
    double bpm = 120; int por_compas = 4;
    std::string duck_json = "{}";
    struct Duck { bool migrado = false; bool on = false, tiene_musica = false; std::vector<int> musica; int voz = 1; double red = -12, umbral = -40, ataque = 30, lib = 500; } duck;
    double limite_master = -1.0;
    bool fx_on = true;
    Audio pista_audio(const Pista& p, size_t n, const Audio* extra = nullptr) const;
    size_t largo() const;
    bool hay_monitor() const { for (auto& p : pistas) if (p.monitor && !p.es_carpeta) return true; return false; }
    Audio mezcla(bool maestro = true) const;   // respeta mute y solo; con efectos, autoduck y limitador maestro como el Editor Python
};

std::vector<double> curva_envolvente(const std::vector<Punto>& pts, size_t n);
void aplicar_envolventes(Audio& a, const std::vector<Punto>& vol, const std::vector<Punto>& pan);
void panear(Audio& a, double pan);

struct Analisis { double pico_db, rms_db, lufs, dc, silencio_pct; int64_t recortes; };
Analisis analizar(const Audio& a);
Analisis analizar_rango(const Audio& a, int64_t desde, int64_t hasta);   // medidores de un tramo
struct Niveles { Analisis maestro; std::vector<Analisis> pistas; };      // para el medidor en vivo
Niveles medidores(const Proyecto& pr, int64_t desde, int64_t hasta);     // maestro y cada pista, sin mute ni solo
double sonoridad_lufs(const Audio& a);

// informe de frecuencias y zumbido eléctrico (mismos algoritmos que engine.py)
struct InformeFrec {
    std::vector<std::pair<std::string, double>> bandas;  // dB respecto a la banda más fuerte
    std::string fuerte;
    std::vector<double> picos;                           // hercios de los 3 picos dominantes
    double zumbido_f0 = 0, zumbido_prom = 0;             // 0 si no hay zumbido
    std::vector<double> zumbido_armonicos;
};
InformeFrec informe_frecuencias(const Audio& a);

// ---- proyecto en carpeta (proyecto.json + fuenteNNN.wav), mismo formato que el Editor Python ----
bool guardar_proyecto(const Proyecto& p, const std::string& carpeta, std::string& error);
bool abrir_proyecto(Proyecto& p, const std::string& carpeta, std::string& error);

// ---- configuración (paso de las flechas, hueco, límite maestro, intervalo de actualización y teclas reasignadas) ----
struct Config {
    double paso_s = 0.1, hueco_s = 5.0, limite_master = -1.0;
    int intervalo_min = 60, modo_teclas = 0;              // modo_teclas: 0 estilo Reaper, 1 clásico
    int aviso_s = 30;                                     // cada cuántos segundos avisa el tiempo al reproducir; 0 = apagado
    int cfg_ver = 2;                                      // versión del archivo de configuración, para migrar los archivos viejos
    int programa_s = 0;                                   // duración del programa para comparar; 0 = sin definir
    int norma = 0;                                        // norma de emisión elegida: 0 radio, 1 EBU R128, 2 ATSC A/85
    std::vector<std::pair<int, int>> teclas;              // (acción, combinación: vk + 1000 * modificadores)
};
std::string config_serializar(const Config& c);            // texto plano, una línea por dato
bool config_leer(const std::string& txt, Config& c);       // lo que falta queda en su valor por defecto
std::wstring aviso_tiempo(double transcurrido_s, double total_s);   // "Van 1 minuto 20 segundos. Quedan 2 minutos."

// ---- preajustes de cadena de voz (provisionales, a la espera de la lista de Osvaldo) ----
const std::vector<std::string>& presets_voz();
void aplicar_preset_voz(Pista& p, int n);      // deja la pista con M-Proces, multibanda y ReaVerb del preajuste

// ---- plantillas de pista (un archivo JSON con los ajustes, sin clips) ----
bool guardar_plantilla(const Pista& p, const std::string& nombre, const std::string& ruta, std::string& error);
bool cargar_plantillas(const std::string& ruta, std::map<std::string, Pista>& out);   // sin error: archivo ausente = mapa vacío

// ---- funciones de radio ----
struct Norma { const char* nombre; double lufs, techo_db; };
const Norma* normas();                 // 3 normas: radio -16/-1, EBU R128 -23/-1, ATSC A/85 -24/-2
int igualar_sonoridad(Proyecto& p, double objetivo_lufs, int* saltados = nullptr);   // ajusta gan_db de cada clip; devuelve cuántos cambió
std::vector<std::pair<std::string, Audio>> renderizar_regiones(const Proyecto& p);    // un audio por región con nombre, de la mezcla completa
std::vector<std::pair<std::string, Audio>> renderizar_pistas(const Proyecto& p);      // un audio por pista, respetando mute y solo
struct Veredicto { std::vector<std::string> problemas; };
Veredicto listo_emitir(const Audio& mezcla, const Norma& n);

// ---- exportar (hito 5) ----
bool exportar_wav(const std::string& ruta, const Audio& a, int bits, std::string& error);   // bits: 16, 24 o 32 (decimal flotante)
Audio audio_recortar(const Audio& a, int64_t ini, int64_t fin);                               // copia [ini, fin) en muestras
double normalizar_lufs(Audio& a, double objetivo_lufs, double techo_db);                      // sube o baja a la sonoridad pedida y limita el pico; devuelve la ganancia aplicada en dB
bool mp3_cargar(const std::string& ruta_libmp3lame);            // carga LAME (DLL aparte); false si no está
bool mp3_disponible();
void mp3_soltar();   // suelta la DLL de LAME (en Windows un archivo cargado no se puede borrar)
bool mp3_asegurar();                                             // la busca junto al programa o la saca del propio ejecutable
bool extraer_lame(const std::string& ruta);                     // saca la DLL incluida a la ruta indicada
bool exportar_mp3(const std::string& ruta, const Audio& a, int kbps, std::string& error);   // CBR estéreo, 32 a 320 kbps
// ---- actualización automática (partes sin Windows) ----
std::vector<int> version_partes(const std::string& v);
int version_comparar(const std::string& a, const std::string& b);     // -1, 0, 1; ignora una "v" inicial; 0.8 == 0.8.0
std::string sha256_hex(const uint8_t* datos, size_t largo);
struct Release { bool ok = false; std::string tag, url, sha256, nombre; int64_t tam = 0; };
Release release_leer(const std::string& json, const std::string& sufijo_archivo);   // respuesta de GitHub releases/latest; elige el asset que termina en sufijo; ignora borradores y prerelease
// cambio de versión en el disco: guarda la actual como .viejo, pone la nueva y, si algo falla, vuelve atrás
bool actualizar_reemplazar(const std::filesystem::path& exe_actual, const std::filesystem::path& exe_nuevo, std::string& error);
bool actualizar_volver(const std::filesystem::path& exe_actual, bool& volvio);   // vuelve a la .viejo (el nuevo no arrancó)
void actualizar_limpiar(const std::filesystem::path& exe_actual);                // borra la .viejo que ya no hace falta   // respuesta de GitHub releases/latest; elige el asset que termina en sufijo; ignora borradores y prerelease

// ---- edicion con deshacer ----
struct Editor {
    Proyecto pr;
    // cada paso guarda tambien la seleccion de tiempo: deshacer la devuelve, como en Reaper
    struct Paso { Proyecto pr; int64_t sel_ini = -1, sel_fin = -1, cursor = -1; };
    std::vector<Paso> deshacer, rehacer;     // los clips comparten la fuente, copiar es barato
    std::vector<Clip> portapapeles;
    int64_t cursor = 0;      // el cursor visible; la ventana lo mantiene al dia y deshacer lo devuelve
    bool modificado = false;
    long pasos = 0, pasos_guardados = 0;   // para saber si el proyecto volvio al punto donde se guardo
    int cascada = 0;    // edición en cascada: 0 apagada, 1 una pista, 2 todas las pistas
    void guardar_estado();
    void descartar_ultimo_paso();   // una operacion que al final no cambio nada no deja paso de deshacer
    void cascada_desplazar(const std::vector<int>& pistas, int64_t desde, int64_t delta);
    bool undo();
    bool redo();
    bool dividir(int pista, int64_t pos);                       // parte el clip que cubre pos
    bool borrar_clip(int pista, int clip);
    bool copiar_clip(int pista, int clip);
    bool cortar_clip(int pista, int clip);
    bool pegar(int pista, int64_t pos);
    bool mover_clip(int pista, int clip, int64_t nuevo_inicio);
    bool duplicar_clip(int pista, int clip);                 // copia el clip justo después, en la misma pista
    bool recortar_clip(int pista, int clip, int64_t pos, bool desde_inicio);   // Ctrl+[ recorta el inicio hasta el cursor; Ctrl+] el final desde el cursor
    int repetir_clip(int pista, int clip, int veces);        // copia el clip varias veces seguidas, una tras otra
    int unir_clips(int pista);
    // procesar el clip solo: se trabaja sobre su audio y queda como audio propio del clip (se puede deshacer)
    bool clip_transformar(int pista, int clip, const std::function<void(Audio&)>& f);
    bool clip_ganancia(int pista, int clip, double db);                              // ganancia del clip en dB
    bool clip_normalizar(int pista, int clip, double objetivo_lufs, double techo_db); // lleva el clip a esa sonoridad
    int clip_partir_silencios(int pista, int clip, double umbral_db, double min_ms, bool quitar, bool guardar = true);   // parte el clip en los silencios y, si quitar, deja solo lo que suena
    bool clip_recortar_bordes(int pista, int clip, double umbral_db);                               // saca el silencio del principio y del final
    int pista_quitar_silencios(int pista, double umbral_db, double min_ms, bool quitar);            // lo mismo, de una vez en todos los clips de la pista
    bool ajustar_clip_a_pulsos(int pista, int clip);                                                // el inicio del clip cae en el pulso más cercano
    int dividir_en_marcadores(int pista);                     // parte los clips de la pista en cada marcador que caiga adentro; devuelve cuántos cortes
    bool fundido_cruzado(int pista, int clip, int64_t muestras);   // funde este clip con el siguiente: el de atrás se adelanta y se cruzan
    int mezclar_todo();                                      // mezcla todas las pistas en una pista nueva y silencia las demás; devuelve la pista nueva o -1
    // ---- marcas de clips para trabajar varios a la vez, como el marcado de Reaper ----
    std::vector<std::pair<int, int>> marcados;               // (pista, clip)
    int marcar_alternar(int pista, int clip);                // 1 quedó marcado, 0 se desmarcó, -1 no hay clip
    bool esta_marcado(int pista, int clip) const;
    int marcar_clip_en(int pista, int64_t pos);              // marca el clip de esa pista que cubre esa posición; 1, 0 o -1
    int marcados_validos();                                  // saca las marcas de clips que ya no existen y cuenta las que quedan
    void marcar_limpiar();
    bool marcar_siguiente(int& pista, int& clip, int dir) const;   // recorre las marcas en orden de proyecto                               // junta todos los clips de la pista en un solo audio, con sus efectos
    bool borrar_pista(int pista);                            // quita la pista y arregla carpetas, destinos, envíos y sidechains
    bool toma_ciclar(int pista, int clip, int direccion);   // 1 siguiente, -1 anterior
    bool toma_agregar(int pista, int clip, std::shared_ptr<const Audio> a, const std::string& nombre);
    bool toma_borrar(int pista, int clip);
    bool toma_original(int pista, int clip);   // vuelve a la toma original (Toma 1), si se cambió de toma
    bool empujar_clip(int pista, int clip, int64_t delta_muestras);   // empuje en milisegundos pasado a muestras
    bool deslizar_clip(int pista, int clip, int64_t delta_muestras);   // corre el audio dentro del clip sin mover sus bordes
    bool ajustar_a_marcador(int pista, int clip);                     // el inicio cae en el marcador más cercano
    int insertar_hueco(int pista, int64_t pos, int64_t gap_muestras);   // abre silencio en pos; cascada 2 mueve todas las pistas, marcadores y regiones
    bool duplicar_pista(int pista);          // copia la pista con clips y ajustes justo debajo; el audio se comparte
    int cerrar_huecos(int pista);            // junta los clips quitando los silencios entre ellos; cascada 2: todas
    int64_t siguiente_borde(int64_t pos, int dir) const;   // borde (inicio o fin) de clip siguiente o anterior en todas las pistas; -1 si no hay
    bool congelar_pista(int pista);     // fija los efectos en un solo clip; volumen, panorama y envolventes quedan vivos
    bool descongelar_pista(int pista);
    // ---- hito 2: selección de tiempo, marcadores, regiones, rejilla ----
    int64_t sel_ini = -1, sel_fin = -1;   // selección de tiempo; -1 si no hay
    bool bucle = false;                   // repetir la selección al reproducir
    void seleccionar(int64_t a, int64_t b);          // ordena los extremos; a == b borra la selección
    bool hay_seleccion() const { return sel_ini >= 0 && sel_fin > sel_ini; }
    bool seleccion_copiar(int pista);                // copia lo que cae dentro de la selección en esa pista (el primer trozo va al portapapeles)
    int seleccion_quitar(int pista, bool copiar);    // quita el audio dentro de la selección; pista -1 = todas; cascada cierra el hueco. Devuelve trozos afectados
    int marcador_agregar(int64_t pos, const std::string& nombre = "");   // índice del marcador; si hay uno en pos no duplica
    bool marcador_quitar_cerca(int64_t pos);         // quita el marcador más cercano a pos
    int64_t marcador_siguiente(int64_t pos, int dir) const;   // posición del marcador siguiente o anterior, -1 si no hay
    int region_desde_seleccion(const std::string& nombre);    // crea una región con la selección; -1 si no hay selección
    int64_t ajustar_rejilla(int64_t pos, int64_t paso) const;
    int64_t pulso_cercano(int64_t pos) const;                  // el pulso más cercano según el tempo del proyecto // redondea al múltiplo más cercano; marcadores y bordes de clip atraen si están a menos de paso/2
};

// ---- efectos (mismos algoritmos que engine.py) ----
void biquad(const char* tipo, double f0, int sr, double gain_db, double q, double b[3], double a[3]);
void filtro(Audio& x, const char* tipo, double f0, double gain_db = 0, double q = 0.707);
void ecualizar(Audio& x, double graves_db, double medios_db, double agudos_db);
void compresor(Audio& x, double umbral_db, double razon, double ataque_ms, double lib_ms, double makeup_db, double rodilla_db = 6.0, double rms_ms = 10.0);
void limitador(Audio& x, double techo_db = -1.0, double anticipacion_ms = 5.0);
void mproces(Audio& x, const std::string& preset);
Audio tono_prueba(int sr, double segundos, double hz, double nivel_db);   // un tono senoidal para probar la cadena
Audio wipe_generar(int sr, double segundos, double desde_hz, double hasta_hz);
void convertir_mono(Audio& x);
// ---- efectos de estudio ----
void saturacion(Audio& x, double cantidad_db, double mezcla);   // saturación suave tipo válvula; cantidad en dB de empuje
void coro(Audio& x, double profundidad_ms, double velocidad_hz, double mezcla);   // coro: delay modulado, los dos canales en contrafase
void exciter(Audio& x, double cantidad_db);                     // exciter de agudos: agrega armónicos arriba de 3 kHz   // suma los dos canales en uno y lo pone igual a los dos lados   // un wipe: barrido de ruido filtrado, entra suave y sale suave
Audio estirar_tiempo(const Audio& x, double factor);   // cambia la duración sin cambiar el tono (WSOLA): factor 2 = el doble de largo
void reducir_ruido(Audio& x, double reduccion_db, double suavizado);   // baja el ruido de fondo estimando su perfil del propio audio
void puerta_ruido(Audio& x, double umbral_db, double reduccion_db, double ataque_ms, double lib_ms);
// ---- separar la voz del fondo y quitar la voz principal (la voz al centro, lo demás a los lados) ----
void separar_voces(const Audio& x, Audio& voz, Audio& fondo, double fuerza = 1.0);   // sumadas las dos pistas vuelve el original
void quitar_voz(Audio& x, double fuerza = 1.0);                                      // anula lo que suena igual en los dos canales
void limpiar_voz(Audio& voz, const Audio& fondo, double fuerza = 0.7);                // saca de la pista de voz lo que suena más fuerte a los lados   // puerta y expansor: baja lo que está por debajo del umbral
std::vector<float> duck_ganancia(const Audio& voz, double red_db, double umbral_db, double ataque_ms, double lib_ms);

// ---- delay y reverb (primera version, hito 3) ----
void delay_aplicar(Audio& x, const Delay& p);                       // alarga el audio con la cola (cola_s)
void multitap_aplicar(Audio& x, const std::vector<Tap>& taps, double mezcla);
void reverb_aplicar(Audio& x, const Reverb& p);                     // alarga el audio con la cola de reverb

// ---- reverb por convolucion, al estilo de ReaVerb ----
void convolucion_aplicar(Audio& x, const Audio& ir, double mezcla, double nivel_ir_db = -12);   // alarga el audio con la cola
Audio ir_generar(int sr, const std::string& tipo, double rt60, double pre_ms, double tamano, double hicut_hz, double locut_hz);   // tipo: Sala, Estudio, Plate, Hall, Cámara
}  // namespace ol
