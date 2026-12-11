// Salida de audio en Linux por la API simple de Pulse, que también atiende PipeWire.
// La biblioteca se carga en tiempo de ejecución: si no está, el editor arranca igual y lo dice.
#include "salida_linux.h"
#include <dlfcn.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

namespace ol {
namespace {
struct pa_simple;                        // opaco
struct pa_sample_spec { int format; uint32_t rate; uint8_t channels; };
const int PA_STREAM_PLAYBACK = 1;
const int PA_SAMPLE_S16LE = 3;

typedef pa_simple* (*FnNew)(const char*, const char*, int, const char*, const char*, const pa_sample_spec*, const void*, const void*, int*);
typedef int (*FnWrite)(pa_simple*, const void*, size_t, int*);
typedef int (*FnDrain)(pa_simple*, int*);
typedef void (*FnFree)(pa_simple*);
typedef int (*FnFlush)(pa_simple*, int*);

struct Pulse {
    void* lib = nullptr;
    FnNew nueva = nullptr; FnWrite escribir = nullptr; FnDrain drenar = nullptr; FnFree libre = nullptr; FnFlush vaciar = nullptr;
    bool cargar() {
        if (lib) return true;
        const char* nombres[] = {"libpulse-simple.so.0", "libpulse-simple.so"};
        for (const char* n : nombres) { lib = dlopen(n, RTLD_NOW); if (lib) break; }
        if (!lib) return false;
        nueva = (FnNew)dlsym(lib, "pa_simple_new");
        escribir = (FnWrite)dlsym(lib, "pa_simple_write");
        drenar = (FnDrain)dlsym(lib, "pa_simple_drain");
        libre = (FnFree)dlsym(lib, "pa_simple_free");
        vaciar = (FnFlush)dlsym(lib, "pa_simple_flush");
        return nueva && escribir && drenar && libre;
    }
};

Pulse& pulse() { static Pulse p; return p; }

class SalidaPulse : public Reproductor {
public:
    ~SalidaPulse() override { parar(); }
    bool iniciar(const Audio& audio, int64_t desde) override {
        parar();
        if (audio.d.empty()) return false;
        audio_ = audio;
        pos_ = desde < 0 ? 0 : desde;
        if (pos_ > (int64_t)audio_.frames()) pos_ = audio_.frames();
        parar_ = false;
        sonando_ = true;
        hilo_ = std::thread([this] { correr(); });
        return true;
    }
    void parar() override {
        parar_ = true;
        if (hilo_.joinable()) hilo_.join();
        sonando_ = false;
    }
    bool sonando() const override { return sonando_; }
    int64_t posicion() const override { return pos_.load(); }

private:
    void correr() {
        Pulse& p = pulse();
        if (!p.cargar()) { sonando_ = false; return; }
        pa_sample_spec ss{PA_SAMPLE_S16LE, (uint32_t)audio_.sr, 2};
        int err = 0;
        pa_simple* s = p.nueva(nullptr, "ol-producciones-editor", PA_STREAM_PLAYBACK, nullptr, "reproduccion", &ss, nullptr, nullptr, &err);
        if (!s) { sonando_ = false; return; }
        const int64_t bloque = (int64_t)audio_.sr / 20;   // 50 milisegundos
        std::vector<int16_t> buf((size_t)bloque * 2);
        while (!parar_.load()) {
            int64_t quedan = (int64_t)audio_.frames() - pos_.load();
            if (quedan <= 0) break;
            int64_t n = quedan < bloque ? quedan : bloque;
            const float* src = audio_.d.data() + (size_t)pos_.load() * 2;
            for (int64_t i = 0; i < n * 2; i++) {
                float v = src[i];
                if (v > 1.f) v = 1.f; else if (v < -1.f) v = -1.f;
                buf[(size_t)i] = (int16_t)(v * 32767.f);
            }
            if (p.escribir(s, buf.data(), (size_t)n * 2 * sizeof(int16_t), &err) < 0) break;
            pos_ += n;
        }
        if (p.drenar) p.drenar(s, &err);
        p.libre(s);
        sonando_ = false;
    }
    Audio audio_;
    std::atomic<int64_t> pos_{0};
    std::atomic<bool> parar_{false};
    std::atomic<bool> sonando_{false};
    std::thread hilo_;
};
}  // namespace

Reproductor* reproductor_crear(std::string& error) {
    if (!pulse().cargar()) {
        error = "no encontré la biblioteca de sonido del sistema (libpulse-simple)";
        return nullptr;
    }
    return new SalidaPulse();
}
}  // namespace ol
