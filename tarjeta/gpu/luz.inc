// La luz completa: un solo dispositivo para todo el proceso, listas que se vuelven a llenar y un buffer donde se suman las muestras.
#define LISTAS 7
// Lo que mide un elemento de cada lista: ramas, triángulos, normales, pintadas, marcos, lámparas y claros.
static const uint64_t MIDE[LISTAS] = {64, 48, 48, 112, 80, 64, 32};
#define AJUSTES 192u
// Lo que dura un envío, para no congelar la tarjeta.
#define ENVIO_US 80000u
// Grados: desde `TIBIA` descansa entre envíos, cada vez más; en `CALIENTE` espera a bajar a `FRESCA`.
#define TIBIA 70
#define FRESCA 75
#define CALIENTE 79
#define MIRA_US 250000u
// Cuántas veces se subió la escena completa: dice si lo que hay en la tarjeta sigue siendo de quien pregunta.
static uint64_t vuelta;
static void dormir_us(uint64_t us) {
#ifdef _WIN32
    Sleep((DWORD)(us / 1000));
#else
    struct timespec t = {(time_t)(us / 1000000), (long)(us % 1000000) * 1000}; nanosleep(&t, NULL);
#endif
}

// Los grados de la tarjeta, o 0 si no se pueden leer. Solo mira: no cambia nada del equipo.
static int grados(void) {
#ifdef _WIN32
    static int (*lee)(void *, int, unsigned *); static void *cual; static bool busque;
    if (!busque) {
        busque = true;
        HMODULE m = LoadLibraryExA("nvml.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        int (*inicia)(void) = m ? (int (*)(void))(void *)GetProcAddress(m, "nvmlInit_v2") : NULL;
        int (*toma)(unsigned, void **) = m ? (int (*)(unsigned, void **))(void *)GetProcAddress(m, "nvmlDeviceGetHandleByIndex_v2") : NULL;
        if (inicia && toma && !inicia() && !toma(0, &cual)) lee = (int (*)(void *, int, unsigned *))(void *)GetProcAddress(m, "nvmlDeviceGetTemperature");
    }
    unsigned g = 0;
    return lee && !lee(cual, 0, &g) ? (int)g : 0;
#else
    return 0;
#endif
}

static struct {
    bool abierta; Paso paso; Caja lista[LISTAS], suma; uint64_t por_envio;
    bool pide_unidad, directa;
    uint64_t abrir_us, subir_us, trazar_us, bajar_us, envios, descanso_us, mira; int ahora_va, tope;
    bool conservar;
    uint64_t subidos[LISTAS];
} L;
#include "residencia.inc"

void ft_luz_cerrar(void) {
    olvidar_listas();
#ifdef _WIN32
    dxr_soltar();
    memset(&R, 0, sizeof R);
    memset(&P, 0, sizeof P);
#endif
    for (int i = 0; i < LISTAS; i++) g_soltar(&L.lista[i]);
    g_soltar(&L.suma);
    g_soltar_paso(&L.paso);
    g_cerrar();
    memset(&L, 0, sizeof L);
}
uint32_t ft_luz_abrir(void) {
    L.abrir_us = 0;
    if (L.abierta) return 1;
    uint64_t t0 = ahora();
    if (!g_abrir() || !g_paso(&L.paso, "exponer", CODIGO(exponer, RAYOS, MATERIA, CAMINO))) { ft_luz_cerrar(); return 0; }
    const char *guardar = getenv("FORMIR_RESIDENTE");
    L.conservar = guardar && !strcmp(guardar, "1");
    const char *modo = getenv("FORMIR_RAYOS");
    L.pide_unidad = modo && !strcmp(modo, "tarjeta");
    bool a_mano = modo && !strcmp(modo, "mano"); (void)a_mano;
#ifdef _WIN32
#ifdef DXR_INDICE_POR_INSTANCIA
    const char *piezas = getenv("FORMIR_PIEZAS");
    P.habilitada = piezas && !strcmp(piezas, "1");
#endif
    if (!a_mano && !dxr_abrir()) { ft_luz_cerrar(); return 0; }
#endif
    L.abierta = true; L.por_envio = 1u << 16; L.abrir_us = ahora() - t0;
    return 1;
}
// Empieza un cuadro: borra lo que se midió y lo que se sumó.
uint32_t ft_luz_empezar(uint32_t ancho, uint32_t alto) {
    uint64_t bytes = (uint64_t)ancho * alto * 52; // 13 números por punto: `CAMPOS` en trazador.blood
    memset(L.subidos, 0, sizeof L.subidos);
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = L.descanso_us = 0; L.tope = 0;
#ifdef _WIN32
    R.armar_us = P.subidos = 0;
    R.uso_unidad = false;
#endif
    if (bytes != L.suma.bytes) { g_soltar(&L.suma); if (!g_caja(&L.suma, bytes)) return 0; }
    return g_borrar(&L.suma);
}
static uint32_t llenar(uint32_t cual, const void *datos, size_t n) {
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], pide = bytes ? bytes : MIDE[cual];
    if (pide > L.lista[cual].bytes) { espejo[cual].valida = false; g_soltar(&L.lista[cual]); if (!g_caja(&L.lista[cual], pide)) return 0; }
    bool bien = subir_lista(cual, 0, datos, bytes, true);
    L.subir_us += ahora() - t0;
    return bien;
}
// Cambia un pedazo de una lista que ya está arriba.
static uint32_t cambiar(uint32_t cual, uint64_t desde, const void *datos, size_t n) {
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], lugar = desde * MIDE[cual];
    if (lugar + bytes > L.lista[cual].bytes) return 0;
    bool bien = subir_lista(cual, lugar, datos, bytes, false);
    L.subir_us += ahora() - t0;
    return bien;
}
uint32_t ft_luz_cambia_ramas(uint64_t desde, const void *d, size_t n) { return cambiar(0, desde, d, n); }
uint32_t ft_luz_cambia_triangulos(uint64_t desde, const void *d, size_t n) {
    if (!cambiar(1, desde, d, n)) return 0;
#ifdef _WIN32
    if (L.directa) return R.disp != NULL;
    return dxr_recibir(desde, d, n, false);
#else
    return 1;
#endif
}
uint32_t ft_luz_cambia_normales(uint64_t desde, const void *d, size_t n) { return cambiar(2, desde, d, n); }
uint32_t ft_luz_locales(const void *d, size_t n) {
#ifdef _WIN32
    if (P.habilitada && R.disp) {
        vuelta++;
        L.directa = true;
        return piezas_locales(d, n);
    }
#else
    (void)d; (void)n;
#endif
    return 0;
}
uint32_t ft_luz_ramas(const void *d, size_t n) {
    vuelta++;
#ifdef _WIN32
    if (L.directa && R.disp) {
        piezas_soltar();
        g_soltar(&R.mundo);
        R.n = 0;
    }
#endif
    L.directa = false;
    return llenar(0, d, n);
}
uint32_t ft_luz_triangulos(const void *d, size_t n) {
    if (!llenar(1, d, n)) return 0;
#ifdef _WIN32
    if (L.directa) return R.disp && R.n == n;
    return dxr_recibir(0, d, n, true);
#else
    return 1;
#endif
}
uint32_t ft_luz_normales(const void *d, size_t n) { return llenar(2, d, n); }
uint32_t ft_luz_pintadas(const void *d, size_t n) { return llenar(3, d, n); }
uint32_t ft_luz_marcos(const void *d, size_t n) {
#ifdef _WIN32
    if (L.directa && (!R.disp || !piezas_marcos(d, n))) return 0;
#endif
    return llenar(4, d, n);
}
uint32_t ft_luz_lamparas(const void *d, size_t n) { return llenar(5, d, n); }
uint32_t ft_luz_claros(const void *d, size_t n) { return llenar(6, d, n); }

