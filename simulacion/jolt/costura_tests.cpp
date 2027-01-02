// Prueba interna de las masas y del dibujo alrededor de un apoyo. Se enlaza con la misma biblioteca de Jolt.
#include "jolt.cpp"
#include <cstdio>

int main() {
    const double g[3] = {};
    for (double ancho : {0.4, 0.8}) {
        auto *m = static_cast<Mundo *>(jf_abrir(4, g, 0.005));
        std::vector<double> apoyo;
        for (int i = 0; i < 8; ++i)
            apoyo.insert(apoyo.end(), {i & 1 ? 0.09 : -0.09, i & 2 ? 0.09 : -0.09, i & 4 ? 0.04 : -0.04});
        const uint32_t n = 8;
        const double estado[13] = {0,0,-0.012,1}, ejes[7] = {1,1,1,1};
        if (jf_cuerpo(m, &n, 1, apoyo.data(), estado, 0, ejes, 0.5, 0) < 0) return 1;
        std::vector<double> p;
        std::vector<uint32_t> caras;
        for (uint32_t j = 0; j <= 8; j++) for (uint32_t i = 0; i <= 8; i++) {
            p.insert(p.end(), {ancho * (i / 8.0 - 0.5), 0.05 * j - 0.2, 0.0});
            const uint32_t k = j * 9 + i;
            if (i && j) caras.insert(caras.end(), {k-10,k-9,k,k-10,k,k-1});
        }
        const uint8_t fijos[81] = {};
        const int t = jf_tela(m,p.data(),81,caras.data(),128,fijos,0.64,0,0,0.5,0.4,0.002,4,0,0);
        if (t < 0) return 2;
        {
            const BodyLockRead l(m->sistema.GetBodyLockInterface(), m->ids[t]);
            const auto &v = static_cast<const SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties())->GetVertices();
            double total = 0;
            for (auto &x : v) total += 1.0 / x.mInvMass;
            if (std::abs(total - 0.64) > 1e-6 || std::abs(v[4].mInvMass - 2 * v[40].mInvMass) > 1e-5) return 3;
        }
        double q[243], peor = 0;
        if (jf_puntos(m,t,q,81) != 81) return 4;
        for (auto [i,j] : m->blandos.back().hilos) {
            double a = 0, b = 0;
            for (int k = 0; k < 3; ++k) {
                a += std::pow(p[3*i+k]-p[3*j+k],2);
                b += std::pow(q[3*i+k]-q[3*j+k],2);
            }
            peor = std::max(peor, std::sqrt(b/a)-1);
        }
        printf("%.2f m, estira %.6f %%, centro %.3f mm\n",ancho,100*peor,1000*q[122]);
        if (peor > (ancho < 0.5 ? 0.001 : 0.012) || q[122] < 0.028) return 5;
        jf_cerrar(m);
    }
    // Esquina fina lejos de 0.25, 0.5 y 0.75 de un hilo de 0.10 m (en u = 0.12): el muestreo por radio la levanta.
    {
        auto *m = static_cast<Mundo *>(jf_abrir(4, g, 0.005));
        std::vector<double> filo;
        for (int i = 0; i < 8; ++i)
            filo.insert(filo.end(), {i & 1 ? 0.002 : -0.002, i & 2 ? 0.20 : -0.20, i & 4 ? 0.02 : -0.02});
        const uint32_t n = 8;
        // El filo asoma 1 mm sobre la tela: la salida más corta es por arriba, no de lado (atraviesa el hilo de parte a parte).
        const double estado[13] = {0.012, 0.0, -0.019, 1}, ejes[7] = {1, 1, 1, 1};
        if (jf_cuerpo(m, &n, 1, filo.data(), estado, 0, ejes, 0.5, 0) < 0) return 6;
        const double p[12] = {0.0, -0.1, 0.0, 0.1, -0.1, 0.0, 0.0, 0.1, 0.0, 0.1, 0.1, 0.0};
        const uint32_t caras[6] = {0, 1, 3, 0, 3, 2};
        const uint8_t fijos[4] = {};
        const int t = jf_tela(m, p, 4, caras, 2, fijos, 0.04, 0, 0, 0.5, 0.4, 0.002, 4, 0, 0);
        if (t < 0) return 7;
        double q[12];
        if (jf_puntos(m, t, q, 4) != 4) return 8;
        // En u = 0.12 del hilo (0..1) y (2..3), la altura interpolada debe pasar sobre el filo (0.001 m).
        const double z_sur = q[2] * 0.88 + q[5] * 0.12;
        const double z_norte = q[8] * 0.88 + q[11] * 0.12;
        printf("filo fino: z_sur %.3f mm, z_norte %.3f mm\n", 1000 * z_sur, 1000 * z_norte);
        if (z_sur < 0.001 || z_norte < 0.001) return 9;
        jf_cerrar(m);
    }
}