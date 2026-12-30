// Prueba de la API de luz con un triángulo frontal a distancia conocida.
// Cada punto mira a (0.25, 0.25, 0) sin apertura. El campo 9 suma 1/distancia.
#include "../gpu/tarjeta.c"
#include <math.h>

#ifdef HAY_VULKAN
#define EXIGE(expr) do { if (!(expr)) { \
    fprintf(stderr, "Falló %s (%s)\n", #expr, motivo); ft_luz_cerrar(); return 1; \
} } while (0)

static VKAPI_ATTR VkResult VKAPI_CALL perder(VkQueue q, uint32_t n, const VkSubmitInfo *s, VkFence v) {
    (void)q; (void)n; (void)s; (void)v;
    return VK_ERROR_DEVICE_LOST;
}
static VKAPI_ATTR VkResult VKAPI_CALL sin_valla(VkDevice d, uint32_t n, const VkFence *v, VkBool32 todas, uint64_t t) {
    (void)d; (void)n; (void)v; (void)todas; (void)t;
    return VK_ERROR_OUT_OF_HOST_MEMORY;
}
static VKAPI_ATTR VkResult VKAPI_CALL sin_espera(VkDevice d) {
    (void)d;
    return VK_ERROR_OUT_OF_HOST_MEMORY;
}

#ifndef _WIN32
static PFN_vkGetPhysicalDeviceMemoryProperties2 memoria_real;
static VKAPI_ATTR void VKAPI_CALL sin_presupuesto(VkPhysicalDevice t, VkPhysicalDeviceMemoryProperties2 *m) {
    memoria_real(t, m);
    VkPhysicalDeviceMemoryBudgetPropertiesEXT *b = m->pNext;
    for (unsigned i = 0; i < m->memoryProperties.memoryHeapCount; i++)
        b->heapBudget[i] = 500000000;
}

// Simular solo las reservas y escrituras de wgpu. El origen sí es Vulkan.
static unsigned vivas, fallar_en;
static bool solapado;
static WGPUBuffer reservar_prueba(WGPUDevice d, const WGPUBufferDescriptor *info) {
    (void)d;
    if (K.d || K.instancia || K.por_cerrar) solapado = true;
    if (vivas + 1 == fallar_en) return NULL;
    WGPUBuffer b = malloc(info->size);
    if (b) vivas++;
    return b;
}
static void liberar_prueba(WGPUBuffer b) { free(b); vivas--; }
static void escribir_prueba(WGPUQueue q, WGPUBuffer b, uint64_t lugar, const void *p, size_t n) {
    (void)q;
    memcpy((uint8_t *)b + lugar, p, n);
}
static bool simular_wgpu(unsigned limite) {
    p_wgpuDeviceCreateBuffer = reservar_prueba;
    p_wgpuBufferRelease = liberar_prueba;
    p_wgpuQueueWriteBuffer = escribir_prueba;
    reloj.pedir = false;
    fallar_en = limite;
    G = calloc(1, sizeof *G);
    return G != NULL;
}

static int probar_respaldo(void) {
    TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
    // Fallar en los ajustes, después en la suma y por fin dejar pasar todo.
    const unsigned limites[] = {1, 4, 0};
    for (unsigned i = 0; i < 3; i++) {
        EXIGE(ft_luz_empezar(4, 4) && ft_luz_triangulos(&t, 1));
        EXIGE(L.pide_unidad && simular_wgpu(limites[i]));
        L.por_envio = 1u << 24;
        memoria_real = K.memoria;
        K.memoria = sin_presupuesto;
        float normales[12] = {0};
        EXIGE(ft_luz_normales(normales, 1) == !limites[i]);
        EXIGE(!solapado && !K.d);
        if (limites[i]) {
            EXIGE(!G && !g_ajustes && !vivas && !L.abierta && !L.lista[1].r && !L.suma.r);
        } else {
            EXIGE(L.abierta && G && L.por_envio == (1u << 16));
            EXIGE(ft_luz_medida(13) == 6 && !ft_luz_medida(18));
            EXIGE(!memcmp(L.lista[1].r, &t, sizeof t));
            // Reproducir la apertura que deja el vídeo directo.
            V.listo = true;
            L.pico_video = L.reserva_video = 1;
        }
        EXIGE(ft_luz_abrir(0) && K.d && !G && !vivas && !V.listo);
    }
    return 0;
}
#endif

