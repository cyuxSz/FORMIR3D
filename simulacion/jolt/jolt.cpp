// Jolt detrás de una interfaz C mínima. Todo entra y sale en metros, kilos y segundos.
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Geometry/ClosestPoint.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/StateRecorderImpl.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/EstimateCollisionResponse.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/SoftBody/SoftBodyContactListener.h>
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>
#include <Jolt/Physics/SoftBody/SoftBodyManifold.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>
#include <Jolt/Physics/SoftBody/SoftBodyShape.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <array>
#include <map>
#include <thread>
#include <memory>
#include <vector>

#ifdef _WIN32
#define SALE extern "C" __declspec(dllexport)
#else
#define SALE extern "C" __attribute__((visibility("default")))
#endif

using namespace JPH;

namespace {
// Lo prestado lo mueve otro motor: aquí solo lo tocan las telas y los trocitos. Lo solo choca con todo menos entre sí.
constexpr ObjectLayer FIJO = 0, SUELTO = 1, PRESTADO = 2, SOLO = 3;
constexpr bool chocan(uint a, uint b) { return a == SUELTO || b == SUELTO || (a == SOLO) != (b == SOLO); }

struct Capas final : BroadPhaseLayerInterface {
    uint GetNumBroadPhaseLayers() const override { return 4; }
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer l) const override { return BroadPhaseLayer(uint8(l)); }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char *GetBroadPhaseLayerName(BroadPhaseLayer) const override { return "capa"; }
#endif
};
struct ContraCapa final : ObjectVsBroadPhaseLayerFilter { bool ShouldCollide(ObjectLayer a, BroadPhaseLayer b) const override { return chocan(a, b.GetValue()); } };
struct ContraCuerpo final : ObjectLayerPairFilter { bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override { return chocan(a, b); } };

struct Toque { double v[10]; };

// GCC no acepta una lambda con argumentos libres.
void callar(const char *, ...) {}

// Jolt no hace chocar una tela consigo misma. Aquí cada punto se frena antes de cruzar una cara cercana.
struct Pliegue {
    uint32_t cuerpo;
    float hueco, celda;
    uint32_t veces;
    std::vector<Vec3> reposo;
    std::vector<uint32_t> cabeza, sigue;
    std::vector<uint8_t> junto;
    std::vector<uint32_t> cajon, orden, inicio; // para buscar sin pedir memoria cada vez
    std::vector<std::pair<uint32_t, uint32_t>> orillas;
    std::vector<uint32_t> desde, de_cada; // las orillas de cada punto
    std::vector<Vec3> previa; // antes del paso
    std::vector<Vec3> base; // dónde estaba la tela al hacer las dos listas que siguen
    std::vector<std::pair<uint32_t, uint32_t>> contra, cruzan;
    struct Roce { uint32_t k; float s, w; Float3 n; float d; }; // qué par de las listas, en qué lugar de cada uno, hacia dónde y a qué distancia
    std::vector<Roce> roces;

    // Reparte `n` cosas entre los hilos, si hay: `f` recibe qué parte es, desde dónde y hasta dónde.
    static constexpr uint32_t PARTES = 4;
    template <class F> static void repartir_en(JobSystem *hilos, uint32_t n, const F &f) {
        if (!hilos || n < 2048) { f(0, 0, n); return; }
        JobSystem::Barrier *fin = hilos->CreateBarrier();
        if (!fin) { f(0, 0, n); return; }
        for (uint32_t k = 0; k < PARTES; k++) fin->AddJob(hilos->CreateJob("tela", Color::sWhite, [&f, k, n] { f(k, uint32_t(uint64_t(n) * k / PARTES), uint32_t(uint64_t(n) * (k + 1) / PARTES)); }));
        hilos->WaitForJobs(fin);
        hilos->DestroyBarrier(fin);
    }
    // Lo mismo, y pega lo que halló cada parte en el orden en que saldría con un solo hilo.
    template <class T, class F> static void juntar(JobSystem *hilos, uint32_t n, std::vector<T> &todo, const F &f) {
        std::vector<T> partes[PARTES];
        repartir_en(hilos, n, [&](uint32_t k, uint32_t de, uint32_t a) { f(k ? partes[k] : todo, de, a); });
        for (const auto &p : partes) todo.insert(todo.end(), p.begin(), p.end());
    }

    bool cosido(uint32_t i, uint32_t j) const { return (reposo[i] - reposo[j]).LengthSq() < celda * celda * 1.02f; }
    void coser(const std::vector<std::pair<uint32_t, uint32_t>> &hilos) {
        orillas = hilos;
        desde.assign(reposo.size() + 1, 0);
        for (const auto &h : hilos) desde[h.first + 1]++, desde[h.second + 1]++;
        for (size_t i = 1; i < desde.size(); i++) desde[i] += desde[i - 1];
        de_cada.resize(hilos.size() * 2);
        auto va = desde;
        for (uint32_t e = 0; e < hilos.size(); e++) de_cada[va[hilos[e].first]++] = e, de_cada[va[hilos[e].second]++] = e;
    }

    static uint32_t llave(int x, int y, int z, uint32_t mascara) { return (uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u ^ uint32_t(z) * 83492791u) & mascara; }
    int de(float v) const { return int(std::floor(v / celda)); }

