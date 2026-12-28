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
    bool abierta; Paso paso, completo, amplio; bool pide_completo, pide_cielo, pide_lejos, pide_amplio, semilla_larga;
    int modo_anterior; Caja lista[LISTAS], suma; uint64_t por_envio;
    bool pide_unidad;
    uint64_t abrir_us, subir_us, trazar_us, bajar_us, envios, descanso_us, mira; int ahora_va, tope;
} L;

void ft_luz_cerrar(void) {
#ifdef _WIN32
    dxr_soltar();
    memset(&R, 0, sizeof R);
#endif
    for (int i = 0; i < LISTAS; i++) g_soltar(&L.lista[i]);
    g_soltar(&L.suma);
    g_soltar_paso(&L.paso);
    g_soltar_paso(&L.completo);
    g_soltar_paso(&L.amplio);
    g_cerrar();
    memset(&L, 0, sizeof L);
}
uint32_t ft_luz_abrir(void) {
    L.abrir_us = 0;
    if (L.abierta) return 1;
    uint64_t t0 = ahora();
    if (!g_abrir() || !g_paso(&L.paso, "exponer", CODIGO(exponer, RAYOS, MATERIA, CAMINO))) { ft_luz_cerrar(); return 0; }
    const char *modo = getenv("FORMIR_RAYOS");
    L.pide_unidad = modo && !strcmp(modo, "tarjeta");
    bool a_mano = modo && !strcmp(modo, "mano"); (void)a_mano;
#ifdef _WIN32
    if (!a_mano && !dxr_abrir()) { ft_luz_cerrar(); return 0; }
#endif
    L.abierta = true; L.por_envio = 1u << 16; L.abrir_us = ahora() - t0;
    return 1;
}
// Empieza un cuadro: borra lo que se midió y lo que se sumó.
uint32_t ft_luz_empezar(uint32_t ancho, uint32_t alto) {
    uint64_t bytes = (uint64_t)ancho * alto * 52; // 13 números por punto: `CAMPOS` en trazador.blood
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = L.descanso_us = 0; L.tope = 0;
#ifdef _WIN32
    R.armar_us = 0;
    R.uso_unidad = false;
#endif
    if (bytes != L.suma.bytes) { g_soltar(&L.suma); if (!g_caja(&L.suma, bytes)) return 0; }
    return g_borrar(&L.suma);
}
static uint32_t llenar(uint32_t cual, const void *datos, size_t n) {
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], pide = bytes ? bytes : MIDE[cual];
    if (pide > L.lista[cual].bytes) { g_soltar(&L.lista[cual]); if (!g_caja(&L.lista[cual], pide)) return 0; }
    bool bien = !bytes || g_poner(&L.lista[cual], 0, datos, bytes);
    L.subir_us += ahora() - t0;
    return bien;
}
// Cambia un pedazo de una lista que ya está arriba.
static uint32_t cambiar(uint32_t cual, uint64_t desde, const void *datos, size_t n) {
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], lugar = desde * MIDE[cual];
    if (lugar + bytes > L.lista[cual].bytes) return 0;
    bool bien = !bytes || g_poner(&L.lista[cual], lugar, datos, bytes);
    L.subir_us += ahora() - t0;
    return bien;
}
uint32_t ft_luz_cambia_ramas(uint64_t desde, const void *d, size_t n) { return cambiar(0, desde, d, n); }
uint32_t ft_luz_cambia_triangulos(uint64_t desde, const void *d, size_t n) {
    if (!cambiar(1, desde, d, n)) return 0;
#ifdef _WIN32
    return dxr_recibir(desde, d, n, false);
#else
    return 1;
#endif
}
uint32_t ft_luz_cambia_normales(uint64_t desde, const void *d, size_t n) { return cambiar(2, desde, d, n); }
uint32_t ft_luz_ramas(const void *d, size_t n) { vuelta++; return llenar(0, d, n); }
uint32_t ft_luz_triangulos(const void *d, size_t n) {
    if (!llenar(1, d, n)) return 0;
#ifdef _WIN32
    return dxr_recibir(0, d, n, true);
#else
    return 1;
#endif
}
uint32_t ft_luz_normales(const void *d, size_t n) { return llenar(2, d, n); }
// Cada material dice si basta el programa sencillo: las clases 6 y 15 son planetas, la 7 es roca, la 8 paneles, la 14 lleva historia, y `n0` lleva a su brillo.
uint32_t ft_luz_pintadas(const void *d, size_t n) {
    L.pide_completo = L.semilla_larga = false;
    for (size_t i = 0; i < n; i++) {
        uint32_t clase, brillo, baja, alta;
        memcpy(&clase, (const uint8_t *)d + i * MIDE[3] + 12, sizeof clase);
        memcpy(&brillo, (const uint8_t *)d + i * MIDE[3] + 72, sizeof brillo);
        // n1 guarda la mitad alta, salvo cuando apunta a la cabecera de una receta.
        // Reservar también margen para las sales de las siguientes capas.
        memcpy(&baja, (const uint8_t *)d + i * MIDE[3] + 44, sizeof baja);
        memcpy(&alta, (const uint8_t *)d + i * MIDE[3] + 76, sizeof alta);
        if (clase != 14 && (alta || baja >= 0xffff0000u)) L.semilla_larga = true;
        if (clase == 6 || clase == 15 || clase == 7 || clase == 8 || clase == 14 || brillo) L.pide_completo = true;
    }
    return llenar(3, d, n);
}
// El `n2` de una pieza no es cero si lleva relieve lejano, y eso solo lo sabe el programa completo.
uint32_t ft_luz_marcos(const void *d, size_t n) {
    uint32_t lejos = 0;
    if (n) memcpy(&lejos, (const uint8_t *)d + 44, sizeof lejos);
    L.pide_lejos = lejos != 0;
    return llenar(4, d, n);
}
uint32_t ft_luz_lamparas(const void *d, size_t n) { return n <= 2097152u && llenar(5, d, n); }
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

