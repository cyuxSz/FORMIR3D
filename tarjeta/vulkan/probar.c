// Prueba mínima de VK_KHR_ray_query en Linux: carga libvulkan.so.1 con dlopen,
// construye una caja y un piso en BLAS/TLAS, lanza 64x64 rayos con probar.spv
// y compara cada distancia contra la cuenta analítica exacta (error <= 1e-4).
// Si no hay soporte de Vulkan 1.3 o ray_query, indica qué falta y sale con 77.
//
// Compilar: cc -std=gnu17 -O2 -Wall -Wextra -Werror tarjeta/vulkan/probar.c -ldl -lm -o probar-vulkan
// Correr:   ./probar-vulkan [ruta/a/probar.spv]

#define _POSIX_C_SOURCE 200809L
#define VK_NO_PROTOTYPES

#include <dlfcn.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

enum {
    LADO = 64,
    TOTAL_RAYOS = LADO * LADO,
    NUM_TRIANGULOS = 14,
    SALIDA_SIN_SOPORTE = 77
};

static const double ERROR_MAX = 1e-4;
static const float RAYO_CERCA = 0.001f;
static const float RAYO_LEJOS = 100.0f;

typedef struct {
    float o[3];
    float near;
    float d[3];
    float far;
} Rayo;

typedef struct {
    VkBuffer buf;
    VkDeviceMemory mem;
    VkDeviceSize size;
    VkDeviceAddress addr;
} Buffer;

#include "funciones.inc"

static int elegir_memoria(const VkPhysicalDeviceMemoryProperties *mp, uint32_t bits, VkMemoryPropertyFlags req) {
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++) {
        if ((bits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & req) == req) return (int)i;
    }
    return -1;
}

static bool crear_buffer(VkDevice dev, const VkDisp *fn, const VkPhysicalDeviceMemoryProperties *mp,
                         VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags mem_flags,
                         Buffer *out) {
    memset(out, 0, sizeof *out);
    out->size = size;
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    if (fn->CreateBuffer(dev, &bci, NULL, &out->buf) != VK_SUCCESS) return false;
    VkMemoryRequirements req;
    fn->GetBufferMemoryRequirements(dev, out->buf, &req);
    int idx = elegir_memoria(mp, req.memoryTypeBits, mem_flags);
    if (idx < 0 && mem_flags == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
        idx = elegir_memoria(mp, req.memoryTypeBits, 0);
    }
    if (idx < 0) {
        fn->DestroyBuffer(dev, out->buf, NULL);
        out->buf = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryAllocateFlagsInfo afi = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT,
    };
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .pNext = (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) ? &afi : NULL,
        .allocationSize = req.size,
        .memoryTypeIndex = (uint32_t)idx,
    };
    if (fn->AllocateMemory(dev, &mai, NULL, &out->mem) != VK_SUCCESS ||
        fn->BindBufferMemory(dev, out->buf, out->mem, 0) != VK_SUCCESS) {
        if (out->mem) fn->FreeMemory(dev, out->mem, NULL);
        fn->DestroyBuffer(dev, out->buf, NULL);
        memset(out, 0, sizeof *out);
        return false;
    }
    if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
        VkBufferDeviceAddressInfo bdai = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = out->buf,
        };
        out->addr = fn->GetBufferDeviceAddress(dev, &bdai);
    }
    return true;
}

static void soltar_buffer(VkDevice dev, const VkDisp *fn, Buffer *b) {
    if (b->buf) fn->DestroyBuffer(dev, b->buf, NULL);
    if (b->mem) fn->FreeMemory(dev, b->mem, NULL);
    memset(b, 0, sizeof *b);
}

static bool subir_buffer(VkDevice dev, const VkDisp *fn, const Buffer *b, const void *src, size_t bytes) {
    void *p = NULL;
    if (fn->MapMemory(dev, b->mem, 0, bytes, 0, &p) != VK_SUCCESS) return false;
    memcpy(p, src, bytes);
    fn->UnmapMemory(dev, b->mem);
    return true;
}

