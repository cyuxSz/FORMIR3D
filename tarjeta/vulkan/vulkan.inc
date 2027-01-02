// Vulkan 1.3, una cola de cómputo y un solo envío pendiente como máximo.
#include "funciones.inc"

// El mundo sustituye a las ramas. Los volúmenes viajan en marcos.
enum { VK_LUZ_AJUSTES = LISTAS + 1, VK_LUZ_AZUL, VK_LUZ_ENLACES };
_Static_assert(LISTAS == 7 && AJUSTES == 48 * sizeof(uint32_t), "enlaces de camino.inc");

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memoria;
    VkDeviceAddress direccion;
    VkDeviceSize reserva, bytes;
    uint32_t heap;
    VkMemoryPropertyFlags propiedades;
    void *mapa;
} VkCaja;

typedef struct {
    VkCaja caja;
    VkAccelerationStructureKHR arbol;
} VkArbol;

static struct {
    void *lib;
    VkInstance instancia;
    PFN_vkDestroyInstance destruir;
    PFN_vkGetPhysicalDeviceMemoryProperties2 memoria;
    VkPhysicalDevice tarjeta;
    VkPhysicalDeviceProperties propiedades;
    VkPhysicalDeviceAccelerationStructurePropertiesKHR limites;
    VkDevice d, por_cerrar;
    bool perdido;
    VkDisp f;
    VkQueue cola;
    VkCommandPool ordenes;
    VkCommandBuffer orden;
    VkFence valla;
    uint64_t reservado[VK_MAX_MEMORY_HEAPS];
    bool local[VK_MAX_MEMORY_HEAPS];
    VkCaja cajas[VK_LUZ_ENLACES], subida, bajada, entrada, auxiliar;
    bool unificada;
    bool al_dia; // La suma ya se bajó y no ha cambiado desde entonces.
    VkArbol malla, mundo;
    size_t triangulos;
    bool cambio;
    uint64_t armados, armar_us, temporal;
    VkDescriptorSetLayout forma;
    VkDescriptorPool enlaces;
    VkDescriptorSet grupo;
    VkPipelineLayout firma;
    VkPipeline programas[5];
    unsigned modo, tandas, franjas, ocio;
    uint32_t familia;
    // Solo con el reloj pedido y si la cola sabe medir.
    struct {
        VkQueryPool par;
        uint64_t mascara, fin;
        bool sigue;
        PFN_vkCreateQueryPool CreateQueryPool;
        PFN_vkDestroyQueryPool DestroyQueryPool;
        PFN_vkCmdResetQueryPool CmdResetQueryPool;
        PFN_vkCmdWriteTimestamp CmdWriteTimestamp;
        PFN_vkGetQueryPoolResults GetQueryPoolResults;
    } reloj;
} K;

static struct {
    PFN_vkCreateInstance CreateInstance;
    PFN_vkEnumeratePhysicalDevices EnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceProperties2 GetPhysicalDeviceProperties2;
    PFN_vkGetPhysicalDeviceFeatures2 GetPhysicalDeviceFeatures2;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties GetPhysicalDeviceQueueFamilyProperties;
    PFN_vkEnumerateDeviceExtensionProperties EnumerateDeviceExtensionProperties;
    PFN_vkCreateDevice CreateDevice;
    PFN_vkGetDeviceProcAddr GetDeviceProcAddr;
} I;

