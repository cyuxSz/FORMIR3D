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
            NO_BAJA, PIERDE_SENSOR, CANCELAR, RAMPA, MODELO, FIJA };
static enum Caso caso;
static uint64_t tiempo, reposo;
static unsigned envios;
static bool doble;
static pthread_barrier_t pausa;

// Temperatura lenta de la tarjeta y un salto de 3 grados al cargarla.
// Un polo de 18 s, equilibrio en reposo de 50 °C y bajo carga de 84 o 110 °C.
static double base, lectura, maxima;
static unsigned tic, llamadas, equilibrio;
static void avanzar(uint64_t us, bool carga) {
    base += ((carga ? equilibrio : 50) - base) * us / (18000000.0 + us);
    lectura = base + (carga ? 3 : 0);
    if (lectura > maxima) maxima = lectura;
    tiempo += us;
}

static uint64_t ahora(void) { return tiempo; }
static int grados(void) {
    if (caso == MODELO) return (int)(lectura + 0.5);
    if (caso == FIJA) return 80;
    if (caso == CRITICA_INICIAL) return 85;
    if (caso == SIN_SENSOR) return 0;
    if (caso == ANTES) return reposo ? 79 : 83;
    if (caso == ULTIMO) return envios == 6 && !reposo ? 83 : 79;
    if (!envios || caso == FRIA) return 78;
    if (caso == RAMPA) return reposo < 80000 ? 82 : 79;
    if (!reposo) return 83;
    if (caso == CRITICA_EN_PAUSA) return 85;
    if (caso == NO_BAJA) return 80;
    if (caso == PIERDE_SENSOR) return 0;
    // El sensor se pierde un instante y vuelve. Ninguna de esas lecturas
    // permite reanudar hasta llegar a 79.
    if (reposo < 200000) return 84;
    if (reposo < 300000) return 0;
    if (reposo < 400000) return 80;
    return 79;
}

