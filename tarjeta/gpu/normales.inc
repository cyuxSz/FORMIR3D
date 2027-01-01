// Las normales llegan con 48 bytes por triángulo y suben juntas, sin perder un solo bit.
// Cada grupo de 256 triángulos guarda una vez cada normal distinta. El triángulo lleva tres índices de 10 bits en un u32.
//   lista[g]                       dónde empieza el grupo g, en u32
//   grupo + 0..255                 índices; el bit 30 avisa que el grupo lleva filos
//   grupo + 256..511               filo de cada triángulo, solo si alguno no es cero
//   después                        las normales distintas, tres f32 cada una
// Todo va en tramos de 48 bytes, así `llenar` y `cambiar` no distinguen esta lista. Lo lee `chocar` en camino.inc.
// Con líquido los dos bits altos indican tres bloques de velocidades, uno por vértice.
// Sin regenerar los programas de Direct3D 12, ahí se siguen leyendo las normales sueltas.
#if defined(_WIN32) && (!defined(FORMIR_NORMALES_GPU) || !defined(FORMIR_NORMALES_DXR))
#define NORMALES_SUELTAS 1
#endif
#define N_GRUPO 256u
#define N_PEOR 3336u // 256 índices, 768 velocidades y 768 normales, en tramos de 12.
static struct {
    size_t n;
    uint32_t grupos;
    uint32_t *lugar, *cabe;
    // Copia de lo que hay arriba. Solo existe si alguna pieza cambia de forma o se mueve.
    uint32_t *datos;
    uint64_t palabras;
} N;

static void n_olvidar(void) {
    free(N.lugar);
    free(N.datos);
    memset(&N, 0, sizeof N);
}
static uint32_t n_tramo(uint32_t palabras) { return (palabras + 11) / 12 * 12; }

// `t` lleva 12 números por triángulo. Devuelve cuántos u32 usó en `out`, que admite N_PEOR.
static uint32_t n_juntar(const uint32_t *t, uint32_t n, uint32_t *out) {
    uint16_t tabla[2048];
    memset(tabla, 0xff, sizeof tabla);
    uint32_t filos = 0, cuantas = 0;
    for (uint32_t i = 0; i < n; i++) filos |= t[i * 12 + 3];
    uint32_t bloques = filos ? 1 : 0;
    for (uint32_t i = 0; i < n; i++) if (t[i*12+7] || t[i*12+11]) { bloques = 3; break; }
    uint32_t *valores = out + N_GRUPO * (1 + bloques);
    memset(out, 0, (size_t)(valores - out) * 4);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t junto = bloques << 30;
        for (uint32_t j = 0; j < 3; j++) {
            const uint32_t *v = t + i * 12 + j * 4;
            uint32_t h = (v[0] * 0x9e3779b1u ^ v[1]) * 0x85ebca77u ^ v[2];
            h = (h * 0xc2b2ae3du) >> 21;
            while (tabla[h] != 0xffff && memcmp(valores + tabla[h] * 3u, v, 12)) h = (h + 1) & 2047;
            if (tabla[h] == 0xffff) {
                memcpy(valores + cuantas * 3, v, 12);
                tabla[h] = (uint16_t)cuantas++;
            }
            junto |= (uint32_t)tabla[h] << (10 * j);
        }
        out[i] = junto;
        for (uint32_t j=0; j<bloques; j++) out[N_GRUPO*(1+j)+i] = t[i*12+3+4*j];
    }
    return (uint32_t)(valores - out) + cuantas * 3;
}
static void n_abrir(const uint32_t *g, uint32_t n, uint32_t *t) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t *valores = g + (1 + (g[i] >> 30)) * N_GRUPO;
        memset(t + i * 12, 0, 48);
        for (uint32_t j = 0; j < 3; j++) memcpy(t + i * 12 + j * 4, valores + (g[i] >> (10 * j) & 1023u) * 3, 12);
        for (uint32_t j=0; j<(g[i] >> 30); j++) t[i*12+3+4*j] = g[N_GRUPO*(1+j)+i];
    }
}
static uint32_t n_del_grupo(uint32_t g) {
    size_t quedan = N.n - (size_t)g * N_GRUPO;
    return quedan < N_GRUPO ? (uint32_t)quedan : N_GRUPO;
}
// Los triángulos del grupo con los cambios encima. `viejo` puede faltar si el cambio lo cubre entero.
static uint32_t n_grupo(const uint32_t *viejo, uint32_t g, uint64_t desde, const void *d, size_t n, uint32_t *t) {
    uint64_t ini = (uint64_t)g * N_GRUPO;
    uint32_t suyos = n_del_grupo(g);
    uint64_t a = desde > ini ? desde : ini, b = desde + n < ini + suyos ? desde + n : ini + suyos;
    if (viejo && (a > ini || b < ini + suyos)) n_abrir(viejo + N.lugar[g], suyos, t);
    if (a < b) memcpy(t + (a - ini) * 12, (const uint8_t *)d + (a - desde) * 48, (b - a) * 48);
    return suyos;
}

// Arma la lista entera. Los grupos que no tocan [desde, desde + n) se copian tal cual de `viejo`.
// Al que creció se le deja un cuarto más: así una tela que se arruga no rehace todo en cada cuadro.
static uint32_t *n_armar(const uint32_t *viejo, uint64_t desde, const void *d, size_t n, uint32_t **lugares, uint64_t *palabras) {
    uint32_t cabeza = n_tramo(N.grupos);
    uint64_t van = cabeza, hay = viejo ? N.palabras + 64 * N_PEOR : (uint64_t)cabeza + N.n * 5 + 64 * N_PEOR;
    uint32_t *out = calloc(hay, 4), *l = malloc((size_t)N.grupos * 8 + 8), t[N_GRUPO * 12];
    for (uint32_t g = 0; out && l && g < N.grupos; g++) {
        if (hay - van < N_PEOR) {
            uint64_t mas = hay + hay / 2 + N_PEOR;
            uint32_t *p = realloc(out, mas * 4);
            if (!p) { free(out); out = NULL; break; }
            memset(p + hay, 0, (mas - hay) * 4);
            out = p;
            hay = mas;
        }
        uint64_t ini = (uint64_t)g * N_GRUPO;
        uint32_t cabe;
        if (viejo && (ini >= desde + n || ini + N_GRUPO <= desde)) {
            cabe = N.cabe[g];
            memcpy(out + van, viejo + N.lugar[g], cabe * 4u);
        } else {
            uint32_t usa = n_juntar(t, n_grupo(viejo, g, desde, d, n, t), out + van);
            cabe = n_tramo(usa);
            if (viejo && cabe > N.cabe[g]) { cabe = n_tramo(usa + usa / 4); if (cabe > N_PEOR) cabe = N_PEOR; }
            else if (viejo) cabe = N.cabe[g];
        }
        // El programa los cuenta con un u32.
        if (van + cabe > UINT32_MAX) { free(out); out = NULL; break; }
        out[g] = l[g] = (uint32_t)van;
        l[N.grupos + g] = cabe;
        van += cabe;
    }
    if (!out || !l) { free(out); free(l); return NULL; }
    *lugares = l;
    *palabras = van;
    return out;
}