static void mirar_grados(void) {
    uint64_t t = ahora();
    if (L.mira && t - L.mira < MIRA_US) return;
    L.mira = t; L.ahora_va = grados();
    if (L.ahora_va > L.tope) L.tope = L.ahora_va;
}
// Descansa según lo caliente que esté la tarjeta. El trabajo es el mismo: solo se reparte en más tiempo.
static void enfriar(uint64_t us) {
    uint64_t t0 = ahora();
    mirar_grados();
    if (L.ahora_va >= CALIENTE) {
        while (L.ahora_va > FRESCA && ahora() - t0 < 30000000u) { dormir_us(100000); mirar_grados(); }
    } else if (L.ahora_va > TIBIA) dormir_us(us * (uint64_t)(L.ahora_va - TIBIA) / 10);
    L.descanso_us += ahora() - t0;
}

// Suma las muestras que piden los ajustes. Las reparte en envíos cortos: varias muestras de toda la imagen, o una por franjas.
uint32_t ft_luz_trazar(const void *ajustes, size_t n) {
    if (n != 1 || !L.abierta || !L.suma.bytes) return 0;
    uint32_t a[AJUSTES / 4];
    memcpy(a, ajustes, sizeof a);
    const uint32_t ancho = a[16], alto = a[17], van = a[18], cuantas = a[19];
    Caja *cajas[8];
    for (int i = 0; i < LISTAS; i++) cajas[i] = &L.lista[i];
    cajas[LISTAS] = &L.suma;
    Paso *paso = &L.paso;
#ifdef _WIN32
    if (R.disp && (!g_subida(256) || !g_bajada(L.suma.bytes) || !dxr_preparar())) return 0;
    // En orden local no existe el árbol a mano. Ante un fallo se repite el cuadro en CPU.
    if (L.directa && !R.mundo.r) return 0;
    if (R.mundo.r) { paso = &R.paso; cajas[0] = &R.mundo; }
#endif
    uint64_t t0 = ahora(), imagen = (uint64_t)ancho * alto;
    uint32_t k = 0, fila = 0;
    bool bien = true;
    while (k < cuantas && bien) {
        uint32_t filas = alto, muestras = 1;
        if (fila == 0 && L.por_envio >= imagen) { uint64_t m = L.por_envio / imagen; muestras = m < cuantas - k ? (uint32_t)m : cuantas - k; }
        else { uint64_t f = L.por_envio / ancho / 8 * 8; if (f < 8) f = 8; filas = f < alto - fila ? (uint32_t)f : alto - fila; }
        a[18] = van + k; a[19] = muestras; a[20] = fila; a[21] = filas;
        uint64_t t1 = ahora();
        bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
#ifdef _WIN32
        if (!bien && paso == &R.paso && dxr_reintentar()) {
            if (L.directa) return 0;
            paso = &L.paso;
            cajas[0] = &L.lista[0];
            bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
        }
        if (bien && paso == &R.paso) R.uso_unidad = true;
#endif
        uint64_t us = ahora() - t1, hecho = (uint64_t)ancho * filas * muestras;
        // El siguiente envío se ajusta a lo que tardó este, sin crecer de golpe.
        uint64_t otro = hecho * ENVIO_US / (us ? us : 1);
        if (otro > L.por_envio * 3) otro = L.por_envio * 3;
        L.por_envio = otro < 4096 ? 4096 : otro;
        L.envios++;
        enfriar(us);
        fila += filas;
        if (fila >= alto) { fila = 0; k += muestras; }
    }
    L.trazar_us += ahora() - t0;
    return bien;
}
uint32_t ft_luz_bajar(float *out, size_t n) {
    uint64_t t0 = ahora();
    bool bien = n * 4 == L.suma.bytes && g_leer(&L.suma, out, L.suma.bytes);
    L.bajar_us += ahora() - t0;
    return bien;
}
// En microsegundos: 0 abrir, 1 subir, 2 trazar, 3 bajar. 4 bytes en la tarjeta, 5 envíos, 6 descanso (va dentro de trazar). 7 los grados más altos, 8 cuántas veces se subió la escena completa.
uint64_t ft_luz_medida(uint32_t cual) {
    if (cual == 26) return L.conservar;
    if (cual >= 27 && cual < 27 + LISTAS) return L.subidos[cual-27];
    uint64_t bytes = L.suma.bytes;
    for (int i = 0; i < LISTAS; i++) bytes += L.lista[i].bytes;
#ifdef _WIN32
    uint64_t mallas = R.malla.bytes + P.bytes;
    uint64_t estructura = mallas + R.mundo.bytes;
    bytes += estructura;
    uint64_t rayos[] = {R.disp != NULL, R.armar_us, estructura, R.veces, R.nota,
                        mallas, R.mundo.bytes, R.temporal, R.n, R.uso_unidad && !R.disp,
                        P.habilitada && R.disp, P.hechas, P.ajustes, P.altas, P.compactas, P.antes, P.subidos};
    if (cual >= 9 && cual - 9 < sizeof rayos / sizeof *rayos) return rayos[cual - 9];
#else
    if (cual == 13 && L.pide_unidad) return 6;
#endif
    uint64_t v[9] = {L.abrir_us, L.subir_us, L.trazar_us, L.bajar_us, bytes, L.envios, L.descanso_us, (uint64_t)L.tope, vuelta};
    return cual < 9 ? v[cual] : 0;
}