static void dormir_us(uint64_t us) {
    assert(us <= 25000);
    if (doble && !reposo) {
        pthread_barrier_wait(&pausa);
        pthread_barrier_wait(&pausa);
    }
    llamadas++;
    if (tic) us = (us + tic - 1) / tic * tic;
    reposo += us;
    if (caso == MODELO) avanzar(us, false);
    else tiempo += us;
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
#define AZUL_PALABRAS 2u
static const uint32_t AZUL_TABLA[AZUL_PALABRAS];
static const float VUELTA_TABLA[2];
static bool g_azul(const void *p, uint64_t n) { (void)p; (void)n; return true; }
static struct { bool medir; uint64_t fin, hueco, pausas, pausa, entre, puntos, llamadas; } envios_gpu;
static struct { bool pedir, parcial; unsigned n; double activo, huecos; uint64_t medidos; } reloj;
#define MAX_MARCAS 4096u
#define PASO_MARCA 256u
static void g_reloj(void) {}
static bool marcas_rotas;
static void g_tiempos(void) {
    if (marcas_rotas) { reloj.parcial = true; return; }
    reloj.medidos += reloj.n;
    reloj.activo += 80000.0 * reloj.n;
}
static void soltar_video(void);
static void soltar_revelar(void) {}
static void soltar_curvas(void) {}
static void nuevo_revelado(uint32_t w, uint32_t h, bool video) { (void)w; (void)h; (void)video; }
static uint64_t bytes_revelado(void) { return 0; }
static void g_limitar_lectura(uint64_t tope) { (void)tope; }
static bool ceder_vecino(void);
static bool g_memoria(uint64_t *concedida, uint64_t *libre) { (void)concedida; (void)libre; return false; }
static bool g_abrir(void) { return true; }
static void g_cerrar(void) {}
static void g_soltar(Caja *c) { c->bytes = 0; }
static void g_soltar_paso(Paso *p) { p->paso = NULL; }
static unsigned programas;
static bool rechazar;
static bool g_paso(Paso *p, const char *s, int n) {
    (void)s; (void)n;
    programas++;
    tiempo += 7;
    p->paso = p;
    if (rechazar) { rechazar = false; return false; }
    return true;
}
static bool g_caja(Caja *c, uint64_t n) { c->bytes = n; return true; }
static bool g_poner(Caja *c, uint64_t i, const void *p, size_t n) {
    (void)c; (void)i; (void)p; (void)n; return true;
}
static bool g_leer(Caja *c, void *p, size_t n) { (void)c; (void)p; (void)n; return true; }
static bool g_leer_desde(Caja *c, uint64_t en, void *p, size_t n) { (void)en; return g_leer(c, p, n); }

// Cada fila acumula los índices de muestra en orden, empezando por 5.
static uint32_t suma[16];
static unsigned fases[16];
static bool g_borrar(Caja *c) { (void)c; memset(suma, 0, sizeof suma); return true; }
#include "gpu/etapas.inc"
static bool g_correr(Paso *p, Caja **c, const void *datos, uint32_t n, uint32_t x, uint32_t y) {
    (void)p; (void)c; (void)n; (void)x; (void)y;
    if (c[6] && !c[1]) {
        uint32_t fase;
        memcpy(&fase, (const uint8_t *)datos + 8, 4);
        assert(fase < 16 && grados() < CALIENTE);
        fases[fase]++;
        tiempo += 4000;
        return true;
    }
    const uint32_t *a = datos;
    registrar_envio();
    assert(grados() < CALIENTE);
    if (caso == ANTES) assert(reposo == 100000);
    if (envios && caso == SUBIDA) assert(reposo == 400000);
    for (unsigned fila = a[20]; fila < a[20] + a[21]; fila++) {
        assert(fila < 16);
        for (unsigned i = 0; i < a[19]; i++) suma[fila] = 10 * suma[fila] + a[18] + i;
    }
    envios++;
    tiempo += 80000;
    if (reloj.pedir && envios_gpu.medir && reloj.n < MAX_MARCAS) reloj.n++;
    return true;
}
#define envios envios_gpu
#include "gpu/luz.inc"
#undef envios
static bool g_caja_opcional(Caja *c, uint64_t n) { return g_caja(c, n); }
static bool g_copiar(Caja *a, uint64_t en, Caja *de, uint64_t desde, uint64_t bytes) {
    return en + bytes <= a->bytes && desde + bytes <= de->bytes;
}
#define envios envios_gpu
#include "gpu/limpiar.inc"
#undef envios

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
        if (prueba == ANTES || prueba == ULTIMO) assert(ft_luz_medida(7) == 83);
        if (prueba == SUBIDA) {
            assert(ft_luz_medida(7) == 84);
            assert(ft_calor_paso(ft_luz_medida(7), 80, reposo, 0, 0) == 0);
            assert(ft_luz_medida(57) == (doble ? 80000u : 0u));
        }
    } else assert(envios == (prueba == CRITICA_INICIAL || prueba == SIN_SENSOR ? 0u : 1u));
    if (plazas) ft_fin_serie();
    ft_luz_cerrar();
}

static void control(bool nuevo) {
    assert(!setenv("FORMIR_CALOR_CONTINUO", nuevo ? "1" : "0", 1));
}

static uint64_t video_corto(bool guardar) {
    caso = FIJA;
    tiempo = reposo = llamadas = 0;
    tic = 15625;
    memset(fases, 0, sizeof fases);
    assert(!setenv("FORMIR_ESPACIAL", guardar ? "1" : "0", 1));
    assert(!setenv("FORMIR_VECINOS", "2", 1));
    float pose[25] = {0}, rgb[3 * 17 * 35];
    assert(ft_video_iniciar(17, 35, 1, 1, 1));
    assert(ft_video_copias(1, 2) == 2);
    for (unsigned k = 1; k <= 2; k++) {
        V.van = 16; // Las guías ya están trazadas.
        assert(ft_video_cuadro(pose, 25, 0, k));
    }
    assert(ft_video_mezclar());
    uint64_t bytes = ft_video_bajar(rgb, 3 * 17 * 35);
    assert(bytes && ft_luz_medida(6) == reposo);
    if (!L.calor.activo) {
        assert(llamadas == 14 && reposo == 14 * tic);
        if (activo("FORMIR_LINEA"))
            assert(L.linea.siestas == 14 && L.linea.pedido == 14 * 1333 && L.linea.real == reposo);
    }
    assert(ft_video_iniciar(17, 35, 1, 1, 1));
    assert(ft_video_guiar(pose, 25) && ft_video_guiar(pose, 25));
    assert(fases[6] == 4 && fases[7] == 4);
    assert(fases[14] == 2 * guardar && fases[15] == 2 * guardar);
    assert(ft_video_mezclar() && ft_video_bajar(rgb, 3 * 17 * 35) == bytes);
    assert(ft_video_iniciar(17, 35, 1, 2, 1));
    assert((V.quien[0] == 0) == guardar && (V.quien[1] == 0) == guardar);
    ft_luz_cerrar();
    return bytes;
}