static int probar_perdida(void) {
    // Fallo antes de enviar. No se debe intentar bajar ni abrir el respaldo.
    K.unificada = false;
    K.f.QueueSubmit = perder;
    EXIGE(!ft_luz_empezar(4, 4) && !K.d && !L.abierta && !L.suma.r);
    EXIGE(ft_luz_abrir(0) && K.d);
    TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
    EXIGE(ft_luz_empezar(4, 4) && ft_luz_triangulos(&t, 1));
    // La orden sí salió. Retener incluso el temporal hasta poder esperar.
    PFN_vkDeviceWaitIdle esperar = K.f.DeviceWaitIdle;
    K.f.WaitForFences = sin_valla;
    K.f.DeviceWaitIdle = sin_espera;
    EXIGE(!vk_armar() && K.perdido && !vk_respaldo(true));
    EXIGE(!L.abierta && !K.d && K.por_cerrar && K.entrada.buffer && K.auxiliar.buffer);
    K.f.DeviceWaitIdle = esperar;
    EXIGE(ft_luz_abrir(0) && K.d && !K.perdido && !K.por_cerrar && !K.entrada.buffer);
    return 0;
}

int main(void) {
#ifdef _WIN32
    _putenv_s("FORMIR_VULKAN", "1");
    _putenv_s("FORMIR_RAYOS", "tarjeta");
#else
    setenv("FORMIR_VULKAN", "1", 1);
    setenv("FORMIR_RAYOS", "tarjeta", 1);
#endif
    if (!ft_luz_abrir(0) || !K.d) { ft_luz_cerrar(); return 77; }
    if (probar_perdida()) return 1;
#ifndef _WIN32
    if (probar_respaldo()) return 1;
#endif
    static float suma[64*64*13];
    struct { float bajo[3]; uint32_t desde; float alto[3]; uint32_t n; } ramas[2] = {
        {{0,0,-1},0,{1,1,0},1}, {{0,0,-1},0,{1,1,0},1}};
    float ceros[28] = {0}, normales[12] = {0,0,1,0, 0,0,1,0, 0,0,1,0};
    struct {
        float camara[16];
        uint32_t ancho, alto, van, cuantas, resto[7], opciones, otros[3];
        float estrellas, fondo[16];
    } a = {.camara={0.25f,0.25f,1,0, 0,0,-1}, .ancho=64, .alto=64};
    _Static_assert(sizeof a == AJUSTES, "ajustes de luz");
    for (unsigned modo = 0; modo < 4; modo++) {
        TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
        EXIGE(ft_luz_empezar(64, 64));
        ft_luz_solo_final(1);
        EXIGE(L.solo_final);
        EXIGE(ft_luz_ramas(ramas, 1) && ft_luz_triangulos(&t, 1));
        EXIGE(ft_luz_normales(normales, 1) && ft_luz_pintadas(ceros, 1));
        EXIGE(ft_luz_marcos(ceros, 1) && ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
        a.estrellas = modo == 1;
        a.opciones = modo == 2 ? 64 : modo == 3 ? 16 : 0;
        uint64_t antes = ft_luz_medida(12);
        a.cuantas = 8;
        if (!modo) L.por_envio = 1024;
        for (a.van = 0; a.van < 16; a.van += 8) {
            EXIGE(ft_luz_trazar(&a, 1) && K.d && ft_luz_medida(9));
            EXIGE(ft_luz_medida(12) == antes + 1 && K.programas[modo]);
        }
        EXIGE(K.tandas == 2 && (modo || K.franjas >= 2));
        EXIGE(!ft_revelar_bajar_rgb(64, 64, 16, suma, 64*64*3));
        EXIGE(!ft_luz_bajar(NULL, 64*64*13) && !ft_luz_bajar(suma, 0));
        EXIGE(!ft_luz_bajar(suma, 64*64*13-1) && !ft_luz_bajar(suma, 64*64*13+1));
        EXIGE(ft_luz_bajar(suma, 64*64*13));
        EXIGE(ft_luz_medida(88) == sizeof suma);
        for (unsigned i = 0; i < 64*64*13; i++) EXIGE(isfinite(suma[i]));
        for (unsigned i = 9; i < 64*64*13; i += 13) EXIGE(suma[i] == 16);
        t.p[2] = -1;
        a.cuantas = 2;
        EXIGE(ft_luz_cambia_triangulos(0, &t, 1) && ft_luz_trazar(&a, 1));
        EXIGE(ft_luz_medida(12) == antes + 2 && ft_luz_bajar(suma, 64*64*13));
        for (unsigned i = 9; i < 64*64*13; i += 13) EXIGE(suma[i] == 17);
    }
    // Perder el dispositivo en una tanda que reutiliza los dos árboles.
    K.f.QueueSubmit = perder;
    EXIGE(!ft_luz_trazar(&a, 1) && !K.d && !L.abierta && !L.suma.r);
    EXIGE(ft_luz_abrir(0) && K.d);
    // Probar también la ruta con copias aunque llvmpipe comparta la memoria.
    K.unificada = false;
    K.limites.minAccelerationStructureScratchOffsetAlignment = 0;
    EXIGE(ft_luz_empezar(32, 32));
    EXIGE(K.bajada.mapa && !K.cajas[LISTAS].mapa);
    EXIGE(K.bajada.propiedades & VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    // Ejercitar la invalidación también si el controlador da memoria coherente.
    K.bajada.propiedades &= ~VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    TrianguloPlano par[2] = {
        {.p={3,0,0}, .u={1,0,0}, .v={0,1,0}},
        {.id=1, .u={1,0,0}, .v={0,1,0}}};
    float dos_normales[24], pinturas[3][28] = {0};
    pinturas[1][20] = 1; // Rojo, tras los 80 bytes de Hecha.
    memcpy(dos_normales, normales, sizeof normales);
    memcpy(dos_normales+12, normales, sizeof normales);
    ramas[0].desde = ramas[1].desde = 1;
    EXIGE(ft_luz_ramas(ramas, 1) && ft_luz_triangulos(par, 1));
    EXIGE(L.lista[1].bytes == sizeof *par && ft_luz_triangulos(par, 2));
    EXIGE(ft_luz_normales(dos_normales, 2) && ft_luz_pintadas(pinturas, 2));
    EXIGE(ft_luz_marcos(ceros, 1) && ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
    EXIGE(L.lista[1].bytes == sizeof par && K.subida.mapa);
    for (unsigned i = 1; i <= LISTAS; i++)
        EXIGE(K.cajas[i].propiedades & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    a.ancho = a.alto = 32;
    a.opciones = a.van = 0;
    a.cuantas = 1;
    EXIGE(ft_luz_trazar(&a, 1) && K.d);
    EXIGE(ft_luz_medida(4) >= K.cajas[LISTAS].reserva + K.mundo.caja.reserva + K.malla.caja.reserva);
    uint64_t armados = K.armados, subidos = L.subidos[1];
    VkBuffer subida = K.subida.buffer;
    par[1].x = 1;
    EXIGE(ft_luz_cambia_triangulos(1, par+1, 1));
    EXIGE(L.subidos[1] == subidos + sizeof *par && K.subida.buffer == subida);
    EXIGE(!ft_luz_cambia_triangulos(2, par+1, 1));
    a.van++;
    EXIGE(ft_luz_trazar(&a, 1) && K.armados == armados);
    EXIGE(ft_luz_bajar(suma, 32*32*13));
    for (unsigned i = 0; i < 32*32*13; i += 13) {
        EXIGE(suma[i+9] == 2);
        EXIGE(suma[i+3] > suma[i+4]);
    }
    par[1].p[2] = -1;
    a.van++;
    EXIGE(ft_luz_cambia_triangulos(1, par+1, 1));
    EXIGE(ft_luz_trazar(&a, 1) && K.armados == armados + 1);
    // La última muestra todavía no se ha bajado.
    L.por_envio = 1u << 24;
#ifndef _WIN32
    if (!cargar()) {
        EXIGE(simular_wgpu(0));
        vk_error("presupuesto agotado en la prueba");
        EXIGE(vk_respaldo(true) && !solapado && L.por_envio == (1u << 16));
        EXIGE(ft_luz_medida(13) == 6 && ft_luz_medida(18));
        memcpy(suma, L.suma.r, L.suma.bytes);
        ft_luz_cerrar();
        for (unsigned i = 9; i < 32*32*13; i += 13) EXIGE(suma[i] == 2.5f);
        EXIGE(!vivas && !G);
        puts("Suma recuperada con wgpu simulado. Falta libwgpu_native.so para el paso real.");
        return 0;
    }
#endif
    K.propiedades.limits.maxStorageBufferRange = sizeof pinturas - 1;
    EXIGE(ft_luz_pintadas(pinturas, 3) && !K.d && L.por_envio == (1u << 16));
    EXIGE(ft_luz_bajar(suma, 32*32*13));
    for (unsigned i = 9; i < 32*32*13; i += 13) EXIGE(suma[i] == 2.5f);
    a.van++;
    EXIGE(ft_luz_trazar(&a, 1) && ft_luz_bajar(suma, 32*32*13));
    for (unsigned i = 9; i < 32*32*13; i += 13) EXIGE(suma[i] == 3);
    ft_luz_cerrar();
    puts("Cuatro programas, subida parcial, material, geometría y suma en " RESPALDO " correctos.");
    return 0;
}
#else
int main(void) {
    fprintf(stderr, "Faltan cabeceras para la prueba de luz con Vulkan 1.3.\n");
    return 77;
}
#endif
