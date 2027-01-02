// Un juego de enlaces por dispositivo. Todos los envíos esperan su valla.
static bool vk_enlaces(void) {
    VkDescriptorSetLayoutBinding b[VK_LUZ_ENLACES];
    for (unsigned i = 0; i < VK_LUZ_ENLACES; i++) {
        b[i] = (VkDescriptorSetLayoutBinding){.binding=i, .descriptorCount=1,
            .descriptorType=i == 0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR :
                            i == VK_LUZ_AJUSTES ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
    }
    VkDescriptorSetLayoutCreateInfo forma = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount=VK_LUZ_ENLACES, .pBindings=b};
    if (!VK_CREAR(K.forma, K.f.CreateDescriptorSetLayout(K.d, &forma, NULL, &K.forma))) return false;
    VkPipelineLayoutCreateInfo firma = {.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount=1, .pSetLayouts=&K.forma};
    if (!VK_CREAR(K.firma, K.f.CreatePipelineLayout(K.d, &firma, NULL, &K.firma))) return false;
    VkDescriptorPoolSize cupo[] = {{b[0].descriptorType,1}, {b[1].descriptorType,VK_LUZ_ENLACES - 2}, {b[VK_LUZ_AJUSTES].descriptorType,1}};
    VkDescriptorPoolCreateInfo pool = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets=1, .poolSizeCount=3, .pPoolSizes=cupo};
    if (!VK_CREAR(K.enlaces, K.f.CreateDescriptorPool(K.d, &pool, NULL, &K.enlaces))) return false;
    VkDescriptorSetAllocateInfo grupo = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool=K.enlaces, .descriptorSetCount=1, .pSetLayouts=&K.forma};
    if (!VK_BIEN(K.f.AllocateDescriptorSets(K.d, &grupo, &K.grupo)) ||
        !vk_caja(&K.cajas[VK_LUZ_AJUSTES], AJUSTES, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_SUBIDA) ||
        !vk_caja(&K.cajas[VK_LUZ_AZUL], TABLAS_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                 VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_DATOS)) return false;
    void *p = vk_destino(&K.cajas[VK_LUZ_AZUL], 0, TABLAS_BYTES);
    if (!p) return false;
    memcpy(p, tablas_luz(), TABLAS_BYTES);
    return vk_subir(&K.cajas[VK_LUZ_AZUL], 0, TABLAS_BYTES);
}

static const char *const vk_nombres[] = {"sencillo", "completo", "amplio", "rapida", "imagen"};

#if __has_include("huellas.inc")
#include "huellas.inc"
#endif

// También se comprueban los archivos de FORMIR_VULKAN_DIR.
static bool vk_comprobar(unsigned modo, const uint8_t *datos, size_t n) {
#ifdef FORMIR_VULKAN_CRC
    static const uint32_t esperadas[] = FORMIR_VULKAN_CRC;
    _Static_assert(sizeof esperadas / sizeof *esperadas == sizeof K.programas / sizeof *K.programas,
                   "falta una huella de luz");
    uint32_t tabla[256];
    for (unsigned i = 0; i < 256; i++) {
        uint32_t x = i;
        for (unsigned j = 0; j < 8; j++) x = (x >> 1) ^ ((x & 1u) ? 0xedb88320u : 0u);
        tabla[i] = x;
    }
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < n; i++) crc = (crc >> 8) ^ tabla[(crc ^ datos[i]) & 255u];
    if (~crc == esperadas[modo]) return true;
#else
    (void)modo; (void)datos; (void)n;
#endif
    return vk_error("SPIR-V sin huella válida, ejecutar tarjeta/vulkan/compilar.sh");
}

