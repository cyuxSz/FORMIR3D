// Abre la biblioteca de Jolt solo cuando se simula con ella y pasa las llamadas tal cual.
#ifdef _WIN32
#include <windows.h>
typedef HMODULE Lib;
#define SYM(l, n) ((void *)GetProcAddress(l, n))
#define DROP(l) FreeLibrary(l)
#else
#include <dlfcn.h>
typedef void *Lib;
#define SYM(l, n) dlsym(l, n)
#define DROP(l) dlclose(l)
#endif
#include <stdint.h>
#include <string.h>

#define JOLT_VERSION "5.7.0"
#define H(h) ((void *)(uintptr_t)(h))

static Lib lib;
static int vivos;
static const char *(*p_version)(void);
static void *(*p_abrir)(uint32_t, const double *, double);
static void (*p_cerrar)(void *);
static int32_t (*p_cuerpo)(void *, const uint32_t *, uint32_t, const double *, const double *, double, const double *, double, double);
static int32_t (*p_hueca)(void *, const double *, uint32_t, const uint32_t *, uint32_t, double, double);
static int32_t (*p_blando)(void *, const double *, uint32_t, const uint8_t *, const uint32_t *, uint32_t, const uint32_t *, uint32_t, const uint32_t *, uint32_t, const uint32_t *, uint32_t, double, double, double, double, double, double, uint32_t);
static int32_t (*p_tela)(void *, const double *, uint32_t, const uint32_t *, uint32_t, const uint8_t *, double, double, double, double, double, double, uint32_t, uint32_t, double);
static int32_t (*p_puntos)(void *, int32_t, double *, uint32_t);
static void (*p_viento)(void *, int32_t, const double *, uint32_t, double);
static int32_t (*p_roces)(void *, int32_t, double *, uint32_t);
static int32_t (*p_cruces)(void *, int32_t);
static int32_t (*p_chocar)(void *, int32_t, double, double, double);
static int32_t (*p_nudos)(void *, int32_t, double *, uint32_t);
static double (*p_hondo)(void *, int32_t, int32_t *);
static int32_t (*p_paso)(void *);
static int32_t (*p_estado)(void *, int32_t, double *);
static void (*p_poner)(void *, int32_t, const double *);
static void (*p_prestar)(void *, int32_t);
static int32_t (*p_miga)(void *, const double *, uint32_t, const double *, double, double, double, double, uint32_t);
static void (*p_quitar)(void *, int32_t);
static void (*p_empujar)(void *, int32_t, const double *);
static void (*p_dt)(void *, double);
static void (*p_guardar)(void *);
static int32_t (*p_volver)(void *);
static int32_t (*p_toques)(void *, double *, uint32_t);

static int di(uint8_t *out, size_t n, const char *s) {
    size_t k = strlen(s);
    if (k > n) k = n;
    memcpy(out, s, k);
    return (int)k;
}

