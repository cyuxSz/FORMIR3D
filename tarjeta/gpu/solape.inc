#define MIB (UINT64_C(1) << 20)
// RAM por píxel: descarga 52, lectura del controlador 52, laboratorio
// 40+16+16+4, temporales 32. Video: suma y lectura, sin duplicar la escena.
// Se reserva espacio para PNG y, al solapar, para los cambios de geometría.
// Etapa 0 antes de reservar, 1 tras la primera descarga, 2 con laboratorio.
uint32_t ft_plazas(uint64_t puntos, uint32_t etapa, uint64_t ram, uint64_t mib) {
    uint64_t faltan = etapa == 0 ? 212 : etapa == 1 ? 108 : 32;
    if (ram < 288 * MIB || puntos > (ram - 288 * MIB) / faltan) return 3;
    if (mib > 1024) mib = 1024;
    if (mib < 32 || puntos > (mib - 32) * MIB / 212 || puntos > 512 * MIB / 104)
        return 1;
    return ram >= (1280 + 128 + 32) * MIB + puntos * faltan ? 2 : 1;
}

// El productor abre y cierra la serie fuera de los ámbitos con tareas.
// La parada y las marcas de trabajo se consultan desde ambos hilos.
#if HAY_TARJETA || defined(_WIN32)
// Impar durante el revelado. Dos cambios también cuentan si el trabajo
// del procesador empieza y termina dentro de un único envío.
static atomic_uint marca;
void ft_marca(void) { atomic_fetch_add(&marca, 1); }
#ifdef _WIN32
static uint64_t disponible(void) {
    MEMORYSTATUSEX m = {.dwLength = sizeof m};
    if (!GlobalMemoryStatusEx(&m)) return 0;
    return m.ullAvailPhys < m.ullAvailPageFile ? m.ullAvailPhys : m.ullAvailPageFile;
}
static bool cabe_local(uint64_t reserva) {
    DXGI_QUERY_VIDEO_MEMORY_INFO v;
    if (!G.adaptador || FAILED(IDXGIAdapter3_QueryVideoMemoryInfo(G.adaptador, 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &v))) return true;
    return v.CurrentUsage <= v.Budget && reserva <= v.Budget - v.CurrentUsage;
}
#else
#include <signal.h>
#include <sys/sysinfo.h>
static struct sigaction anterior;
static void cancelar_serie(int signo) { (void)signo; detener(1); }
static uint64_t disponible(void) {
    // MemAvailable incluye la caché recuperable de archivos.
    FILE *f = fopen("/proc/meminfo", "r");
    if (f) {
        char linea[128];
        unsigned long long kib;
        while (fgets(linea, sizeof linea, f)) {
            if (sscanf(linea, "MemAvailable: %llu kB", &kib) == 1) {
                fclose(f);
                return kib * 1024;
            }
        }
        fclose(f);
    }
    struct sysinfo m;
    if (sysinfo(&m)) return 0;
    return ((uint64_t)m.freeram + m.bufferram) * m.mem_unit;
}
static bool cabe_local(uint64_t reserva) { (void)reserva; return true; }
#endif

uint32_t ft_vuelo(uint64_t puntos, uint32_t etapa) {
    const char *modo = getenv("FORMIR_SOLAPE");
    if (modo && !strcmp(modo, "0")) return 0;
    const char *limite = getenv("FORMIR_SOLAPE_RAM_MIB");
    return ft_plazas(puntos, etapa, disponible(), limite ? strtoull(limite, NULL, 10) : 1024);
}
uint32_t ft_iniciar_serie(uint64_t puntos) {
    atomic_store(&parada, 0);
    atomic_store(&marca, 0);
    (void)ft_tibia();
    if (ft_vuelo(puntos, 0) == 3) return 2;
#ifdef _WIN32
    if (!SetConsoleCtrlHandler(interrumpir, TRUE)) return 3;
#else
    struct sigaction accion = {.sa_handler = cancelar_serie};
    sigemptyset(&accion.sa_mask);
    if (sigaction(SIGINT, &accion, &anterior)) return 3;
#endif
    en_vuelo = true;
    return 0;
}
void ft_luz_cerrar(void);
void ft_fin_serie(void) {
    if (atomic_load(&parada)) ft_luz_cerrar();
    en_vuelo = false;
#ifdef _WIN32
    SetConsoleCtrlHandler(interrumpir, FALSE);
#else
    sigaction(SIGINT, &anterior, NULL);
#endif
}
uint32_t ft_parada(uint32_t causa) {
    if (causa) detener(causa);
    return atomic_load(&parada);
}
static bool seguir(void) {
    if (disponible() < 256 * MIB || !cabe_local(32 * MIB)) detener(2);
    return !atomic_load(&parada);
}
#else
uint32_t ft_vuelo(uint64_t puntos, uint32_t etapa) { (void)puntos; (void)etapa; return 0; }
uint32_t ft_iniciar_serie(uint64_t puntos) { (void)puntos; return 3; }
void ft_fin_serie(void) {}
void ft_marca(void) {}
uint32_t ft_parada(uint32_t causa) { return causa; }
#endif

// El escritor comparte la reserva del solape incluso cuando FORMIR_SOLAPE=0.
// Descontar sus imágenes y el PNG antes de calcular si caben dos cuadros.
uint32_t ft_guardado(uint64_t puntos, uint64_t bytes) {
    const char *limite = getenv("FORMIR_SOLAPE_RAM_MIB");
    uint64_t mib = limite ? strtoull(limite, NULL, 10) : 1024;
    if (mib > 1024) mib = 1024;
    uint64_t usados = (bytes + MIB - 1) / MIB;
    if (usados >= mib) return 0;
#if HAY_TARJETA || defined(_WIN32)
    uint64_t ram = disponible();
#else
    uint64_t ram = UINT64_MAX;
#endif
    return ram > bytes && ft_plazas(puntos, 0, ram - bytes, mib - usados) == 2;
}
