// Mide una tela sin lo demás, para escoger sus números. Uso: probar ESCENA PROPIA VUELTAS DOBLA PASO(ms) CALMA(1/s) AIRE CALMA_DE_LADO
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef _WIN32
#define VIENE extern "C" __declspec(dllimport)
#else
#define VIENE extern "C"
#endif
VIENE void *jf_abrir(uint32_t, const double *, double);
VIENE void jf_cerrar(void *);
VIENE int32_t jf_cuerpo(void *, const uint32_t *, uint32_t, const double *, const double *, double, const double *, double, double);
VIENE int32_t jf_tela(void *, const double *, uint32_t, const uint32_t *, uint32_t, const uint8_t *, double, double, double, double, double, double, uint32_t, uint32_t, double);
VIENE void jf_viento(void *, int32_t, const double *, double);
VIENE void jf_calma(void *, int32_t, double, double);
VIENE int32_t jf_cruces(void *, int32_t);
VIENE int32_t jf_puntos(void *, int32_t, double *, uint32_t);
VIENE double jf_hondo(void *, int32_t, int32_t *);
VIENE int32_t jf_paso(void *);

static void caja(void *m, double x, double y, double z, double alto) {
    std::vector<double> p;
    for (int i = 0; i < 8; i++) p.insert(p.end(), {(i & 1 ? x : -x) / 2, (i & 2 ? y : -y) / 2, (i & 4 ? z : -z) / 2});
    const uint32_t n = 8;
    const double e[13] = {0, 0, alto, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}, ejes[7] = {1, 1, 1, 1, 0, 0, 0};
    if (jf_cuerpo(m, &n, 1, p.data(), e, 0, ejes, 0.5, 0) < 0) { puts("sin caja"); exit(1); }
}

int main(int c, char **v) {
    if (c < 9) return 2;
    const bool grande = !strcmp(v[1], "grande"), mantel = grande || !strcmp(v[1], "mantel");
    const double dt = atof(v[5]) * 0.001, g[3] = {0, 0, -9.80665}, a = grande ? 1.3 : mantel ? 0.9 : 0.5, b = grande ? 1.3 : mantel ? 0.9 : 0.7;
    void *m = jf_abrir(8, g, dt);
    if (grande) caja(m, 0.9, 0.9, 0.04, 0.49); else if (mantel) caja(m, 0.6, 0.6, 0.04, 0.48); else caja(m, 2, 2, 0.04, -0.02);
    const double lado = mantel ? a / 48 : 0.02;
    const uint32_t nx = uint32_t(std::ceil(a / lado - 0.001)) + 1, ny = uint32_t(std::ceil(b / lado - 0.001)) + 1, n = nx * ny;
    std::vector<double> p, q(n * 3), antes;
    std::vector<uint32_t> f;
    for (uint32_t j = 0; j < ny; j++) for (uint32_t i = 0; i < nx; i++) {
        const double x = a * (double(i) / (nx - 1) - 0.5), y = b * (double(j) / (ny - 1) - 0.5);
        if (mantel) p.insert(p.end(), {x, y, grande ? 0.561 : 0.54}); else p.insert(p.end(), {x, 0, 0.4 + y});
    }
    for (uint32_t j = 0; j + 1 < ny; j++) for (uint32_t i = 0; i + 1 < nx; i++) {
        const uint32_t A = j * nx + i, B = A + 1, C = A + nx, D = C + 1;
        if ((i + j) % 2 == 0) f.insert(f.end(), {A, B, D, A, D, C}); else f.insert(f.end(), {A, B, C, B, D, C});
    }
    const std::vector<uint8_t> s(n, 0);
    const int32_t t = jf_tela(m, p.data(), n, f.data(), uint32_t(f.size() / 3), s.data(), a * b * 0.2, 0, atof(v[4]), 0.5, 0.4, 0.002, uint32_t(atoi(v[3])), uint32_t(atoi(v[2])), atof(v[6]));
    if (t < 0) { puts("sin tela"); return 1; }
    jf_calma(m, t, atof(v[6]), atof(v[8]));
    double pronto = 0;
    int peor = 0;
    double hondo = 0, estira = 0, anda = 0, llega = 0;
    std::vector<double> medio;
    const double segundos = mantel ? 4 : 3;
    const int pasos = int(segundos / dt + 0.5), marco = int(1.0 / 30 / dt + 0.5);
    const auto t0 = std::chrono::steady_clock::now();
    double tarda = 0;
    std::vector<double> camino(n, 0);
    for (int k = 1; k <= pasos; k++) {
        const auto t1 = std::chrono::steady_clock::now();
        const double quieto[3] = {0, 0, 0};
        if (atof(v[7]) > 0) jf_viento(m, t, quieto, atof(v[7]));
        if (jf_paso(m)) { puts("se llenó"); return 1; }
        tarda += std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
        if (k % marco) continue;
        jf_puntos(m, t, q.data(), n);
        peor = std::max(peor, jf_cruces(m, t));
        int32_t con;
        hondo = std::max(hondo, jf_hondo(m, t, &con));
        auto d = [&](const std::vector<double> &x, uint32_t i, const std::vector<double> &y, uint32_t j) { return std::sqrt(std::pow(x[i * 3] - y[j * 3], 2) + std::pow(x[i * 3 + 1] - y[j * 3 + 1], 2) + std::pow(x[i * 3 + 2] - y[j * 3 + 2], 2)); };
        for (uint32_t j = 0; j < ny; j++) for (uint32_t i = 0; i + 1 < nx; i++) estira = std::max(estira, d(q, j * nx + i, q, j * nx + i + 1) / d(p, j * nx + i, p, j * nx + i + 1) - 1);
        if (k * dt > segundos - 0.5) { if (medio.empty()) medio = q; else for (uint32_t i = 0; i < n; i++) camino[i] += d(q, i, antes, i); }
        antes = q;
        if (k * dt < 0.8) pronto = q[nx / 2 * 3 + 2];
        if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > 25) { printf("%s propia=%s vueltas=%s dobla=%s paso=%g calma=%s aire=%s lado=%s: pasa de 25 s en %.2f s; cruces %d, estira %.0f%%\n", v[1], v[2], v[3], v[4], dt * 1000, v[6], v[7], v[8], k * dt, peor, estira * 100); return 0; }
    }
    double bajo = 1e9;
    for (uint32_t i = 0; i < n; i++) {
        bajo = std::min(bajo, q[i * 3 + 2]);
        const double l = std::sqrt(std::pow(q[i * 3] - medio[i * 3], 2) + std::pow(q[i * 3 + 1] - medio[i * 3 + 1], 2) + std::pow(q[i * 3 + 2] - medio[i * 3 + 2], 2));
        if (camino[i] - l > anda - llega) anda = camino[i], llega = l;
    }
    printf("%s propia=%s vueltas=%s dobla=%s paso=%g calma=%s aire=%s lado=%s: %.2f s, cruces %d, hondo %.1f mm, estira %.1f%%, bajo %.0f mm, orilla %.0f y luego %.0f mm, tiembla %.2f mm (avanza %.2f)\n", v[1], v[2], v[3], v[4], dt * 1000, v[6], v[7], v[8], tarda, peor, hondo * 1000, estira * 100, bajo * 1000, pronto * 1000, q[nx / 2 * 3 + 2] * 1000, (anda - llega) * 1000, llega * 1000);
    jf_cerrar(m);
}