// 0 si abrió; si no, largo del mensaje escrito en err.
int32_t bf_jolt(const uint8_t *path, size_t n, uint8_t *err, size_t errn) {
    if (lib) return 0;
#ifdef _WIN32
    wchar_t w[1024], full[1024];
    int k = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path, (int)n, w, 1023);
    if (k <= 0) return di(err, errn, "ruta no válida");
    w[k] = 0;
    // Ruta completa y sin buscar en otras carpetas, para no abrir una biblioteca ajena.
    DWORD f = GetFullPathNameW(w, 1024, full, NULL);
    if (!f || f >= 1024) return di(err, errn, "ruta no válida");
    lib = LoadLibraryExW(full, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
#else
    char w[4096];
    if (n >= sizeof w || !memchr(path, '/', n)) return di(err, errn, "ruta no válida");
    memcpy(w, path, n);
    w[n] = 0;
    lib = dlopen(w, RTLD_NOW | RTLD_LOCAL);
#endif
    if (!lib) return di(err, errn, "no se encontró la biblioteca de Jolt");
#define GET(v, name) if (!(*(void **)&v = SYM(lib, name))) { DROP(lib); lib = NULL; return di(err, errn, "falta " name); }
    GET(p_version, "jf_version") GET(p_abrir, "jf_abrir") GET(p_cerrar, "jf_cerrar") GET(p_cuerpo, "jf_cuerpo")
    GET(p_hueca, "jf_hueca") GET(p_tela, "jf_tela") GET(p_blando, "jf_blando") GET(p_puntos, "jf_puntos") GET(p_viento, "jf_viento") GET(p_hondo, "jf_hondo") GET(p_cruces, "jf_cruces") GET(p_roces, "jf_roces")
    GET(p_paso, "jf_paso") GET(p_estado, "jf_estado") GET(p_poner, "jf_poner") GET(p_toques, "jf_toques")
    GET(p_prestar, "jf_prestar") GET(p_miga, "jf_miga") GET(p_quitar, "jf_quitar") GET(p_empujar, "jf_empujar") GET(p_dt, "jf_dt") GET(p_guardar, "jf_guardar") GET(p_volver, "jf_volver")
#undef GET
    // Una biblioteca de antes sirve para todo lo demás.
    *(void **)&p_chocar = SYM(lib, "jf_chocar");
    *(void **)&p_nudos = SYM(lib, "jf_nudos");
    if (strcmp(p_version(), JOLT_VERSION)) { DROP(lib); lib = NULL; return di(err, errn, "se esperaba Jolt " JOLT_VERSION); }
    return 0;
}
int32_t bf_jolt_soltar(void) {
    if (vivos) return 0;
    if (lib) DROP(lib);
    lib = NULL;
    return 1;
}