static bool vk_programa(unsigned modo) {
    static const char *const entradas[] = {"exponer_tarjeta", "exponer_tarjeta_completo",
                                           "exponer_tarjeta_amplio", "exponer_tarjeta_rapida", "exponer_tarjeta_imagen"};
    const char *dir = getenv("FORMIR_VULKAN_DIR");
    if (!dir || !*dir) dir = "tarjeta/vulkan";
    char ruta[4096];
    if (snprintf(ruta, sizeof ruta, "%s/%s.spv", dir, vk_nombres[modo]) >= (int)sizeof ruta)
        return vk_error("ruta de programa Vulkan demasiado larga");
    FILE *f = fopen(ruta, "rb");
    if (!f) {
        snprintf(motivo, sizeof motivo, "no se pudo abrir %.450s (revisa FORMIR_VULKAN_DIR)", ruta);
        return false;
    }
    long n = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    rewind(f);
    uint32_t *codigo = n >= 20 && !(n % 4) && n <= 64 * 1024 * 1024 ? malloc(n) : NULL;
    bool bien = codigo && fread(codigo, 1, n, f) == (size_t)n && codigo[0] == 0x07230203;
    fclose(f);
    if (!bien) { free(codigo); return vk_error("programa SPIR-V incompleto o inválido"); }
    if (!vk_comprobar(modo, (const uint8_t *)codigo, n)) { free(codigo); return false; }
    VkShaderModuleCreateInfo info = {.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize=n, .pCode=codigo};
    VkShaderModule modulo;
    bien = VK_BIEN(K.f.CreateShaderModule(K.d, &info, NULL, &modulo));
    VkPipelineCache cache = VK_NULL_HANDLE;
#ifdef _WIN32
    wchar_t archivo[MAX_PATH];
    ClavePrograma clave = {0};
    if (bien && directorio[0]) {
        clave.formato = UINT64_C(0x564b50534f000001);
        clave.modelo = ((uint64_t)K.propiedades.vendorID << 32) | K.propiedades.deviceID;
        clave.controlador = K.propiedades.driverVersion;
        clave.firma = huella(K.propiedades.pipelineCacheUUID, VK_UUID_SIZE);
        clave.programa = huella(codigo, n);
        swprintf(archivo, MAX_PATH, L"%ls\\vk-%016llx.bin", directorio, (unsigned long long)clave.programa);
        D3D12_CACHED_PIPELINE_STATE previo = leer_estado(archivo, clave);
        VkPipelineCacheCreateInfo ci = {.sType=VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
            .initialDataSize=previo.CachedBlobSizeInBytes, .pInitialData=previo.pCachedBlob};
        VkResult r = K.f.CreatePipelineCache(K.d, &ci, NULL, &cache);
        free((void *)previo.pCachedBlob);
        if (r != VK_SUCCESS) cache = VK_NULL_HANDLE;
    }
#endif
    free(codigo);
    if (!bien) return false;
    VkComputePipelineCreateInfo p = {.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .layout=K.firma, .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage=VK_SHADER_STAGE_COMPUTE_BIT, .module=modulo, .pName=entradas[modo]}};
    bien = VK_CREAR(K.programas[modo], K.f.CreateComputePipelines(K.d, cache, 1, &p, NULL, &K.programas[modo]));
#ifdef _WIN32
    if (cache) {
        size_t bytes = 0;
        if (bien && K.f.GetPipelineCacheData(K.d, cache, &bytes, NULL) == VK_SUCCESS && bytes && bytes <= MAX_ESTADO) {
            void *datos = malloc(bytes);
            if (datos && K.f.GetPipelineCacheData(K.d, cache, &bytes, datos) == VK_SUCCESS)
                guardar_estado(archivo, clave, datos, bytes);
            free(datos);
        }
        K.f.DestroyPipelineCache(K.d, cache, NULL);
    }
#endif
    K.f.DestroyShaderModule(K.d, modulo, NULL);
    return bien;
}

static bool vk_preparar(void) {
    if (!vk_armar()) return false;
    // La subida de una escena grande no se queda ocupando RAM si ya solo pasan cosas chicas.
    if (K.subida.bytes > 16u << 20 && ++K.ocio > 2) vk_soltar(&K.subida);
    VkWriteDescriptorSetAccelerationStructureKHR mundo = {
        .sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount=1, .pAccelerationStructures=&K.mundo.arbol};
    VkWriteDescriptorSet e[VK_LUZ_ENLACES];
    VkDescriptorBufferInfo b[VK_LUZ_ENLACES];
    e[0] = (VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext=&mundo,
        .dstSet=K.grupo, .descriptorCount=1, .descriptorType=VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR};
    for (unsigned i = 1; i < VK_LUZ_ENLACES; i++) {
        if (!K.cajas[i].buffer) return vk_error("falta una lista de luz");
        b[i] = (VkDescriptorBufferInfo){.buffer=K.cajas[i].buffer, .range=K.cajas[i].bytes};
        e[i] = (VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet=K.grupo,
            .dstBinding=i, .descriptorCount=1, .pBufferInfo=&b[i],
            .descriptorType=i == VK_LUZ_AJUSTES ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
    }
    K.f.UpdateDescriptorSets(K.d, VK_LUZ_ENLACES, e, 0, NULL);
    return true;
}

static bool vk_correr(unsigned modo, const uint32_t *a) {
    uint32_t x = (a[16]+7)/8, y = (a[21]+7)/8;
    if (x > K.propiedades.limits.maxComputeWorkGroupCount[0] ||
        y > K.propiedades.limits.maxComputeWorkGroupCount[1]) return vk_error("franja demasiado grande");
    if (a[21] < a[17]) K.franjas++;
    K.al_dia = false;
    memcpy(K.cajas[VK_LUZ_AJUSTES].mapa, a, AJUSTES);
    if (!vk_empezar()) return false;
    K.f.CmdBindPipeline(K.orden, VK_PIPELINE_BIND_POINT_COMPUTE, K.programas[modo]);
    K.f.CmdBindDescriptorSets(K.orden, VK_PIPELINE_BIND_POINT_COMPUTE, K.firma, 0, 1, &K.grupo, 0, NULL);
    vk_marcar(0);
    K.f.CmdDispatch(K.orden, x, y, 1);
    vk_marcar(1);
    // La suma queda visible tanto para la siguiente franja como para la bajada.
    vk_barrera(VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
               VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_HOST_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
               VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT);
    if (!vk_enviar()) return false;
    vk_sumar_marcas();
    return true;
}