    void repartir(const Array<SoftBodyVertex> &v) {
        uint32_t n = 64;
        while (n < v.size()) n *= 2;
        cabeza.assign(n, UINT32_MAX);
        sigue.resize(v.size());
        for (uint32_t i = 0; i < v.size(); i++) {
            uint32_t &c = cabeza[llave(de(v[i].mPosition.GetX()), de(v[i].mPosition.GetY()), de(v[i].mPosition.GetZ()), n - 1)];
            sigue[i] = c;
            c = i;
        }
    }
    // Llama a `f` con cada punto de la caja, una sola vez.
    template <class F> void cerca(const Array<SoftBodyVertex> &v, Vec3 lo, Vec3 hi, F f) const {
        const uint32_t n = uint32_t(cabeza.size()) - 1;
        // Una cara muy estirada tocaría millones de casillas: sale más barato ver todos los puntos.
        const Vec3 l = (hi - lo) / celda + Vec3::sOne();
        if (!(l.GetX() * l.GetY() * l.GetZ() < float(v.size()) + 512.0f)) {
            for (uint32_t i = 0; i < v.size(); i++) if (!Vec3::sLess(v[i].mPosition, lo).TestAnyXYZTrue() && !Vec3::sGreater(v[i].mPosition, hi).TestAnyXYZTrue()) f(i);
            return;
        }
        for (int x = de(lo.GetX()); x <= de(hi.GetX()); x++) for (int y = de(lo.GetY()); y <= de(hi.GetY()); y++) for (int z = de(lo.GetZ()); z <= de(hi.GetZ()); z++)
            for (uint32_t i = cabeza[llave(x, y, z, n)]; i != UINT32_MAX; i = sigue[i]) {
                const Vec3 p = v[i].mPosition;
                if (de(p.GetX()) == x && de(p.GetY()) == y && de(p.GetZ()) == z) f(i);
            }
    }
    bool vecino(uint32_t i, const SoftBodySharedSettings::Face &c) const {
        for (int k = 0; k < 3; k++) if ((reposo[i] - reposo[c.mVertex[k]]).Length() < celda * 1.01f) return true;
        return false;
    }
    // Marca los puntos que tienen cerca una parte de la tela que extendida les queda lejos. Donde no hay pliegues no hay nada que cuidar.
    // Cada pareja se mira una vez, desde casillas del tamaño de `lejos`. Si dos casillas caen en el mismo cajón se repite alguna, y da igual.
    void marcar(const Array<SoftBodyVertex> &v, float lejos) {
        junto.assign(v.size(), 0);
        const uint32_t n = uint32_t(cabeza.size());
        const float lado = lejos * 1.001f;
        const auto casilla = [&](uint32_t i, int k) { return int(std::floor(v[i].mPosition[k] / lado)); };
        cajon.resize(v.size()), orden.resize(v.size()), inicio.assign(n + 1, 0);
        for (uint32_t i = 0; i < v.size(); i++) inicio[(cajon[i] = llave(casilla(i, 0), casilla(i, 1), casilla(i, 2), n - 1)) + 1]++;
        for (uint32_t c = 0; c < n; c++) inicio[c + 1] += inicio[c];
        for (uint32_t i = uint32_t(v.size()); i-- > 0;) orden[--inicio[cajon[i] + 1]] = i;
        // `inicio[c + 1]` quedó donde empieza el cajón `c`, y el siguiente dice dónde acaba.
        inicio.push_back(uint32_t(v.size()));
        const auto mirar = [&](uint32_t i, uint32_t j) {
            if (junto[i] && junto[j]) return;
            const float d = (v[i].mPosition - v[j].mPosition).LengthSq();
            if (d < lejos * lejos && d < 0.5f * (reposo[i] - reposo[j]).LengthSq()) junto[i] = junto[j] = 1;
        };
        for (uint32_t i = 0; i < v.size(); i++) {
            const int x = casilla(i, 0), y = casilla(i, 1), z = casilla(i, 2);
            for (uint32_t k = inicio[cajon[i] + 1]; k < inicio[cajon[i] + 2]; k++) if (orden[k] > i) mirar(i, orden[k]);
            for (int q = 14; q < 27; q++) {
                const uint32_t c = llave(x + q / 9 - 1, y + q / 3 % 3 - 1, z + q % 3 - 1, n - 1);
                for (uint32_t k = inicio[c + 1]; k < inicio[c + 2]; k++) mirar(i, orden[k]);
            }
        }
    }
    // Quita a cuatro puntos la velocidad con que se juntarían de más. `b` dice cuánto pesa cada uno en los dos lugares que se acercan.
    void apartar(Array<SoftBodyVertex> &v, const uint32_t *q, const float *b, Vec3 n, float d, float dt) const {
        float peso = 0;
        Vec3 r = Vec3::sZero();
        for (int k = 0; k < 4; k++) peso += b[k] * b[k] * v[q[k]].mInvMass, r += v[q[k]].mVelocity * b[k];
        if (peso <= 0) return;
        const float va = r.Dot(n), quiere = d > hueco ? (0.5f * hueco - d) / dt : std::min(0.1f * (hueco - d) / dt, 0.15f);
        if (va >= quiere) return;
        Vec3 j = n * (quiere - va);
        if (d < hueco) j -= (r - n * va) * 0.1f;
        j /= peso;
        for (int k = 0; k < 4; k++) v[q[k]].mVelocity += j * (b[k] * v[q[k]].mInvMass);
    }
    // Anota qué puntos y caras, y qué orillas, podrían encontrarse antes de que la tela se mueva `aire` / 2 por dentro.
    void buscar(const SoftBodyMotionProperties *t, float aire, JobSystem *hilos) {
        const auto &v = t->GetVertices();
        repartir(v);
        marcar(v, aire + celda * 1.3f);
        base.resize(v.size());
        for (size_t i = 0; i < v.size(); i++) base[i] = v[i].mPosition;
        contra.clear(), cruzan.clear();
        const Vec3 ancho = Vec3::sReplicate(aire);
        const auto &caras = t->GetFaces();
        juntar(hilos, uint32_t(caras.size()), contra, [&](auto &van, uint32_t de, uint32_t a_) { for (uint32_t f = de; f < a_; f++) {
            const auto &c = caras[f];
            if (!junto[c.mVertex[0]] && !junto[c.mVertex[1]] && !junto[c.mVertex[2]]) continue;
            const Vec3 a = v[c.mVertex[0]].mPosition, b = v[c.mVertex[1]].mPosition, d = v[c.mVertex[2]].mPosition;
            const Vec3 n = (b - a).Cross(d - a).NormalizedOr(Vec3::sZero());
            cerca(v, Vec3::sMin(a, Vec3::sMin(b, d)) - ancho, Vec3::sMax(a, Vec3::sMax(b, d)) + ancho, [&](uint32_t i) {
                if (std::abs((v[i].mPosition - a).Dot(n)) < aire && !vecino(i, c)) van.push_back({i, f});
            });
        } });
        const Vec3 mas = ancho + Vec3::sReplicate(celda * 0.51f);
        juntar(hilos, uint32_t(orillas.size()), cruzan, [&](auto &van, uint32_t de, uint32_t a_) {
        std::vector<uint32_t> vista(orillas.size() - de, UINT32_MAX); // la última orilla con que se miró cada una
        for (uint32_t e = de; e < a_; e++) {
            const auto [i, j] = orillas[e];
            if (!junto[i] && !junto[j]) continue;
            const Vec3 a = v[i].mPosition, b = v[j].mPosition, lo = Vec3::sMin(a, b) - ancho, hi = Vec3::sMax(a, b) + ancho;
            cerca(v, lo + ancho - mas, hi - ancho + mas, [&](uint32_t k) {
                for (uint32_t h = desde[k]; h < desde[k + 1]; h++) {
                    const uint32_t o = de_cada[h];
                    if (o <= e || vista[o - de] == e) continue;
                    vista[o - de] = e;
                    const auto [g, l] = orillas[o];
                    const Vec3 c = v[g].mPosition, d = v[l].mPosition;
                    if (Vec3::sLess(Vec3::sMax(c, d), lo).TestAnyXYZTrue() || Vec3::sGreater(Vec3::sMin(c, d), hi).TestAnyXYZTrue()) continue;
                    if (cosido(i, g) || cosido(i, l) || cosido(j, g) || cosido(j, l)) continue;
                    van.push_back({e, o});
                }
            });
        }
        });
    }
    bool movida(const Array<SoftBodyVertex> &v, float tope) const {
        if (base.size() != v.size()) return true;
        Vec3 va = Vec3::sZero();
        for (size_t i = 0; i < v.size(); i++) va += v[i].mPosition - base[i];
        va /= float(v.size());
        for (size_t i = 0; i < v.size(); i++) if ((v[i].mPosition - base[i] - va).LengthSq() > tope * tope) return true;
        return false;
    }
    // Antes de cada paso: cuida cada punto contra las caras y cada orilla contra las otras. Nunca mueve puntos, porque eso estira los
    // hilos y al regresar la tela estalla.
    void frenar(SoftBodyMotionProperties *t, float dt, JobSystem *hilos) {
        auto &v = t->GetVertices();
        const float ve = hueco + std::min(celda * 0.5f, 6.0f * dt), holgura = celda * 0.4f;
        if (movida(v, holgura * 0.5f)) buscar(t, ve + holgura, hilos);
        const auto &caras = t->GetFaces();
        // Los puntos no se mueven mientras se frena: lo que mide cada encuentro se saca una vez y las vueltas solo tocan velocidades.
        roces.clear();
        const auto puntos_y_caras = [&](std::vector<Roce> &van, uint32_t de, uint32_t a_) {
            for (uint32_t k = de; k < a_; k++) {
                const auto [i, f] = contra[k];
                const uint32_t *q = caras[f].mVertex;
                const Vec3 a = v[q[0]].mPosition, ab = v[q[1]].mPosition - a, ac = v[q[2]].mPosition - a, p = v[i].mPosition - a;
                const Vec3 n = ab.Cross(ac);
                const float nn = n.LengthSq(), h = p.Dot(n);
                if (nn < 1.0e-16f || h * h > ve * ve * nn) continue;
                const float u = p.Cross(ac).Dot(n) / nn, w = ab.Cross(p).Dot(n) / nn;
                if (u < -0.05f || w < -0.05f || u + w > 1.05f) continue;
                const float largo = std::sqrt(nn);
                Roce r{k, u, w, {}, std::abs(h) / largo};
                ((h < 0 ? -n : n) / largo).StoreFloat3(&r.n);
                van.push_back(r);
            }
        };
        const auto orilla_y_orilla = [&](std::vector<Roce> &van, uint32_t de, uint32_t a_) {
            for (uint32_t k = de; k < a_; k++) {
                const auto [i, j] = orillas[cruzan[k].first];
                const auto [g, l] = orillas[cruzan[k].second];
                const Vec3 a = v[i].mPosition, x = v[j].mPosition - a, c = v[g].mPosition, y = v[l].mPosition - c, z = a - c;
                const float xx = x.LengthSq(), yy = y.LengthSq(), xy = x.Dot(y), xz = x.Dot(z), yz = y.Dot(z), den = xx * yy - xy * xy;
                if (den < 1.0e-4f * xx * yy) continue;
                const float s = (xy * yz - xz * yy) / den, w = (xx * yz - xy * xz) / den;
                if (s < 0 || s > 1 || w < 0 || w > 1) continue;
                const Vec3 n = z + x * s - y * w;
                const float d = n.Length();
                if (d > ve || d < 1.0e-7f) continue;
                Roce r{k, s, w, {}, d};
                (n / d).StoreFloat3(&r.n);
                van.push_back(r);
            }
        };
        juntar(hilos, uint32_t(contra.size()), roces, puntos_y_caras);
        const size_t de_cara = roces.size();
        juntar(hilos, uint32_t(cruzan.size()), roces, orilla_y_orilla);
        for (uint32_t vez = 0; vez < veces; vez++) for (size_t x = 0; x < roces.size(); x++) {
            const Roce &c = roces[x];
            if (x < de_cara) {
                const uint32_t *f = caras[contra[c.k].second].mVertex, q[4] = {contra[c.k].first, f[0], f[1], f[2]};
                const float b[4] = {1, c.s + c.w - 1, -c.s, -c.w};
                apartar(v, q, b, Vec3(c.n), c.d, dt);
            } else {
                const auto &e = orillas[cruzan[c.k].first], &o = orillas[cruzan[c.k].second];
                const uint32_t q[4] = {e.first, e.second, o.first, o.second};
                const float b[4] = {1 - c.s, c.s, c.w - 1, -c.w};
                apartar(v, q, b, Vec3(c.n), c.d, dt);
            }
        }
    }
    void recordar(const Array<SoftBodyVertex> &v) {
        previa.resize(v.size());
        for (size_t i = 0; i < v.size(); i++) previa[i] = v[i].mPosition;
    }
    // Después del paso: si algo alcanzó a cruzar, sus cuatro puntos avanzan juntos desde donde estaban, a la velocidad de todos.
    // En un montón, separar a unos cruza a otros: si en ocho vueltas no se acaba, todos los que se estorban avanzan como un solo grupo,
    // y por dentro ya no pueden cruzarse.
    void deshacer(SoftBodyMotionProperties *t, JobSystem *hilos) const {
        auto &v = t->GetVertices();
        const auto &caras = t->GetFaces();
        const auto junta = [&](const uint32_t *q) {
            // La velocidad se promedia aparte: Jolt saca de un empujón al punto que se metió en algo, y contarlo como velocidad mete
            // más energía cuanto más chico es el paso.
            Vec3 va = Vec3::sZero(), lleva = Vec3::sZero();
            float masa = 0;
            for (int k = 0; k < 4; k++) {
                if (v[q[k]].mInvMass <= 0) { va = lleva = Vec3::sZero(), masa = 1; break; }
                const float m = 1 / v[q[k]].mInvMass;
                va += (v[q[k]].mPosition - previa[q[k]]) * m, lleva += v[q[k]].mVelocity * m, masa += m;
            }
            va /= masa, lleva /= masa;
            for (int k = 0; k < 4; k++) v[q[k]].mPosition = previa[q[k]] + va, v[q[k]].mVelocity = lleva;
        };
        std::vector<uint32_t> jefe, en_grupo;
        const auto manda = [&](uint32_t i) { while (jefe[i] != i) i = jefe[i] = jefe[jefe[i]]; return i; };
        const auto separa = [&](const uint32_t *q) {
            if (jefe.empty()) { junta(q); return; }
            for (int k = 0; k < 4; k++) en_grupo.push_back(q[k]);
            for (int k = 1; k < 4; k++) jefe[manda(q[k])] = manda(q[0]);
        };
        struct Suma { Vec3 va, lleva; float masa; bool fijo; };
        const auto cruza_cara = [&](uint32_t i, uint32_t f) {
            const uint32_t *q = caras[f].mVertex;
            const Vec3 a = v[q[0]].mPosition, ab = v[q[1]].mPosition - a, ac = v[q[2]].mPosition - a, p = v[i].mPosition - a, n = ab.Cross(ac);
            const Vec3 z = previa[q[0]], m = (previa[q[1]] - z).Cross(previa[q[2]] - z);
            const float era = (previa[i] - z).Dot(m), es = p.Dot(n);
            if (era * es >= 0) return false;
            const auto dentro = [](Vec3 p, Vec3 ab, Vec3 ac) {
                const Vec3 n = ab.Cross(ac);
                const float nn = n.LengthSq(), u = p.Cross(ac).Dot(n), w = ab.Cross(p).Dot(n);
                return u >= -0.05f * nn && w >= -0.05f * nn && u + w <= 1.05f * nn;
            };
            // También cuenta si pasó por la cara y al final del paso ya se había salido de ella: se mira en el momento en que cruza.
            const float t = era / (era - es);
            const Vec3 a0 = z + (a - z) * t;
            if (!dentro(p, ab, ac) && !dentro(previa[i] + (v[i].mPosition - previa[i]) * t - a0, previa[q[1]] + (v[q[1]].mPosition - previa[q[1]]) * t - a0, previa[q[2]] + (v[q[2]].mPosition - previa[q[2]]) * t - a0)) return false;
            return true;
        };
        const auto cruza_orilla = [&](uint32_t e, uint32_t o) {
            const uint32_t q[4] = {orillas[e].first, orillas[e].second, orillas[o].first, orillas[o].second};
            const Vec3 a = v[q[0]].mPosition, x = v[q[1]].mPosition - a, c = v[q[2]].mPosition, y = v[q[3]].mPosition - c, z = a - c;
            const Vec3 a0 = previa[q[0]], c0 = previa[q[2]];
            const Vec3 x0 = previa[q[1]] - a0, y0 = previa[q[3]] - c0;
            const float era = (a0 - c0).Dot(x0.Cross(y0)), es = z.Dot(x.Cross(y));
            if (era * es >= 0) return false;
            const auto tocan = [](Vec3 x, Vec3 y, Vec3 z) {
                const float xx = x.LengthSq(), yy = y.LengthSq(), xy = x.Dot(y), xz = x.Dot(z), yz = y.Dot(z), den = xx * yy - xy * xy;
                const float s = xy * yz - xz * yy, w = xx * yz - xy * xz;
                return s >= -0.02f * den && s <= 1.02f * den && w >= -0.02f * den && w <= 1.02f * den;
            };
            const float t = era / (era - es);
            if (!tocan(x, y, z) && !tocan(x0 + (x - x0) * t, y0 + (y - y0) * t, (a0 - c0) * (1 - t) + z * t)) return false;
            return true;
        };
        // Casi ningún paso cruza nada: el primer cruce se busca entre todos los hilos y solo de ahí en adelante se arregla en orden.
        const uint32_t nc = uint32_t(contra.size()), no = uint32_t(cruzan.size());
        const auto cruza = [&](uint32_t k) { return k < nc ? cruza_cara(contra[k].first, contra[k].second) : cruza_orilla(cruzan[k - nc].first, cruzan[k - nc].second); };
        for (int vez = 0; vez < 40; vez++) {
            if (vez == 8) { jefe.resize(v.size()); for (uint32_t i = 0; i < jefe.size(); i++) jefe[i] = i; }
            uint32_t halla[PARTES];
            std::fill(halla, halla + PARTES, nc + no);
            repartir_en(hilos, nc + no, [&](uint32_t parte, uint32_t de, uint32_t a) { for (uint32_t k = de; k < a; k++) if (cruza(k)) { halla[parte] = k; return; } });
            const uint32_t primero = *std::min_element(halla, halla + PARTES);
            if (primero == nc + no) return;
            for (uint32_t k = primero; k < nc + no; k++) {
                if (k > primero && !cruza(k)) continue;
                if (k < nc) {
                    const uint32_t *c = caras[contra[k].second].mVertex, q[4] = {contra[k].first, c[0], c[1], c[2]};
                    separa(q);
                } else {
                    const auto &x = orillas[cruzan[k - nc].first], &y = orillas[cruzan[k - nc].second];
                    const uint32_t q[4] = {x.first, x.second, y.first, y.second};
                    separa(q);
                }
            }
            if (jefe.empty()) continue;
            std::sort(en_grupo.begin(), en_grupo.end());
            en_grupo.erase(std::unique(en_grupo.begin(), en_grupo.end()), en_grupo.end());
            std::map<uint32_t, Suma> grupos;
            for (uint32_t i : en_grupo) {
                Suma &g = grupos.emplace(manda(i), Suma{Vec3::sZero(), Vec3::sZero(), 0, false}).first->second;
                if (v[i].mInvMass <= 0) { g.fijo = true; continue; }
                const float m = 1 / v[i].mInvMass;
                g.va += (v[i].mPosition - previa[i]) * m, g.lleva += v[i].mVelocity * m, g.masa += m;
            }
            for (uint32_t i : en_grupo) {
                const Suma &g = grupos.at(manda(i));
                const bool quieto = g.fijo || g.masa <= 0;
                v[i].mPosition = quieto ? previa[i] : previa[i] + g.va / g.masa, v[i].mVelocity = quieto ? Vec3::sZero() : g.lleva / g.masa;
            }
        }
    }
    // Cuántas orillas de la tela pasan por en medio de otra de sus caras.
    int cruces(const SoftBodyMotionProperties *t) {
        const auto &v = t->GetVertices();
        repartir(v);
        std::vector<std::vector<uint32_t>> con(v.size());
        for (const auto &c : t->GetFaces()) for (int k = 0; k < 3; k++) { const uint32_t x = std::min(c.mVertex[k], c.mVertex[(k + 1) % 3]), y = std::max(c.mVertex[k], c.mVertex[(k + 1) % 3]); if (std::find(con[x].begin(), con[x].end(), y) == con[x].end()) con[x].push_back(y); }
        int n = 0;
        const Vec3 aire = Vec3::sReplicate(celda);
        for (const auto &c : t->GetFaces()) {
            const Vec3 a = v[c.mVertex[0]].mPosition, ab = v[c.mVertex[1]].mPosition - a, ac = v[c.mVertex[2]].mPosition - a, m = ab.Cross(ac);
            cerca(v, Vec3::sMin(a, Vec3::sMin(a + ab, a + ac)) - aire, Vec3::sMax(a, Vec3::sMax(a + ab, a + ac)) + aire, [&](uint32_t i) {
                if (vecino(i, c)) return;
                for (uint32_t j : con[i]) {
                    if (vecino(j, c)) continue;
                    const Vec3 p = v[i].mPosition - a, d = v[j].mPosition - v[i].mPosition;
                    const float s = p.Dot(m), e = (p + d).Dot(m);
                    if ((s > 0) == (e > 0)) continue;
                    const Vec3 q = p + d * (s / (s - e));
                    const float u = q.Cross(ac).Dot(m) / m.LengthSq(), w = ab.Cross(q).Dot(m) / m.LengthSq();
                    if (u > 0 && w > 0 && u + w < 1) n++;
                }
            });
        }
        return n;
    }
};

