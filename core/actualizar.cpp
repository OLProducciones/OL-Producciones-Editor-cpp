// Piezas de la actualización automática que no dependen de Windows: comparar versiones, huella sha256, elegir el archivo de una release.
#include "core.h"
#include <cstring>
#include <cstdlib>
#include <filesystem>
namespace ol {
std::vector<int> version_partes(const std::string& v) {
    std::vector<int> r; size_t i = 0; while (i < v.size() && !(v[i] >= '0' && v[i] <= '9')) i++;   // salta "v" o "versión "
    while (i < v.size()) { if (v[i] >= '0' && v[i] <= '9') { int n = 0; while (i < v.size() && v[i] >= '0' && v[i] <= '9') n = n * 10 + (v[i++] - '0'); r.push_back(n); } else if (v[i] == '.') i++; else break; }
    return r;
}
int version_comparar(const std::string& a, const std::string& b) {
    auto x = version_partes(a), y = version_partes(b); size_t n = std::max(x.size(), y.size());
    for (size_t i = 0; i < n; i++) { int p = i < x.size() ? x[i] : 0, q = i < y.size() ? y[i] : 0; if (p != q) return p < q ? -1 : 1; }
    return 0;
}
static inline uint32_t rr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
std::string sha256_hex(const uint8_t* d, size_t len) {
    static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    std::vector<uint8_t> m(d, d + len); m.push_back(0x80); while (m.size() % 64 != 56) m.push_back(0);
    uint64_t bits = (uint64_t)len * 8; for (int i = 7; i >= 0; i--) m.push_back((uint8_t)(bits >> (8 * i)));
    for (size_t o = 0; o < m.size(); o += 64) {
        uint32_t w[64]; for (int i = 0; i < 16; i++) w[i] = (uint32_t)m[o + 4 * i] << 24 | (uint32_t)m[o + 4 * i + 1] << 16 | (uint32_t)m[o + 4 * i + 2] << 8 | m[o + 4 * i + 3];
        for (int i = 16; i < 64; i++) { uint32_t s0 = rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ (w[i - 2] >> 10); w[i] = w[i - 16] + s0 + w[i - 7] + s1; }
        uint32_t a = h[0], b = h[1], c = h[2], dd = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) { uint32_t S1 = rr(e, 6) ^ rr(e, 11) ^ rr(e, 25), ch = (e & f) ^ (~e & g), t1 = hh + S1 + ch + K[i] + w[i], S0 = rr(a, 2) ^ rr(a, 13) ^ rr(a, 22), mj = (a & b) ^ (a & c) ^ (b & c), t2 = S0 + mj; hh = g; g = f; f = e; e = dd + t1; dd = c; c = b; b = a; a = t1 + t2; }
        h[0] += a; h[1] += b; h[2] += c; h[3] += dd; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    char out[65]; for (int i = 0; i < 8; i++) snprintf(out + 8 * i, 9, "%08x", h[i]); return out;
}

// ---- cambio de versión en el disco ----
namespace fs = std::filesystem;
bool actualizar_reemplazar(const fs::path& exe_actual, const fs::path& exe_nuevo, std::string& error) {
    fs::path viejo = exe_actual; viejo += ".viejo";
    std::error_code ec;
    fs::remove(viejo, ec);
    fs::rename(exe_actual, viejo, ec);
    if (ec) { error = "No pude actualizar: la carpeta del programa no se puede escribir."; return false; }
    fs::copy_file(exe_nuevo, exe_actual, fs::copy_options::overwrite_existing, ec);
    if (ec) { std::error_code e2; fs::rename(viejo, exe_actual, e2); error = "No pude copiar la versión nueva."; return false; }
    return true;
}
bool actualizar_volver(const fs::path& exe_actual, bool& volvio) {
    fs::path viejo = exe_actual; viejo += ".viejo";
    std::error_code ec; volvio = false;
    if (!fs::exists(viejo, ec)) return false;
    fs::remove(exe_actual, ec);
    fs::rename(viejo, exe_actual, ec);
    volvio = !ec;
    return volvio;
}
void actualizar_limpiar(const fs::path& exe_actual) {
    fs::path viejo = exe_actual; viejo += ".viejo";
    std::error_code ec; fs::remove(viejo, ec);
}
}  // namespace ol