static uint32_t *leer_spv(const char *ruta_dada, size_t *out_bytes, const char **ruta_usada) {
    const char *candidatas[3];
    int n = 0;
    if (ruta_dada) {
        candidatas[n++] = ruta_dada;
    } else {
        candidatas[n++] = "probar.spv";
        candidatas[n++] = "tarjeta/vulkan/probar.spv";
    }
    FILE *f = NULL;
    for (int i = 0; i < n; i++) {
        f = fopen(candidatas[i], "rb");
        if (f) { *ruta_usada = candidatas[i]; break; }
    }
    if (!f) {
        fprintf(stderr, "No se encontró probar.spv. Ejecuta antes: sh tarjeta/vulkan/compilar.sh\n");
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long tam = ftell(f);
    if (tam <= 0 || (tam % 4) != 0) {
        fprintf(stderr, "Archivo SPIR-V inválido (%ld bytes): %s\n", tam, *ruta_usada);
        fclose(f);
        return NULL;
    }
    rewind(f);
    uint32_t *buf = malloc((size_t)tam);
    if (!buf || fread(buf, 1, (size_t)tam, f) != (size_t)tam) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    if (buf[0] != 0x07230203u) {
        fprintf(stderr, "Encabezado SPIR-V inválido en %s\n", *ruta_usada);
        free(buf);
        return NULL;
    }
    *out_bytes = (size_t)tam;
    return buf;
}

// Agrega un cuadrilátero (2 triángulos) con normal exterior (b-a) x (c-a).
static void agregar_cara(float *v, int *pos, const float a[3], const float b[3], const float c[3], const float d[3]) {
    const float *tri[6] = {a, b, c, a, c, d};
    for (int i = 0; i < 6; i++) {
        v[(*pos)++] = tri[i][0];
        v[(*pos)++] = tri[i][1];
        v[(*pos)++] = tri[i][2];
    }
}

// Piso z=0 en [-10,10]^2 y caja [-1,1] x [-1,1] x [0,2], ambos con normales hacia afuera.
static void construir_escena(float vertices[NUM_TRIANGULOS * 3 * 3]) {
    int pos = 0;
    const float p0[3] = {-10, -10, 0}, p1[3] = {10, -10, 0}, p2[3] = {10, 10, 0}, p3[3] = {-10, 10, 0};
    agregar_cara(vertices, &pos, p0, p1, p2, p3); // +Z piso

    const float c000[3] = {-1, -1, 0}, c100[3] = {1, -1, 0}, c110[3] = {1, 1, 0}, c010[3] = {-1, 1, 0};
    const float c001[3] = {-1, -1, 2}, c101[3] = {1, -1, 2}, c111[3] = {1, 1, 2}, c011[3] = {-1, 1, 2};
    agregar_cara(vertices, &pos, c001, c101, c111, c011); // +Z techo
    agregar_cara(vertices, &pos, c000, c010, c110, c100); // -Z base
    agregar_cara(vertices, &pos, c100, c110, c111, c101); // +X derecha
    agregar_cara(vertices, &pos, c000, c001, c011, c010); // -X izquierda
    agregar_cara(vertices, &pos, c010, c011, c111, c110); // +Y fondo
    agregar_cara(vertices, &pos, c000, c100, c101, c001); // -Y frente
}

static void construir_rayos(Rayo rayos[TOTAL_RAYOS]) {
    const double ox = 3.37, oy = -4.43, oz = 3.19;
    const double tx = 0.0, ty = 0.0, tz = 0.65;
    double fx = tx - ox, fy = ty - oy, fz = tz - oz;
    double fl = sqrt(fx * fx + fy * fy + fz * fz);
    fx /= fl; fy /= fl; fz /= fl;

    // derecha = normalize(frente x (0,0,1)) = normalize((fy, -fx, 0))
    double rx = fy, ry = -fx, rz = 0.0;
    double rl = sqrt(rx * rx + ry * ry);
    rx /= rl; ry /= rl;

    // arriba = derecha x frente
    double ux = ry * fz - rz * fy;
    double uy = rz * fx - rx * fz;
    double uz = rx * fy - ry * fx;

    const double alza = 0.65;
    for (int y = 0; y < LADO; y++) {
        double v = (1.0 - ((double)y + 0.5) / (double)LADO * 2.0) * alza;
        for (int x = 0; x < LADO; x++) {
            double u = (((double)x + 0.5) / (double)LADO * 2.0 - 1.0) * alza;
            double dx = fx + rx * u + ux * v;
            double dy = fy + ry * u + uy * v;
            double dz = fz + rz * u + uz * v;
            double dl = sqrt(dx * dx + dy * dy + dz * dz);
            Rayo *r = &rayos[y * LADO + x];
            r->o[0] = (float)ox; r->o[1] = (float)oy; r->o[2] = (float)oz;
            r->near = RAYO_CERCA;
            r->d[0] = (float)(dx / dl); r->d[1] = (float)(dy / dl); r->d[2] = (float)(dz / dl);
            r->far = RAYO_LEJOS;
        }
    }
}

// Cuenta analítica exacta contra la caja [-1,1]x[-1,1]x[0,2] y el piso z=0 en [-10,10]^2.
// Devuelve -1 si no golpea. En *tipo: 0 nada, 1 caja, 2 piso.
static double distancia_exacta(const Rayo *r, int *tipo) {
    const double o[3] = {r->o[0], r->o[1], r->o[2]};
    const double d[3] = {r->d[0], r->d[1], r->d[2]};
    const double near_t = r->near;
    const double far_t = r->far;

    double mejor = -1.0;
    *tipo = 0;

    // Caja [-1,1] x [-1,1] x [0,2]
    const double lo[3] = {-1.0, -1.0, 0.0};
    const double hi[3] = {1.0, 1.0, 2.0};
    double tmin = near_t, tmax = far_t;
    bool toca_caja = true;
    for (int i = 0; i < 3; i++) {
        if (fabs(d[i]) < 1e-12) {
            if (o[i] < lo[i] || o[i] > hi[i]) { toca_caja = false; break; }
        } else {
            double t0 = (lo[i] - o[i]) / d[i];
            double t1 = (hi[i] - o[i]) / d[i];
            if (t0 > t1) { double tmp = t0; t0 = t1; t1 = tmp; }
            if (t0 > tmin) tmin = t0;
            if (t1 < tmax) tmax = t1;
            if (tmin > tmax) { toca_caja = false; break; }
        }
    }
    if (toca_caja && tmin >= near_t && tmin <= far_t) {
        mejor = tmin;
        *tipo = 1;
    }

    // Piso z = 0, normal +Z (solo rayos descendentes golpean la cara frontal)
    if (d[2] < -1e-12) {
        double tp = -o[2] / d[2];
        if (tp >= near_t && tp <= far_t) {
            double px = o[0] + tp * d[0];
            double py = o[1] + tp * d[1];
            if (fabs(px) <= 10.0 && fabs(py) <= 10.0) {
                if (mejor < 0.0 || tp < mejor) {
                    mejor = tp;
                    *tipo = 2;
                }
            }
        }
    }
    return mejor;
}

static void anotar_motivo(char *buf, size_t cap, size_t *usado, const char *nombre, const char *detalle) {
    if (*usado >= cap) return;
    int n = snprintf(buf + *usado, cap - *usado, "  - %s: %s\n", nombre, detalle);
    if (n > 0) *usado += (size_t)n < cap - *usado ? (size_t)n : cap - *usado - 1;
}

int main(int argc, char **argv) {
    const char *ruta_spv_arg = argc > 1 ? argv[1] : NULL;

    void *lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        fprintf(stderr, "Sin soporte Vulkan: falta libvulkan.so.1 (%s)\n", dlerror());
        return SALIDA_SIN_SOPORTE;
    }

    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = NULL;
    void *sym = dlsym(lib, "vkGetInstanceProcAddr");
    memcpy(&vkGetInstanceProcAddr, &sym, sizeof sym);
    if (!vkGetInstanceProcAddr) {
        fprintf(stderr, "Sin soporte Vulkan: falta vkGetInstanceProcAddr en libvulkan.so.1\n");
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }

    PFN_vkEnumerateInstanceVersion vkEnumerateInstanceVersion =
        (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(NULL, "vkEnumerateInstanceVersion");
    uint32_t version_inst = VK_API_VERSION_1_0;
    if (vkEnumerateInstanceVersion) vkEnumerateInstanceVersion(&version_inst);
    if (version_inst < VK_API_VERSION_1_3) {
        fprintf(stderr, "Sin soporte Vulkan: falta Vulkan 1.3 en el cargador (encontrado %u.%u)\n",
                VK_API_VERSION_MAJOR(version_inst), VK_API_VERSION_MINOR(version_inst));
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }

    PFN_vkCreateInstance vkCreateInstance =
        (PFN_vkCreateInstance)vkGetInstanceProcAddr(NULL, "vkCreateInstance");
    if (!vkCreateInstance) {
        fprintf(stderr, "Sin soporte Vulkan: falta vkCreateInstance\n");
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }

    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "formir-vulkan-probar",
        .apiVersion = VK_API_VERSION_1_3,
    };
    VkInstanceCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
    };
    VkInstance inst = VK_NULL_HANDLE;
    VkResult res = vkCreateInstance(&ici, NULL, &inst);
    if (res != VK_SUCCESS) {
        fprintf(stderr, "Sin soporte Vulkan: vkCreateInstance devolvió %d\n", (int)res);
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }

    PFN_vkDestroyInstance vkDestroyInstance =
        (PFN_vkDestroyInstance)vkGetInstanceProcAddr(inst, "vkDestroyInstance");
    PFN_vkEnumeratePhysicalDevices vkEnumeratePhysicalDevices =
        (PFN_vkEnumeratePhysicalDevices)vkGetInstanceProcAddr(inst, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties vkGetPhysicalDeviceProperties =
        (PFN_vkGetPhysicalDeviceProperties)vkGetInstanceProcAddr(inst, "vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceProperties2 vkGetPhysicalDeviceProperties2 =
        (PFN_vkGetPhysicalDeviceProperties2)vkGetInstanceProcAddr(inst, "vkGetPhysicalDeviceProperties2");
    PFN_vkGetPhysicalDeviceFeatures2 vkGetPhysicalDeviceFeatures2 =
        (PFN_vkGetPhysicalDeviceFeatures2)vkGetInstanceProcAddr(inst, "vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties =
        (PFN_vkGetPhysicalDeviceQueueFamilyProperties)vkGetInstanceProcAddr(inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    PFN_vkEnumerateDeviceExtensionProperties vkEnumerateDeviceExtensionProperties =
        (PFN_vkEnumerateDeviceExtensionProperties)vkGetInstanceProcAddr(inst, "vkEnumerateDeviceExtensionProperties");
    PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties =
        (PFN_vkGetPhysicalDeviceMemoryProperties)vkGetInstanceProcAddr(inst, "vkGetPhysicalDeviceMemoryProperties");
    PFN_vkCreateDevice vkCreateDevice =
        (PFN_vkCreateDevice)vkGetInstanceProcAddr(inst, "vkCreateDevice");
    PFN_vkGetDeviceProcAddr vkGetDeviceProcAddr =
        (PFN_vkGetDeviceProcAddr)vkGetInstanceProcAddr(inst, "vkGetDeviceProcAddr");

    if (!vkDestroyInstance || !vkEnumeratePhysicalDevices || !vkGetPhysicalDeviceProperties ||
        !vkGetPhysicalDeviceProperties2 || !vkGetPhysicalDeviceFeatures2 ||
        !vkGetPhysicalDeviceQueueFamilyProperties || !vkEnumerateDeviceExtensionProperties ||
        !vkGetPhysicalDeviceMemoryProperties || !vkCreateDevice || !vkGetDeviceProcAddr) {
        fprintf(stderr, "Sin soporte Vulkan: faltan funciones de instancia Vulkan 1.3\n");
        if (vkDestroyInstance) vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }

    uint32_t num_disp = 0;
    if (vkEnumeratePhysicalDevices(inst, &num_disp, NULL) != VK_SUCCESS || num_disp == 0) {
        fprintf(stderr, "Sin soporte Vulkan: no se encontró ninguna tarjeta gráfica\n");
        vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }
    VkPhysicalDevice *disps = calloc(num_disp, sizeof *disps);
    if (!disps || vkEnumeratePhysicalDevices(inst, &num_disp, disps) != VK_SUCCESS) {
        free(disps);
        vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return 1;
    }

    const char *extensiones_req[3] = {
        VK_KHR_RAY_QUERY_EXTENSION_NAME,
        VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
    };

    VkPhysicalDevice elegido = VK_NULL_HANDLE;
    uint32_t cola_familia = UINT32_MAX;
    int mejor_prio = -1;
    char nombre_elegido[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE] = {0};
    char motivos_descarte[2048] = {0};
    size_t usado_motivos = 0;

    for (uint32_t i = 0; i < num_disp; i++) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(disps[i], &props);

        if (props.apiVersion < VK_API_VERSION_1_3) {
            char det[64];
            snprintf(det, sizeof det, "falta Vulkan 1.3 (tiene %u.%u)",
                     VK_API_VERSION_MAJOR(props.apiVersion), VK_API_VERSION_MINOR(props.apiVersion));
            anotar_motivo(motivos_descarte, sizeof motivos_descarte, &usado_motivos, props.deviceName, det);
            continue;
        }

        uint32_t nq = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(disps[i], &nq, NULL);
        VkQueueFamilyProperties *qprops = calloc(nq ? nq : 1, sizeof *qprops);
        if (!qprops) continue;
        vkGetPhysicalDeviceQueueFamilyProperties(disps[i], &nq, qprops);
        uint32_t fam = UINT32_MAX;
        for (uint32_t q = 0; q < nq; q++) {
            if (qprops[q].queueFlags & VK_QUEUE_COMPUTE_BIT) { fam = q; break; }
        }
        free(qprops);
        if (fam == UINT32_MAX) {
            anotar_motivo(motivos_descarte, sizeof motivos_descarte, &usado_motivos,
                          props.deviceName, "falta cola de cómputo (VK_QUEUE_COMPUTE_BIT)");
            continue;
        }

        uint32_t nexts = 0;
        vkEnumerateDeviceExtensionProperties(disps[i], NULL, &nexts, NULL);
        VkExtensionProperties *exts = calloc(nexts ? nexts : 1, sizeof *exts);
        if (!exts) continue;
        vkEnumerateDeviceExtensionProperties(disps[i], NULL, &nexts, exts);

        const char *falta_ext = NULL;
        for (int e = 0; e < 3; e++) {
            if (!tiene_extension(exts, nexts, extensiones_req[e])) {
                falta_ext = extensiones_req[e];
                break;
            }
        }
        free(exts);
        if (falta_ext) {
            char det[128];
            snprintf(det, sizeof det, "falta la extensión %s", falta_ext);
            anotar_motivo(motivos_descarte, sizeof motivos_descarte, &usado_motivos, props.deviceName, det);
            continue;
        }

        VkPhysicalDeviceRayQueryFeaturesKHR rq = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
        };
        VkPhysicalDeviceAccelerationStructureFeaturesKHR as = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
            .pNext = &rq,
        };
        VkPhysicalDeviceVulkan12Features v12 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = &as,
        };
        VkPhysicalDeviceFeatures2 f2 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &v12,
        };
        vkGetPhysicalDeviceFeatures2(disps[i], &f2);

        const char *falta_cap = NULL;
        if (!rq.rayQuery) falta_cap = "VK_KHR_ray_query (rayQuery)";
        else if (!as.accelerationStructure) falta_cap = "VK_KHR_acceleration_structure (accelerationStructure)";
        else if (!v12.bufferDeviceAddress) falta_cap = "VK_KHR_buffer_device_address (bufferDeviceAddress)";
        else if (!v12.scalarBlockLayout) falta_cap = "VK_EXT_scalar_block_layout (scalarBlockLayout)";

        if (falta_cap) {
            char det[128];
            snprintf(det, sizeof det, "falta la capacidad %s", falta_cap);
            anotar_motivo(motivos_descarte, sizeof motivos_descarte, &usado_motivos, props.deviceName, det);
            continue;
        }

        int prio = prioridad_tarjeta(props.deviceType);
        if (prio > mejor_prio) {
            mejor_prio = prio;
            elegido = disps[i];
            cola_familia = fam;
            snprintf(nombre_elegido, sizeof nombre_elegido, "%s", props.deviceName);
        }
    }
    free(disps);

    if (elegido == VK_NULL_HANDLE) {
        fprintf(stderr, "Sin soporte de ray_query en Vulkan:\n%s", motivos_descarte);
        vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return SALIDA_SIN_SOPORTE;
    }

    size_t spv_bytes = 0;
    const char *ruta_spv = NULL;
    uint32_t *spv = leer_spv(ruta_spv_arg, &spv_bytes, &ruta_spv);
    if (!spv) {
        vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return 2;
    }

    VkPhysicalDeviceAccelerationStructurePropertiesKHR as_props = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR,
    };
    VkPhysicalDeviceProperties2 props2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        .pNext = &as_props,
    };
    vkGetPhysicalDeviceProperties2(elegido, &props2);

    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(elegido, &mem_props);

    float prio_cola = 1.0f;
    VkDeviceQueueCreateInfo qci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = cola_familia,
        .queueCount = 1,
        .pQueuePriorities = &prio_cola,
    };
    VkPhysicalDeviceRayQueryFeaturesKHR en_rq = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
        .rayQuery = VK_TRUE,
    };
    VkPhysicalDeviceAccelerationStructureFeaturesKHR en_as = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
        .pNext = &en_rq,
        .accelerationStructure = VK_TRUE,
    };
    VkPhysicalDeviceVulkan12Features en_v12 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &en_as,
        .scalarBlockLayout = VK_TRUE,
        .bufferDeviceAddress = VK_TRUE,
    };
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &en_v12,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &qci,
        .enabledExtensionCount = 3,
        .ppEnabledExtensionNames = extensiones_req,
    };

    VkDevice dev = VK_NULL_HANDLE;
    res = vkCreateDevice(elegido, &dci, NULL, &dev);
    if (res != VK_SUCCESS) {
        fprintf(stderr, "Error: vkCreateDevice en '%s' devolvió %d\n", nombre_elegido, (int)res);
        free(spv);
        vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return 1;
    }

    VkDisp fn = {0};
    if (!cargar_disp(vkGetDeviceProcAddr, dev, &fn)) {
        free(spv);
        if (fn.DestroyDevice) fn.DestroyDevice(dev, NULL);
        vkDestroyInstance(inst, NULL);
        dlclose(lib);
        return 1;
    }

    VkQueue cola = VK_NULL_HANDLE;
    fn.GetDeviceQueue(dev, cola_familia, 0, &cola);

    int codigo_salida = 1;
    Buffer vert_buf = {0}, inst_buf = {0}, blas_buf = {0}, tlas_buf = {0}, scratch_buf = {0};
    Buffer rayos_buf = {0}, dist_buf = {0};
    VkAccelerationStructureKHR blas = VK_NULL_HANDLE, tlas = VK_NULL_HANDLE;
    VkShaderModule modulo = VK_NULL_HANDLE;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkPipelineLayout pl = VK_NULL_HANDLE;
    VkPipeline pipe = VK_NULL_HANDLE;
    VkDescriptorPool dpool = VK_NULL_HANDLE;
    VkCommandPool cpool = VK_NULL_HANDLE;
    VkFence valla = VK_NULL_HANDLE;

    float vertices[NUM_TRIANGULOS * 3 * 3];
    construir_escena(vertices);
    Rayo rayos[TOTAL_RAYOS];
    construir_rayos(rayos);

    const VkMemoryPropertyFlags HOST_VIS =
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    const VkMemoryPropertyFlags DEV_LOC = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

    if (!crear_buffer(dev, &fn, &mem_props, sizeof vertices,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            HOST_VIS, &vert_buf) ||
        !subir_buffer(dev, &fn, &vert_buf, vertices, sizeof vertices)) {
        fprintf(stderr, "Error creando buffer de vértices\n");
        goto limpiar;
    }

    VkAccelerationStructureGeometryKHR blas_geom = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR,
        .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
        .geometry.triangles = {
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
            .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
            .vertexData.deviceAddress = vert_buf.addr,
            .vertexStride = sizeof(float) * 3,
            .maxVertex = NUM_TRIANGULOS * 3 - 1,
            .indexType = VK_INDEX_TYPE_NONE_KHR,
        },
    };
    VkAccelerationStructureBuildGeometryInfoKHR blas_build = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &blas_geom,
    };
    uint32_t prim_count = NUM_TRIANGULOS;
    VkAccelerationStructureBuildSizesInfoKHR blas_sizes = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR,
    };
    fn.GetAccelerationStructureBuildSizesKHR(dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &blas_build, &prim_count, &blas_sizes);

    if (!crear_buffer(dev, &fn, &mem_props, blas_sizes.accelerationStructureSize,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            DEV_LOC, &blas_buf)) {
        fprintf(stderr, "Error creando buffer para BLAS\n");
        goto limpiar;
    }
    VkAccelerationStructureCreateInfoKHR blas_ci = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
        .buffer = blas_buf.buf,
        .size = blas_sizes.accelerationStructureSize,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
    };
    if (fn.CreateAccelerationStructureKHR(dev, &blas_ci, NULL, &blas) != VK_SUCCESS) {
        fprintf(stderr, "Error creando BLAS\n");
        goto limpiar;
    }
    VkAccelerationStructureDeviceAddressInfoKHR blas_dai = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR,
        .accelerationStructure = blas,
    };
    VkDeviceAddress blas_addr = fn.GetAccelerationStructureDeviceAddressKHR(dev, &blas_dai);

    VkAccelerationStructureInstanceKHR instancia = {0};
    instancia.transform.matrix[0][0] = 1.0f;
    instancia.transform.matrix[1][1] = 1.0f;
    instancia.transform.matrix[2][2] = 1.0f;
    instancia.instanceCustomIndex = 0;
    instancia.mask = 0xFF;
    instancia.instanceShaderBindingTableRecordOffset = 0;
    instancia.flags = 0;
    instancia.accelerationStructureReference = blas_addr;

    if (!crear_buffer(dev, &fn, &mem_props, sizeof instancia,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            HOST_VIS, &inst_buf) ||
        !subir_buffer(dev, &fn, &inst_buf, &instancia, sizeof instancia)) {
        fprintf(stderr, "Error creando buffer de instancia\n");
        goto limpiar;
    }

    VkAccelerationStructureGeometryKHR tlas_geom = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
        .geometry.instances = {
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
            .arrayOfPointers = VK_FALSE,
            .data.deviceAddress = inst_buf.addr,
        },
    };
    VkAccelerationStructureBuildGeometryInfoKHR tlas_build = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &tlas_geom,
    };
    uint32_t inst_count = 1;
    VkAccelerationStructureBuildSizesInfoKHR tlas_sizes = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR,
    };
    fn.GetAccelerationStructureBuildSizesKHR(dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &tlas_build, &inst_count, &tlas_sizes);

    if (!crear_buffer(dev, &fn, &mem_props, tlas_sizes.accelerationStructureSize,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            DEV_LOC, &tlas_buf)) {
        fprintf(stderr, "Error creando buffer para TLAS\n");
        goto limpiar;
    }
    VkAccelerationStructureCreateInfoKHR tlas_ci = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
        .buffer = tlas_buf.buf,
        .size = tlas_sizes.accelerationStructureSize,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
    };
    if (fn.CreateAccelerationStructureKHR(dev, &tlas_ci, NULL, &tlas) != VK_SUCCESS) {
        fprintf(stderr, "Error creando TLAS\n");
        goto limpiar;
    }

    VkDeviceSize align = as_props.minAccelerationStructureScratchOffsetAlignment;
    if (align == 0) align = 256;
    VkDeviceSize scratch_need = blas_sizes.buildScratchSize > tlas_sizes.buildScratchSize
        ? blas_sizes.buildScratchSize : tlas_sizes.buildScratchSize;
    if (scratch_need == 0) scratch_need = 256;
    if (!crear_buffer(dev, &fn, &mem_props, scratch_need + align,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            DEV_LOC, &scratch_buf)) {
        fprintf(stderr, "Error creando buffer temporal (scratch)\n");
        goto limpiar;
    }
    VkDeviceAddress scratch_addr = ((scratch_buf.addr + align - 1) / align) * align;
    blas_build.dstAccelerationStructure = blas;
    blas_build.scratchData.deviceAddress = scratch_addr;
    tlas_build.dstAccelerationStructure = tlas;
    tlas_build.scratchData.deviceAddress = scratch_addr;

    if (!crear_buffer(dev, &fn, &mem_props, sizeof rayos, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, HOST_VIS, &rayos_buf) ||
        !subir_buffer(dev, &fn, &rayos_buf, rayos, sizeof rayos) ||
        !crear_buffer(dev, &fn, &mem_props, TOTAL_RAYOS * sizeof(float), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, HOST_VIS, &dist_buf)) {
        fprintf(stderr, "Error creando buffers de rayos o distancias\n");
        goto limpiar;
    }

    VkShaderModuleCreateInfo smci = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = spv_bytes,
        .pCode = spv,
    };
    if (fn.CreateShaderModule(dev, &smci, NULL, &modulo) != VK_SUCCESS) {
        fprintf(stderr, "Error cargando módulo SPIR-V: %s\n", ruta_spv);
        goto limpiar;
    }

    VkDescriptorSetLayoutBinding bindings[3] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 2, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
    };
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 3,
        .pBindings = bindings,
    };
    if (fn.CreateDescriptorSetLayout(dev, &dslci, NULL, &dsl) != VK_SUCCESS) {
        fprintf(stderr, "Error creando DescriptorSetLayout\n");
        goto limpiar;
    }

    VkPipelineLayoutCreateInfo plci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &dsl,
    };
    if (fn.CreatePipelineLayout(dev, &plci, NULL, &pl) != VK_SUCCESS) {
        fprintf(stderr, "Error creando PipelineLayout\n");
        goto limpiar;
    }

    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = modulo,
            .pName = "main",
        },
        .layout = pl,
    };
    if (fn.CreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, NULL, &pipe) != VK_SUCCESS) {
        fprintf(stderr, "Error creando ComputePipeline\n");
        goto limpiar;
    }

    VkDescriptorPoolSize pools[2] = {
        {.type = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, .descriptorCount = 1},
        {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 2},
    };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = 2,
        .pPoolSizes = pools,
    };
    if (fn.CreateDescriptorPool(dev, &dpci, NULL, &dpool) != VK_SUCCESS) {
        fprintf(stderr, "Error creando DescriptorPool\n");
        goto limpiar;
    }

    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool,
        .descriptorSetCount = 1,
        .pSetLayouts = &dsl,
    };
    VkDescriptorSet dset = VK_NULL_HANDLE;
    if (fn.AllocateDescriptorSets(dev, &dsai, &dset) != VK_SUCCESS) {
        fprintf(stderr, "Error reservando DescriptorSet\n");
        goto limpiar;
    }

    VkWriteDescriptorSetAccelerationStructureKHR was = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &tlas,
    };
    VkDescriptorBufferInfo bi_rayos = {.buffer = rayos_buf.buf, .offset = 0, .range = VK_WHOLE_SIZE};
    VkDescriptorBufferInfo bi_dist = {.buffer = dist_buf.buf, .offset = 0, .range = VK_WHOLE_SIZE};
    VkWriteDescriptorSet writes[3] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = &was, .dstSet = dset, .dstBinding = 0,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dset, .dstBinding = 1,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_rayos},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = dset, .dstBinding = 2,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi_dist},
    };
    fn.UpdateDescriptorSets(dev, 3, writes, 0, NULL);

    VkCommandPoolCreateInfo cmd_pci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = cola_familia,
    };
    if (fn.CreateCommandPool(dev, &cmd_pci, NULL, &cpool) != VK_SUCCESS) {
        fprintf(stderr, "Error creando CommandPool\n");
        goto limpiar;
    }
    VkCommandBufferAllocateInfo cbai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = cpool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    if (fn.AllocateCommandBuffers(dev, &cbai, &cmd) != VK_SUCCESS) {
        fprintf(stderr, "Error reservando CommandBuffer\n");
        goto limpiar;
    }

    VkCommandBufferBeginInfo cbbi = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (fn.BeginCommandBuffer(cmd, &cbbi) != VK_SUCCESS) {
        fprintf(stderr, "Error iniciando CommandBuffer\n");
        goto limpiar;
    }

    VkAccelerationStructureBuildRangeInfoKHR blas_range = {.primitiveCount = NUM_TRIANGULOS};
    const VkAccelerationStructureBuildRangeInfoKHR *p_blas_range = &blas_range;
    fn.CmdBuildAccelerationStructuresKHR(cmd, 1, &blas_build, &p_blas_range);

    VkMemoryBarrier mb_blas = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
        .dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
    };
    fn.CmdPipelineBarrier(cmd,
        VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        0, 1, &mb_blas, 0, NULL, 0, NULL);

    VkAccelerationStructureBuildRangeInfoKHR tlas_range = {.primitiveCount = 1};
    const VkAccelerationStructureBuildRangeInfoKHR *p_tlas_range = &tlas_range;
    fn.CmdBuildAccelerationStructuresKHR(cmd, 1, &tlas_build, &p_tlas_range);

    VkMemoryBarrier mb_tlas = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
        .dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR,
    };
    fn.CmdPipelineBarrier(cmd,
        VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        0, 1, &mb_tlas, 0, NULL, 0, NULL);

    fn.CmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
    fn.CmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &dset, 0, NULL);
    fn.CmdDispatch(cmd, LADO / 8, LADO / 8, 1);

    VkMemoryBarrier mb_host = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
    };
    fn.CmdPipelineBarrier(cmd,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_HOST_BIT,
        0, 1, &mb_host, 0, NULL, 0, NULL);

    if (fn.EndCommandBuffer(cmd) != VK_SUCCESS) {
        fprintf(stderr, "Error cerrando CommandBuffer\n");
        goto limpiar;
    }

    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    if (fn.CreateFence(dev, &fci, NULL, &valla) != VK_SUCCESS) {
        fprintf(stderr, "Error creando Fence\n");
        goto limpiar;
    }

    VkSubmitInfo si = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &cmd,
    };
    if (fn.QueueSubmit(cola, 1, &si, valla) != VK_SUCCESS ||
        fn.WaitForFences(dev, 1, &valla, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        fprintf(stderr, "Error ejecutando órdenes en la tarjeta\n");
        goto limpiar;
    }

    void *mapeado = NULL;
    if (fn.MapMemory(dev, dist_buf.mem, 0, TOTAL_RAYOS * sizeof(float), 0, &mapeado) != VK_SUCCESS) {
        fprintf(stderr, "Error leyendo distancias desde la tarjeta\n");
        goto limpiar;
    }
    const float *got = (const float *)mapeado;

    unsigned hits_caja = 0, hits_piso = 0, fallos_aire = 0, errores = 0;
    double err_max = 0.0;
    for (int i = 0; i < TOTAL_RAYOS; i++) {
        int tipo = 0;
        double ref = distancia_exacta(&rayos[i], &tipo);
        if (tipo == 1) hits_caja++;
        else if (tipo == 2) hits_piso++;
        else fallos_aire++;

        double g = (double)got[i];
        bool ok = false;
        double err = 0.0;
        if (ref < 0.0 && g < 0.0) {
            ok = true;
        } else if (ref >= 0.0 && g >= 0.0) {
            err = fabs(g - ref);
            if (err > err_max) err_max = err;
            ok = err <= ERROR_MAX;
        }
        if (!ok) {
            if (errores < 10) {
                fprintf(stderr, "Discrepancia en rayo %d (%d,%d): gpu=%.6f exacta=%.6f\n",
                        i, i % LADO, i / LADO, g, ref);
            }
            errores++;
        }
    }
    fn.UnmapMemory(dev, dist_buf.mem);

    printf("Tarjeta: %s\n", nombre_elegido);
    printf("Rayos: %d (caja=%u, piso=%u, cielo=%u) | error_max=%.6g | discrepancias=%u\n",
           TOTAL_RAYOS, hits_caja, hits_piso, fallos_aire, err_max, errores);

    if (errores == 0) {
        puts("OK");
        codigo_salida = 0;
    }

limpiar:
    if (valla) fn.DestroyFence(dev, valla, NULL);
    if (cpool) fn.DestroyCommandPool(dev, cpool, NULL);
    if (dpool) fn.DestroyDescriptorPool(dev, dpool, NULL);
    if (pipe) fn.DestroyPipeline(dev, pipe, NULL);
    if (pl) fn.DestroyPipelineLayout(dev, pl, NULL);
    if (dsl) fn.DestroyDescriptorSetLayout(dev, dsl, NULL);
    if (modulo) fn.DestroyShaderModule(dev, modulo, NULL);
    if (tlas) fn.DestroyAccelerationStructureKHR(dev, tlas, NULL);
    if (blas) fn.DestroyAccelerationStructureKHR(dev, blas, NULL);
    soltar_buffer(dev, &fn, &dist_buf);
    soltar_buffer(dev, &fn, &rayos_buf);
    soltar_buffer(dev, &fn, &scratch_buf);
    soltar_buffer(dev, &fn, &tlas_buf);
    soltar_buffer(dev, &fn, &inst_buf);
    soltar_buffer(dev, &fn, &blas_buf);
    soltar_buffer(dev, &fn, &vert_buf);
    free(spv);
    fn.DestroyDevice(dev, NULL);
    vkDestroyInstance(inst, NULL);
    dlclose(lib);
    return codigo_salida;
}