// Lo que una tela o un cuerpo blando toca en este paso, junto por cada cuerpo con el que choca.
struct Blando { uint32_t cuerpo; std::vector<Vec3> antes; struct Con { BodyID quien; Vec3 punto, normal, lleva; float fuerza; }; std::vector<Con> toca; std::vector<std::pair<uint32_t, uint32_t>> hilos; float calma; std::vector<Vec3> dibujo;
    bool tela = false;
    std::vector<float> topes; // lo más rápido que puede acabar cada punto en este paso
    std::vector<float> largos; // lo más que puede medir cada hilo, al cuadrado
    void medir(const double *p) {
        for (const auto &h : hilos) {
            const double x = p[h.first * 3] - p[h.second * 3], y = p[h.first * 3 + 1] - p[h.second * 3 + 1], z = p[h.first * 3 + 2] - p[h.second * 3 + 2];
            largos.push_back(float(100.0 * (x * x + y * y + z * z)));
        }
    }
};

// Jolt solo hace chocar los nudos de una tela, y lo que cabe entre dos la atraviesa. Aquí chocan también sus caras con las puntas de las
// piezas y con los trocitos. Cada punta recuerda de qué lado de la tela venía: si el paso la pasó al otro, se le regresa.
struct Red {
    uint32_t cuerpo;
    float grueso, roce;
    Pliegue h{};
    std::vector<uint32_t> desde, de_cada; // las caras de cada punto
    std::vector<uint32_t> vista; // para quién se miró cada cara: sale una vez por cada una de sus esquinas
    uint32_t turno = 0;
    std::vector<uint8_t> orilla;
    std::map<uint64_t, float> lado;

    struct Pega { Body *quien; Vec3 r, n; uint32_t q[4]; float b[3], hueco, jn; Vec3 jt; Vec3 lugar, iba; };
    std::vector<Pega> pegan;

    void coser(uint32_t n, const uint32_t *esquinas, uint32_t caras, float celda) {
        h.celda = celda;
        desde.assign(n + 1, 0);
        orilla.assign(n, 0);
        std::map<std::pair<uint32_t, uint32_t>, int> lados;
        for (uint32_t i = 0; i < caras * 3; i++) {
            desde[esquinas[i] + 1]++;
            const uint32_t x = esquinas[i], y = esquinas[i / 3 * 3 + (i + 1) % 3];
            lados[{std::min(x, y), std::max(x, y)}]++;
        }
        for (uint32_t i = 1; i <= n; i++) desde[i] += desde[i - 1];
        de_cada.resize(caras * 3);
        vista.assign(caras, 0);
        auto va = desde;
        for (uint32_t i = 0; i < caras * 3; i++) de_cada[va[esquinas[i]]++] = i / 3;
        for (const auto &l : lados) if (l.second == 1) orilla[l.first.first] = orilla[l.first.second] = 1;
    }
    // Hacia dónde mira la tela en ese lugar de una cara. En un doblez se juntan varias, y una sola engaña sobre el lado: cada una cuenta
    // según el ángulo con que llega.
    Vec3 mira(const SoftBodyMotionProperties *t, uint32_t cual, const float *b) const {
        const auto &v = t->GetVertices();
        const auto &caras = t->GetFaces();
        const uint32_t *q = caras[cual].mVertex;
        uint32_t en[3], n = 0;
        for (int k = 0; k < 3; k++) if (b[k] > 0.001f) en[n++] = q[k];
        const auto normal = [&](const uint32_t *w) { return (v[w[1]].mPosition - v[w[0]].mPosition).Cross(v[w[2]].mPosition - v[w[0]].mPosition).NormalizedOr(Vec3::sZero()); };
        if (n != 1 && n != 2) return normal(q);
        Vec3 suma = Vec3::sZero();
        for (uint32_t k = desde[en[0]]; k < desde[en[0] + 1]; k++) {
            const uint32_t *w = caras[de_cada[k]].mVertex;
            if (n == 2) {
                if (w[0] == en[1] || w[1] == en[1] || w[2] == en[1]) suma += normal(w);
                continue;
            }
            const int e = w[0] == en[0] ? 0 : w[1] == en[0] ? 1 : 2;
            const Vec3 x = (v[w[(e + 1) % 3]].mPosition - v[en[0]].mPosition).NormalizedOr(Vec3::sZero()), y = (v[w[(e + 2) % 3]].mPosition - v[en[0]].mPosition).NormalizedOr(Vec3::sZero());
            suma += normal(w) * std::acos(std::min(std::max(x.Dot(y), -1.0f), 1.0f));
        }
        return suma.NormalizedOr(normal(q));
    }
    void punta(const SoftBodyMotionProperties *t, uint64_t llave, Body *c, Vec3 x, Vec3 r, float radio, float dt) {
        const auto &v = t->GetVertices();
        const auto &caras = t->GetFaces();
        const float corre = (c->GetLinearVelocity() + c->GetAngularVelocity().Cross(r)).Length() * dt * 2, alcance = radio + grueso + std::max(h.celda * 0.5f, corre);
        float mejor = alcance * alcance;
        uint32_t cual = UINT32_MAX;
        Vec3 en = Vec3::sZero();
        turno++;
        const Vec3 ancho = Vec3::sReplicate(alcance + h.celda * 0.6f);
        h.cerca(v, x - ancho, x + ancho, [&](uint32_t i) {
            for (uint32_t k = desde[i]; k < desde[i + 1]; k++) {
                const uint32_t f = de_cada[k];
                if (vista[f] == turno) continue;
                vista[f] = turno;
                const uint32_t *q = caras[f].mVertex;
                uint32_t parte;
                const Vec3 p = ClosestPoint::GetClosestPointOnTriangle(v[q[0]].mPosition - x, v[q[1]].mPosition - x, v[q[2]].mPosition - x, parte);
                if (p.LengthSq() < mejor) mejor = p.LengthSq(), cual = f, en = p;
            }
        });
        if (cual == UINT32_MAX) { lado.erase(llave); return; }
        const uint32_t *q = caras[cual].mVertex;
        const Vec3 a = v[q[0]].mPosition - x, b = v[q[1]].mPosition - x, d = v[q[2]].mPosition - x;
        Pega y{c, r, Vec3::sZero(), {q[0], q[1], q[2], 0}, {0, 0, 0}, 0, 0, Vec3::sZero(), x + en, Vec3::sZero()};
        if (!ClosestPoint::GetBaryCentricCoordinates(a - en, b - en, d - en, y.b[0], y.b[1], y.b[2])) return;
        const Vec3 cara = mira(t, cual, y.b);
        const float s = -en.Dot(cara), lejos = std::sqrt(mejor);
        const auto ya = lado.find(llave);
        const float signo = ya != lado.end() ? ya->second : (s >= 0 ? 1.0f : -1.0f);
        // Ya se salió por la orilla de la tela: no hay nada que lo detenga.
        bool fuera = true;
        for (int k = 0; k < 3; k++) if (y.b[k] > 0.001f && !orilla[q[k]]) fuera = false;
        if (fuera && std::abs(s) < lejos * 0.7f) { lado.erase(llave); return; }
        if (ya == lado.end()) lado[llave] = signo;
        const bool bien = signo * s >= 0;
        y.n = lejos > 1.0e-6f ? en * ((bien ? -1.0f : 1.0f) / lejos) : cara * signo;
        y.hueco = (bien ? lejos : -lejos) - radio - grueso;
        for (int k = 0; k < 3; k++) y.iba += v[q[k]].mVelocity * y.b[k];
        pegan.push_back(y);
    }
    void resolver(SoftBodyMotionProperties *t, float dt) {
        auto &v = t->GetVertices();
        const auto empuja = [&](Pega &y, Vec3 j) {
            MotionProperties *m = y.quien->GetMotionProperties();
            m->SetLinearVelocity(m->GetLinearVelocity() + j * m->GetInverseMass());
            m->SetAngularVelocity(m->GetAngularVelocity() + y.quien->GetInverseInertia().Multiply3x3(y.r.Cross(j)));
            for (int k = 0; k < 3; k++) v[y.q[k]].mVelocity -= j * (y.b[k] * v[y.q[k]].mInvMass);
        };
        const auto cede = [&](const Pega &y, Vec3 n) {
            float w = y.quien->GetMotionProperties()->GetInverseMass() + y.quien->GetInverseInertia().Multiply3x3(y.r.Cross(n)).Cross(y.r).Dot(n);
            for (int k = 0; k < 3; k++) w += y.b[k] * y.b[k] * v[y.q[k]].mInvMass;
            return w;
        };
        const auto junta = [&](const Pega &y) {
            Vec3 u = y.quien->GetLinearVelocity() + y.quien->GetAngularVelocity().Cross(y.r);
            for (int k = 0; k < 3; k++) u -= v[y.q[k]].mVelocity * y.b[k];
            return u;
        };
        // La tela tensa regresa a sus nudos en el mismo paso, y pesan tan poco que un tope fijo no la alcanza: entre más hondo, más rápido.
        for (int vez = 0; vez < 8; vez++) for (auto &y : pegan) {
            const float w = cede(y, y.n), quiere = y.hueco > 0 ? -y.hueco / dt : std::min(-0.2f * y.hueco / dt, 1.0f - 500.0f * y.hueco);
            if (w <= 0) continue;
            const float jn = std::max(y.jn + (quiere - junta(y).Dot(y.n)) / w, 0.0f);
            empuja(y, y.n * (jn - y.jn));
            y.jn = jn;
            Vec3 u = junta(y);
            u -= y.n * u.Dot(y.n);
            const float va = u.Length();
            if (va < 1.0e-6f) continue;
            const Vec3 antes = y.jt;
            y.jt -= u / cede(y, u / va);
            const float tope = roce * jn, lleva = y.jt.Length();
            if (lleva > tope) y.jt *= tope / lleva;
            empuja(y, y.jt - antes);
        }
    }
};

