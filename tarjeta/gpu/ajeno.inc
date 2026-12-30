// Open Image Denoise 2.5.1 (Intel, Apache-2.0) como módulo aparte: se abre mientras el programa corre y, sin él, limpia el nuestro.
// Usa la tarjeta si puede y, si no, el procesador. Aquí solo van las funciones de su interfaz en C que hacen falta.
#ifdef _WIN32
#include <windows.h>
#define ABRIR_AJENO(f) ((void *)GetProcAddress((HMODULE)A.lib, f))
#else
#include <dlfcn.h>
#define ABRIR_AJENO(f) dlsym(A.lib, f)
#endif
#define AJENAS(X) \
    X(void *, oidnNewDevice, (int)) X(void, oidnCommitDevice, (void *)) X(void, oidnReleaseDevice, (void *)) \
    X(void, oidnSetDeviceBool, (void *, const char *, bool)) X(int, oidnGetDeviceInt, (void *, const char *)) \
    X(int, oidnGetDeviceError, (void *, const char **)) X(void *, oidnNewBuffer, (void *, size_t)) X(void, oidnReleaseBuffer, (void *)) \
    X(void, oidnWriteBuffer, (void *, size_t, size_t, const void *)) X(void, oidnReadBuffer, (void *, size_t, size_t, void *)) \
    X(void *, oidnNewFilter, (void *, const char *)) X(void, oidnReleaseFilter, (void *)) \
    X(void, oidnSetFilterImage, (void *, const char *, void *, int, size_t, size_t, size_t, size_t, size_t)) \
    X(void, oidnSetFilterBool, (void *, const char *, bool)) X(void, oidnSetFilterInt, (void *, const char *, int)) \
    X(void, oidnCommitFilter, (void *)) X(void, oidnExecuteFilter, (void *))
static struct {
    char ruta[2048], por[300];
    void *lib, *disp, *caja, *filtro[3];
    uint32_t w, h;
    uint64_t hasta;
#define X(r, f, a) r (*f) a;
    AJENAS(X)
#undef X
} A;
enum { AJENO_CAMPOS = 13, AJENO_FILAS = 32, AJENO_FLOAT3 = 3, AJENO_MIB = 640 };

static void soltar_ajeno(void) {
    if (!A.lib) return;
    for (int i = 0; i < 3; i++) if (A.filtro[i]) A.oidnReleaseFilter(A.filtro[i]);
    if (A.caja) A.oidnReleaseBuffer(A.caja);
    memset(A.filtro, 0, sizeof A.filtro);
    A.caja = NULL;
    A.w = A.h = 0;
}
// La carpeta del módulo; vacía lo apaga y suelta su memoria. La biblioteca queda abierta: descargarla a media vida no es seguro.
void ft_ajeno_usar(const uint8_t *ruta, size_t n, uint64_t hasta) {
    soltar_ajeno();
    if (A.disp) A.oidnReleaseDevice(A.disp);
    A.disp = NULL;
    A.ruta[0] = A.por[0] = 0;
    if (!n || n >= sizeof A.ruta - 40 || memchr(ruta, 0, n)) return;
    memcpy(A.ruta, ruta, n);
    A.hasta = hasta;
    A.ruta[n] = 0;
}
uint32_t ft_ajeno_listo(uint64_t muestras) { return A.ruta[0] != 0 && muestras <= A.hasta; }
// Con quién limpió o por qué no pudo.
uint64_t ft_ajeno_nota(uint8_t *out, size_t n) {
    static const char *const quien[] = {"su mejor opción", "procesador", "tarjeta (SYCL)", "tarjeta (CUDA)", "tarjeta (HIP)", "tarjeta (Metal)"};
    int t = A.disp ? A.oidnGetDeviceInt(A.disp, "type") : 0;
    const char *s = A.por[0] ? A.por : quien[t > 0 && t < 6 ? t : 0];
    size_t van = strlen(s);
    if (van > n) van = n;
    memcpy(out, s, van);
    return van;
}
// Si falla una vez ya no se intenta más: así un video no mezcla cuadros de los dos limpiadores a cada rato.
static uint32_t fallo_ajeno(const char *por) {
    char razon[sizeof A.por];
    snprintf(razon, sizeof razon, "%s", por ? por : "sin motivo");
    ft_ajeno_usar(NULL, 0, 0);
    memcpy(A.por, razon, sizeof razon);
    return 0;
}
static bool mal_ajeno(const char **por) { *por = NULL; return A.oidnGetDeviceError(A.disp, por) != 0; }