// Las estrellas y la nebulosa no dependen de una pieza: las piden los ajustes de cada cuadro.
static bool va_completo(void) { return L.pide_completo || L.pide_cielo || L.pide_lejos; }
static Paso *paso_a_mano(void) {
    if (L.pide_amplio) {
#if !defined(_WIN32) || defined(HAY_exponer_amplio)
        if (!L.amplio.paso && !g_paso(&L.amplio, "exponer", CODIGO(exponer_amplio, RAYOS, AMPLIO, MATERIA, BRILLOS, PROCESOS, CIELO, PLANETA, CAMINO))) return NULL;
        return &L.amplio;
#else
        snprintf(motivo, sizeof motivo, "falta regenerar con generar.sh luz");
        return NULL;
#endif
    }
    if (!va_completo()) return &L.paso;
    if (!L.completo.paso && !g_paso(&L.completo, "exponer", CODIGO(exponer_completo, RAYOS, COMPLETO, MATERIA, BRILLOS, PROCESOS, CIELO, PLANETA, CAMINO))) return NULL;
    return &L.completo;
}
#ifdef _WIN32
static Paso *con_unidad(void) {
    if (L.pide_amplio) {
#ifdef HAY_exponer_tarjeta_amplio
        if (!R.amplio.paso && !g_paso(&R.amplio, "exponer_tarjeta", CODIGO(exponer_tarjeta_amplio))) return NULL;
        return &R.amplio;
#else
        return NULL;
#endif
    }
    if (!va_completo()) return &R.paso;
    if (!R.completo.paso && !g_paso(&R.completo, "exponer_tarjeta", CODIGO(exponer_tarjeta_completo))) return NULL;
    return &R.completo;
}
#endif

// Suma las muestras que piden los ajustes. Las reparte en envíos cortos: varias muestras de toda la imagen, o una por franjas.
uint32_t ft_luz_trazar(const void *ajustes, size_t n) {
    if (n != 1 || !L.abierta || !L.suma.bytes) return 0;
    uint32_t a[AJUSTES / 4];
    memcpy(a, ajustes, sizeof a);
    const uint32_t ancho = a[16], alto = a[17], van = a[18], cuantas = a[19];
    if (a[22] > L.lista[5].bytes / MIDE[5]) return 0;
    L.pide_amplio = a[22] > 8u || L.semilla_larga || (a[27] & 2u);
    L.pide_cielo = (a[31] | a[35]) != 0;
    Caja *cajas[8];
    for (int i = 0; i < LISTAS; i++) cajas[i] = &L.lista[i];
    cajas[LISTAS] = &L.suma;
    Paso *paso = NULL;
#ifdef _WIN32
    if (R.disp && (!g_subida(256) || !g_bajada(L.suma.bytes) || !dxr_preparar())) return 0;
    if (R.mundo.r && !(paso = con_unidad()) && !dxr_mano(SIN_PROGRAMA)) return 0;
    bool unidad = paso != NULL;
    if (unidad) cajas[0] = &R.mundo;
#endif
    if (!paso && !(paso = paso_a_mano())) return 0;
    // El otro programa tarda distinto: se vuelve a tantear desde envíos cortos.
    int modo = L.pide_amplio ? 2 : va_completo();
    if (modo != L.modo_anterior) { L.modo_anterior = modo; L.por_envio = 1u << 16; }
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
        if (!bien && unidad && dxr_reintentar()) {
            unidad = false;
            if (!(paso = paso_a_mano())) return 0;
            cajas[0] = &L.lista[0];
            bien = g_correr(paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
        }
        if (bien && unidad) R.uso_unidad = true;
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
    uint64_t bytes = L.suma.bytes;
    for (int i = 0; i < LISTAS; i++) bytes += L.lista[i].bytes;
#ifdef _WIN32
    uint64_t estructura = R.malla.bytes + R.mundo.bytes;
    bytes += estructura;
    uint64_t rayos[] = {R.disp != NULL, R.armar_us, estructura, R.veces, R.nota,
                        R.malla.bytes, R.mundo.bytes, R.temporal, R.n, R.uso_unidad && !R.disp};
    if (cual >= 9 && cual - 9 < sizeof rayos / sizeof *rayos) return rayos[cual - 9];
#else
    if (cual == 13 && L.pide_unidad) return 6;
#endif
    uint64_t v[9] = {L.abrir_us, L.subir_us, L.trazar_us, L.bajar_us, bytes, L.envios, L.descanso_us, (uint64_t)L.tope, vuelta};
    return cual < 9 ? v[cual] : 0;
}