struct Mundo final : ContactListener, SoftBodyContactListener {
    TempAllocatorImplWithMallocFallback memoria{16 * 1024 * 1024};
    // Un solo hilo: el orden no cambia y el resultado tampoco.
    JobSystemSingleThreaded trabajos{cMaxPhysicsJobs};
    // Varios hilos solo para una tela grande sin nada suelto alrededor: Jolt la parte en grupos que no comparten puntos y el orden da igual.
    std::unique_ptr<JobSystemThreadPool> varios;
    Capas capas;
    ContraCapa contra_capa;
    ContraCuerpo contra_cuerpo;
    PhysicsSystem sistema;
    std::vector<BodyID> ids;
    // Lo que mide cada trocito, en metros; 0 si no es uno.
    std::vector<float> migas;
    // A qué velocidad iba lo más rápido que tocó cada trocito en este paso.
    std::vector<float> topes;
    // Qué tanto está metido cada trocito en algo fijo, en partes de su tamaño: en este paso y en el anterior.
    std::vector<float> hunde, hundia;
    // Las puntas de lo prestado, desde su centro, y lo que mide la más lejana.
    std::vector<std::vector<Vec3>> puntas;
    std::vector<Vec3> sueltas; // las del último cuerpo que se puso
    uint32_t partes = 0;
    std::vector<float> alcanza;
    std::vector<Red> redes;
    std::vector<std::map<uint64_t, float>> lados;
    StateRecorderImpl guardado;
    std::vector<Toque> toques;
    std::vector<Pliegue> pliegues;
    std::vector<Blando> blandos;
    float dt = 0.001f;
    bool listo = false;

    void anotar(const Body &a, const Body &b, const ContactManifold &m, const ContactSettings &s) {
        if (m.mRelativeContactPointsOn1.empty()) return;
        CollisionEstimationResult r;
        EstimateCollisionResponse(a, b, m, r, s, 0.05f);
        const uint n = m.mRelativeContactPointsOn1.size();
        for (uint i = 0; i < n; i++) {
            const RVec3 p = m.GetWorldSpaceContactPointOn1(i);
            const Vec3 q = -m.mWorldSpaceNormal; // empuja al primero
            const float j = i < r.mContactImpulse.size() ? r.mContactImpulse[i] : 0.0f;
            const float hondo = m.mPenetrationDepth > 0.0f ? m.mPenetrationDepth : 0.0f;
            toques.push_back({{double(a.GetUserData()), double(b.GetUserData()), double(p.GetX()), double(p.GetY()), double(p.GetZ()), q.GetX(), q.GetY(), q.GetZ(), j / dt, hondo}});
        }
    }
    // De los trocitos contra la tela se encarga la red.
    SoftBodyValidateResult OnSoftBodyContactValidate(const Body &, const Body &b, SoftBodyContactSettings &) override { return miga(b) > 0 ? SoftBodyValidateResult::RejectContact : SoftBodyValidateResult::AcceptContact; }
    // Hace chocar las caras de cada tela con lo que se mueve cerca.
    void enredar(Blando &b, Body &tela) {
        if (migas.empty() && puntas.empty()) return;
        for (auto &red : redes) {
            if (red.cuerpo != b.cuerpo) continue;
            auto *t = static_cast<SoftBodyMotionProperties *>(tela.GetMotionProperties());
            const auto &v = t->GetVertices();
            const RVec3 c = tela.GetCenterOfMassPosition();
            Vec3 lo = v[0].mPosition, hi = lo;
            for (const auto &x : v) lo = Vec3::sMin(lo, x.mPosition), hi = Vec3::sMax(hi, x.mPosition);
            red.h.repartir(v);
            red.pegan.clear();
            for (size_t i = 0; i < ids.size(); i++) {
                const float chico = i < migas.size() ? migas[i] : 0.0f;
                const bool duro = i < puntas.size() && !puntas[i].empty();
                if (ids[i].IsInvalid() || (chico <= 0 && !duro)) continue;
                Body *q = sistema.GetBodyLockInterfaceNoLock().TryGetBody(ids[i]);
                if (!q) continue;
                const Vec3 x = Vec3(q->GetCenterOfMassPosition() - c), ancho = Vec3::sReplicate((duro ? alcanza[i] : chico) + red.h.celda + q->GetLinearVelocity().Length() * dt * 2);
                if (Vec3::sLess(x + ancho, lo).TestAnyXYZTrue() || Vec3::sGreater(x - ancho, hi).TestAnyXYZTrue()) continue;
                if (!duro) { red.punta(t, uint64_t(i) << 16, q, x, Vec3::sZero(), chico * 0.4f, dt); continue; }
                const Quat gira = q->GetRotation();
                const Vec3 cerca = Vec3::sReplicate(red.grueso + red.h.celda + (q->GetLinearVelocity().Length() + q->GetAngularVelocity().Length() * alcanza[i]) * dt * 2);
                for (size_t k = 0; k < puntas[i].size(); k++) { const Vec3 r = gira * puntas[i][k]; if (Vec3::sLess(x + r + cerca, lo).TestAnyXYZTrue() || Vec3::sGreater(x + r - cerca, hi).TestAnyXYZTrue()) continue; red.punta(t, uint64_t(i) << 16 | k, q, x + r, r, 0.0f, dt); }
            }
            red.resolver(t, dt);
            for (const auto &y : red.pegan) {
                if (y.jn <= 0) continue;
                const BodyID quien = y.quien->GetID();
                if (!y.quien->IsActive()) sistema.GetBodyInterfaceNoLock().ActivateBody(quien);
                if (miga(*y.quien) > 0) continue;
                Blando::Con *z = nullptr;
                for (auto &w : b.toca) if (w.quien == quien) z = &w;
                if (!z) { b.toca.push_back({quien, Vec3::sZero(), Vec3::sZero(), Vec3::sZero(), 0}); z = &b.toca.back(); }
                const float f = y.jn / dt;
                z->punto += y.lugar * f, z->normal -= y.n * f, z->lleva += y.iba * f, z->fuerza += f;
            }
        }
    }
    void OnSoftBodyContactAdded(const Body &a, const SoftBodyManifold &m) override {
        for (auto &b : blandos) {
            if (ids[b.cuerpo] != a.GetID()) continue;
            const auto &v = m.GetVertices();
            const Vec3 g = sistema.GetGravity();
            for (size_t i = 0; i < v.size(); i++) {
                if (!m.HasContact(v[i]) || v[i].mInvMass <= 0) continue;
                const BodyID q = m.GetContactBodyID(v[i]);
                const Vec3 n = -m.GetContactNormal(v[i]);
                // Lo que lo frenó contra el otro cuerpo, sin contar lo que cae.
                const float f = ((v[i].mVelocity - b.antes[i]) / dt - g).Dot(n) / v[i].mInvMass;
                if (f <= 0) continue;
                Blando::Con *c = nullptr;
                for (auto &x : b.toca) if (x.quien == q) c = &x;
                if (!c) { b.toca.push_back({q, Vec3::sZero(), Vec3::sZero(), Vec3::sZero(), 0}); c = &b.toca.back(); }
                c->punto += m.GetLocalContactPoint(v[i]) * f;
                c->normal += n * f;
                c->lleva += b.antes[i] * f;
                c->fuerza += f;
            }
        }
    }
    float miga(const Body &b) const { const size_t i = size_t(b.GetUserData()); return i < migas.size() ? migas[i] : 0.0f; }
    void tocar(const Body &a, const Body &b, const ContactManifold &m, ContactSettings &s) {
        const float x = miga(a), y = miga(b);
        if (x <= 0 && y <= 0) { anotar(a, b, m, s); return; }
        const RVec3 p = m.GetWorldSpaceContactPointOn1(0);
        if (x > 0) { float &t = topes[size_t(a.GetUserData())]; t = std::max(t, b.IsStatic() ? 0.0f : b.GetPointVelocity(p).Length()); }
        if (y > 0) { float &t = topes[size_t(b.GetUserData())]; t = std::max(t, a.IsStatic() ? 0.0f : a.GetPointVelocity(p).Length()); }
        // Un trocito nace apretado entre los demás: lo que está muy encimado se deja salir en vez de aventarlo.
        const float chico = x > 0 && y > 0 ? std::min(x, y) : std::max(x, y);
        if (!a.IsStatic() && !b.IsStatic() && m.mPenetrationDepth > 0.15f * chico) { s.mIsSensor = true; return; }
        // Uno que quedó debajo de un trozo pesado: si ya se hundió en el piso, el trozo deja de empujarlo y el piso lo saca.
        const size_t cual = size_t((x > 0 ? a : b).GetUserData());
        if (a.IsStatic() || b.IsStatic()) hunde[cual] = std::max(hunde[cual], m.mPenetrationDepth / chico);
        else if ((x > 0 ? b : a).GetObjectLayer() == PRESTADO && hundia[cual] > 0.15f) { s.mIsSensor = true; return; }
        // El otro motor no se entera de los trocitos, así que aquí tampoco mueven a lo prestado.
        if (a.GetObjectLayer() == PRESTADO) s.mInvMassScale1 = s.mInvInertiaScale1 = 0.0f;
        if (b.GetObjectLayer() == PRESTADO) s.mInvMassScale2 = s.mInvInertiaScale2 = 0.0f;
    }
    void OnContactAdded(const Body &a, const Body &b, const ContactManifold &m, ContactSettings &s) override { tocar(a, b, m, s); }
    void OnContactPersisted(const Body &a, const Body &b, const ContactManifold &m, ContactSettings &s) override { tocar(a, b, m, s); }
};

