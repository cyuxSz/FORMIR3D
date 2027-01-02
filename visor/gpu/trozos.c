#include "trozos.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t POR_TROZO[TIPOS] = { 256, 256, 128 }; // Triángulos, aristas y aristas suaves.
#define LEJOS_DESDE 200000u // Triángulos a la vista desde los que conviene una versión lejana.
#define LEJOS_PIXEL 0.5f    // Lo más que puede correrse un punto en pantalla.

static void suelta_lejos(Malla *m) {
    free(m->lejos);
    free(m->origen);
    m->lejos = m->origen = NULL;
    m->lejos_n = 0;
    m->sin_lejos = m->quiere_lejos = 0;
}

void malla_olvida(Malla *m) {
    suelta_lejos(m);
    free(m->huella);
    free(m->cambio);
    for (int k = 0; k < TIPOS; k++) { free(m->t[k]); free(m->v[k]); }
    memset(m, 0, sizeof *m);
}

static uint64_t gira(uint64_t v, int n) { return v << n | v >> (64 - n); }

// Cada paso se puede deshacer: cambiar un solo número siempre cambia la huella.
static uint64_t huella_de(const uint8_t *p, uint64_t n) {
    const uint64_t K = 0x9E3779B185EBCA87ull;
    uint64_t h[4] = { 1, 2, 3, 4 }, w[4], i = 0;
    for (; i + 32 <= n; i += 32) {
        memcpy(w, p + i, 32);
        for (int k = 0; k < 4; k++) h[k] = gira(h[k] ^ w[k], 29) * K;
    }
    if (i < n) {
        memset(w, 0, sizeof w);
        memcpy(w, p + i, n - i);
        for (int k = 0; k < 4; k++) h[k] = gira(h[k] ^ w[k], 29) * K;
    }
    uint64_t s = n * K;
    for (int k = 0; k < 4; k++) { s = gira(s ^ h[k], 31) * K; s ^= s >> 29; }
    return s;
}

static int tocado(const Malla *m, int lista, uint64_t a, uint64_t b) { // Bytes de `a` a `b`, los dos dentro.
    for (uint64_t k = a / BLOQUE; k <= b / BLOQUE; k++) if (m->bloque[lista] + k >= m->bloque[lista + 1] || m->cambio[m->bloque[lista] + k]) return 1;
    return 0;
}

