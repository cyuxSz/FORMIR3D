// Linux, sin tarjeta. Se sustituyen el reloj, el sensor y el controlador.
// La serie, las vallas entre envíos y el avance de muestras son los de producción.
#include <assert.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HAY_TARJETA 1
#include "gpu/calor.inc"
#include "gpu/solape.inc"

enum Caso { FRIA, SUBIDA, ANTES, ULTIMO, SIN_SENSOR, CRITICA_INICIAL, CRITICA_EN_PAUSA,
            NO_BAJA, PIERDE_SENSOR, CANCELAR, RAMPA };
static enum Caso caso;
static uint64_t tiempo, reposo;
static unsigned envios;
static bool doble;
static pthread_barrier_t pausa;

static uint64_t ahora(void) { return tiempo; }
static int grados(void) {
    if (caso == CRITICA_INICIAL) return 85;
    if (caso == SIN_SENSOR) return 0;
    if (caso == ANTES) return reposo ? 75 : 79;
    if (caso == ULTIMO) return envios == 6 && !reposo ? 79 : 75;
    if (!envios || caso == FRIA) return 74;
    if (caso == RAMPA) return reposo < 80000 ? 78 : 75;
    if (!reposo) return 79;
    if (caso == CRITICA_EN_PAUSA) return 85;
    if (caso == NO_BAJA) return 76;
    if (caso == PIERDE_SENSOR) return 0;
    // El sensor se pierde un instante y vuelve. Ninguna de esas lecturas
    // permite reanudar hasta llegar a 75.
    if (reposo < 200000) return 84;
    if (reposo < 300000) return 0;
    if (reposo < 400000) return 76;
    return 75;
}

static void dormir_us(uint64_t us) {
    assert(us <= 25000);
    if (doble && !reposo) {
        pthread_barrier_wait(&pausa);
        pthread_barrier_wait(&pausa);
    }
    reposo += us;
    tiempo += us;
    if (caso == CANCELAR) raise(SIGINT);
}

// El consumidor termina y puede publicar mientras el productor duerme.
static void *escritor(void *arg) {
    (void)arg;
    pthread_barrier_wait(&pausa);
    assert(!ft_parada(0));
    ft_marca();
    pthread_barrier_wait(&pausa);
    return NULL;
}

typedef struct { void *r; uint64_t bytes; } Caja;
typedef struct { void *paso; bool azul; } Paso;
typedef int Codigo;
#define CODIGO(...) 0
static char motivo[600];
static const uint32_t AZUL_TABLA[2];
static bool g_azul(const void *p, uint64_t n) { (void)p; (void)n; return true; }
static struct { bool medir; uint64_t fin, hueco, pausas, pausa, entre, puntos, llamadas; } envios_gpu;
static struct { bool pedir; unsigned n; double activo, huecos; uint64_t medidos; } reloj;
#define MAX_MARCAS 4096u
#define PASO_MARCA 256u
static void g_reloj(void) {}
static void g_tiempos(void) {}
static void soltar_video(void) {}
static bool ceder_vecino(void) { return false; }
static bool g_memoria(uint64_t *concedida, uint64_t *libre) { (void)concedida; (void)libre; return false; }
static bool g_abrir(void) { return true; }
static void g_cerrar(void) {}
static void g_soltar(Caja *c) { c->bytes = 0; }
static void g_soltar_paso(Paso *p) { p->paso = NULL; }
static bool g_paso(Paso *p, const char *s, int n) { (void)s; (void)n; p->paso = p; return true; }
static bool g_caja(Caja *c, uint64_t n) { c->bytes = n; return true; }
static bool g_poner(Caja *c, uint64_t i, const void *p, size_t n) {
    (void)c; (void)i; (void)p; (void)n; return true;
}
static bool g_leer(Caja *c, void *p, size_t n) { (void)c; (void)p; (void)n; return true; }