uint64_t bf_j_abrir(uint32_t cuerpos, const double *g, size_t gn, double dt) {
    if (!lib || gn < 3) return 0;
    void *h = p_abrir(cuerpos, g, dt);
    if (h) vivos++;
    return (uint64_t)(uintptr_t)h;
}
void bf_j_cerrar(uint64_t h) { p_cerrar(H(h)); vivos--; }
int32_t bf_j_cuerpo(uint64_t h, const uint32_t *cuantos, size_t partes, const double *puntos, size_t n, const double *e, size_t en, double kg, const double *ejes, size_t jn, double roce, double rebote) {
    size_t suma = 0;
    for (size_t i = 0; i < partes; i++) suma += cuantos[i];
    if (en < 13 || jn < 6 || suma * 3 != n) return -1;
    return p_cuerpo(H(h), cuantos, (uint32_t)partes, puntos, e, kg, ejes, roce, rebote);
}
int32_t bf_j_hueca(uint64_t h, const double *puntos, size_t n, const uint32_t *caras, size_t cn, double roce, double rebote) {
    for (size_t i = 0; i < cn; i++) if (caras[i] >= n / 3) return -1;
    return p_hueca(H(h), puntos, (uint32_t)(n / 3), caras, (uint32_t)(cn / 3), roce, rebote);
}
static int caben(const uint32_t *x, size_t n, size_t tope) { for (size_t i = 0; i < n; i++) if (x[i] >= tope) return 0; return 1; }
int32_t bf_j_blando(uint64_t h, const double *puntos, size_t n, const uint8_t *sujeto, size_t sn, const uint32_t *caras, size_t cn, const uint32_t *orillas, size_t on, const uint32_t *dobleces, size_t dn, const uint32_t *cuartos, size_t qn, double kg, double cede, double dobla, double roce, double freno, double radio, uint32_t vueltas) {
    if (sn != n / 3 || !n || !(kg > 0) || !caben(caras, cn, sn) || !caben(orillas, on, sn) || !caben(dobleces, dn, sn) || !caben(cuartos, qn, sn)) return -1;
    return p_blando(H(h), puntos, (uint32_t)sn, sujeto, caras, (uint32_t)(cn / 3), orillas, (uint32_t)(on / 2), dobleces, (uint32_t)(dn / 2), cuartos, (uint32_t)(qn / 4), kg, cede, dobla, roce, freno, radio, vueltas);
}
int32_t bf_j_tela(uint64_t h, const double *puntos, size_t n, const uint32_t *caras, size_t cn, const uint8_t *sujeto, size_t sn, double kg, double cede, double dobla, double roce, double freno, double grueso, uint32_t vueltas, uint32_t propia, double calma) {
    if (sn != n / 3 || !n || !(kg > 0)) return -1;
    for (size_t i = 0; i < cn; i++) if (caras[i] >= n / 3) return -1;
    return p_tela(H(h), puntos, (uint32_t)(n / 3), caras, (uint32_t)(cn / 3), sujeto, kg, cede, dobla, roce, freno, grueso, vueltas, propia, calma);
}
int32_t bf_j_puntos(uint64_t h, int32_t i, double *out, size_t n) { return p_puntos(H(h), i, out, (uint32_t)(n / 3)); }
void bf_j_viento(uint64_t h, int32_t i, const double *v, size_t n, double aire) { if (n >= 6) p_viento(H(h), i, v, (uint32_t)n, aire); }
int32_t bf_j_roces(uint64_t h, int32_t i, double *out, size_t n) { return p_roces(H(h), i, out, (uint32_t)(n / 11)); }
int32_t bf_j_cruces(uint64_t h, int32_t i) { return p_cruces(H(h), i); }
// -1 si la biblioteca es de antes de que los cables chocaran.
int32_t bf_j_chocar(uint64_t h, int32_t i, double radio, double roce, double curva) { return p_chocar && p_nudos ? p_chocar(H(h), i, radio, roce, curva) : -1; }
int32_t bf_j_nudos(uint64_t h, int32_t i, double *out, size_t n) { return p_nudos ? p_nudos(H(h), i, out, (uint32_t)(n / 5)) : 0; }
double bf_j_hondo(uint64_t h, int32_t i, int32_t *cual) { *cual = -1; return p_hondo(H(h), i, cual); }
int32_t bf_j_paso(uint64_t h) { return p_paso(H(h)); }
int32_t bf_j_estado(uint64_t h, int32_t i, double *e, size_t n) { return n < 13 ? 0 : p_estado(H(h), i, e); }
void bf_j_poner(uint64_t h, int32_t i, const double *e, size_t n) { if (n >= 13) p_poner(H(h), i, e); }
void bf_j_prestar(uint64_t h, int32_t i) { p_prestar(H(h), i); }
int32_t bf_j_miga(uint64_t h, const double *puntos, size_t n, const double *e, size_t en, double kg, double mide, double roce, double rebote, uint32_t juntos) {
    if (en < 13 || !(kg > 0) || !(mide > 0)) return -1;
    return p_miga(H(h), puntos, (uint32_t)(n / 3), e, kg, mide, roce, rebote, juntos);
}
void bf_j_quitar(uint64_t h, int32_t i) { p_quitar(H(h), i); }
void bf_j_empujar(uint64_t h, int32_t i, const double *v, size_t n) { if (n >= 6) p_empujar(H(h), i, v); }
void bf_j_dt(uint64_t h, double dt) { p_dt(H(h), dt); }
void bf_j_guardar(uint64_t h) { p_guardar(H(h)); }
int32_t bf_j_volver(uint64_t h) { return p_volver(H(h)); }
uint32_t bf_j_toques(uint64_t h, double *out, size_t n) { return (uint32_t)p_toques(H(h), out, (uint32_t)(n / 10)); }

// Las bibliotecas anteriores siguen sirviendo para las demás simulaciones.
int32_t bf_reaccion(double *datos, size_t n) {
    typedef int32_t (*Reaccion)(double *, size_t);
    Reaccion f = lib ? (Reaccion)SYM(lib, "jf_reaccion") : NULL;
    return f ? f(datos,n) : -4;
}