static void rodea(Malla *m, int tipo, Trozo *t, const float *pts, const float *normales, const uint32_t *lista, double *filo) {
    const uint32_t npts = (uint32_t)(m->bytes[L_PUNTOS] / 12), nn = (uint32_t)(m->bytes[L_NORMALES] / 12);
    const uint32_t paso = tipo == T_CARAS ? 6 : tipo == T_ARISTAS ? 2 : 4, puntas = tipo == T_CARAS ? 3 : 2, salto = tipo == T_CARAS ? 2 : 1;
    float lo[3] = { INFINITY, INFINITY, INFINITY }, hi[3] = { -INFINITY, -INFINITY, -INFINITY };
    const uint32_t *l = lista + (size_t)t->desde * paso;
    t->p0 = t->n0 = UINT32_MAX;
    t->p1 = t->n1 = 0;
    t->r = INFINITY;
    t->cose = -2;
    t->lejos = t->lejos_n = 0;
    t->error = INFINITY;
    for (uint32_t i = 0; i < t->cuantos; i++) for (uint32_t k = 0; k < puntas; k++) {
        uint32_t p = l[(size_t)i * paso + k * salto];
        if (p >= npts) { t->p0 = 0; t->p1 = npts ? npts - 1 : 0; return; } // Lista rara: se dibuja siempre.
        if (p < t->p0) t->p0 = p;
        if (p > t->p1) t->p1 = p;
        for (int e = 0; e < 3; e++) { float x = pts[(size_t)p * 3 + e]; if (x < lo[e]) lo[e] = x; if (x > hi[e]) hi[e] = x; }
    }
    float r2 = 0;
    for (int e = 0; e < 3; e++) t->c[e] = lo[e] + (hi[e] - lo[e]) * 0.5f;
    for (uint32_t i = 0; i < t->cuantos; i++) {
        float lado[3] = { 0, 0, 0 };
        for (uint32_t k = 0; k < puntas; k++) {
            const float *p = pts + (size_t)l[(size_t)i * paso + k * salto] * 3, *q = pts + (size_t)l[(size_t)i * paso + (k + 1) % puntas * salto] * 3;
            float x = p[0] - t->c[0], y = p[1] - t->c[1], z = p[2] - t->c[2], d = x * x + y * y + z * z;
            if (!(d <= r2)) r2 = d;
            if (filo) { x = p[0] - q[0]; y = p[1] - q[1]; z = p[2] - q[2]; lado[k] = x * x + y * y + z * z; }
        }
        if (filo) *filo += sqrtf(fminf(lado[0], fminf(lado[1], lado[2])));
    }
    t->r = sqrtf(r2) * 1.0001f;
    if (tipo != T_SUAVES) return;
    // Una arista suave solo se ve si una de sus caras mira a la cámara y la otra no.
    float s[3] = { 0, 0, 0 }, cose = 1;
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        for (uint32_t i = 0; i < t->cuantos; i++) for (int k = 2; k < 4; k++) {
            uint64_t n = (uint64_t)m->flat + l[(size_t)i * 4 + k];
            if (n >= nn) { t->n0 = 0; t->n1 = nn ? nn - 1 : 0; return; }
            if (n < t->n0) t->n0 = (uint32_t)n;
            if (n > t->n1) t->n1 = (uint32_t)n;
            const float *v = normales + n * 3;
            if (vuelta == 0) {
                float d = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
                if (!(d > 0.99f && d < 1.01f)) cose = -2;
                for (int e = 0; e < 3; e++) s[e] += v[e];
            } else cose = fminf(cose, v[0] * s[0] + v[1] * s[1] + v[2] * s[2]);
        }
        if (vuelta == 0) {
            float d = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
            if (cose < 0) return; // Los límites ya quedaron anotados.
            if (!(d > 1e-3f)) return;
            for (int e = 0; e < 3; e++) s[e] /= d;
        }
    }
    if (!(cose > 0.05f)) return;
    memcpy(t->eje, s, sizeof s);
    t->cose = cose;
    t->seno = sqrtf(fmaxf(0, 1 - cose * cose));
}

