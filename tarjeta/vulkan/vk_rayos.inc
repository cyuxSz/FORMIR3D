// Una sola malla en el orden de TrianguloPlano. El índice de instancia es cero.
#ifndef _WIN32
typedef struct { float p[3]; uint32_t id; float u[3]; uint32_t x; float v[3]; uint32_t y; } TrianguloPlano;
typedef struct { float p[3], b[3], c[3]; } Vertices;
#endif
_Static_assert(sizeof(TrianguloPlano) == 48 && sizeof(Vertices) == 36, "geometría de luz");

static bool vk_reservar_arbol(VkArbol *arbol, VkAccelerationStructureTypeKHR tipo,
                              const VkAccelerationStructureGeometryKHR *geo, uint32_t n,
                              VkAccelerationStructureBuildGeometryInfoKHR *info, VkDeviceSize *temporal) {
    *info = (VkAccelerationStructureBuildGeometryInfoKHR){
        .sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type=tipo, .mode=VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .flags=VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .geometryCount=1, .pGeometries=geo};
    VkAccelerationStructureBuildSizesInfoKHR tamanos = {
        .sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    K.f.GetAccelerationStructureBuildSizesKHR(K.d, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                              info, &n, &tamanos);
    if (!vk_caja(&arbol->caja, tamanos.accelerationStructureSize,
                 VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                 VK_LOCAL)) return false;
    VkAccelerationStructureCreateInfoKHR crear = {.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
        .buffer=arbol->caja.buffer, .size=tamanos.accelerationStructureSize, .type=tipo};
    // Tras un fallo el asa queda indefinida.
    arbol->arbol = VK_NULL_HANDLE;
    if (!VK_BIEN(K.f.CreateAccelerationStructureKHR(K.d, &crear, NULL, &arbol->arbol))) {
        arbol->arbol = VK_NULL_HANDLE;
        return false;
    }
    info->dstAccelerationStructure = arbol->arbol;
    if (*temporal < tamanos.buildScratchSize) *temporal = tamanos.buildScratchSize;
    return true;
}

static bool vk_construir(uint32_t n) {
    // La instancia va primero, alineada a 16 bytes. Detrás van los vértices.
    VkCaja *entrada = &K.entrada;
    VkBufferUsageFlags uso = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
                             VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    size_t inicio = sizeof(VkAccelerationStructureInstanceKHR);
    if (!vk_caja(entrada, inicio + n * sizeof(Vertices), uso, VK_DATOS)) return false;
    VkAccelerationStructureGeometryKHR geo = {.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType=VK_GEOMETRY_TYPE_TRIANGLES_KHR, .flags=VK_GEOMETRY_OPAQUE_BIT_KHR,
        .geometry.triangles={.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
            .vertexFormat=VK_FORMAT_R32G32B32_SFLOAT, .vertexStride=12, .maxVertex=3*n-1,
            .vertexData.deviceAddress=entrada->direccion + inicio, .indexType=VK_INDEX_TYPE_NONE_KHR}};
    VkAccelerationStructureGeometryKHR inst = {.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType=VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry.instances={.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
            .data.deviceAddress=entrada->direccion}};
    VkAccelerationStructureBuildGeometryInfoKHR malla, mundo;
    VkDeviceSize bytes = 0;
    if (!vk_reservar_arbol(&K.malla, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, &geo, n, &malla, &bytes) ||
        !vk_reservar_arbol(&K.mundo, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &inst, 1, &mundo, &bytes)) return false;
    VkDeviceSize alineacion = K.limites.minAccelerationStructureScratchOffsetAlignment;
    VkDeviceSize mascara = (alineacion ? alineacion : 256) - 1;
    if (!vk_caja(&K.auxiliar, bytes + mascara + 1,
                 VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VK_LOCAL)) return false;
    malla.scratchData.deviceAddress = mundo.scratchData.deviceAddress = (K.auxiliar.direccion + mascara) & ~mascara;
    if (K.auxiliar.reserva > K.temporal) K.temporal = K.auxiliar.reserva;

    VkAccelerationStructureDeviceAddressInfoKHR da = {
        .sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, .accelerationStructure=K.malla.arbol};
    VkAccelerationStructureInstanceKHR instancia = {
        .transform.matrix={{1,0,0,0},{0,1,0,0},{0,0,1,0}}, .mask=255,
        .accelerationStructureReference=K.f.GetAccelerationStructureDeviceAddressKHR(K.d, &da)};
    if (!instancia.accelerationStructureReference) return vk_error("malla sin dirección Vulkan");
    uint8_t *p = vk_destino(entrada, 0, entrada->bytes);
    if (!p) return false;
    memcpy(p, &instancia, sizeof instancia);
    Vertices *v = (Vertices *)(p + inicio);
    for (size_t i = 0; i < n; i++) {
        TrianguloPlano g;
        memcpy(&g, (const uint8_t *)L.lista[1].r + i * sizeof g, sizeof g);
        for (int j = 0; j < 3; j++) {
            v[i].p[j] = g.p[j];
            v[i].b[j] = g.p[j] + g.u[j];
            v[i].c[j] = g.p[j] + g.v[j];
        }
    }

    if (!vk_empezar()) return false;
    if (!entrada->mapa) vk_copiar_subida(entrada, 0, entrada->bytes);
    VkAccelerationStructureBuildRangeInfoKHR rango = {.primitiveCount=n};
    const VkAccelerationStructureBuildRangeInfoKHR *r = &rango;
    VkPipelineStageFlags etapa = VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    VkAccessFlags lee = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
    VkAccessFlags escribe = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
    K.f.CmdBuildAccelerationStructuresKHR(K.orden, 1, &malla, &r);
    // El mundo lee la malla y vuelve a escribir en el mismo temporal.
    vk_barrera(etapa, lee | escribe, etapa, lee | escribe);
    rango.primitiveCount = 1;
    K.f.CmdBuildAccelerationStructuresKHR(K.orden, 1, &mundo, &r);
    vk_barrera(etapa, escribe, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, lee);
    return vk_enviar();
}

static bool vk_armar(void) {
    if (!K.cambio && K.mundo.arbol) return true;
    size_t n = K.triangulos;
    if (!n || n > K.limites.maxPrimitiveCount || n > UINT32_MAX / 3 ||
        n > K.cajas[1].bytes / sizeof(TrianguloPlano)) return vk_error("cantidad de triángulos fuera de rango");
    uint64_t t = ahora();
    vk_soltar_arbol(&K.mundo);
    vk_soltar_arbol(&K.malla);
    bool bien = vk_construir((uint32_t)n);
    if (K.por_cerrar) return false;
    vk_soltar(&K.auxiliar);
    vk_soltar(&K.entrada);
    if (bien) {
        K.cambio = false;
        K.armados++;
        K.armar_us += ahora() - t;
    } else {
        // No dejar árboles a medias antes de pasar al respaldo.
        vk_soltar_arbol(&K.mundo);
        vk_soltar_arbol(&K.malla);
    }
    return bien;
}