// Cada fila acumula los índices de muestra en orden, empezando por 5.
static uint32_t suma[16];
static bool g_borrar(Caja *c) { (void)c; memset(suma, 0, sizeof suma); return true; }
static bool g_correr(Paso *p, Caja **c, const void *datos, uint32_t n, uint32_t x, uint32_t y) {
    (void)p; (void)c; (void)n; (void)x; (void)y;
    const uint32_t *a = datos;
    assert(grados() < CALIENTE);
    if (caso == ANTES) assert(reposo == 100000);
    if (envios && caso == SUBIDA) assert(reposo == 400000);
    for (unsigned fila = a[20]; fila < a[20] + a[21]; fila++) {
        assert(fila < 16);
        for (unsigned i = 0; i < a[19]; i++) suma[fila] = 10 * suma[fila] + a[18] + i;
    }
    envios++;
    tiempo += 80000;
    return true;
}
#define envios envios_gpu
#include "gpu/luz.inc"
#undef envios
static uint64_t medida_vecinos(uint32_t cual) { (void)cual; return 0; }

static void probar(enum Caso prueba, unsigned plazas, unsigned causa, uint64_t espera) {
    caso = prueba;
    doble = plazas == 2;
    tiempo = reposo = envios = 0;
    assert(ft_luz_abrir(0));
    if (plazas) assert(!ft_iniciar_serie(512 * 16));
    pthread_t hilo;
    if (doble) {
        ft_marca();
        assert(!pthread_create(&hilo, NULL, escritor, NULL));
    }
    // Ocho filas por envío. La subida sucede a media muestra.
    L.por_envio = 4096;
    uint32_t a[AJUSTES / 4] = {[16] = 512, [17] = 16, [18] = 5, [19] = 3};
    bool bien = ft_luz_empezar(512, 16) && ft_luz_trazar(a, 1);
    if (doble) assert(!pthread_join(hilo, NULL));
    assert(bien == !causa && ft_parada(0) == causa);
    assert(reposo == espera && ft_luz_medida(6) == espera);
    if (bien) {
        assert(envios == 6);
        for (int i = 0; i < 16; i++) assert(suma[i] == 567);
        if (prueba == ANTES || prueba == ULTIMO) assert(ft_luz_medida(7) == 79);
        if (prueba == SUBIDA) {
            assert(ft_luz_medida(7) == 84);
            assert(ft_calor_paso(ft_luz_medida(7), 76, reposo, 0, 0) == 0);
            assert(ft_luz_medida(57) == (doble ? 80000u : 0u));
        }
    } else assert(envios == (prueba == CRITICA_INICIAL ? 0u : 1u));
    if (plazas) ft_fin_serie();
    ft_luz_cerrar();
}

int main(void) {
    assert(!setenv("FORMIR_TIBIA", "76", 1));
    assert(!pthread_barrier_init(&pausa, NULL, 2));
    probar(FRIA, 1, 0, 0);
    probar(SIN_SENSOR, 1, 0, 0);
    probar(RAMPA, 1, 0, 80000);
    probar(ANTES, 1, 0, 100000);
    probar(ULTIMO, 1, 0, 100000);
    probar(SUBIDA, 0, 0, 400000);
    probar(SUBIDA, 1, 0, 400000);
    probar(SUBIDA, 2, 0, 400000);
    probar(CRITICA_INICIAL, 0, 3, 0);
    probar(CRITICA_INICIAL, 1, 3, 0);
    probar(CRITICA_EN_PAUSA, 1, 3, 100000);
    probar(NO_BAJA, 0, 6, 30000000);
    probar(NO_BAJA, 1, 6, 30000000);
    probar(PIERDE_SENSOR, 1, 6, 30000000);
    probar(CANCELAR, 1, 1, 25000);
    assert(!pthread_barrier_destroy(&pausa));
    puts("Pausa, muestras, escritor, temperatura y cancelación correctos");
}