int malla_cambia(Malla *m, const void *const de[LISTAS], const uint64_t bytes[LISTAS], uint32_t flat) {
    // Sin aristas suaves nada depende de dónde empiezan las luces planas.
    int igual = m->huella != NULL && (m->flat == flat || (!m->bytes[L_SUAVES] && !bytes[L_SUAVES])), otra = m->huella != NULL;
    for (int l = 0; l < LISTAS; l++) if (m->bytes[l] != bytes[l] && (bytes[l] > m->cabe[l] || l == L_CARAS || l == L_PINTURA)) igual = 0;
    if (igual) {
        // Un bloque que se quedó sin datos se olvida, por si la lista vuelve a crecer.
        for (int l = 0; l < LISTAS; l++) for (uint64_t k = m->bloque[l] + (bytes[l] + BLOQUE - 1) / BLOQUE; k < m->bloque[l + 1]; k++) { m->huella[k] = 0; m->cambio[k] = 0; }
        memcpy(m->bytes, bytes, sizeof m->bytes);
        m->flat = flat;
    } else {
        malla_olvida(m);
        uint64_t n = 0, suma = 0;
        for (int l = 0; l < LISTAS; l++) suma += bytes[l];
        // La que ya cambió de tamaño una vez seguirá cambiando: se le aparta un octavo más.
        for (int l = 0; l < LISTAS; l++) m->cabe[l] = bytes[l] + (otra && bytes[l] && l < L_CARAS && suma < 3000000000u ? bytes[l] / 128 * 16 + BLOQUE : 0);
        for (int l = 0; l < LISTAS; l++) { m->bloque[l] = n; n += (m->cabe[l] + BLOQUE - 1) / BLOQUE; }
        m->bloque[LISTAS] = n;
        m->huella = calloc(n + 1, sizeof *m->huella);
        m->cambio = calloc(n + 1, 1);
        if (!m->huella || !m->cambio) { malla_olvida(m); return 0; }
        memcpy(m->bytes, bytes, sizeof m->bytes);
        m->flat = flat;
        // Las listas vacías también necesitan una dirección válida. La pintura va pegada a las caras: así la busca el shader.
        for (int l = 0; l < L_CARAS; l++) { m->at[l] = m->total; m->total += (m->cabe[l] + 15) / 16 * 16 + 16; }
        m->at[L_CARAS] = m->total;
        m->at[L_PINTURA] = m->total + bytes[L_CARAS];
        m->total += (bytes[L_CARAS] + bytes[L_PINTURA] + 15) / 16 * 16 + 16;
    }
    int malla = !igual, luces = !igual, color = 0;
    for (int l = 0; l < LISTAS; l++) for (uint64_t k = m->bloque[l], fin = k + (bytes[l] + BLOQUE - 1) / BLOQUE; k < fin; k++) {
        uint64_t a = (k - m->bloque[l]) * BLOQUE, n = bytes[l] - a < BLOQUE ? bytes[l] - a : BLOQUE;
        uint64_t h = huella_de((const uint8_t *)de[l] + a, n);
        m->cambio[k] = !igual || h != m->huella[k];
        m->huella[k] = h;
        if (!m->cambio[k]) continue;
        if (l == L_PUNTOS || l == L_ESQUINAS || l == L_ARISTAS || l == L_SUAVES) malla = 1;
        if (l == L_NORMALES) luces = 1;
        if (l == L_CARAS || l == L_PINTURA) color = 1;
    }
    if (malla || color) suelta_lejos(m);
    if (!malla && !luces) return igual ? 2 : 1;
    static const int LISTA[TIPOS] = { L_ESQUINAS, L_ARISTAS, L_SUAVES }, MIDE[TIPOS] = { 24, 8, 16 };
    for (int k = 0; k < TIPOS; k++) {
        uint32_t todos = (uint32_t)(bytes[LISTA[k]] / MIDE[k]), n = (todos + POR_TROZO[k] - 1) / POR_TROZO[k];
        if (!m->t[k]) {
            uint64_t caben = m->cabe[LISTA[k]] / MIDE[k] / POR_TROZO[k] + 2;
            m->t[k] = calloc((size_t)caben, sizeof(Trozo));
            m->v[k] = calloc((size_t)caben, sizeof(Tanda));
            if (!m->t[k] || !m->v[k]) { malla_olvida(m); return 0; }
        }
        m->nt[k] = n;
        double filo = 0;
        for (uint32_t i = 0; i < n; i++) {
            Trozo *t = m->t[k] + i;
            uint64_t a = (uint64_t)i * POR_TROZO[k];
            uint32_t c = todos - a < POR_TROZO[k] ? (uint32_t)(todos - a) : POR_TROZO[k];
            // Un pedazo que no cambió conserva su esfera.
            if (igual && t->cuantos == c && !tocado(m, LISTA[k], a * MIDE[k], (a + c) * MIDE[k] - 1) && !tocado(m, L_PUNTOS, t->p0 * 12ull, t->p1 * 12ull + 11)
                && (k != T_SUAVES || !tocado(m, L_NORMALES, t->n0 * 12ull, t->n1 * 12ull + 11))) continue;
            t->desde = (uint32_t)a;
            t->cuantos = c;
            rodea(m, k, t, de[L_PUNTOS], de[L_NORMALES], de[LISTA[k]], k == T_CARAS && !igual ? &filo : NULL);
        }
        if (k == T_CARAS && !igual && todos) m->filo = (float)(filo / todos);
    }
    return igual ? 2 : 1;
}

static void agrega(Malla *m, int k, uint32_t desde, uint32_t cuantos, uint32_t lejos) {
    m->vistos[k] += cuantos;
    if (m->nv[k]) {
        Tanda *a = m->v[k] + m->nv[k] - 1;
        if (a->lejos == lejos && a->desde + a->cuantos == desde) { a->cuantos += cuantos; return; }
    }
    if (cuantos) m->v[k][m->nv[k]++] = (Tanda){ desde, cuantos, lejos };
}

