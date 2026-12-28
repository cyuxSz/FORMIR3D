// La luz completa: un solo dispositivo para todo el proceso, listas que se vuelven a llenar y un buffer donde se suman las muestras.
#define LISTAS 7
// Lo que mide un elemento de cada lista: ramas, triángulos, normales, pintadas, marcos, lámparas y claros.
static const uint64_t MIDE[LISTAS] = {64, 48, 48, 112, 80, 64, 32};
#define AJUSTES 192u
// Lo que dura un envío, para no congelar la tarjeta.
#define ENVIO_US 80000u
// Desde aquí se descansa entre envíos.
#define SIN_PAUSA_US 10000000u
static uint64_t trabajo;
static void dormir_us(uint64_t us) {
#ifdef _WIN32
    Sleep((DWORD)(us / 1000));
#else
    struct timespec t = {(time_t)(us / 1000000), (long)(us % 1000000) * 1000}; nanosleep(&t, NULL);
#endif
}

static struct {
    bool abierta; Paso paso; Caja lista[LISTAS], suma; uint64_t por_envio;
    uint64_t abrir_us, subir_us, trazar_us, bajar_us, envios;
} L;

void ft_luz_cerrar(void) {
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
    L.abierta = true; L.por_envio = 1u << 16; L.abrir_us = ahora() - t0;
    return 1;
}
// Empieza un cuadro: borra lo que se midió y lo que se sumó.
uint32_t ft_luz_empezar(uint32_t ancho, uint32_t alto) {
    uint64_t bytes = (uint64_t)ancho * alto * 52; // 13 números por punto: `CAMPOS` en trazador.blood
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = 0;
    if (bytes != L.suma.bytes) { g_soltar(&L.suma); if (!g_caja(&L.suma, bytes)) return 0; }
    return g_borrar(&L.suma);
}
static uint32_t llenar(uint32_t cual, const void *datos, size_t n) {
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], pide = bytes ? bytes : MIDE[cual];
    if (pide > L.lista[cual].bytes) { g_soltar(&L.lista[cual]); if (!g_caja(&L.lista[cual], pide)) return 0; }
    bool bien = !bytes || g_poner(&L.lista[cual], datos, bytes);
    L.subir_us += ahora() - t0;
    return bien;
}
uint32_t ft_luz_ramas(const void *d, size_t n) { return llenar(0, d, n); }
uint32_t ft_luz_triangulos(const void *d, size_t n) { return llenar(1, d, n); }
uint32_t ft_luz_normales(const void *d, size_t n) { return llenar(2, d, n); }
uint32_t ft_luz_pintadas(const void *d, size_t n) { return llenar(3, d, n); }
uint32_t ft_luz_marcos(const void *d, size_t n) { return llenar(4, d, n); }
uint32_t ft_luz_lamparas(const void *d, size_t n) { return llenar(5, d, n); }
uint32_t ft_luz_claros(const void *d, size_t n) { return llenar(6, d, n); }

// Suma las muestras que piden los ajustes. Las reparte en envíos cortos: varias muestras de toda la imagen, o una por franjas.
uint32_t ft_luz_trazar(const void *ajustes, size_t n) {
    if (n != 1 || !L.abierta || !L.suma.bytes) return 0;
    uint32_t a[AJUSTES / 4];
    memcpy(a, ajustes, sizeof a);
    const uint32_t ancho = a[16], alto = a[17], van = a[18], cuantas = a[19];
    Caja *cajas[8];
    for (int i = 0; i < LISTAS; i++) cajas[i] = &L.lista[i];
    cajas[LISTAS] = &L.suma;
    uint64_t t0 = ahora(), imagen = (uint64_t)ancho * alto;
    uint32_t k = 0, fila = 0;
    bool bien = true;
    while (k < cuantas && bien) {
        uint32_t filas = alto, muestras = 1;
        if (fila == 0 && L.por_envio >= imagen) { uint64_t m = L.por_envio / imagen; muestras = m < cuantas - k ? (uint32_t)m : cuantas - k; }
        else { uint64_t f = L.por_envio / ancho / 8 * 8; if (f < 8) f = 8; filas = f < alto - fila ? (uint32_t)f : alto - fila; }
        a[18] = van + k; a[19] = muestras; a[20] = fila; a[21] = filas;
        uint64_t t1 = ahora();
        bien = g_correr(&L.paso, cajas, a, 0, (ancho + 7) / 8, (filas + 7) / 8);
        uint64_t us = ahora() - t1, hecho = (uint64_t)ancho * filas * muestras;
        // El siguiente envío se ajusta a lo que tardó este, sin crecer de golpe.
        uint64_t otro = hecho * ENVIO_US / (us ? us : 1);
        if (otro > L.por_envio * 3) otro = L.por_envio * 3;
        L.por_envio = otro < 4096 ? 4096 : otro;
        L.envios++;
        // En una toma larga descansa un poco entre envíos: así la tarjeta no se calienta de más.
        trabajo += us;
        if (trabajo > SIN_PAUSA_US) dormir_us(us / 6);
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
// En microsegundos: 0 abrir, 1 subir, 2 trazar, 3 bajar. 4 bytes en la tarjeta, 5 envíos.
uint64_t ft_luz_medida(uint32_t cual) {
    uint64_t bytes = L.suma.bytes;
    for (int i = 0; i < LISTAS; i++) bytes += L.lista[i].bytes;
    uint64_t v[6] = {L.abrir_us, L.subir_us, L.trazar_us, L.bajar_us, bytes, L.envios};
    return cual < 6 ? v[cual] : 0;
}
