#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <psapi.h>

// La ventana de medición vive en el mismo hilo que Present.
extern void ui_medir_presentacion(void (*lector)(HRESULT, UINT, bool));
static LARGE_INTEGER inicio, frecuencia;
static uint64_t marca;
static bool software;
static UINT intervalo;

static void presentado(HRESULT resultado, UINT vertical, bool warp) {
    LARGE_INTEGER ahora;
    QueryPerformanceCounter(&ahora);
    software = software || warp;
    intervalo = vertical;
    if (resultado != S_OK || marca) {
        marca = UINT64_MAX;
        return;
    }
    uint64_t ticks = ahora.QuadPart - inicio.QuadPart;
    uint64_t hz = frecuencia.QuadPart;
    marca = ticks / hz * 1000000000ull + ticks % hz * 1000000000ull / hz;
}

void fg_medir(uint32_t activo) {
    marca = 0;
    software = false;
    intervalo = 0;
    QueryPerformanceFrequency(&frecuencia);
    QueryPerformanceCounter(&inicio);
    ui_medir_presentacion(activo ? presentado : NULL);
}

uint64_t fg_marca(void) {
    uint64_t t = marca;
    marca = 0;
    return t == UINT64_MAX ? 1 : t;
}

uint64_t fg_ram(void) {
    PROCESS_MEMORY_COUNTERS m;
    return GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m) ? m.PeakWorkingSetSize : 0;
}

uint64_t fg_ram_ahora(void) {
    PROCESS_MEMORY_COUNTERS m;
    return GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m) ? m.WorkingSetSize : 0;
}

// Es un contador de baja resolución. Se resta por tramo, nunca por cuadro.
uint64_t fg_hilo(void) {
    FILETIME a, b, k, u;
    if (!GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u)) return 0;
    return (((uint64_t)k.dwHighDateTime + u.dwHighDateTime) << 32) + k.dwLowDateTime + u.dwLowDateTime;
}

// Identifica el adaptador de la cola real, también en equipos con dos tarjetas.
uint64_t fg_equipo(uint64_t cola, uint64_t ventana, uint32_t *datos, size_t n, uint8_t *nombre, size_t cap) {
    if (!cola || !ventana || n < 3 || cap < 512) return 0;
    datos[0] = software;
    datos[1] = intervalo;
    MONITORINFOEXW m = { .cbSize = sizeof m };
    DEVMODEW modo = { .dmSize = sizeof modo };
    HMONITOR monitor = MonitorFromWindow((HWND)(uintptr_t)ventana, MONITOR_DEFAULTTONEAREST);
    if (GetMonitorInfoW(monitor, (MONITORINFO *)&m) && EnumDisplaySettingsW(m.szDevice, ENUM_CURRENT_SETTINGS, &modo)
        && modo.dmDisplayFrequency > 1) datos[2] = modo.dmDisplayFrequency;

    ID3D12CommandQueue *q = (ID3D12CommandQueue *)(uintptr_t)cola;
    ID3D12Device *d = NULL;
    if (FAILED(ID3D12CommandQueue_GetDevice(q, &IID_ID3D12Device, (void **)&d))) return 0;
    LUID id;
    (void)d->lpVtbl->GetAdapterLuid(d, &id);
    ID3D12Device_Release(d);
    IDXGIFactory4 *f = NULL;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&f))) return 0;
    IDXGIAdapter1 *a = NULL;
    HRESULT hr = IDXGIFactory4_EnumAdapterByLuid(f, id, &IID_IDXGIAdapter1, (void **)&a);
    IDXGIFactory4_Release(f);
    if (FAILED(hr)) return 0;
    DXGI_ADAPTER_DESC1 desc;
    hr = IDXGIAdapter1_GetDesc1(a, &desc);
    IDXGIAdapter1_Release(a);
    if (FAILED(hr)) return 0;
    if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) datos[0] = 1;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, (char *)nombre, (int)cap, NULL, NULL);
    return bytes > 0 ? (uint64_t)(bytes - 1) : 0;
}
#else
void fg_medir(uint32_t activo) { (void)activo; }
uint64_t fg_marca(void) { return 0; }
uint64_t fg_ram(void) { return 0; }
uint64_t fg_ram_ahora(void) {
    unsigned long total = 0, viva = 0;
    FILE *f = fopen("/proc/self/statm", "r");
    if (!f) return 0;
    int n = fscanf(f, "%lu %lu", &total, &viva);
    fclose(f);
    return n == 2 ? (uint64_t)viva * 4096 : 0;
}
uint64_t fg_hilo(void) { return 0; }
uint64_t fg_equipo(uint64_t cola, uint64_t ventana, uint32_t *datos, size_t n, uint8_t *nombre, size_t cap) {
    (void)cola; (void)ventana; (void)datos; (void)n; (void)nombre; (void)cap;
    return 0;
}
#endif