static void saldos(void) {
    caso = FIJA;
    control(true);
    tic = 15625;
    tiempo = reposo = llamadas = 0;
    assert(ft_luz_abrir(0));
    empezar_cuentas();
    // 80 grados deben un quinto. Dos etapas comparten el mismo saldo.
    for (unsigned i = 0; i < 19; i++) {
        tiempo += 4000;
        assert(enfriar((Lote){7, 32, 4000}));
        assert(!reposo);
    }
    empezar_cuentas();
    tiempo += 4000;
    assert(enfriar((Lote){-1, 8, 4000}));
    assert(reposo == 31250 && llamadas == 1 && L.calor.saldo == -15250);
    tiempo += 80000;
    assert(enfriar((Lote){6, 32, 80000}));
    assert(llamadas == 1 && L.calor.saldo == 750);
    tiempo += 800;
    assert(enfriar((Lote){.fase=-1}) && L.calor.saldo == 0);
    assert(pausa_continua(80, 6000000) == 1000000);
    tiempo += 2000000;
    assert(enfriar((Lote){.fase=-1}) && L.calor.saldo == 0);
    ft_luz_cerrar();
}

static void enviar(Lote lote) {
    assert(enfriar((Lote){.fase=lote.fase}));
    assert(grados() < CALIENTE);
    avanzar(lote.us, true);
    assert(enfriar(lote));
}

static uint64_t simular(bool nuevo, bool video, unsigned paso, unsigned carga) {
    equilibrio = carga;
    control(nuevo);
    caso = MODELO;
    tic = paso;
    tiempo = reposo = llamadas = 0;
    maxima = lectura = base = 56;
    assert(ft_luz_abrir(0));
    // Misma carga útil en ambas pasadas, al menos 30 minutos de trabajo.
    for (unsigned i = 0; i < 225; i++) {
        empezar_cuentas();
        for (unsigned j = 0; j < 100; j++) enviar((Lote){-1, 1080, 80000});
        if (video) {
            for (int k = 0; k < 5; k++)
                for (unsigned y = 0; y < 1080; y += 32) {
                    unsigned filas = y == 1056 ? 24 : 32;
                    enviar((Lote){k ? 7 : 6, filas, 125 * filas});
                }
        }
        avanzar(30000, false);
    }
    printf("%s %s carga=%u tic=%u total=%.3f s reposo=%.3f s máximo=%.2f °C llamadas=%u\n",
           nuevo ? "continuo" : "original", video ? "vídeo" : "trazar", carga, tic,
           tiempo / 1e6, reposo / 1e6, maxima, llamadas);
    assert(maxima <= 84 && !detenido());
    if (carga == 110) assert(L.tope == CALIENTE);
    ft_luz_cerrar();
    return tiempo;
}

typedef struct { int instancia, adaptador, disp; } Tarjeta;
static Tarjeta peticion;
static bool fallo;
static int eventos;
static void wgpuInstanceProcessEvents(int n) {
    eventos++;
    if (n == 1) peticion.adaptador = 1;
    if (n == 2 && eventos == 2) peticion.disp = 1;
    if (n == 3) fallo = true;
}
static void pausa_prueba(struct timespec *t, void *resto) { (void)resto; tiempo += t->tv_nsec / 1000; }
#define nanosleep pausa_prueba
#include "gpu/espera.inc"
#undef nanosleep

static void probar_espera(void) {
    peticion.instancia = 1;
    esperar_apertura(&peticion, false);
    esperar_apertura(&peticion, false);
    assert(eventos == 1 && !tiempo);
    eventos = 0;
    peticion.instancia = 2;
    esperar_apertura(&peticion, true);
    assert(eventos == 2 && tiempo == 62);
    peticion = (Tarjeta){.instancia = 3};
    esperar_apertura(&peticion, false);
    assert(fallo && tiempo == 62);
    fallo = false;
    peticion.instancia = 0;
    esperar_apertura(&peticion, false);
    assert(tiempo >= 1000000 && tiempo < 1001100);
}