int vivos = 0;

Mat44 inercia(const double *n) {
    return Mat44(Vec4(float(n[0]), float(n[3]), float(n[4]), 0), Vec4(float(n[3]), float(n[1]), float(n[5]), 0), Vec4(float(n[4]), float(n[5]), float(n[2]), 0), Vec4(0, 0, 0, 1));
}
Quat giro(const double *e) { return Quat(float(e[4]), float(e[5]), float(e[6]), float(e[3])).Normalized(); }
} // namespace

SALE const char *jf_version() { return "5.7.0"; }

SALE void *jf_abrir(uint32_t cuerpos, const double *gravedad, double dt) {
    if (!vivos++) {
        RegisterDefaultAllocator();
        Trace = callar;
        Factory::sInstance = new Factory();
        RegisterTypes();
    }
    auto *m = new Mundo;
    m->dt = float(dt);
    m->sistema.Init(cuerpos + 16, 0, 65536, 65536, m->capas, m->contra_capa, m->contra_cuerpo);
    m->sistema.SetGravity(Vec3(float(gravedad[0]), float(gravedad[1]), float(gravedad[2])));
    m->sistema.SetContactListener(m);
    m->sistema.SetSoftBodyContactListener(m);
    PhysicsSettings s = m->sistema.GetPhysicsSettings();
    s.mPenetrationSlop = 0.0005f;
    s.mSpeculativeContactDistance = 0.002f;
    s.mNumVelocitySteps = 20;
    s.mNumPositionSteps = 4;
    s.mMinVelocityForRestitution = 0.05f;
    m->sistema.SetPhysicsSettings(s);
    return m;
}

SALE void jf_cerrar(void *h) {
    delete static_cast<Mundo *>(h);
    if (!--vivos) {
        UnregisterTypes();
        delete Factory::sInstance;
        Factory::sInstance = nullptr;
    }
}

// Cada parte es la envoltura de sus puntos. `kg` 0 lo deja fijo. Devuelve su número, o -1 si la forma no sirve.
SALE int32_t jf_cuerpo(void *h, const uint32_t *cuantos, uint32_t partes, const double *puntos, const double *estado, double kg, const double *ejes, double roce, double rebote) {
    auto *m = static_cast<Mundo *>(h);
    const double *inicio = puntos;
    StaticCompoundShapeSettings junta;
    ShapeRefC forma;
    for (uint32_t k = 0; k < partes; k++) {
        Array<Vec3> v;
        for (uint32_t i = 0; i < cuantos[k]; i++, puntos += 3) v.push_back(Vec3(float(puntos[0]), float(puntos[1]), float(puntos[2])));
        ConvexHullShapeSettings s(v, 0.0f);
        s.mHullTolerance = 1.0e-5f;
        auto r = s.Create();
        // Un trozo muy delgado no cierra con tanta precisión: con una décima de milímetro, sí.
        if (r.HasError()) {
            ConvexHullShapeSettings holgada(v, 0.0f);
            holgada.mHullTolerance = 1.0e-4f;
            r = holgada.Create();
        }
        if (r.HasError()) return -1;
        forma = r.Get();
        junta.AddShape(Vec3::sZero(), Quat::sIdentity(), forma);
    }
    // Sin forma solo lleva el movimiento: nadie la toca.
    const bool vacia = partes == 0;
    if (vacia) forma = new EmptyShape();
    if (partes > 1) {
        auto r = junta.Create();
        if (r.HasError()) return -1;
        forma = r.Get();
    }
    // La masa manda desde fuera y está en el origen: se corre el centro que calculó Jolt.
    const Vec3 c = forma->GetCenterOfMass();
    if (kg > 0 && c.Length() > 1.0e-7f) forma = OffsetCenterOfMassShapeSettings(-c, forma).Create().Get();
    BodyCreationSettings b(forma, RVec3(estado[0], estado[1], estado[2]), giro(estado), kg > 0 ? EMotionType::Dynamic : EMotionType::Static, kg > 0 ? SUELTO : FIJO);
    b.mFriction = float(roce);
    b.mRestitution = float(rebote);
    b.mUserData = m->ids.size();
    b.mLinearDamping = b.mAngularDamping = 0.0f;
    b.mMaxLinearVelocity = b.mMaxAngularVelocity = 1.0e5f;
    // Sin esto Jolt deja fijo el giro de una pieza dispareja que vuela libre, y así se inventa o pierde vueltas: 2.3 % en un segundo.
    b.mApplyGyroscopicForce = kg > 0;
    b.mAllowSleeping = false;
    b.mMotionQuality = vacia ? EMotionQuality::Discrete : EMotionQuality::LinearCast;
    if (kg > 0) {
        b.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
        b.mMassPropertiesOverride.mMass = float(kg);
        b.mMassPropertiesOverride.mInertia = inercia(ejes);
    }
    const BodyID id = m->sistema.GetBodyInterface().CreateAndAddBody(b, kg > 0 ? EActivation::Activate : EActivation::DontActivate);
    if (id.IsInvalid()) return -1;
    m->partes = partes;
    m->sueltas.clear();
    for (uint32_t k = 0, todos = 0; k < partes; k++) for (uint32_t i = 0; i < cuantos[k]; i++, todos++) m->sueltas.push_back(Vec3(float(inicio[todos * 3]), float(inicio[todos * 3 + 1]), float(inicio[todos * 3 + 2])));
    m->ids.push_back(id);
    return int32_t(m->ids.size() - 1);
}

// Lo mueve otro motor: aquí no pesa, y solo lo empujan las telas.
SALE void jf_prestar(void *h, int32_t i) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size()) return;
    BodyInterface &b = m->sistema.GetBodyInterfaceNoLock();
    b.SetObjectLayer(m->ids[i], PRESTADO);
    b.SetGravityFactor(m->ids[i], 0.0f);
    if (size_t(i) + 1 != m->ids.size()) return;
    m->puntas.resize(m->ids.size());
    m->alcanza.resize(m->ids.size(), 0.0f);
    for (const Vec3 &x : m->sueltas) m->alcanza[i] = std::max(m->alcanza[i], x.Length());
    // Dos puntas muy juntas chocan con la misma cara: de cada casilla basta la que más sale.
    std::vector<Vec3> &p = m->puntas[i];
    for (float casilla = m->alcanza[i] / 20; ; casilla *= 1.3f) {
        std::map<std::array<int, 3>, Vec3> una;
        for (const Vec3 &x : m->sueltas) {
            const auto y = una.emplace(std::array<int, 3>{int(std::floor(x.GetX() / casilla)), int(std::floor(x.GetY() / casilla)), int(std::floor(x.GetZ() / casilla))}, x);
            if (!y.second && x.LengthSq() > y.first->second.LengthSq()) y.first->second = x;
        }
        if (una.size() > 120) continue;
        p.clear();
        for (const auto &x : una) p.push_back(x.second);
        break;
    }
    // Jolt mide cada nudo de la tela contra todas las caras de la pieza. De las orillas finas ya se encargan las puntas: a los nudos les
    // basta una envoltura con pocas caras.
    if (m->blandos.empty() || m->partes != 1) return;
    Array<Vec3> v;
    for (const Vec3 &x : m->sueltas) v.push_back(x);
    for (const float parte : {0.02f, 0.035f, 0.05f}) {
        ConvexHullShapeSettings s(v, 0.0f);
        s.mHullTolerance = parte * m->alcanza[i];
        const auto r = s.Create();
        if (r.HasError()) return;
        const ShapeRefC forma = r.Get();
        const Vec3 c = forma->GetCenterOfMass();
        b.SetShape(m->ids[i], OffsetCenterOfMassShapeSettings(-c, forma).Create().Get(), false, EActivation::Activate);
        if (static_cast<const ConvexHullShape *>(forma.GetPtr())->GetNumFaces() <= 40) return;
    }
}

// Un trocito. Sus puntos van desde su centro; si no cierran, es una bola. `juntos` 0: no chocan entre ellos.
SALE int32_t jf_miga(void *h, const double *puntos, uint32_t n, const double *estado, double kg, double mide, double roce, double rebote, uint32_t juntos) {
    auto *m = static_cast<Mundo *>(h);
    Array<Vec3> v;
    for (uint32_t i = 0; i < n; i++) v.push_back(Vec3(float(puntos[i * 3]), float(puntos[i * 3 + 1]), float(puntos[i * 3 + 2])));
    // Con cantos vivos, dos caras que apenas se tocan no dicen de qué lado están, y a veces Jolt saca un trocito quieto por debajo del piso.
    // Un canto redondo del 2 % de lo que mide lo evita.
    ConvexHullShapeSettings s(v, float(mide) * 0.02f);
    s.mHullTolerance = std::max(1.0e-6f, float(mide) * 0.001f);
    const auto r = s.Create();
    ShapeRefC forma = r.HasError() ? ShapeRefC(new SphereShape(std::max(float(mide) * 0.3f, 1.0e-5f))) : ShapeRefC(r.Get());
    const Vec3 c = forma->GetCenterOfMass();
    if (c.Length() > 1.0e-7f) forma = OffsetCenterOfMassShapeSettings(-c, forma).Create().Get();
    BodyCreationSettings b(forma, RVec3(estado[0], estado[1], estado[2]), giro(estado), EMotionType::Dynamic, juntos ? SUELTO : SOLO);
    b.mLinearVelocity = Vec3(float(estado[7]), float(estado[8]), float(estado[9]));
    b.mAngularVelocity = Vec3(float(estado[10]), float(estado[11]), float(estado[12]));
    b.mFriction = float(roce);
    b.mRestitution = float(rebote);
    b.mUserData = m->ids.size();
    b.mLinearDamping = b.mAngularDamping = 0.0f;
    b.mMaxLinearVelocity = b.mMaxAngularVelocity = 1.0e5f;
    // En el espacio, ir despacio no es estar quieto.
    b.mAllowSleeping = m->sistema.GetGravity().LengthSq() > 0;
    b.mMotionQuality = EMotionQuality::LinearCast;
    // Gira como una bola: así, suelto, su giro no cambia y su camino se guarda en un solo tramo.
    b.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
    b.mMassPropertiesOverride.mMass = float(kg);
    b.mMassPropertiesOverride.mInertia = Mat44::sScale(float(kg * mide * mide * 0.1));
    const BodyID id = m->sistema.GetBodyInterface().CreateAndAddBody(b, EActivation::Activate);
    if (id.IsInvalid()) return -1;
    m->migas.resize(m->ids.size() + 1, 0.0f);
    m->migas.back() = float(mide);
    m->topes.resize(m->ids.size() + 1, 0.0f);
    m->hunde.resize(m->ids.size() + 1, 0.0f);
    m->ids.push_back(id);
    return int32_t(m->ids.size() - 1);
}

SALE void jf_quitar(void *h, int32_t i) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size() || m->ids[i].IsInvalid()) return;
    BodyInterface &b = m->sistema.GetBodyInterface();
    b.RemoveBody(m->ids[i]);
    b.DestroyBody(m->ids[i]);
    m->ids[i] = BodyID();
    if (size_t(i) < m->puntas.size()) m->puntas[i].clear();
    for (auto &r : m->redes) r.lado.erase(r.lado.lower_bound(uint64_t(i) << 16), r.lado.lower_bound(uint64_t(i + 1) << 16));
}