static bool vk_error(const char *texto) {
    snprintf(motivo, sizeof motivo, "%s", texto);
    return false;
}
static bool vk_resultado(VkResult r, const char *que) {
    if (r == VK_SUCCESS) return true;
    if (r == VK_ERROR_DEVICE_LOST) K.perdido = true;
    const char *detalle = r == VK_ERROR_INCOMPATIBLE_DRIVER ? "controlador incompatible con Vulkan 1.3" :
                          r == VK_ERROR_OUT_OF_DEVICE_MEMORY ? "memoria de tarjeta insuficiente" :
                          r == VK_ERROR_OUT_OF_HOST_MEMORY ? "memoria del sistema insuficiente" :
                          r == VK_ERROR_DEVICE_LOST ? "se perdió el dispositivo" : "fallo de Vulkan";
    snprintf(motivo, sizeof motivo, "%s en %s (VkResult %d)", detalle, que, (int)r);
    return false;
}
#define VK_BIEN(expr) vk_resultado((expr), #expr)
// Tras un fallo Vulkan deja el asa indefinida: se anula antes de crearla y otra vez si falla.
#define VK_CREAR(asa, expr) \
    ((asa) = VK_NULL_HANDLE, vk_resultado((expr), #expr) || ((asa) = VK_NULL_HANDLE, false))

static void vk_soltar(VkCaja *c) {
    if (c->mapa) K.f.UnmapMemory(K.d, c->memoria);
    if (c->buffer) K.f.DestroyBuffer(K.d, c->buffer, NULL);
    if (c->memoria) K.f.FreeMemory(K.d, c->memoria, NULL);
    K.reservado[c->heap] -= c->reserva;
    *c = (VkCaja){0};
}
static void vk_soltar_arbol(VkArbol *a) {
    if (a->arbol) K.f.DestroyAccelerationStructureKHR(K.d, a->arbol, NULL);
    a->arbol = VK_NULL_HANDLE;
    vk_soltar(&a->caja);
}
static void vk_cerrar(void) {
    // Si ni la valla ni la cola respondieron, conservar todo el envío.
    if (K.por_cerrar) {
        K.d = K.por_cerrar;
        VkResult r = K.f.DeviceWaitIdle(K.d);
        if (!vk_resultado(r, "vkDeviceWaitIdle") && r != VK_ERROR_DEVICE_LOST) {
            K.d = VK_NULL_HANDLE;
            return;
        }
    }
    if (K.ordenes) K.f.DestroyCommandPool(K.d, K.ordenes, NULL);
    if (K.valla) K.f.DestroyFence(K.d, K.valla, NULL);
    if (K.reloj.par) K.reloj.DestroyQueryPool(K.d, K.reloj.par, NULL);
    for (unsigned i = 0; i < 5; i++)
        if (K.programas[i]) K.f.DestroyPipeline(K.d, K.programas[i], NULL);
    if (K.enlaces) K.f.DestroyDescriptorPool(K.d, K.enlaces, NULL);
    if (K.firma) K.f.DestroyPipelineLayout(K.d, K.firma, NULL);
    if (K.forma) K.f.DestroyDescriptorSetLayout(K.d, K.forma, NULL);
    vk_soltar_arbol(&K.mundo);
    vk_soltar_arbol(&K.malla);
    for (unsigned i = 0; i < VK_LUZ_ENLACES; i++) vk_soltar(&K.cajas[i]);
    vk_soltar(&K.entrada);
    vk_soltar(&K.auxiliar);
    vk_soltar(&K.subida);
    vk_soltar(&K.bajada);
    if (K.d && K.f.DestroyDevice) K.f.DestroyDevice(K.d, NULL);
    if (K.instancia) K.destruir(K.instancia, NULL);
#ifdef _WIN32
    if (K.lib) FreeLibrary(K.lib);
#else
    if (K.lib) dlclose(K.lib);
#endif
    memset(&K, 0, sizeof K);
}

static bool vk_ordenes(void) {
    VkCommandPoolCreateInfo pool = {.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex=K.familia, .flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
    if (!VK_CREAR(K.ordenes, K.f.CreateCommandPool(K.d, &pool, NULL, &K.ordenes))) return false;
    VkCommandBufferAllocateInfo cmd = {.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=K.ordenes, .level=VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount=1};
    VkFenceCreateInfo fence = {.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    return VK_BIEN(K.f.AllocateCommandBuffers(K.d, &cmd, &K.orden)) &&
           VK_CREAR(K.valla, K.f.CreateFence(K.d, &fence, NULL, &K.valla));
}

// Dos marcas del propio aparato por envío. Si no se puede, el informe sigue con la pared y lo dice.
static void vk_abrir_reloj(PFN_vkGetDeviceProcAddr pide, uint32_t bits) {
    if (!reloj.pedir || !bits || !(K.propiedades.limits.timestampPeriod > 0)) return;
#define PIDE(n) K.reloj.n = (PFN_vk##n)pide(K.d, "vk" #n); if (!K.reloj.n) return
    PIDE(CreateQueryPool);
    PIDE(DestroyQueryPool);
    PIDE(CmdResetQueryPool);
    PIDE(CmdWriteTimestamp);
    PIDE(GetQueryPoolResults);
#undef PIDE
    K.reloj.mascara = bits >= 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
    VkQueryPoolCreateInfo q = {.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType=VK_QUERY_TYPE_TIMESTAMP, .queryCount=2};
    if (K.reloj.CreateQueryPool(K.d, &q, NULL, &K.reloj.par) != VK_SUCCESS) K.reloj.par = VK_NULL_HANDLE;
}
static void vk_marcar(unsigned i) {
    if (!K.reloj.par || !envios.medir) return;
    if (!i) K.reloj.CmdResetQueryPool(K.orden, K.reloj.par, 0, 2);
    K.reloj.CmdWriteTimestamp(K.orden, i ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, K.reloj.par, i);
}
// Se lee tras la valla de ese envío. La máscara cubre los relojes que dan la vuelta.
static void vk_sumar_marcas(void) {
    if (!reloj.pedir || !envios.medir) return;
    uint64_t p[2];
    if (!K.reloj.par || K.reloj.GetQueryPoolResults(K.d, K.reloj.par, 0, 2, sizeof p, p, sizeof *p,
                                                  VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) {
        reloj.parcial = true;
        return;
    }
    double us = K.propiedades.limits.timestampPeriod / 1000.0;
    if (K.reloj.sigue) reloj.huecos += ((p[0] - K.reloj.fin) & K.reloj.mascara) * us;
    reloj.activo += ((p[1] - p[0]) & K.reloj.mascara) * us;
    reloj.medidos++;
    K.reloj.fin = p[1];
    K.reloj.sigue = true;
}

static bool vk_cargar(void) {
    if (K.lib) return true;
#ifdef _WIN32
    K.lib = LoadLibraryExW(L"vulkan-1.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!K.lib) return vk_error("falta vulkan-1.dll en System32");
#define VK_BUSCAR(n) GetProcAddress(K.lib, n)
#else
    K.lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!K.lib) return vk_error("falta libvulkan.so.1");
#define VK_BUSCAR(n) dlsym(K.lib, n)
#endif
#define SIMBOLO(n) I.n = (PFN_vk##n)VK_BUSCAR("vk" #n); \
    if (!I.n) return vk_error("falta vk" #n)
    SIMBOLO(CreateInstance);
    K.destruir = (PFN_vkDestroyInstance)VK_BUSCAR("vkDestroyInstance");
    if (!K.destruir) return vk_error("falta vkDestroyInstance");
    SIMBOLO(EnumeratePhysicalDevices);
    SIMBOLO(GetPhysicalDeviceProperties2);
    SIMBOLO(GetPhysicalDeviceFeatures2);
    SIMBOLO(GetPhysicalDeviceQueueFamilyProperties);
    K.memoria = (PFN_vkGetPhysicalDeviceMemoryProperties2)VK_BUSCAR("vkGetPhysicalDeviceMemoryProperties2");
    if (!K.memoria) return vk_error("falta vkGetPhysicalDeviceMemoryProperties2");
    SIMBOLO(EnumerateDeviceExtensionProperties);
    SIMBOLO(CreateDevice);
    SIMBOLO(GetDeviceProcAddr);
#undef SIMBOLO
#undef VK_BUSCAR
    return true;
}

static bool vk_abrir(void) {
    if (K.por_cerrar) {
        vk_cerrar();
        if (K.por_cerrar) return false;
    }
    if (!vk_cargar()) return false;
    PFN_vkCreateInstance CreateInstance = I.CreateInstance;
    PFN_vkEnumeratePhysicalDevices EnumeratePhysicalDevices = I.EnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceProperties2 GetPhysicalDeviceProperties2 = I.GetPhysicalDeviceProperties2;
    PFN_vkGetPhysicalDeviceFeatures2 GetPhysicalDeviceFeatures2 = I.GetPhysicalDeviceFeatures2;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties GetPhysicalDeviceQueueFamilyProperties =
        I.GetPhysicalDeviceQueueFamilyProperties;
    PFN_vkEnumerateDeviceExtensionProperties EnumerateDeviceExtensionProperties =
        I.EnumerateDeviceExtensionProperties;
    PFN_vkCreateDevice CreateDevice = I.CreateDevice;
    PFN_vkGetDeviceProcAddr GetDeviceProcAddr = I.GetDeviceProcAddr;
    VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName="Formir", .apiVersion=VK_API_VERSION_1_3};
    VkInstanceCreateInfo ici = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo=&app};
    if (!VK_CREAR(K.instancia, CreateInstance(&ici, NULL, &K.instancia))) return false;
    const char *ext[] = {VK_KHR_RAY_QUERY_EXTENSION_NAME, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME};
    uint32_t n = 0, familia = 0, bits = 0;
    if (!VK_BIEN(EnumeratePhysicalDevices(K.instancia, &n, NULL)) || !n)
        return vk_error("no hay tarjetas Vulkan");
    VkPhysicalDevice *lista = calloc(n, sizeof *lista);
    if (!lista) return vk_error("sin memoria para enumerar las tarjetas");
    if (!VK_BIEN(EnumeratePhysicalDevices(K.instancia, &n, lista))) { free(lista); return false; }
    int mejor = -1;
    const char *falta = "Vulkan 1.3";
    for (uint32_t i = 0; i < n; i++) {
        VkPhysicalDevice t = lista[i];
        VkPhysicalDeviceAccelerationStructurePropertiesKHR limites = {
            .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
        VkPhysicalDeviceProperties2 p = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext=&limites};
        GetPhysicalDeviceProperties2(t, &p);
        int prioridad = prioridad_tarjeta(p.properties.deviceType);
        if (prioridad <= mejor || p.properties.apiVersion < VK_API_VERSION_1_3) continue;
        if (p.properties.limits.maxPerStageDescriptorStorageBuffers < 8 ||
            p.properties.limits.maxDescriptorSetStorageBuffers < 8) { falta = "8 buffers de almacenamiento"; continue; }
        uint32_t ne = 0;
        if (!VK_BIEN(EnumerateDeviceExtensionProperties(t, NULL, &ne, NULL))) {
            if (K.perdido) break;
            continue;
        }
        VkExtensionProperties *e = calloc(ne, sizeof *e);
        if (!e) continue;
        bool bien = VK_BIEN(EnumerateDeviceExtensionProperties(t, NULL, &ne, e));
        for (unsigned j = 0; bien && j < 4; j++)
            if (!tiene_extension(e, ne, ext[j])) { bien = false; falta = ext[j]; }
        free(e);
        if (K.perdido) break;
        if (!bien) continue;
        VkPhysicalDeviceRayQueryFeaturesKHR rq = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
        VkPhysicalDeviceAccelerationStructureFeaturesKHR as = {
            .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, .pNext=&rq};
        VkPhysicalDeviceVulkan12Features v = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext=&as};
        VkPhysicalDeviceFeatures2 f = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext=&v};
        GetPhysicalDeviceFeatures2(t, &f);
        if (!f.features.shaderInt64) { falta = "shaderInt64"; continue; }
        if (!v.scalarBlockLayout || !v.bufferDeviceAddress) { falta = "scalarBlockLayout o bufferDeviceAddress"; continue; }
        if (!as.accelerationStructure || !rq.rayQuery) { falta = "accelerationStructure o rayQuery"; continue; }
        uint32_t nq = 0;
        GetPhysicalDeviceQueueFamilyProperties(t, &nq, NULL);
        VkQueueFamilyProperties *q = calloc(nq, sizeof *q);
        if (!q) continue;
        GetPhysicalDeviceQueueFamilyProperties(t, &nq, q);
        uint32_t j = 0;
        while (j < nq && !(q[j].queueFlags & VK_QUEUE_COMPUTE_BIT)) j++;
        uint32_t sabe = j < nq ? q[j].timestampValidBits : 0;
        free(q);
        if (j == nq) { falta = "cola de cómputo"; continue; }
        mejor = prioridad;
        familia = j;
        bits = sabe;
        K.tarjeta = t;
        K.propiedades = p.properties;
        K.limites = limites;
    }
    free(lista);
    if (K.perdido) return false;
    if (!K.tarjeta) {
        snprintf(motivo, sizeof motivo, "sin tarjeta compatible, falta %s", falta);
        return false;
    }
    K.familia = familia;
    K.unificada = K.propiedades.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ||
                  K.propiedades.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
    float prioridad = 1;
    VkDeviceQueueCreateInfo q = {.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex=familia, .queueCount=1, .pQueuePriorities=&prioridad};
    VkPhysicalDeviceRayQueryFeaturesKHR rq = {
        .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR, .rayQuery=VK_TRUE};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR as = {
        .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
        .pNext=&rq, .accelerationStructure=VK_TRUE};
    VkPhysicalDeviceVulkan12Features v = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext=&as, .scalarBlockLayout=VK_TRUE, .bufferDeviceAddress=VK_TRUE};
    VkPhysicalDeviceFeatures f = {.shaderInt64=VK_TRUE};
    VkDeviceCreateInfo d = {.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext=&v, .pEnabledFeatures=&f,
        .queueCreateInfoCount=1, .pQueueCreateInfos=&q, .enabledExtensionCount=4, .ppEnabledExtensionNames=ext};
    if (!VK_CREAR(K.d, CreateDevice(K.tarjeta, &d, NULL, &K.d))) return false;
    if (!cargar_disp(GetDeviceProcAddr, K.d, &K.f)) return vk_error("faltan funciones del dispositivo");
    K.f.GetDeviceQueue(K.d, familia, 0, &K.cola);
    vk_abrir_reloj(GetDeviceProcAddr, bits);
    return vk_ordenes();
}

typedef enum { VK_LOCAL, VK_SUBIDA, VK_BAJADA, VK_DATOS } VkDestino;

static bool vk_caja(VkCaja *c, VkDeviceSize bytes, VkBufferUsageFlags uso, VkDestino destino) {
    VkBufferCreateInfo info = {.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size=bytes,
        .usage=uso, .sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    // Tras un fallo Vulkan deja el asa indefinida: se anula para no liberarla.
    c->buffer = VK_NULL_HANDLE;
    if (!VK_BIEN(K.f.CreateBuffer(K.d, &info, NULL, &c->buffer))) {
        c->buffer = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryRequirements r;
    K.f.GetBufferMemoryRequirements(K.d, c->buffer, &r);
    VkPhysicalDeviceMemoryBudgetPropertiesEXT b = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 m = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext=&b};
    K.memoria(K.tarjeta, &m);
    const VkMemoryPropertyFlags visible = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    const VkMemoryPropertyFlags coherente = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    const VkMemoryPropertyFlags cache = VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    const VkMemoryPropertyFlags local = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    VkMemoryPropertyFlags pide = destino == VK_SUBIDA ? visible | coherente :
                                destino == VK_BAJADA ? visible | cache : local;
    // En memoria compartida el mapa sirve también de copia para el respaldo.
    bool directa = destino == VK_DATOS && K.unificada;
    VkMemoryAllocateFlagsInfo flags = {.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    bool direccion = uso & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    bool intento = false;
    unsigned tipos = m.memoryProperties.memoryTypeCount;
    for (unsigned j = 0; j < tipos * (directa ? 2u : 1u); j++) {
        unsigned i = j % tipos;
        VkMemoryType t = m.memoryProperties.memoryTypes[i];
        if (!(r.memoryTypeBits & (1u << i)) || (t.propertyFlags & pide) != pide) continue;
        // En una tarjeta aparte no leer por la ventana de memoria local.
        if (K.propiedades.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU &&
            (t.propertyFlags & local) && (destino == VK_BAJADA || destino == VK_SUBIDA)) continue;
        bool mapa = destino == VK_SUBIDA || destino == VK_BAJADA || (directa && j < tipos);
        if (directa && mapa && (t.propertyFlags & (visible | coherente | cache)) != (visible | coherente | cache)) continue;
        // heapUsage puede ir atrasado. No descontar dos veces las reservas propias.
        uint32_t h = t.heapIndex;
        uint64_t usado = b.heapUsage[h] > K.reservado[h] ? b.heapUsage[h] : K.reservado[h];
        uint64_t margen = 500000000;
        if (usado >= b.heapBudget[h] || b.heapBudget[h] - usado <= margen ||
            r.size > b.heapBudget[h] - usado - margen) continue;
        VkMemoryAllocateInfo a = {.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext=direccion ? &flags : NULL,
            .allocationSize=r.size, .memoryTypeIndex=i};
        // No pisar una memoria válida al probar otro tipo.
        if (c->memoria) break;
        intento = true;
        c->memoria = VK_NULL_HANDLE;
        if (!VK_BIEN(K.f.AllocateMemory(K.d, &a, NULL, &c->memoria))) {
            c->memoria = VK_NULL_HANDLE;
            if (K.perdido) break;
            continue;
        }
        c->propiedades = t.propertyFlags;
        c->heap = h;
        c->reserva = r.size;
        K.reservado[h] += r.size;
        K.local[h] = (m.memoryProperties.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0;
        c->bytes = bytes;
        if (!VK_BIEN(K.f.BindBufferMemory(K.d, c->buffer, c->memoria, 0))) break;
        c->mapa = NULL;
        if (mapa && !VK_BIEN(K.f.MapMemory(K.d, c->memoria, 0, VK_WHOLE_SIZE, 0, &c->mapa))) {
            c->mapa = NULL;
            break;
        }
        if (direccion) {
            VkBufferDeviceAddressInfo da = {.sType=VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer=c->buffer};
            c->direccion = K.f.GetBufferDeviceAddress(K.d, &da);
            if (!c->direccion) { vk_error("buffer sin dirección Vulkan"); break; }
        }
        motivo[0] = 0;
        return true;
    }
    vk_soltar(c);
    if (!intento) return vk_error("sin memoria compatible dentro del presupuesto Vulkan (margen de 0.5 GB)");
    return false;
}

static bool vk_empezar(void) {
    VkCommandBufferBeginInfo b = {.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    return VK_BIEN(K.f.ResetCommandBuffer(K.orden, 0)) && VK_BIEN(K.f.BeginCommandBuffer(K.orden, &b));
}
static bool vk_enviar(void) {
    VkSubmitInfo s = {.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount=1, .pCommandBuffers=&K.orden};
    if (!VK_BIEN(K.f.EndCommandBuffer(K.orden)) || !VK_BIEN(K.f.ResetFences(K.d, 1, &K.valla))) return false;
    al_enviar();
    if (!VK_BIEN(K.f.QueueSubmit(K.cola, 1, &s, K.valla))) return false;
    uint64_t t = inicio_espera();
    bool bien = VK_BIEN(K.f.WaitForFences(K.d, 1, &K.valla, VK_TRUE, UINT64_MAX));
    if (!bien && !K.perdido) {
        VkResult r = K.f.DeviceWaitIdle(K.d);
        if (!vk_resultado(r, "vkDeviceWaitIdle")) {
            K.perdido = true;
            if (r != VK_ERROR_DEVICE_LOST) K.por_cerrar = K.d;
        }
    }
    fin_espera(t);
    return bien;
}

static void vk_barrera(VkPipelineStageFlags de, VkAccessFlags acceso_previo,
                       VkPipelineStageFlags a, VkAccessFlags acceso) {
    VkMemoryBarrier b = {.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask=acceso_previo, .dstAccessMask=acceso};
    K.f.CmdPipelineBarrier(K.orden, de, a, 0, 1, &b, 0, NULL, 0, NULL);
}

// Un solo envío pendiente. La valla permite reutilizar la subida desde cero.
static void *vk_destino(VkCaja *c, size_t desde, size_t bytes) {
    if (c->mapa) return (uint8_t *)c->mapa + desde;
    if (bytes > K.subida.bytes / 4) K.ocio = 0;
    if (K.subida.bytes < bytes) {
        vk_soltar(&K.subida);
        if (!vk_caja(&K.subida, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_SUBIDA)) return NULL;
    }
    return K.subida.mapa;
}

static void vk_tras_escribir(void) {
    vk_barrera(VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
               VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR |
               VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_HOST_BIT,
               VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_HOST_READ_BIT);
}

static void vk_copiar_subida(VkCaja *c, size_t desde, size_t bytes) {
    VkBufferCopy tramo = {.dstOffset=desde, .size=bytes};
    K.f.CmdCopyBuffer(K.orden, K.subida.buffer, c->buffer, 1, &tramo);
    vk_tras_escribir();
}

static bool vk_subir(VkCaja *c, size_t desde, size_t bytes) {
    if (c->mapa) return true;
    if (!vk_empezar()) return false;
    vk_copiar_subida(c, desde, bytes);
    return vk_enviar();
}

static bool vk_borrar(VkCaja *c) {
    if (c->mapa) { memset(c->mapa, 0, c->bytes); return true; }
    if (!vk_empezar()) return false;
    K.f.CmdFillBuffer(K.orden, c->buffer, 0, c->bytes, 0);
    vk_tras_escribir();
    return vk_enviar();
}

static bool vk_bajar(void) {
    VkCaja *s = &K.cajas[LISTAS], *b = &K.bajada;
    if (s->bytes != L.suma.bytes || (!s->mapa && s->bytes > b->bytes))
        return vk_error("tamaño incorrecto de la suma de luz");
    if (s->mapa || !s->bytes) return true;
    if (!vk_empezar()) return false;
    VkBufferCopy tramo = {.size=s->bytes};
    K.f.CmdCopyBuffer(K.orden, s->buffer, b->buffer, 1, &tramo);
    vk_barrera(VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
               VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);
    if (!vk_enviar()) return false;
    if (b->propiedades & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) return true;
    VkMappedMemoryRange rango = {.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=b->memoria, .size=VK_WHOLE_SIZE};
    return VK_BIEN(K.f.InvalidateMappedMemoryRanges(K.d, 1, &rango));
}