static float punto(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void malla_ve(Malla *m, const float *hoja, const float *sitios, size_t nsitios, uint32_t pide) {
    static const float QUIETO[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };
    // El lugar de cada dato es el de `Sheet` en vista.hlsl.
    const float *derecha = hoja, *arriba = hoja + 4, *atras = hoja + 8, *mira = hoja + 12, *ojo = hoja + 16, *corte = hoja + 104, *tramos = hoja + 184;
    const float lente = hoja[3], cerca = hoja[7], dist = hoja[11], sobra = 4 + 2 * hoja[22];
    const float mx = (hoja[20] * 0.5f + sobra) / lente, my = (hoja[21] * 0.5f + sobra) / lente;
    const float lx = sqrtf(1 + mx * mx), ly = sqrtf(1 + my * my), filo = sqrtf(punto(corte, corte));
    const int sueltos = (int)hoja[176];
    // Con varias copias, o con una movida, se dibuja todo.
    const int todo = nsitios != 16 || memcmp(sitios, QUIETO, sizeof QUIETO) != 0;
    const int mueve = (pide & MUEVE) && !todo && !sueltos && sitios[12] >= 1;
    m->quiere_lejos = 0;
    for (int k = 0; k < TIPOS; k++) {
        m->nv[k] = m->vistos[k] = 0;
        for (uint32_t i = 0; i < m->nt[k]; i++) {
            const Trozo *t = m->t[k] + i;
            float hondo = 0, lejos = 0;
            int suelto = todo;
            for (int j = 0; j < sueltos && !suelto; j++) suelto = (float)t->p1 >= tramos[j * 4] && (float)t->p0 < tramos[j * 4 + 1];
            if (!suelto) {
                float d[3] = { t->c[0] - mira[0], t->c[1] - mira[1], t->c[2] - mira[2] };
                float x = punto(d, derecha), y = punto(d, arriba), r = t->r + 1e-5f * (fabsf(dist) + sqrtf(punto(d, d)) + t->r);
                hondo = dist - punto(d, atras);
                // Delante de la cámara todo lo que se ve cumple |x| <= mx * z: basta con que la esfera quede de un solo lado.
                if (hondo + r < cerca || x - mx * hondo > r * lx || -x - mx * hondo > r * lx || y - my * hondo > r * ly || -y - my * hondo > r * ly) continue;
                if (punto(t->c, corte) - corte[3] > r * filo + 1e-5f * fabsf(corte[3])) continue;
                lejos = hondo - r;
                if (k == T_SUAVES && t->cose > 0) {
                    float a[3] = { ojo[0] - t->c[0], ojo[1] - t->c[1], ojo[2] - t->c[2] }, largo = sqrtf(punto(a, a));
                    float cosa = punto(a, t->eje) / largo, seno = sqrtf(fmaxf(0, 1 - cosa * cosa)), s = seno * t->seno;
                    float nada = (t->r + 1e-4f * largo + 1e-5f * (sqrtf(punto(ojo, ojo)) + sqrtf(punto(t->c, t->c)))) / largo * 1.0001f;
                    // Todas miran a la cámara, o todas miran al otro lado.
                    if (cosa > 0 ? cosa * t->cose - s > nada : cosa * t->cose + s < -nada) continue;
                }
            }
            if (k == T_CARAS && mueve && m->lejos && t->lejos_n < t->cuantos && lejos > cerca && t->error * lente <= LEJOS_PIXEL * lejos) agrega(m, k, t->lejos, t->lejos_n, 1);
            else agrega(m, k, t->desde, t->cuantos, 0);
        }
    }
    // Un punto se corre como mucho la diagonal de un cuadro que mide dos lados.
    if (mueve && !m->lejos && !m->sin_lejos && m->vistos[T_CARAS] >= LEJOS_DESDE && 3.5f * m->filo * lente <= LEJOS_PIXEL * dist) m->quiere_lejos = 1;
}

// La esfera que rodea las de todos los pedazos.
static void mide(Malla *m) {
    float lo[3] = { INFINITY, INFINITY, INFINITY }, hi[3] = { -INFINITY, -INFINITY, -INFINITY };
    m->alcance = 0;
    for (int k = 0; k < TIPOS; k++) for (uint32_t i = 0; i < m->nt[k]; i++) for (int e = 0; e < 3; e++) {
        const Trozo *t = m->t[k] + i;
        if (!(t->r < INFINITY)) { m->alcance = INFINITY; return; }
        lo[e] = fminf(lo[e], t->c[e] - t->r);
        hi[e] = fmaxf(hi[e], t->c[e] + t->r);
    }
    for (int e = 0; e < 3; e++) m->medio[e] = lo[e] <= hi[e] ? lo[e] + (hi[e] - lo[e]) * 0.5f : 0;
    for (int k = 0; k < TIPOS; k++) for (uint32_t i = 0; i < m->nt[k]; i++) {
        const Trozo *t = m->t[k] + i;
        float d[3] = { t->c[0] - m->medio[0], t->c[1] - m->medio[1], t->c[2] - m->medio[2] };
        m->alcance = fmaxf(m->alcance, sqrtf(punto(d, d)) * 1.0001f + t->r);
    }
}

uint32_t malla_copias(Malla *m, const float *hoja, const float *sitios, size_t nsitios, uint32_t pide, float *salen, uint32_t *cerca, float marca[3]) {
    const float *derecha = hoja, *arriba = hoja + 4, *atras = hoja + 8, *mira = hoja + 12, *corte = hoja + 104;
    const float lente = hoja[3], plano = hoja[7], dist = hoja[11], sobra = 4 + 2 * hoja[22];
    const float mx = (hoja[20] * 0.5f + sobra) / lente, my = (hoja[21] * 0.5f + sobra) / lente;
    const float lx = sqrtf(1 + mx * mx), ly = sqrtf(1 + my * my), filo = sqrtf(punto(corte, corte));
    const uint32_t copias = (uint32_t)(nsitios / 16);
    const float era[3] = { marca[0], marca[1], marca[2] };
    uint32_t n = 0, atrasadas = 0;
    float chica = INFINITY; // El milímetro de una copia que se ve más chico.
    mide(m);
    for (int j = 0; j < 3; j++) marca[j] = -1;
    // Las lejanas se juntan al final de `salen` y luego se recorren: así no hace falta otra lista.
    for (uint32_t i = 0; i < copias; i++) {
        const float *s = sitios + (size_t)i * 16;
        const float veces = 1 / s[13], r0 = m->alcance * veces;
        float c[3] = { punto(s, m->medio) + s[3], punto(s + 4, m->medio) + s[7], punto(s + 8, m->medio) + s[11] };
        float d[3] = { c[0] - mira[0], c[1] - mira[1], c[2] - mira[2] };
        float x = punto(d, derecha), y = punto(d, arriba), r = r0 + 1e-5f * (fabsf(dist) + sqrtf(punto(d, d)) + sqrtf(punto(c, c)) + r0), hondo = dist - punto(d, atras);
        if (hondo + r < plano || x - mx * hondo > r * lx || -x - mx * hondo > r * lx || y - my * hondo > r * ly || -y - my * hondo > r * ly) continue;
        if (punto(c, corte) - corte[3] > r * filo + 1e-5f * fabsf(corte[3])) continue;
        const float lejos = hondo - r;
        const int atras_va = (pide & MUEVE) && m->lejos && s[12] >= 1 && lejos > plano && m->error * veces * lente <= LEJOS_PIXEL * lejos;
        if (lejos > plano) chica = fminf(chica, veces / lejos);
        const uint32_t va = atras_va ? copias - 1 - atrasadas++ : n++;
        memcpy(salen + (size_t)va * 16, s, 64);
        for (int j = 0; j < 3; j++) if (era[j] == (float)i) marca[j] = (float)va;
    }
    const uint32_t desde = copias - atrasadas;
    if (desde > n) for (uint32_t i = 0; i < atrasadas; i++) memmove(salen + (size_t)(n + i) * 16, salen + (size_t)(desde + i) * 16, 64);
    for (int j = 0; j < 3; j++) if (marca[j] >= (float)n) marca[j] -= (float)(desde - n);
    static const int LISTA[TIPOS] = { L_ESQUINAS, L_ARISTAS, L_SUAVES }, MIDE[TIPOS] = { 24, 8, 16 };
    for (int k = 0; k < TIPOS; k++) m->nv[k] = 0;
    for (int k = 0; k < TIPOS; k++) m->vistos[k] = (uint32_t)(m->bytes[LISTA[k]] / MIDE[k]) * (k == T_CARAS ? n : n + atrasadas);
    m->vistos[T_CARAS] += m->lejos_n * atrasadas;
    m->quiere_lejos = (pide & MUEVE) && !m->lejos && !m->sin_lejos && m->vistos[T_CARAS] >= LEJOS_DESDE && 3.5f * m->filo * lente * chica <= LEJOS_PIXEL;
    *cerca = n;
    return n + atrasadas;
}

int malla_lejos(Malla *m, const float *pts, const uint32_t *esquinas) {
    const uint32_t n = (uint32_t)(m->bytes[L_PUNTOS] / 12), todos = (uint32_t)(m->bytes[L_ESQUINAS] / 24);
    suelta_lejos(m);
    m->sin_lejos = 1;
    if (!(m->filo > 0) || !isfinite(m->filo) || !todos || n > 1u << 30) return 0;
    const float k = 1 / (2 * m->filo);
    uint32_t lugares = 1024;
    while (lugares < n * 2u) lugares *= 2;
    // Los puntos que caen en el mismo cuadro se vuelven el primero de ellos.
    uint32_t *tabla = calloc(lugares, 4), *va = malloc((size_t)n * 4 + 4), *lejos = malloc((size_t)todos * 24), *origen = malloc((size_t)todos * 4);
    int bien = tabla && va && lejos && origen;
    for (uint32_t i = 0; bien && i < n; i++) {
        float q[3] = { floorf(pts[i * 3ull] * k), floorf(pts[i * 3ull + 1] * k), floorf(pts[i * 3ull + 2] * k) };
        if (!(fabsf(q[0]) < 1e9f && fabsf(q[1]) < 1e9f && fabsf(q[2]) < 1e9f)) { bien = 0; break; }
        uint64_t h = ((uint64_t)(int64_t)q[0] * 73856093u) ^ ((uint64_t)(int64_t)q[1] * 19349663u) ^ ((uint64_t)(int64_t)q[2] * 83492791u);
        h = (h ^ h >> 32) * 0x9E3779B185EBCA87ull;
        uint32_t en = (uint32_t)(h >> 32) & (lugares - 1);
        for (;; en = (en + 1) & (lugares - 1)) {
            if (!tabla[en]) { tabla[en] = i + 1; va[i] = i; break; }
            const float *o = pts + (size_t)(tabla[en] - 1) * 3;
            if (floorf(o[0] * k) == q[0] && floorf(o[1] * k) == q[1] && floorf(o[2] * k) == q[2]) { va[i] = tabla[en] - 1; break; }
        }
    }
    uint32_t hay = 0;
    m->error = 0;
    for (uint32_t j = 0; bien && j < m->nt[T_CARAS]; j++) {
        Trozo *t = m->t[T_CARAS] + j;
        float peor = 0;
        t->lejos = hay;
        for (uint32_t i = t->desde; i < t->desde + t->cuantos; i++) {
            uint32_t p[3];
            for (int e = 0; e < 3; e++) {
                uint32_t a = esquinas[i * 6ull + e * 2];
                if (a >= n) { bien = 0; break; }
                p[e] = va[a];
                const float *u = pts + (size_t)a * 3, *v = pts + (size_t)p[e] * 3;
                float x = u[0] - v[0], y = u[1] - v[1], z = u[2] - v[2], d = x * x + y * y + z * z;
                if (d > peor) peor = d;
            }
            if (!bien) break;
            if (p[0] == p[1] || p[1] == p[2] || p[0] == p[2]) continue;
            for (int e = 0; e < 3; e++) { lejos[hay * 6ull + e * 2] = p[e]; lejos[hay * 6ull + e * 2 + 1] = esquinas[i * 6ull + e * 2 + 1]; }
            origen[hay++] = i;
        }
        t->lejos_n = hay - t->lejos;
        t->error = sqrtf(peor);
        if (t->error > m->error) m->error = t->error;
    }
    free(tabla);
    free(va);
    if (!bien || hay > todos / 10 * 6) { free(lejos); free(origen); return 0; }
    uint32_t *menos = realloc(lejos, (size_t)hay * 24 + 24), *menos_o = realloc(origen, (size_t)hay * 4 + 4);
    m->lejos = menos ? menos : lejos;
    m->origen = menos_o ? menos_o : origen;
    m->lejos_n = hay;
    m->sin_lejos = 0;
    return 1;
}

// Lo de abajo solo lo usan las pruebas, que no tienen tarjeta.
uint64_t fg_malla_abre(void) { return (uint64_t)(uintptr_t)calloc(1, sizeof(Malla)); }
void fg_malla_cierra(uint64_t h) { Malla *m = (Malla *)(uintptr_t)h; if (m) { malla_olvida(m); free(m); } }

// Los bytes que habría que subir.
uint64_t fg_malla_sube(uint64_t h, const float *pts, size_t npts, const float *normals, size_t nnormals, const uint32_t *corners, size_t ncorners,
                       const uint32_t *lines, size_t nlines, const uint32_t *turns, size_t nturns, const uint8_t *cover, size_t ncover,
                       const uint32_t *skin, size_t nskin, const uint32_t *paint, size_t npaint, uint32_t flat) {
    Malla *m = (Malla *)(uintptr_t)h;
    const void *de[LISTAS] = { pts, normals, corners, lines, turns, cover, skin, paint };
    const uint64_t bytes[LISTAS] = { npts * 12ull, nnormals * 12ull, ncorners * 8ull, nlines * 4ull, nturns * 16ull, ncover, nskin * 4ull, npaint * 4ull };
    uint64_t suma = 0;
    if (!m || !malla_cambia(m, de, bytes, flat)) return UINT64_MAX;
    for (int l = 0; l < LISTAS; l++) for (uint64_t k = m->bloque[l]; k < m->bloque[l + 1]; k++) if (m->cambio[k]) {
        uint64_t a = (k - m->bloque[l]) * BLOQUE;
        suma += bytes[l] - a < BLOQUE ? bytes[l] - a : BLOQUE;
    }
    return suma;
}

// Cada tanda en cuatro números: tipo, si es de la versión lejana, desde y cuántos. Devuelve cuántos números escribió.
uint64_t fg_malla_ve(uint64_t h, const float *hoja, size_t nhoja, const float *sitios, size_t nsitios, uint32_t pide, uint32_t *out, size_t cap) {
    Malla *m = (Malla *)(uintptr_t)h;
    size_t n = 0;
    if (!m || nhoja != 216) return 0;
    malla_ve(m, hoja, sitios, nsitios, pide);
    for (int k = 0; k < TIPOS; k++) for (uint32_t i = 0; i < m->nv[k] && n + 4 <= cap; i++) {
        out[n++] = (uint32_t)k;
        out[n++] = m->v[k][i].lejos;
        out[n++] = m->v[k][i].desde;
        out[n++] = m->v[k][i].cuantos;
    }
    return n;
}

// Los lugares que salen y, en `marca`, dónde quedaron las copias marcadas. Devuelve cuántas salen; en `cerca`, las que van completas.
uint64_t fg_malla_copias(uint64_t h, const float *hoja, size_t nhoja, const float *sitios, size_t nsitios, uint32_t pide, float *out, size_t cap, uint32_t *cerca, size_t uno, float *marca, size_t tres) {
    Malla *m = (Malla *)(uintptr_t)h;
    if (!m || nhoja != 216 || cap < nsitios || uno < 1 || tres < 3) return 0;
    return malla_copias(m, hoja, sitios, nsitios, pide, out, cerca, marca);
}

uint32_t fg_malla_quiere(uint64_t h) { const Malla *m = (const Malla *)(uintptr_t)h; return m && m->quiere_lejos; }

// Escribe la versión lejana, seis números por triángulo, y de dónde salió cada uno. Devuelve cuántos triángulos tiene.
uint64_t fg_malla_lejos(uint64_t h, const float *pts, size_t npts, const uint32_t *corners, size_t ncorners, uint32_t *out, size_t cap, uint32_t *de, size_t cap_de) {
    Malla *m = (Malla *)(uintptr_t)h;
    if (!m || npts * 12ull != m->bytes[L_PUNTOS] || ncorners * 8ull != m->bytes[L_ESQUINAS] || !malla_lejos(m, pts, corners)) return 0;
    if (cap < m->lejos_n * 6ull || cap_de < m->lejos_n) return 0;
    memcpy(out, m->lejos, m->lejos_n * 24ull);
    memcpy(de, m->origen, m->lejos_n * 4ull);
    return m->lejos_n;
}
