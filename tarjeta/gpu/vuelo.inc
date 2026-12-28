// El productor abre y cierra la serie fuera de los ámbitos con tareas.
// Los otros hilos solo consultan la parada o publican el primer error.
#if HAY_TARJETA || defined(_WIN32)
#include <stdatomic.h>
#define MIB (UINT64_C(1) << 20)
static atomic_uint parada;
static void detener(unsigned causa) {
    unsigned libre = 0;
    atomic_compare_exchange_strong(&parada, &libre, causa);
}
#ifdef _WIN32
static BOOL WINAPI cancelar_serie(DWORD tipo) {
    if (tipo != CTRL_C_EVENT && tipo != CTRL_BREAK_EVENT) return FALSE;
    detener(1);
    return TRUE;
}
static uint64_t disponible(void) {
    MEMORYSTATUSEX m = {.dwLength = sizeof m};
    if (!GlobalMemoryStatusEx(&m)) return 0;
    return m.ullAvailPhys < m.ullAvailPageFile ? m.ullAvailPhys : m.ullAvailPageFile;
}
static bool cabe_video(uint64_t reserva) {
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
    struct sysinfo m;
    if (sysinfo(&m)) return 0;
    return ((uint64_t)m.freeram + m.bufferram) * m.mem_unit;
}
static bool cabe_video(uint64_t reserva) { (void)reserva; return true; }
#endif

// Límites para la imagen, independientes de las listas y las estructuras de escena.
// Una suma de 52 B/píxel en la tarjeta y una sola lectura del mismo tamaño.
uint32_t ft_vuelo(uint64_t puntos) {
    const char *modo = getenv("FORMIR_SOLAPE");
    if (!modo || strcmp(modo, "1")) return 0;
    const char *limite = getenv("FORMIR_SOLAPE_RAM_MIB");
    uint64_t mib = limite ? strtoull(limite, NULL, 10) : 1024;
    if (mib > 1024) mib = 1024;
    uint64_t ram = disponible(), margen = 256 * MIB;
    if (mib < 32 || puntos > (mib - 32) * MIB / 288 || puntos > 512 * MIB / 104 ||
        ram < margen + 32 * MIB + puntos * 288) return 1;
    return 2;
}
uint32_t ft_iniciar_serie(uint64_t puntos) {
    atomic_store(&parada, 0);
    if (disponible() < 288 * MIB + puntos * 236) return 2;
#ifdef _WIN32
    if (!SetConsoleCtrlHandler(cancelar_serie, TRUE)) return 3;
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
    SetConsoleCtrlHandler(cancelar_serie, FALSE);
#else
    sigaction(SIGINT, &anterior, NULL);
#endif
}
uint32_t ft_parada(uint32_t causa) {
    if (causa) detener(causa);
    return atomic_load(&parada);
}
static bool seguir(void) {
    if (disponible() < 256 * MIB || !cabe_video(32 * MIB)) detener(2);
    return !atomic_load(&parada);
}
#else
uint32_t ft_vuelo(uint64_t puntos) { (void)puntos; return 0; }
uint32_t ft_iniciar_serie(uint64_t puntos) { (void)puntos; return 3; }
void ft_fin_serie(void) {}
uint32_t ft_parada(uint32_t causa) { return causa; }
#endif