// Cambia solo a qué velocidad va, sin despertar lo que ya se durmió si casi no cambia.
SALE void jf_empujar(void *h, int32_t i, const double *v) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size() || m->ids[i].IsInvalid()) return;
    BodyInterface &b = m->sistema.GetBodyInterfaceNoLock();
    const Vec3 u{float(v[0]), float(v[1]), float(v[2])};
    if (!b.IsActive(m->ids[i]) && u.LengthSq() < 1.0e-4f) return;
    b.SetLinearAndAngularVelocity(m->ids[i], u, Vec3(float(v[3]), float(v[4]), float(v[5])));
}

SALE void jf_dt(void *h, double dt) { static_cast<Mundo *>(h)->dt = float(dt); }

// Recuerda cómo está todo, para poder regresar si algo se rompe a medio cuadro. En medio no se pone ni se quita nada.
SALE void jf_guardar(void *h) {
    auto *m = static_cast<Mundo *>(h);
    m->guardado.Clear();
    m->sistema.SaveState(m->guardado);
    m->lados.clear();
    for (const auto &r : m->redes) m->lados.push_back(r.lado);
}
SALE int32_t jf_volver(void *h) {
    auto *m = static_cast<Mundo *>(h);
    m->guardado.Rewind();
    if (!m->sistema.RestoreState(m->guardado)) return 0;
    for (auto &p : m->pliegues) p.base.clear();
    for (size_t k = 0; k < m->redes.size() && k < m->lados.size(); k++) m->redes[k].lado = m->lados[k];
    for (auto &b : m->blandos) b.dibujo.clear(), b.toca.clear();
    return 1;
}

// Una pieza fija con huecos: choca con cada una de sus caras.
SALE int32_t jf_hueca(void *h, const double *puntos, uint32_t n, const uint32_t *esquinas, uint32_t caras, double roce, double rebote) {
    auto *m = static_cast<Mundo *>(h);
    VertexList v;
    IndexedTriangleList t;
    for (uint32_t i = 0; i < n; i++) v.push_back(Float3(float(puntos[i * 3]), float(puntos[i * 3 + 1]), float(puntos[i * 3 + 2])));
    for (uint32_t i = 0; i < caras; i++) t.push_back(IndexedTriangle(esquinas[i * 3], esquinas[i * 3 + 1], esquinas[i * 3 + 2], 0));
    auto r = MeshShapeSettings(v, t).Create();
    if (r.HasError()) return -1;
    BodyCreationSettings b(r.Get(), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, FIJO);
    b.mFriction = float(roce);
    b.mRestitution = float(rebote);
    b.mUserData = m->ids.size();
    const BodyID id = m->sistema.GetBodyInterface().CreateAndAddBody(b, EActivation::DontActivate);
    if (id.IsInvalid()) return -1;
    m->ids.push_back(id);
    return int32_t(m->ids.size() - 1);
}

// `sujeto` dice qué puntos no se mueven. `cede` va de 0, que no se estira, hacia arriba; `dobla`, igual para el doblez.
SALE int32_t jf_tela(void *h, const double *puntos, uint32_t n, const uint32_t *esquinas, uint32_t caras, const uint8_t *sujeto, double kg, double cede, double dobla, double roce, double freno, double grueso, uint32_t vueltas, uint32_t propia, double calma) {
    auto *m = static_cast<Mundo *>(h);
    Ref<SoftBodySharedSettings> s = new SoftBodySharedSettings;
    // Cada punto pesa lo que pesa la tela que lleva: un tercio de cada cara que toca. Si pesaran igual, orillas y esquinas irían de más.
    std::vector<double> lleva(n, 0.0);
    double toda = 0;
    for (uint32_t i = 0; i < caras; i++) {
        const uint32_t *f = esquinas + i * 3; double u[3], w[3];
        for (int e = 0; e < 3; e++) u[e] = puntos[f[1] * 3 + e] - puntos[f[0] * 3 + e], w[e] = puntos[f[2] * 3 + e] - puntos[f[0] * 3 + e];
        const double x = u[1] * w[2] - u[2] * w[1], y = u[2] * w[0] - u[0] * w[2], z = u[0] * w[1] - u[1] * w[0], area = std::sqrt(x * x + y * y + z * z) / 6;
        for (int k = 0; k < 3; k++) lleva[f[k]] += area;
        toda += area * 3;
    }
    for (uint32_t i = 0; i < n; i++) s->mVertices.push_back(SoftBodySharedSettings::Vertex(Float3(float(puntos[i * 3]), float(puntos[i * 3 + 1]), float(puntos[i * 3 + 2])), Float3(0, 0, 0), sujeto[i] ? 0.0f : !(lleva[i] > 0) ? float(n / kg) : float(toda / (kg * lleva[i]))));
    for (uint32_t i = 0; i < caras; i++) s->AddFace(SoftBodySharedSettings::Face(esquinas[i * 3], esquinas[i * 3 + 1], esquinas[i * 3 + 2]));
    const SoftBodySharedSettings::VertexAttributes a(float(cede), float(cede), float(dobla), SoftBodySharedSettings::ELRAType::GeodesicDistance, 1.02f);
    s->CreateConstraints(&a, 1, SoftBodySharedSettings::EBendType::Dihedral);
    s->Optimize();
    SoftBodyCreationSettings b(s, RVec3::sZero(), Quat::sIdentity(), SUELTO);
    b.mFriction = float(roce);
    b.mRestitution = 0.0f;
    b.mLinearDamping = float(freno);
    b.mVertexRadius = float(grueso);
    b.mNumIterations = vueltas;
    b.mFacesDoubleSided = true;
    b.mAllowSleeping = false;
    b.mUpdatePosition = false;
    b.mUserData = m->ids.size();
    const BodyID id = m->sistema.GetBodyInterface().CreateAndAddSoftBody(b, EActivation::Activate);
    if (id.IsInvalid()) return -1;
    m->blandos.push_back({uint32_t(m->ids.size()), std::vector<Vec3>(n, Vec3::sZero()), {}, {}, float(calma), {}});
    for (uint32_t i = 0; i < caras; i++) for (int k = 0; k < 3; k++) { const uint32_t x = esquinas[i * 3 + k], y = esquinas[i * 3 + (k + 1) % 3]; m->blandos.back().hilos.push_back({std::min(x, y), std::max(x, y)}); }
    m->blandos.back().tela = true;
    auto &hilos = m->blandos.back().hilos;
    std::sort(hilos.begin(), hilos.end());
    hilos.erase(std::unique(hilos.begin(), hilos.end()), hilos.end());
    m->blandos.back().medir(puntos);
    {
        Red r{uint32_t(m->ids.size()), float(grueso), float(roce)};
        float celda = 0;
        const auto lugar = [&](uint32_t i) { return Vec3(float(puntos[i * 3]), float(puntos[i * 3 + 1]), float(puntos[i * 3 + 2])); };
        for (const auto &x : hilos) celda = std::max(celda, (lugar(x.first) - lugar(x.second)).Length());
        r.coser(n, esquinas, caras, celda);
        m->redes.push_back(std::move(r));
    }
    if (propia) {
        Pliegue p{uint32_t(m->ids.size()), 0, 0, propia, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};
        for (uint32_t i = 0; i < n; i++) p.reposo.push_back(Vec3(float(puntos[i * 3]), float(puntos[i * 3 + 1]), float(puntos[i * 3 + 2])));
        for (uint32_t i = 0; i < caras; i++) for (int k = 0; k < 3; k++) p.celda = std::max(p.celda, (p.reposo[esquinas[i * 3 + k]] - p.reposo[esquinas[i * 3 + (k + 1) % 3]]).Length());
        p.hueco = std::max(float(grueso) * 1.5f, p.celda * 0.25f);
        p.coser(hilos);
        m->pliegues.push_back(std::move(p));
    }
    m->ids.push_back(id);
    return int32_t(m->ids.size() - 1);
}

namespace {
// Dónde se dibuja cada punto. Entre lo apoyado y lo que cuelga un hilo va recto y corta la esquina de lo que toca: se aparta lo justo.
// La simulación no se entera, así que esto no la puede hacer temblar.
const std::vector<Vec3> &acomodar(const Mundo &m, Blando &b, const Body &yo) {
    const auto &v = static_cast<const SoftBodyMotionProperties *>(yo.GetMotionProperties())->GetVertices();
    auto &p = b.dibujo;
    if (p.size() == v.size()) return p;
    for (const auto &x : v) p.push_back(x.mPosition);
    const RMat44 a = yo.GetCenterOfMassTransform();
    const IgnoreSingleBodyFilter otros(yo.GetID());
    SphereShape bola(static_cast<const SoftBodyMotionProperties *>(yo.GetMotionProperties())->GetVertexRadius() * 0.5f);
    bola.SetEmbedded();
    const CollideShapeSettings como;
    std::vector<uint8_t> movido(v.size(), 1), sigue(v.size());
    std::vector<Vec3> corre(v.size());
    std::vector<float> cuantos(v.size());
    for (int vez = 0; vez < 24; vez++) {
        // Cada punto se aparta distinto y el doblez quedaría con dientes: lo que se corrió uno lo comparte con sus vecinos.
        if (vez == 6 || vez == 12) for (int k = 0; k < 4; k++) {
            for (size_t i = 0; i < v.size(); i++) corre[i] = p[i] - v[i].mPosition, cuantos[i] = 1;
            const auto era = corre;
            for (const auto &[i, j] : b.hilos) corre[i] += era[j], corre[j] += era[i], cuantos[i]++, cuantos[j]++;
            for (size_t i = 0; i < v.size(); i++) if (v[i].mInvMass > 0) p[i] = v[i].mPosition + corre[i] / cuantos[i], movido[i] |= corre[i].LengthSq() > 1.0e-12f;
        }
        // Apartar un punto estira los hilos que lo tocan: se recupera su largo, o el que ya traía si venía más estirado. Apartar va
        // después y tiene la última palabra, así que esto nunca deja la tela metida. Se perdona 2 %: no se nota y ahorra casi todo el costo.
        if (b.tela && vez > 0) for (size_t h = 0; h < b.hilos.size(); h++) {
            const auto [i, j] = b.hilos[h];
            const float x = v[i].mInvMass, y = v[j].mInvMass, q = (p[j] - p[i]).LengthSq();
            const float cabe = std::max(b.largos[h] * 0.01f, (v[j].mPosition - v[i].mPosition).LengthSq());
            if (q <= cabe * 1.04f || x + y <= 0) continue;
            const Vec3 e = (p[j] - p[i]) * ((1 - std::sqrt(cabe / q)) / (x + y));
            p[i] += e * x, p[j] -= e * y;
            movido[i] = movido[j] = 1;
        }
        bool hubo = false;
        std::fill(sigue.begin(), sigue.end(), uint8_t(0));
        for (const auto &[i, j] : b.hilos) {
            if (!movido[i] && !movido[j]) continue;
            for (const float u : {0.5f, 0.25f, 0.75f}) {
                const RVec3 q = a * (p[i] + (p[j] - p[i]) * u);
                ClosestHitCollisionCollector<CollideShapeCollector> c;
                m.sistema.GetNarrowPhaseQuery().CollideShape(&bola, Vec3::sOne(), RMat44::sTranslation(q), como, q, c, {}, {}, otros);
                if (!c.HadHit() || c.mHit.mPenetrationDepth < 1.0e-5f) continue;
                const float x = v[i].mInvMass > 0 ? 1 - u : 0, y = v[j].mInvMass > 0 ? u : 0, peso = x * x + y * y;
                if (peso <= 0) continue;
                const Vec3 e = a.Multiply3x3Transposed(-c.mHit.mPenetrationAxis.NormalizedOr(Vec3::sZero())) * (c.mHit.mPenetrationDepth / peso);
                p[i] += e * x, p[j] += e * y;
                sigue[i] = sigue[j] = 1, hubo = true;
            }
        }
        if (!hubo) { if (vez == 0 || vez >= 12) break; vez = vez < 6 ? 5 : 11; }
        movido.swap(sigue);
    }
    return p;
}
// Pone a la tela como se dibuja mientras alguien la mide, y luego la deja como estaba.
struct Vestida {
    Array<SoftBodyVertex> *v = nullptr;
    std::vector<Vec3> suyos;
    Vestida(Mundo &m, int32_t i, const Body &yo) {
        for (auto &b : m.blandos) {
            if (int32_t(b.cuerpo) != i) continue;
            const auto &p = acomodar(m, b, yo);
            v = &const_cast<SoftBodyMotionProperties *>(static_cast<const SoftBodyMotionProperties *>(yo.GetMotionProperties()))->GetVertices();
            for (size_t k = 0; k < p.size(); k++) suyos.push_back((*v)[k].mPosition), (*v)[k].mPosition = p[k];
        }
    }
    ~Vestida() { for (size_t k = 0; k < suyos.size(); k++) (*v)[k].mPosition = suyos[k]; }
};
} // namespace