static void probar_programas(void) {
    assert(!etapas.activa);
    ft_etapas(1);
    tiempo += 3;
    registrar_envio();
    assert(etapas.primer_envio == 3 && !etapas.primer_trazado);
    assert(ft_luz_abrir(1) && !programas);
    uint32_t a[AJUSTES / 4] = {[16] = 1, [17] = 1, [19] = 1, [31] = 1};
    assert(ft_luz_empezar(1, 1) && ft_luz_trazar(a, 1));
    assert(programas == 1 && L.completo.paso && !L.paso.paso);
    assert(etapas.programas == 7 && etapas.trazar == 80000 && etapas.primer_trazado == 10);
    assert(ft_luz_abrir(1) && ft_luz_medida(52) == 7);
    assert(ft_luz_trazar(a, 1) && programas == 1);
    a[31] = 0;
    L.breve = true;
    assert(ft_luz_trazar(a, 1) && programas == 2 && !L.paso.paso);
    // El vídeo conserva el programa general y lo reutiliza en el cuadro siguiente.
    assert(trazar_en(a, 1, &L.suma, 1) && programas == 3 && L.paso.paso);
    assert(trazar_en(a, 1, &L.suma, 1) && programas == 3);
    ft_luz_cerrar();
    assert(ft_luz_abrir(0) && ft_luz_empezar(1, 1));
    L.breve = rechazar = true;
    assert(ft_luz_trazar(a, 1) && L.apartada == 3 && L.paso.paso && programas == 5);
    ft_etapas(0);
    assert(!etapas.activa && etapas.creados == 5);
    ft_luz_cerrar();
}

// Más envíos que marcas en un bloque: se miden todos, o el total no se da por bueno.
static void probar_marcas(void) {
    caso = FRIA;
    for (int rota = 0; rota < 2; rota++) {
        tiempo = reposo = envios = 0;
        marcas_rotas = rota;
        ft_luz_marcas(1);
        assert(ft_luz_abrir(0) && ft_luz_empezar(512, 16));
        L.por_envio = 4096;
        uint32_t a[AJUSTES / 4] = {[16] = 512, [17] = 16, [19] = 2100};
        assert(ft_luz_trazar(a, 1) && envios > MAX_MARCAS);
        assert(ft_luz_medida(100) == !rota);
        if (!rota) assert(ft_luz_medida(38) == envios && ft_luz_medida(101) == 80000ull * envios);
        ft_luz_marcas(0);
        assert(!ft_luz_medida(100) && !ft_luz_medida(101));
    }
    marcas_rotas = false;
    ft_luz_cerrar();
}

int main(void) {
    control(false);
    assert(!setenv("FORMIR_TIBIA", "80", 1));
    assert(!pthread_barrier_init(&pausa, NULL, 2));
    probar_espera();
    probar_programas();
    probar_marcas();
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
    control(true);
    probar(FIJA, 1, 0, 6 * 16000);
    probar(ANTES, 1, 0, 100000);
    probar(ULTIMO, 1, 0, 100000);
    probar(SUBIDA, 2, 0, 400000);
    probar(CRITICA_INICIAL, 1, 3, 0);
    probar(CRITICA_EN_PAUSA, 1, 3, 100000);
    probar(NO_BAJA, 1, 6, 30000000);
    probar(PIERDE_SENSOR, 1, 6, 30000000);
    probar(SIN_SENSOR, 1, 6, 30000000);
    probar(CANCELAR, 1, 1, 25000);
    assert(!pthread_barrier_destroy(&pausa));
    control(false);
    uint64_t bytes = video_corto(false);
    control(true);
    assert(video_corto(true) == bytes);
    saldos();
    assert(!unsetenv("FORMIR_LINEA"));
    for (int video = 0; video <= 1; video++) {
        for (unsigned paso = 1000; paso <= 15625; paso += 14625) {
            uint64_t original = simular(false, video, paso, 84);
            uint64_t nuevo = simular(true, video, paso, 84);
            assert(nuevo < original);
        }
    }
    // Calentamiento sostenido suficiente para entrar en la pausa de 83 a 79.
    uint64_t original = simular(false, true, 1000, 110);
    uint64_t nuevo = simular(true, true, 1000, 110);
    assert(nuevo <= original * 1.001);
    puts("Pausa, muestras, escritor, temperatura y cancelación correctos");
}
