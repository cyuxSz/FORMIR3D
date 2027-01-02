// La memoria que el equipo puede dar sin empezar a usar el disco, en bytes. 0 si no se sabe.
#include <stdint.h>
#ifdef _WIN32
#include <windows.h>
uint64_t fmm_libre(void) {
    MEMORYSTATUSEX m = {.dwLength = sizeof m};
    if (!GlobalMemoryStatusEx(&m)) return 0;
    return m.ullAvailPhys < m.ullAvailPageFile ? m.ullAvailPhys : m.ullAvailPageFile;
}
#else
#include <stdio.h>
uint64_t fmm_libre(void) {
    FILE *f = fopen("/proc/meminfo", "r");
    char r[128];
    unsigned long long kb = 0;
    if (!f) return 0;
    while (fgets(r, sizeof r, f)) if (sscanf(r, "MemAvailable: %llu kB", &kb) == 1) break;
    fclose(f);
    return (uint64_t)kb * 1024;
}
#endif