// Un cuerpo blando de cuartitos o una cuerda. Lo que se estira y lo que se dobla cede distinto; el volumen se conserva.
SALE int32_t jf_blando(void *h, const double *puntos, uint32_t n, const uint8_t *sujeto, const uint32_t *caras, uint32_t nc, const uint32_t *orillas, uint32_t no, const uint32_t *dobleces, uint32_t nd, const uint32_t *cuartos, uint32_t nq, double kg, double cede, double dobla, double roce, double freno, double radio, uint32_t vueltas) {
    auto *m = static_cast<Mundo *>(h);
    Ref<SoftBodySharedSettings> s = new SoftBodySharedSettings;
    const float cada = float(n / kg);
    // Se cuentan desde su centro: en pasos tan cortos lo que cae es tan poco que lejos del cero se pierde al redondear.
    double c[3] = {0, 0, 0};
    for (uint32_t i = 0; i < n * 3; i++) c[i % 3] += puntos[i] / n;
    for (uint32_t i = 0; i < n; i++) s->mVertices.push_back(SoftBodySharedSettings::Vertex(Float3(float(puntos[i * 3] - c[0]), float(puntos[i * 3 + 1] - c[1]), float(puntos[i * 3 + 2] - c[2])), Float3(0, 0, 0), sujeto[i] ? 0.0f : cada));
    for (uint32_t i = 0; i < nc; i++) s->AddFace(SoftBodySharedSettings::Face(caras[i * 3], caras[i * 3 + 1], caras[i * 3 + 2]));
    for (uint32_t i = 0; i < no; i++) s->mEdgeConstraints.push_back(SoftBodySharedSettings::Edge(orillas[i * 2], orillas[i * 2 + 1], float(cede)));
    for (uint32_t i = 0; i < nd; i++) s->mEdgeConstraints.push_back(SoftBodySharedSettings::Edge(dobleces[i * 2], dobleces[i * 2 + 1], float(dobla)));
    for (uint32_t i = 0; i < nq; i++) s->mVolumeConstraints.push_back(SoftBodySharedSettings::Volume(cuartos[i * 4], cuartos[i * 4 + 1], cuartos[i * 4 + 2], cuartos[i * 4 + 3], 0.0f));
    s->CalculateEdgeLengths();
    s->CalculateVolumeConstraintVolumes();
    s->Optimize();
    SoftBodyCreationSettings b(s, RVec3(c[0], c[1], c[2]), Quat::sIdentity(), SUELTO);
    b.mFriction = float(roce);
    b.mRestitution = 0.0f;
    b.mLinearDamping = float(freno);
    b.mVertexRadius = float(radio);
    b.mNumIterations = vueltas;
    b.mAllowSleeping = false;
    b.mUpdatePosition = false;
    b.mUserData = m->ids.size();
    const BodyID id = m->sistema.GetBodyInterface().CreateAndAddSoftBody(b, EActivation::Activate);
    if (id.IsInvalid()) return -1;
    // La goma y la cuerda también rozan por dentro: sin eso vibran para siempre.
    m->blandos.push_back({uint32_t(m->ids.size()), std::vector<Vec3>(n, Vec3::sZero()), {}, {}, nq ? 120.0f : 30.0f, {}});
    for (uint32_t i = 0; i < no; i++) m->blandos.back().hilos.push_back({orillas[i * 2], orillas[i * 2 + 1]});
    m->blandos.back().medir(puntos);
    m->ids.push_back(id);
    return int32_t(m->ids.size() - 1);
}

// Cuántas veces se cruza la tela consigo misma en este momento.
SALE int32_t jf_cruces(void *h, int32_t i) {
    auto *m = static_cast<Mundo *>(h);
    for (auto &p : m->pliegues) {
        if (int32_t(p.cuerpo) != i) continue;
        const BodyLockRead l(m->sistema.GetBodyLockInterface(), m->ids[i]);
        if (!l.Succeeded()) return 0;
        const Vestida puesta(*m, i, l.GetBody());
        return p.cruces(static_cast<const SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties()));
    }
    return 0;
}

// Deja en `out` los puntos de la tela. Devuelve cuántos son.
SALE int32_t jf_puntos(void *h, int32_t i, double *out, uint32_t caben) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size()) return 0;
    const BodyLockRead l(m->sistema.GetBodyLockInterface(), m->ids[i]);
    if (!l.Succeeded() || !l.GetBody().IsSoftBody()) return 0;
    const Body &b = l.GetBody();
    const Vestida puesta(*m, i, b);
    const auto &v = static_cast<const SoftBodyMotionProperties *>(b.GetMotionProperties())->GetVertices();
    for (size_t k = 0; k < v.size() && k < caben; k++) {
        const RVec3 p = b.GetCenterOfMassTransform() * v[k].mPosition;
        out[k * 3] = double(p.GetX()), out[k * 3 + 1] = double(p.GetY()), out[k * 3 + 2] = double(p.GetZ());
    }
    return int32_t(v.size());
}

// Lo más adentro de otro cuerpo que quedó un punto de la tela o el centro de una de sus caras, en metros.
SALE double jf_hondo(void *h, int32_t i, int32_t *cual) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size()) return 0;
    std::vector<RVec3> donde;
    {
        const BodyLockRead l(m->sistema.GetBodyLockInterface(), m->ids[i]);
        if (!l.Succeeded() || !l.GetBody().IsSoftBody()) return 0;
        const Vestida puesta(*m, i, l.GetBody());
        const RMat44 a = l.GetBody().GetCenterOfMassTransform();
        const auto *t = static_cast<const SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties());
        const auto &v = t->GetVertices();
        for (const auto &x : v) donde.push_back(a * x.mPosition);
        for (const auto &f : t->GetFaces()) {
            donde.push_back(a * ((v[f.mVertex[0]].mPosition + v[f.mVertex[1]].mPosition + v[f.mVertex[2]].mPosition) / 3.0f));
            for (int k = 0; k < 3; k++) if (f.mVertex[k] < f.mVertex[(k + 1) % 3]) donde.push_back(a * ((v[f.mVertex[k]].mPosition + v[f.mVertex[(k + 1) % 3]].mPosition) / 2.0f));
        }
    }
    const float r = 1.0e-4f;
    const Ref<SphereShape> bola = new SphereShape(r);
    CollideShapeSettings s;
    s.mBackFaceMode = EBackFaceMode::IgnoreBackFaces;
    const IgnoreSingleBodyFilter otros(m->ids[i]);
    double peor = 0;
    for (const RVec3 &p : donde) {
        AllHitCollisionCollector<CollideShapeCollector> c;
        m->sistema.GetNarrowPhaseQuery().CollideShape(bola, Vec3::sOne(), RMat44::sTranslation(p), s, p, c, {}, {}, otros);
        for (const auto &x : c.mHits) {
            if (double(x.mPenetrationDepth) - r <= peor) continue;
            peor = double(x.mPenetrationDepth) - r;
            for (size_t k = 0; k < m->ids.size(); k++) if (m->ids[k] == x.mBodyID2) *cual = int32_t(k);
        }
    }
    return peor;
}

// El aire empuja cada cara de la tela según qué tan de frente le pega, en m/s. `aire` son kg por metro cúbico.
// `v` trae el viento medio, a cuántos metros a lo largo de él empieza la primera ráfaga, cada cuántos va otra, y cuánto vale cada una.
SALE void jf_viento(void *h, int32_t i, const double *v, uint32_t n, double aire) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size()) return;
    const BodyLockWrite l(m->sistema.GetBodyLockInterface(), m->ids[i]);
    if (!l.Succeeded() || !l.GetBody().IsSoftBody()) return;
    auto *t = static_cast<SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties());
    auto &p = t->GetVertices();
    const Vec3 medio{float(v[0]), float(v[1]), float(v[2])};
    if (n < 6) return;
    // Quieto, el aire solo frena.
    const Vec3 rumbo = medio.NormalizedOr(Vec3::sZero());
    const float corre = float(Vec3(l.GetBody().GetCenterOfMassPosition()).Dot(rumbo) - v[3]), cada = float(v[4]);
    const int ultima = int(n) - 6;
    // La ráfaga en ese lugar de la tela, entre las dos medidas más cercanas.
    const auto racha = [&](Vec3Arg lugar) {
        const float x = std::clamp((corre + lugar.Dot(rumbo)) / cada, 0.0f, float(ultima));
        const int k = std::min(int(x), std::max(ultima - 1, 0));
        return medio * float(v[5 + k] + (v[5 + std::min(k + 1, ultima)] - v[5 + k]) * (x - float(k)));
    };
    // Una cuerda no tiene caras: cada tramo es un cilindro y solo lo empuja el aire que lo cruza.
    if (t->GetFaces().empty()) {
        for (const auto &b : m->blandos) {
            if (int32_t(b.cuerpo) != i) continue;
            for (const auto &h : b.hilos) {
                auto &x = p[h.first], &y = p[h.second];
                const float suma = x.mInvMass + y.mInvMass;
                const Vec3 d = y.mPosition - x.mPosition;
                const float largo = d.Length();
                if (suma <= 0 || largo <= 0) continue;
                const Vec3 e = d / largo;
                Vec3 q = racha((x.mPosition + y.mPosition) * 0.5f) - (x.mVelocity + y.mVelocity) * 0.5f;
                q -= e * q.Dot(e);
                // Medio impulso a cada punta. Nunca le gana al aire: un hilo muy ligero se va con él y no más rápido.
                const float k = 0.5f * float(aire) * 1.1f * 2.0f * t->GetVertexRadius() * largo * q.Length() * m->dt * 0.5f;
                const Vec3 j = q * (k / (1.0f + k * suma * 0.5f));
                x.mVelocity += j * x.mInvMass, y.mVelocity += j * y.mInvMass;
            }
        }
        return;
    }
    for (const auto &f : t->GetFaces()) {
        auto &a = p[f.mVertex[0]], &b = p[f.mVertex[1]], &c = p[f.mVertex[2]];
        const Vec3 n = (b.mPosition - a.mPosition).Cross(c.mPosition - a.mPosition); // dos áreas
        const float area2 = n.Length();
        if (area2 <= 0) continue;
        const Vec3 u = n / area2;
        const Vec3 w = racha((a.mPosition + b.mPosition + c.mPosition) / 3.0f);
        const float q = (w - (a.mVelocity + b.mVelocity + c.mVelocity) / 3.0f).Dot(u);
        const Vec3 j = u * (0.5f * float(aire) * 1.2f * q * std::abs(q) * area2 * 0.5f * m->dt / 3.0f);
        a.mVelocity += j * a.mInvMass, b.mVelocity += j * b.mInvMass, c.mVelocity += j * c.mInvMass;
    }
}