static bool abrir_ajeno(const char **por) {
    if (A.disp) return true;
    if (!A.lib) {
        char ruta[sizeof A.ruta + 40];
#ifdef _WIN32
        // Sus otras DLL están junto a ella y no en la carpeta del programa.
        wchar_t larga[sizeof ruta];
        snprintf(ruta, sizeof ruta, "%s\\OpenImageDenoise.dll", A.ruta);
        for (char *c = ruta; *c; c++) if (*c == '/') *c = '\\';
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ruta, -1, larga, sizeof ruta))
            A.lib = (void *)LoadLibraryExW(larga, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
#else
        // La publicación no dice dónde están sus otras bibliotecas: abiertas antes, el sistema las encuentra por su nombre.
        static const char *const nombres[] = {"libtbb.so.12", "libOpenImageDenoise_core.so.2.5.1", "libOpenImageDenoise.so.2"};
        for (int i = 0; i < 3; i++) {
            snprintf(ruta, sizeof ruta, "%s/%s", A.ruta, nombres[i]);
            A.lib = dlopen(ruta, RTLD_NOW | RTLD_LOCAL);
        }
#endif
        if (!A.lib) { *por = "no se pudo abrir la biblioteca del módulo"; return false; }
        bool todas = true;
#define X(r, f, a) { void *p = ABRIR_AJENO(#f); memcpy(&A.f, &p, sizeof p); todas = todas && p; }
        AJENAS(X)
#undef X
        if (!todas) {
#ifdef _WIN32
            FreeLibrary((HMODULE)A.lib);
#else
            dlclose(A.lib);
#endif
            A.lib = NULL;
            *por = "la biblioteca del módulo no es la 2.5.1";
            return false;
        }
    }
    A.disp = A.oidnNewDevice(0);
    if (!A.disp) { *por = "no hay con qué correrlo"; return false; }
    A.oidnSetDeviceBool(A.disp, "setAffinity", false);
    A.oidnCommitDevice(A.disp);
    return !mal_ajeno(por);
}
// Tres filtros sobre una sola caja con cuatro imágenes seguidas: luz, color, dirección y la salida. Los dos primeros limpian las guías en su lugar.
static bool armar_ajeno(uint32_t w, uint32_t h, const char **por) {
    if (A.w == w && A.h == h) return true;
    soltar_ajeno();
    size_t una = (size_t)w * h * 12;
    if (!(A.caja = A.oidnNewBuffer(A.disp, 4 * una))) { if (!mal_ajeno(por)) *por = "falta memoria"; return false; }
    static const char *const guias[] = {"albedo", "normal"};
    for (int i = 0; i < 3; i++) {
        void *f = A.filtro[i] = A.oidnNewFilter(A.disp, "RT");
        if (!f) { mal_ajeno(por); return false; }
        for (int g = 0; g < 2; g++)
            if (i == g || i == 2) A.oidnSetFilterImage(f, guias[g], A.caja, AJENO_FLOAT3, w, h, (1 + g) * una, 0, 0);
        if (i == 2) {
            A.oidnSetFilterImage(f, "color", A.caja, AJENO_FLOAT3, w, h, 0, 0, 0);
            A.oidnSetFilterBool(f, "hdr", true);
            A.oidnSetFilterBool(f, "cleanAux", true);
        }
        A.oidnSetFilterImage(f, "output", A.caja, AJENO_FLOAT3, w, h, (i == 2 ? 3 : 1 + i) * una, 0, 0);
        A.oidnSetFilterInt(f, "maxMemoryMB", AJENO_MIB);
        A.oidnCommitFilter(f);
    }
    if (mal_ajeno(por)) return false;
    A.w = w; A.h = h;
    return true;
}
// `suma` es la de siempre, 13 campos por punto. `out` recibe RGB. 0 si no se pudo; el motivo queda en ft_ajeno_nota.
uint32_t ft_ajeno_limpiar(const float *suma, size_t n, uint32_t w, uint32_t h, float muestras, float fuerza, float *out, size_t m) {
    const char *por = NULL;
    size_t puntos = (size_t)w * h, una = puntos * 12;
    if (!A.ruta[0]) return 0;
    if (!w || !h || w > 16384 || h > 16384 || n != puntos * AJENO_CAMPOS || m != puntos * 3 || !(muestras > 0) || !(fuerza > 0)) return fallo_ajeno("medidas de la imagen");
    if (!abrir_ajeno(&por) || !armar_ajeno(w, h, &por)) return fallo_ajeno(por);
    // Se sube por renglones para no armar otra copia entera en la memoria.
    float *paso = malloc((size_t)w * AJENO_FILAS * 12);
    if (!paso) return fallo_ajeno("falta memoria");
    for (uint32_t y = 0; y < h; y += AJENO_FILAS) {
        size_t filas = h - y < AJENO_FILAS ? h - y : AJENO_FILAS, van = filas * w, desde = (size_t)y * w;
        for (int k = 0; k < 3; k++) {
            for (size_t i = 0; i < van; i++) for (int c = 0; c < 3; c++) {
                float v = suma[(desde + i) * AJENO_CAMPOS + 3 * k + c] / muestras;
                paso[3 * i + c] = k == 1 ? (v > 1 ? 1 : v > 0 ? v : 0) : v;
            }
            A.oidnWriteBuffer(A.caja, k * una + desde * 12, van * 12, paso);
        }
    }
    for (int i = 0; i < 3; i++) A.oidnExecuteFilter(A.filtro[i]);
    bool bien = !mal_ajeno(&por);
    float f = fuerza < 1 ? fuerza : 1;
    for (uint32_t y = 0; bien && y < h; y += AJENO_FILAS) {
        size_t filas = h - y < AJENO_FILAS ? h - y : AJENO_FILAS, van = filas * w, desde = (size_t)y * w;
        A.oidnReadBuffer(A.caja, 3 * una + desde * 12, van * 12, paso);
        if (mal_ajeno(&por)) { bien = false; break; }
        for (size_t i = 0; i < van; i++) for (int c = 0; c < 3; c++) {
            float crudo = suma[(desde + i) * AJENO_CAMPOS + c] / muestras, v = crudo + (paso[3 * i + c] - crudo) * f;
            // Resta de un número consigo mismo: solo da 0 si es finito.
            if (v - v != 0) { bien = false; por = "luz no finita"; }
            out[3 * (desde + i) + c] = v;
        }
    }
    free(paso);
    return bien ? 1 : fallo_ajeno(por);
}
