#include <stdatomic.h>

#if HAY_TARJETA || defined(_WIN32)
// `en_vuelo`: una serie encima el trazado de un cuadro con el revelado del anterior.
static bool en_vuelo;
// Por qué hay que parar: 1 lo pidió la persona, 2 memoria, 3 y 6 calor, 4 no se pudo escribir, 5 falló la tarjeta.
static atomic_uint parada;
static void detener(unsigned causa) {
    unsigned libre = 0;
    atomic_compare_exchange_strong(&parada, &libre, causa);
}
static bool detenido(void) { return atomic_load(&parada) != 0; }
#endif

// Pausa con un grado de margen respecto al objetivo de 80 °C.
#define TIBIA 76
#define TIBIA_MIN 60
#define TIBIA_MAX 77
#define FRESCA 75
#define CALIENTE 79
#define CRITICA 85
#define PLAZO_US 30000000u

// Descanso en microsegundos entre envíos de duración `us`.
// NVML da grados enteros. Con 76, 77 y 78 se descansa 1/3, 2/3 y un envío.
// En `CALIENTE` o más se espera o se detiene la toma, no se duerme un tramo.
uint64_t ft_descanso_calor(uint32_t grados, uint32_t tibia, uint64_t us) {
    if (grados < tibia || grados >= CALIENTE || !grados) return 0;
    uint64_t tramo = (uint64_t)(CALIENTE - tibia);
    uint64_t dif = (uint64_t)(grados - tibia + 1);
    return (us / tramo) * dif + (us % tramo) * dif / tramo;
}

// 0 indica que hubo pausa, 1 que conviene ir en serie, 2 que cabe solapar.
uint32_t ft_calor_paso(uint32_t grados, uint32_t tibia, uint64_t descanso_us, uint64_t ahorro_us, uint32_t frenado) {
    if (grados >= CALIENTE) return 0;
    // Solo se recupera el solape tras un cuadro en serie con un máximo
    // conocido de hasta FRESCA. Un sensor ausente no acredita la recuperación.
    if (frenado && (!grados || grados > FRESCA)) return 1;
    if (grados >= tibia && descanso_us > ahorro_us) return 1;
    return 2;
}

static atomic_int tibia_cache;
static uint32_t tibia_de(const char *texto, bool *aviso) {
    if (aviso) *aviso = false;
    if (!texto || !*texto) return TIBIA;
    char *fin = NULL;
    long v = strtol(texto, &fin, 10);
    while (fin && (*fin == ' ' || *fin == '\t')) fin++;
    if (fin == texto || (fin && *fin != '\0') || v < TIBIA_MIN || v > TIBIA_MAX) {
        if (aviso) *aviso = true;
        return TIBIA;
    }
    return (uint32_t)v;
}
uint32_t ft_tibia(void) {
    int actual = atomic_load(&tibia_cache);
    if (actual) return (uint32_t)actual;
    const char *texto = getenv("FORMIR_TIBIA");
    bool aviso = false;
    uint32_t v = tibia_de(texto, &aviso);
    int esperado = 0;
    if (atomic_compare_exchange_strong(&tibia_cache, &esperado, (int)v)) {
        if (aviso) {
            fprintf(stderr, "aviso: FORMIR_TIBIA=%s inválido (se admite de %d a %d); se usa %d °C\n",
                    texto, TIBIA_MIN, TIBIA_MAX, TIBIA);
        }
        return v;
    }
    return (uint32_t)esperado;
}