// 0 si pudo; si no, qué se llenó.
SALE int32_t jf_paso(void *h) {
    auto *m = static_cast<Mundo *>(h);
    if (!m->listo) {
        m->sistema.OptimizeBroadPhase(), m->listo = true;
        bool sola = m->blandos.size() == 1;
        size_t puntos = 0;
        for (const BodyID &id : m->ids) {
            const BodyLockRead l(m->sistema.GetBodyLockInterface(), id);
            if (!l.Succeeded()) continue;
            if (l.GetBody().IsSoftBody()) puntos += static_cast<const SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties())->GetVertices().size();
            else sola = sola && !l.GetBody().IsDynamic();
        }
        const int hilos = std::min(int(std::thread::hardware_concurrency()), 4);
        if (sola && puntos >= 4000 && hilos > 1) m->varios = std::make_unique<JobSystemThreadPool>(cMaxPhysicsJobs, cMaxPhysicsBarriers, hilos - 1);
    }
    m->toques.clear();
    for (auto &b : m->blandos) {
        b.toca.clear();
        b.dibujo.clear();
        const BodyLockWrite l(m->sistema.GetBodyLockInterface(), m->ids[b.cuerpo]);
        if (!l.Succeeded()) continue;
        auto *t = static_cast<SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties());
        auto &v = t->GetVertices();
        // El tejido roza por dentro: dos puntos unidos se contagian la velocidad. Calma el temblor y no toca cómo cae.
        if (b.calma > 0) {
            const float parte = 1.0f - std::exp(-b.calma * m->dt);
            // A lo largo de un hilo que no se estira no debe quedar velocidad. Cada paso de Jolt deja un poco, y con pasos cortos se junta
            // hasta que las puntas dan latigazos de cien metros por segundo.
            const float largo = b.tela ? std::max(0.5f - parte, 0.0f) : 0.0f;
            for (const auto &h : b.hilos) {
                auto &x = v[h.first], &y = v[h.second];
                const float w = x.mInvMass + y.mInvMass;
                if (w <= 0) continue;
                const Vec3 va = y.mVelocity - x.mVelocity, hilo = y.mPosition - x.mPosition;
                const Vec3 d = (va * parte + hilo * (largo * va.Dot(hilo) / std::max(hilo.LengthSq(), 1.0e-12f))) / w;
                x.mVelocity += d * x.mInvMass, y.mVelocity -= d * y.mInvMass;
            }
        }
        for (auto &p : m->pliegues) if (p.cuerpo == b.cuerpo) p.frenar(t, m->dt, m->varios.get()), p.recordar(v);
        m->enredar(b, l.GetBody());
        for (size_t i = 0; i < v.size(); i++) b.antes[i] = v[i].mVelocity;
        if (!b.tela) continue;
        b.topes.resize(v.size());
        for (size_t i = 0; i < v.size(); i++) b.topes[i] = b.antes[i].LengthSq();
        for (const auto &h : b.hilos) b.topes[h.first] = std::max(b.topes[h.first], b.antes[h.second].LengthSq()), b.topes[h.second] = std::max(b.topes[h.second], b.antes[h.first].LengthSq());
    }
    std::vector<Vec3> iban(m->migas.size(), Vec3::sZero());
    for (size_t i = 0; i < m->migas.size(); i++) if (m->migas[i] > 0) iban[i] = m->sistema.GetBodyInterfaceNoLock().GetLinearVelocity(m->ids[i]), m->topes[i] = 0;
    m->hundia = m->hunde;
    std::fill(m->hunde.begin(), m->hunde.end(), 0.0f);
    std::vector<RVec3> centro;
    for (const auto &p : m->pliegues) centro.push_back(m->sistema.GetBodyInterfaceNoLock().GetCenterOfMassPosition(m->ids[p.cuerpo]));
    const int32_t r = int32_t(m->sistema.Update(m->dt, 1, &m->memoria, m->varios ? static_cast<JobSystem *>(m->varios.get()) : &m->trabajos));
    // Un montón de tela trabado pide lugares imposibles, y Jolt vuelve velocidad cada intento. Una tela que no se estira no guarda con qué
    // acelerarse: donde tiene otro pliegue cerca, un punto que nada golpea no acaba más rápido que como iban él o sus vecinos, más lo que
    // cae en el paso. El resto queda libre: a una capa que gira la jalan de verdad, y frenarla la estira.
    for (auto &b : m->blandos) {
        if (!b.tela) continue;
        const BodyLockWrite l(m->sistema.GetBodyLockInterface(), m->ids[b.cuerpo]);
        if (!l.Succeeded()) continue;
        auto *t = static_cast<SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties());
        std::vector<bool> junto(b.topes.size(), false);
        for (const auto &p : m->pliegues) if (p.cuerpo == b.cuerpo) for (const auto &[i, f] : p.contra) {
            junto[i] = true;
            for (uint32_t k : t->GetFace(f).mVertex) junto[k] = true;
        }
        const float mas = 2 * m->sistema.GetGravity().Length() * m->dt;
        for (size_t i = 0; i < junto.size(); i++) {
            if (!junto[i]) continue;
            auto &x = t->GetVertices()[i];
            const float tope = std::sqrt(b.topes[i]) + mas, va = x.mVelocity.Length();
            if (va > tope && !x.mHasContact) x.mVelocity *= tope / va;
        }
    }
    // Un choque no deja a un trocito más rápido que lo que iba, ni que lo que le pegó: sin esto, uno prensado sale como semilla.
    const float cae = m->sistema.GetGravity().Length() * m->dt;
    for (size_t i = 0; i < m->migas.size(); i++) {
        if (m->migas[i] <= 0) continue;
        BodyInterface &q = m->sistema.GetBodyInterfaceNoLock();
        const Vec3 u = q.GetLinearVelocity(m->ids[i]), w = q.GetAngularVelocity(m->ids[i]);
        const float tope = std::max(iban[i].Length(), m->topes[i] * 1.1f) + cae, va = u.Length();
        const float gira = 2.5f * std::max(tope, 0.05f) / m->migas[i] + 60.0f, vuelta = w.Length();
        if (va <= tope && vuelta <= gira) continue;
        q.SetLinearAndAngularVelocity(m->ids[i], va > tope ? u * (tope / va) : u, vuelta > gira ? w * (gira / vuelta) : w);
    }
    for (size_t k = 0; k < m->pliegues.size(); k++) {
        auto &p = m->pliegues[k];
        const BodyLockWrite l(m->sistema.GetBodyLockInterface(), m->ids[p.cuerpo]);
        if (!l.Succeeded()) continue;
        // Los puntos se cuentan desde el centro de la tela, y el centro se movió.
        const Vec3 corre = Vec3(l.GetBody().GetCenterOfMassPosition() - centro[k]);
        for (auto &x : p.previa) x -= corre;
        p.deshacer(static_cast<SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties()), m->varios.get());
    }
    // Un hilo diez veces más largo ya no es una tela: la cuenta estalló y seguir no sirve.
    for (const auto &b : m->blandos) {
        const BodyLockRead l(m->sistema.GetBodyLockInterfaceNoLock(), m->ids[b.cuerpo]);
        if (!l.Succeeded()) continue;
        const auto &v = static_cast<const SoftBodyMotionProperties *>(l.GetBody().GetMotionProperties())->GetVertices();
        for (size_t i = 0; i < b.hilos.size(); i++) if (!((v[b.hilos[i].first].mPosition - v[b.hilos[i].second].mPosition).LengthSq() < b.largos[i])) return -1;
    }
    return r;
}

SALE int32_t jf_estado(void *h, int32_t i, double *e) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size()) return 0;
    if (m->ids[i].IsInvalid()) return 0;
    const BodyInterface &b = m->sistema.GetBodyInterfaceNoLock();
    const RVec3 p = b.GetCenterOfMassPosition(m->ids[i]);
    const Quat q = b.GetRotation(m->ids[i]);
    Vec3 v, w;
    b.GetLinearAndAngularVelocity(m->ids[i], v, w);
    const double s[13] = {double(p.GetX()), double(p.GetY()), double(p.GetZ()), q.GetW(), q.GetX(), q.GetY(), q.GetZ(), v.GetX(), v.GetY(), v.GetZ(), w.GetX(), w.GetY(), w.GetZ()};
    memcpy(e, s, sizeof s);
    return 1;
}

SALE void jf_poner(void *h, int32_t i, const double *e) {
    auto *m = static_cast<Mundo *>(h);
    if (i < 0 || size_t(i) >= m->ids.size()) return;
    if (m->ids[i].IsInvalid()) return;
    BodyInterface &b = m->sistema.GetBodyInterfaceNoLock();
    // El origen es el centro de masa: la forma ya se corrió al crearla.
    b.SetPositionRotationAndVelocity(m->ids[i], RVec3(e[0], e[1], e[2]), giro(e), Vec3(float(e[7]), float(e[8]), float(e[9])), Vec3(float(e[10]), float(e[11]), float(e[12])));
}

// Once números por cada cuerpo que toca: cuál, el punto, hacia dónde empuja a la tela, la fuerza y a qué velocidad llegó esa parte.
SALE int32_t jf_roces(void *h, int32_t i, double *out, uint32_t caben) {
    auto *m = static_cast<Mundo *>(h);
    for (auto &b : m->blandos) {
        if (int32_t(b.cuerpo) != i) continue;
        RMat44 a;
        {
            const BodyLockRead l(m->sistema.GetBodyLockInterface(), m->ids[i]);
            if (!l.Succeeded()) return 0;
            a = l.GetBody().GetCenterOfMassTransform();
        }
        uint32_t n = 0;
        for (const auto &c : b.toca) {
            if (n == caben) break;
            const RVec3 p = a * (c.punto / c.fuerza);
            const Vec3 u = c.normal.NormalizedOr(Vec3::sAxisZ()), v = c.lleva / c.fuerza;
            int32_t cual = -1;
            for (size_t k = 0; k < m->ids.size(); k++) if (m->ids[k] == c.quien) cual = int32_t(k);
            if (cual >= 0 && size_t(cual) < m->migas.size() && m->migas[cual] > 0) continue;
            const double s[11] = {double(cual), double(p.GetX()), double(p.GetY()), double(p.GetZ()), u.GetX(), u.GetY(), u.GetZ(), c.fuerza, v.GetX(), v.GetY(), v.GetZ()};
            memcpy(out + 11 * n++, s, sizeof s);
        }
        return int32_t(n);
    }
    return 0;
}

// Diez números por toque: los dos cuerpos, el punto, hacia dónde empuja al primero, la fuerza y qué tan encimados están.
SALE int32_t jf_toques(void *h, double *out, uint32_t caben) {
    auto *m = static_cast<Mundo *>(h);
    const size_t n = m->toques.size() < caben ? m->toques.size() : caben;
    if (n) memcpy(out, m->toques.data(), n * sizeof(Toque));
    return int32_t(m->toques.size());
}
