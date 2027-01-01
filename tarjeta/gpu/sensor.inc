static void dormir_us(uint64_t us) {
#ifdef _WIN32
    Sleep((DWORD)((us + 999) / 1000));
#else
    struct timespec t = {(time_t)(us / 1000000), (long)(us % 1000000) * 1000}; nanosleep(&t, NULL);
#endif
}

// Los grados de la tarjeta, o 0 si no se pueden leer. Solo mira: no cambia nada del equipo.
static int grados(void) {
    static int (*lee)(void *, int, unsigned *); static void *cual; static bool busque;
    if (!busque) {
        busque = true;
#ifdef _WIN32
        HMODULE m = LoadLibraryExA("nvml.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
#define NVML(nombre) ((void *)GetProcAddress(m, nombre))
#else
        void *m = dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL);
#define NVML(nombre) dlsym(m, nombre)
#endif
        int (*inicia)(void) = m ? (int (*)(void))NVML("nvmlInit_v2") : NULL;
        int (*toma)(unsigned, void **) = m ? (int (*)(unsigned, void **))NVML("nvmlDeviceGetHandleByIndex_v2") : NULL;
        if (inicia && toma && !inicia() && !toma(0, &cual)) lee = (int (*)(void *, int, unsigned *))NVML("nvmlDeviceGetTemperature");
#undef NVML
    }
    unsigned g = 0;
    return lee && !lee(cual, 0, &g) ? (int)g : 0;
}
