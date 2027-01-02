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

// Ganchos sobre las funciones reales: cuentan envíos y ensucian el asa cuando fallan.
static struct {
    VkDisp f;
    PFN_vkGetPhysicalDeviceMemoryProperties2 propiedades;
    unsigned envios, intentos, arboles, sin_memoria, arbol_roto, rotas;
    bool sin_buffer, sin_union, sin_mapa, dos_tipos, sucia, perdida;
    uint32_t tipo;
    int vivas;
} gancho;

static void ensuciar(void *asa, size_t n) { memset(asa, 0xa5, n); }
// Cuenta lo que se suelta y no entrega al controlador un asa sucia.
static bool soltable(const void *asa, size_t n) {
    unsigned char sucia[8];
    ensuciar(sucia, sizeof sucia);
    if (!memcmp(asa, sucia, n)) { gancho.sucia = true; return false; }
    gancho.vivas--;
    return true;
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_enviar(VkQueue q, uint32_t n, const VkSubmitInfo *s, VkFence v) {
    gancho.envios++;
    return gancho.f.QueueSubmit(q, n, s, v);
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_crear(VkDevice d, const VkBufferCreateInfo *i, const VkAllocationCallbacks *c, VkBuffer *b) {
    if (gancho.sin_buffer) { ensuciar(b, sizeof *b); return VK_ERROR_OUT_OF_HOST_MEMORY; }
    VkResult r = gancho.f.CreateBuffer(d, i, c, b);
    if (r == VK_SUCCESS) gancho.vivas++;
    return r;
}
static VKAPI_ATTR void VKAPI_CALL gancho_destruir(VkDevice d, VkBuffer b, const VkAllocationCallbacks *c) {
    if (soltable(&b, sizeof b)) gancho.f.DestroyBuffer(d, b, c);
}
// Dos copias del mismo tipo real, para que siempre haya otro que probar.
static VKAPI_ATTR void VKAPI_CALL gancho_propiedades(VkPhysicalDevice t, VkPhysicalDeviceMemoryProperties2 *m) {
    gancho.propiedades(t, m);
    if (!gancho.dos_tipos) return;
    VkMemoryType tipo = m->memoryProperties.memoryTypes[gancho.tipo];
    m->memoryProperties.memoryTypeCount = 2;
    m->memoryProperties.memoryTypes[0] = m->memoryProperties.memoryTypes[1] = tipo;
}
static VKAPI_ATTR void VKAPI_CALL gancho_requisitos(VkDevice d, VkBuffer b, VkMemoryRequirements *r) {
    gancho.f.GetBufferMemoryRequirements(d, b, r);
    if (gancho.dos_tipos) r->memoryTypeBits = 3;
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_reservar(VkDevice d, const VkMemoryAllocateInfo *i, const VkAllocationCallbacks *c, VkDeviceMemory *m) {
    gancho.intentos++;
    if (gancho.sin_memoria) {
        gancho.sin_memoria--;
        ensuciar(m, sizeof *m);
        return gancho.perdida ? VK_ERROR_DEVICE_LOST : VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    VkMemoryAllocateInfo a = *i;
    if (gancho.dos_tipos) a.memoryTypeIndex = gancho.tipo;
    else gancho.tipo = a.memoryTypeIndex;
    VkResult r = gancho.f.AllocateMemory(d, &a, c, m);
    if (r == VK_SUCCESS) gancho.vivas++;
    return r;
}
static VKAPI_ATTR void VKAPI_CALL gancho_liberar(VkDevice d, VkDeviceMemory m, const VkAllocationCallbacks *c) {
    if (soltable(&m, sizeof m)) gancho.f.FreeMemory(d, m, c);
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_unir(VkDevice d, VkBuffer b, VkDeviceMemory m, VkDeviceSize o) {
    return gancho.sin_union ? VK_ERROR_OUT_OF_DEVICE_MEMORY : gancho.f.BindBufferMemory(d, b, m, o);
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_mapear(VkDevice d, VkDeviceMemory m, VkDeviceSize o, VkDeviceSize n, VkMemoryMapFlags f, void **p) {
    if (gancho.sin_mapa) { ensuciar(p, sizeof *p); return VK_ERROR_MEMORY_MAP_FAILED; }
    VkResult r = gancho.f.MapMemory(d, m, o, n, f, p);
    if (r == VK_SUCCESS) gancho.vivas++;
    return r;
}
static VKAPI_ATTR void VKAPI_CALL gancho_desmapear(VkDevice d, VkDeviceMemory m) {
    gancho.vivas--;
    gancho.f.UnmapMemory(d, m);
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_crear_arbol(VkDevice d, const VkAccelerationStructureCreateInfoKHR *i,
                                                    const VkAllocationCallbacks *c, VkAccelerationStructureKHR *a) {
    if (++gancho.arboles == gancho.arbol_roto) { ensuciar(a, sizeof *a); return VK_ERROR_OUT_OF_HOST_MEMORY; }
    VkResult r = gancho.f.CreateAccelerationStructureKHR(d, i, c, a);
    if (r == VK_SUCCESS) gancho.vivas++;
    return r;
}
static VKAPI_ATTR void VKAPI_CALL gancho_destruir_arbol(VkDevice d, VkAccelerationStructureKHR a, const VkAllocationCallbacks *c) {
    if (soltable(&a, sizeof a)) gancho.f.DestroyAccelerationStructureKHR(d, a, c);
}
// El asa debe llegar nula y se ensucia al fallar.
static VkResult gancho_romper(void *asa, size_t n) {
    static const unsigned char nula[8];
    gancho.rotas++;
    if (memcmp(asa, nula, n)) gancho.sucia = true;
    ensuciar(asa, n);
    return VK_ERROR_OUT_OF_HOST_MEMORY;
}
#define GANCHO_SOLTAR(Asa) \
static VKAPI_ATTR void VKAPI_CALL gancho_soltar_##Asa(VkDevice d, Vk##Asa a, const VkAllocationCallbacks *c) { \
    if (soltable(&a, sizeof a)) gancho.f.Destroy##Asa(d, a, c); \
}
#define GANCHO_ROMPER(Asa) \
static VKAPI_ATTR VkResult VKAPI_CALL gancho_romper_##Asa(VkDevice d, const Vk##Asa##CreateInfo *i, \
                                                         const VkAllocationCallbacks *c, Vk##Asa *a) { \
    (void)d; (void)i; (void)c; \
    return gancho_romper(a, sizeof *a); \
} \
GANCHO_SOLTAR(Asa)
GANCHO_ROMPER(DescriptorSetLayout)
GANCHO_ROMPER(PipelineLayout)
GANCHO_ROMPER(DescriptorPool)
GANCHO_ROMPER(CommandPool)
GANCHO_ROMPER(Fence)
GANCHO_SOLTAR(Pipeline)
#undef GANCHO_ROMPER
#undef GANCHO_SOLTAR
static VKAPI_ATTR VkResult VKAPI_CALL gancho_romper_programa(VkDevice d, VkPipelineCache k, uint32_t n,
        const VkComputePipelineCreateInfo *i, const VkAllocationCallbacks *c, VkPipeline *p) {
    (void)d; (void)k; (void)n; (void)i; (void)c;
    return gancho_romper(p, sizeof *p);
}
static PFN_vkDestroyInstance destruir_real;
static VKAPI_ATTR VkResult VKAPI_CALL gancho_romper_instancia(const VkInstanceCreateInfo *i,
        const VkAllocationCallbacks *c, VkInstance *a) {
    (void)i; (void)c;
    return gancho_romper(a, sizeof *a);
}
static VKAPI_ATTR void VKAPI_CALL gancho_soltar_instancia(VkInstance a, const VkAllocationCallbacks *c) {
    if (soltable(&a, sizeof a)) destruir_real(a, c);
}
static VKAPI_ATTR VkResult VKAPI_CALL gancho_romper_dispositivo(VkPhysicalDevice t, const VkDeviceCreateInfo *i,
        const VkAllocationCallbacks *c, VkDevice *d) {
    (void)t; (void)i; (void)c;
    return gancho_romper(d, sizeof *d);
}
static void enganchar(void) {
    memset(&gancho, 0, sizeof gancho);
    gancho.f = K.f;
    gancho.propiedades = K.memoria;
    K.memoria = gancho_propiedades;
    K.f.QueueSubmit = gancho_enviar;
    K.f.CreateBuffer = gancho_crear;
    K.f.DestroyBuffer = gancho_destruir;
    K.f.GetBufferMemoryRequirements = gancho_requisitos;
    K.f.AllocateMemory = gancho_reservar;
    K.f.FreeMemory = gancho_liberar;
    K.f.BindBufferMemory = gancho_unir;
    K.f.MapMemory = gancho_mapear;
    K.f.UnmapMemory = gancho_desmapear;
    K.f.CreateAccelerationStructureKHR = gancho_crear_arbol;
    K.f.DestroyAccelerationStructureKHR = gancho_destruir_arbol;
    K.f.DestroyDescriptorSetLayout = gancho_soltar_DescriptorSetLayout;
    K.f.DestroyPipelineLayout = gancho_soltar_PipelineLayout;
    K.f.DestroyDescriptorPool = gancho_soltar_DescriptorPool;
    K.f.DestroyPipeline = gancho_soltar_Pipeline;
    K.f.DestroyCommandPool = gancho_soltar_CommandPool;
    K.f.DestroyFence = gancho_soltar_Fence;
}
static void desenganchar(void) {
    K.f = gancho.f;
    K.memoria = gancho.propiedades;
}
static uint64_t reservado_total(void) {
    uint64_t n = 0;
    for (unsigned h = 0; h < VK_MAX_MEMORY_HEAPS; h++) n += K.reservado[h];
    return n;
}
static bool caja_vacia(const VkCaja *c) { return !c->buffer && !c->memoria && !c->mapa && !c->reserva && !c->bytes; }
static bool arboles_vacios(void) {
    return !K.malla.arbol && !K.mundo.arbol && caja_vacia(&K.malla.caja) && caja_vacia(&K.mundo.caja) &&
           caja_vacia(&K.entrada) && caja_vacia(&K.auxiliar);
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

// En Windows el respaldo es el Direct3D 12 real; en Linux, wgpu simulado.
static bool preparar_respaldo(void) {
    TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
    if (!ft_luz_empezar(4, 4) || !ft_luz_triangulos(&t, 1)) return false;
#ifndef _WIN32
    if (!simular_wgpu(0)) return false;
#endif
    enganchar();
    return true;
}
static bool respaldo_limpio(void) {
    if (K.d || !L.abierta || gancho.sucia) return false;
#ifdef _WIN32
    return G.disp && L.suma.r;
#else
    return G && !solapado;
#endif
}
static bool reabrir_vulkan(void) {
    // Con el respaldo abierto, ft_luz_abrir lo conservaría.
    ft_luz_cerrar();
    if (!ft_luz_abrir(0) || !K.d) return false;
#ifdef _WIN32
    return !G.disp;
#else
    return !G && !vivas;
#endif
}

// Un asa sucia tras fallar tampoco impide el respaldo.
static int probar_respaldo_sucio(void) {
    EXIGE(preparar_respaldo());
    gancho.sin_buffer = true;
    float normales[12] = {0};
    EXIGE(ft_luz_normales(normales, 1) && respaldo_limpio());
    EXIGE(reabrir_vulkan());
    EXIGE(preparar_respaldo());
    gancho.arbol_roto = 2;
    EXIGE(!vk_armar() && vk_respaldo(true) && respaldo_limpio());
    EXIGE(reabrir_vulkan());
    EXIGE(preparar_respaldo());
    if (K.programas[0]) {
        K.f.DestroyPipeline(K.d, K.programas[0], NULL);
        K.programas[0] = VK_NULL_HANDLE;
    }
    K.f.CreateComputePipelines = gancho_romper_programa;
    ensuciar(&K.programas[0], sizeof K.programas[0]);
    EXIGE(!vk_programa(0) && gancho.rotas == 1 && !gancho.sucia && !K.programas[0]);
    EXIGE(vk_respaldo(true) && respaldo_limpio());
    EXIGE(reabrir_vulkan());
    return 0;
}

static bool preparar_abrir_roto(void) {
    ft_luz_cerrar();
    memset(&gancho, 0, sizeof gancho);
    return vk_cargar();
}

// CreateInstance y CreateDevice reciben el asa nula y la dejan nula si fallan.
static int probar_abrir(void) {
    EXIGE(preparar_abrir_roto());
    destruir_real = K.destruir;
    I.CreateInstance = gancho_romper_instancia;
    K.destruir = gancho_soltar_instancia;
    ensuciar(&K.instancia, sizeof K.instancia);
    EXIGE(!vk_abrir() && gancho.rotas == 1 && !gancho.sucia && !K.instancia);
    vk_cerrar();
    EXIGE(!gancho.sucia && ft_luz_abrir(0) && K.d);
    EXIGE(preparar_abrir_roto());
    I.CreateDevice = gancho_romper_dispositivo;
    ensuciar(&K.d, sizeof K.d);
    EXIGE(!vk_abrir() && gancho.rotas == 1 && !gancho.sucia && !K.d);
    vk_cerrar();
    EXIGE(!gancho.sucia && ft_luz_abrir(0) && K.d);
    for (unsigned i = 0; i < 2; i++) {
        EXIGE(preparar_respaldo());
        desenganchar();
        K.f.DestroyFence(K.d, K.valla, NULL);
        K.f.DestroyCommandPool(K.d, K.ordenes, NULL);
        K.valla = VK_NULL_HANDLE;
        K.ordenes = VK_NULL_HANDLE;
        K.orden = VK_NULL_HANDLE;
        enganchar();
        if (i == 0) {
            K.f.CreateCommandPool = gancho_romper_CommandPool;
            ensuciar(&K.ordenes, sizeof K.ordenes);
        } else {
            K.f.CreateFence = gancho_romper_Fence;
            ensuciar(&K.valla, sizeof K.valla);
        }
        EXIGE(!vk_ordenes() && gancho.rotas == 1 && !gancho.sucia);
        EXIGE(!K.ordenes == (i == 0) && !K.valla);
        EXIGE(vk_respaldo(false) && respaldo_limpio());
        EXIGE(reabrir_vulkan());
    }
    return 0;
}

// Cada creación de vk_enlaces recibe el asa nula y la deja nula si falla.
static int probar_enlaces(void) {
    for (unsigned i = 0; i < 3; i++) {
        K.f.DestroyDescriptorPool(K.d, K.enlaces, NULL);
        K.f.DestroyPipelineLayout(K.d, K.firma, NULL);
        K.f.DestroyDescriptorSetLayout(K.d, K.forma, NULL);
        K.enlaces = VK_NULL_HANDLE;
        K.grupo = VK_NULL_HANDLE;
        K.firma = VK_NULL_HANDLE;
        K.forma = VK_NULL_HANDLE;
        enganchar();
        if (i == 0) {
            K.f.CreateDescriptorSetLayout = gancho_romper_DescriptorSetLayout;
            ensuciar(&K.forma, sizeof K.forma);
        } else if (i == 1) {
            K.f.CreatePipelineLayout = gancho_romper_PipelineLayout;
            ensuciar(&K.firma, sizeof K.firma);
        } else {
            K.f.CreateDescriptorPool = gancho_romper_DescriptorPool;
            ensuciar(&K.enlaces, sizeof K.enlaces);
        }
        EXIGE(!vk_enlaces() && gancho.rotas == 1 && !gancho.sucia);
        EXIGE(!K.forma == (i == 0) && !K.firma == (i <= 1) && !K.enlaces);
        ft_luz_cerrar();
        EXIGE(!gancho.sucia && ft_luz_abrir(0) && K.d);
    }
    return 0;
}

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

static int probar_asas(void) {
    const VkBufferUsageFlags uso = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    VkCaja c = {0};
    VkArbol vacio = {0};
    enganchar();
    vk_soltar(&c);
    vk_soltar_arbol(&vacio);
    EXIGE(caja_vacia(&c) && !vacio.arbol && !gancho.vivas);
    EXIGE(vk_caja(&c, 256, uso, VK_SUBIDA) && gancho.vivas == 3);
    vk_soltar(&c);
    uint64_t antes = reservado_total();
    gancho.dos_tipos = true;

    gancho.sin_buffer = true;
    EXIGE(!vk_caja(&c, 256, uso, VK_SUBIDA) && caja_vacia(&c));
    gancho.sin_buffer = false;
    // Falla el primer tipo y sirve el último.
    gancho.intentos = 0;
    gancho.sin_memoria = 1;
    EXIGE(vk_caja(&c, 256, uso, VK_SUBIDA) && gancho.intentos == 2 && c.memoria && c.mapa);
    EXIGE(gancho.vivas == 3 && reservado_total() == antes + c.reserva);
    vk_soltar(&c);
    // Fallan todos.
    gancho.intentos = 0;
    gancho.sin_memoria = 2;
    EXIGE(!vk_caja(&c, 256, uso, VK_SUBIDA) && gancho.intentos == 2 && caja_vacia(&c));
    // Una memoria ya válida no se pisa con otra reserva.
    VkMemoryAllocateInfo previa = {.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize=256, .memoryTypeIndex=gancho.tipo};
    EXIGE(VK_BIEN(K.f.AllocateMemory(K.d, &previa, NULL, &c.memoria)));
    gancho.intentos = 0;
    EXIGE(!vk_caja(&c, 256, uso, VK_SUBIDA) && !gancho.intentos && caja_vacia(&c));
    EXIGE(!gancho.vivas);
    // Si falla la unión o el mapa no se prueba otro tipo.
    gancho.intentos = 0;
    gancho.sin_union = true;
    EXIGE(!vk_caja(&c, 256, uso, VK_SUBIDA) && gancho.intentos == 1 && caja_vacia(&c));
    gancho.sin_union = false;
    gancho.intentos = 0;
    gancho.sin_mapa = true;
    EXIGE(!vk_caja(&c, 256, uso, VK_SUBIDA) && gancho.intentos == 1 && caja_vacia(&c));
    gancho.sin_mapa = false;
    // Perder el dispositivo corta los intentos.
    gancho.intentos = 0;
    gancho.sin_memoria = 2;
    gancho.perdida = true;
    EXIGE(!vk_caja(&c, 256, uso, VK_SUBIDA) && gancho.intentos == 1 && K.perdido && caja_vacia(&c));
    K.perdido = gancho.perdida = gancho.dos_tipos = false;
    gancho.sin_memoria = 0;
    EXIGE(!gancho.sucia && !gancho.vivas && reservado_total() == antes);

    // Árboles: sin triángulos, por encima del límite y con cada estructura rota.
    // Los dos primeros se rechazan antes de reservar nada.
    EXIGE(ft_luz_empezar(4, 4));
    gancho.intentos = 0;
    motivo[0] = 0;
    EXIGE(!vk_armar() && strstr(motivo, "fuera de rango") && !gancho.intentos && arboles_vacios());
    TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
    EXIGE(ft_luz_triangulos(&t, 1));
    uint64_t limite = K.limites.maxPrimitiveCount;
    K.limites.maxPrimitiveCount = 0;
    gancho.intentos = 0;
    motivo[0] = 0;
    EXIGE(!vk_armar() && strstr(motivo, "fuera de rango") && !gancho.intentos && arboles_vacios());
    K.limites.maxPrimitiveCount = limite;
    K.unificada = false;
    // Reservar antes la subida para que no altere la cuenta.
    VkCaja sin_mapa = {0};
    EXIGE(vk_destino(&sin_mapa, 0, 4096));
    antes = reservado_total();
    int vivas_antes = gancho.vivas;
    for (unsigned i = 1; i <= 2; i++) {
        gancho.arboles = 0;
        gancho.arbol_roto = i;
        EXIGE(!vk_armar() && gancho.arboles == i && arboles_vacios() && K.cambio);
        EXIGE(!gancho.sucia && gancho.vivas == vivas_antes && reservado_total() == antes);
    }
    gancho.arbol_roto = 0;
    EXIGE(vk_armar() && K.malla.arbol && K.mundo.arbol && !K.cambio);
    desenganchar();
    ft_luz_cerrar();
    EXIGE(ft_luz_abrir(0) && K.d);
    return 0;
}

// Llena la suma en la tarjeta y ensucia la copia de bajada.
static bool llenar_suma(float base) {
    float *p = vk_destino(&K.cajas[LISTAS], 0, L.suma.bytes);
    if (!p) return false;
    for (size_t i = 0; i < L.suma.bytes / 4; i++) p[i] = base + (float)i;
    memset(L.suma.r, 0xff, L.suma.bytes);
    return vk_subir(&K.cajas[LISTAS], 0, L.suma.bytes);
}

static int probar_tramos(void) {
    enum { N = 4*4*13 };
    float out[N];
    K.unificada = false;
    EXIGE(ft_luz_empezar(4, 4) && K.bajada.mapa && llenar_suma(1));
    enganchar();
    // Los tramos vacíos o fuera de rango no bajan nada.
    EXIGE(!ft_luz_bajar_desde(0, NULL, 1, 0) && !ft_luz_bajar_desde(0, out, 0, 0));
    EXIGE(!ft_luz_bajar_desde(N, out, 1, 0) && !ft_luz_bajar_desde(N + 1, out, 1, 0));
    EXIGE(!ft_luz_bajar_desde(UINT64_MAX, out, 1, 0) && !ft_luz_bajar_desde(N - 1, out, 2, 0));
    EXIGE(!ft_luz_bajar_desde(1, out, SIZE_MAX, 0) && !gancho.envios);
    // Empezar por el final y bajar una sola vez.
    EXIGE(ft_luz_bajar_desde(N - 1, out, 1, 0) && out[0] == N && gancho.envios == 1);
    EXIGE(ft_luz_bajar_desde(13, out, 26, 0) && out[0] == 14 && out[25] == 39);
    EXIGE(ft_luz_bajar_desde(0, out, N, 1) && out[0] == 1 && out[N - 1] == N);
    EXIGE(ft_luz_bajar_desde(0, out, 1, 0) && gancho.envios == 1);
    // Otro cuadro del mismo tamaño vuelve a bajar.
    EXIGE(ft_luz_empezar(4, 4) && llenar_suma(100));
    gancho.envios = 0;
    EXIGE(ft_luz_bajar_desde(5, out, 2, 1) && out[0] == 105 && out[1] == 106 && gancho.envios == 1);
    // El cuadro más pequeño.
    EXIGE(ft_luz_empezar(1, 1) && llenar_suma(7));
    gancho.envios = 0;
    EXIGE(ft_luz_bajar_desde(12, out, 1, 0) && out[0] == 19);
    EXIGE(ft_luz_bajar_desde(0, out, 13, 1) && out[0] == 7 && gancho.envios == 1);
    // Si falla la bajada de un tramo intermedio se descarta el cuadro.
    EXIGE(ft_luz_empezar(1, 1));
    desenganchar();
    K.f.QueueSubmit = perder;
    EXIGE(!ft_luz_bajar_desde(3, out, 1, 0) && !K.d && !L.abierta && !L.suma.r);
    EXIGE(!ft_luz_bajar_desde(0, out, 1, 0));
    EXIGE(ft_luz_abrir(0) && K.d);
    return 0;
}

// Con el costo pedido cada envío lleva sus dos marcas y la suma no cambia. Apagado no queda nada.
static int probar_marcas(void) {
    static float sumas[3][32*32*13];
    struct { float bajo[3]; uint32_t desde; float alto[3]; uint32_t n; } rama = {{0,0,-1},0,{1,1,0},1};
    float ceros[28] = {0}, normales[12] = {0,0,1,0, 0,0,1,0, 0,0,1,0};
    TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
    uint32_t a[AJUSTES / 4] = {[16]=32, [17]=32, [19]=8};
    float camara[7] = {0.25f,0.25f,1,0, 0,0,-1};
    memcpy(a, camara, sizeof camara);
    for (int vez = 0; vez < 3; vez++) {
        ft_luz_marcas(vez == 1);
        EXIGE(ft_luz_abrir(0) && K.d && ft_luz_empezar(32, 32));
        EXIGE(ft_luz_ramas(&rama, 1) && ft_luz_triangulos(&t, 1) && ft_luz_normales(normales, 1));
        EXIGE(ft_luz_pintadas(ceros, 1) && ft_luz_marcos(ceros, 1) && ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
        L.por_envio = 1024;
        EXIGE(ft_luz_trazar(a, 1) && K.d && ft_luz_bajar(sumas[vez], 32*32*13));
        EXIGE(!memcmp(sumas[vez], sumas[0], sizeof sumas[0]));
        if (vez != 1) { EXIGE(!K.reloj.par && !ft_luz_medida(100) && !ft_luz_medida(101)); continue; }
        if (!K.reloj.par) { puts("La cola no da marcas: el costo sigue con la pared."); EXIGE(!ft_luz_medida(100)); continue; }
        EXIGE(ft_luz_medida(100) == 1 && L.envios > 1 && ft_luz_medida(38) == L.envios);
        EXIGE(ft_luz_medida(101) > 0 && ft_luz_medida(101) <= ft_luz_medida(104));
        printf("Marcas de Vulkan: %u envíos, tarjeta %u us, pared %u us\n", (unsigned)L.envios,
               (unsigned)ft_luz_medida(101), (unsigned)ft_luz_medida(104));
        // Un envío sin marcas invalida el total en vez de darlo corto.
        VkQueryPool par = K.reloj.par;
        K.reloj.par = VK_NULL_HANDLE;
        EXIGE(ft_luz_trazar(a, 1) && !ft_luz_medida(100));
        K.reloj.par = par;
    }
    ft_luz_cerrar();
    EXIGE(ft_luz_abrir(0) && K.d);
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
    if (probar_perdida() || probar_asas() || probar_enlaces() || probar_abrir() || probar_tramos() || probar_marcas()) return 1;
#ifndef _WIN32
    if (probar_respaldo()) return 1;
#endif
    if (probar_respaldo_sucio()) return 1;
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
    for (unsigned modo = 0; modo < 5; modo++) {
        TrianguloPlano t = {.u={1,0,0}, .v={0,1,0}};
        EXIGE(ft_luz_empezar(64, 64));
        ft_luz_solo_final(1);
        EXIGE(L.solo_final);
        EXIGE(ft_luz_ramas(ramas, 1) && ft_luz_triangulos(&t, 1));
        EXIGE(ft_luz_normales(normales, 1) && ft_luz_pintadas(ceros, 1));
        EXIGE(ft_luz_marcos(ceros, 1) && ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
        if (modo == 4) {
            // Una tinta sin imágenes, y los puntos por trozos y en orden.
            uint32_t banco[32] = {2, 0, 2, 0, 0, 0, 4, 8};
            EXIGE(!ft_luz_imagen(40, banco, 12) && !ft_luz_imagen(24, banco, 32) && ft_luz_imagen(40, banco, 32));
            EXIGE(!ft_luz_medida(91) && !ft_luz_imagen_trozo(33, ceros, 16) && ft_luz_imagen_trozo(32, ceros, 16));
            EXIGE(!ft_luz_medida(91) && ft_luz_imagen_trozo(36, ceros, 16) && ft_luz_medida(91) && !ft_luz_imagen_trozo(40, ceros, 4));
        }
        a.estrellas = modo == 1;
        a.opciones = modo == 4 ? CON_IMAGEN : modo == 2 ? 64 : modo == 3 ? 16 : 0;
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
    float tramo;
    EXIGE(ft_luz_bajar_desde(9, &tramo, 1, 0) && tramo == 1);
    EXIGE(ft_luz_medida(4) >= K.cajas[LISTAS].reserva + K.mundo.caja.reserva + K.malla.caja.reserva);
    uint64_t armados = K.armados, subidos = L.subidos[1];
    VkBuffer subida = K.subida.buffer;
    par[1].x = 1;
    EXIGE(ft_luz_cambia_triangulos(1, par+1, 1));
    EXIGE(L.subidos[1] == subidos + sizeof *par && K.subida.buffer == subida);
    EXIGE(!ft_luz_cambia_triangulos(2, par+1, 1));
    a.van++;
    EXIGE(ft_luz_trazar(&a, 1) && K.armados == armados);
    // Trazar otra vez obliga a bajar de nuevo.
    EXIGE(ft_luz_bajar_desde(9, &tramo, 1, 0) && tramo == 2);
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
    puts("Cinco programas, subida parcial, material, geometría y suma en " RESPALDO " correctos.");
    return 0;
}
#else
int main(void) {
    fprintf(stderr, "Faltan cabeceras para la prueba de luz con Vulkan 1.3.\n");
    return 77;
}
#endif
