#include "unidad.inc"

typedef struct { float p[3], b[3], c[3]; } Vertices;
typedef struct { float p[3]; uint32_t id; float u[3]; uint32_t x; float v[3]; uint32_t y; } TrianguloPlano;
enum { SIN_NIVEL = 1, SIN_MODELO, SIN_MEMORIA, SIN_PROGRAMA, SIN_MALLA, SOLO_MANO, SIN_ENTEROS };
static struct {
    ID3D12Device5 *disp;
    ID3D12GraphicsCommandList4 *lista;
    Paso paso, dibujo, agua, completo, rapida, amplio, humo, con_imagen;
    Caja malla, mundo;
    Vertices *vertices;
    size_t n;
    bool pendiente, uso_unidad;
    // Con la malla armada y todo quieto, de los vértices solo queda su huella. `cambiante`: alguna pieza cambió sola y se conservan.
    bool cambiante, sin_huella;
    uint64_t huella[2];
    uint64_t armar_us, veces, temporal;
    unsigned nota;
} R;

static void piezas_soltar(void);
static void ligas_soltar(void);
static void dxr_soltar(void) {
    piezas_soltar();
    ligas_soltar();
    g_soltar(&R.malla);
    g_soltar(&R.mundo);
    g_soltar_paso(&R.paso);
    g_soltar_paso(&R.dibujo);
    g_soltar_paso(&R.agua);
    g_soltar_paso(&R.completo);
    g_soltar_paso(&R.rapida);
    g_soltar_paso(&R.amplio);
    g_soltar_paso(&R.humo);
    g_soltar_paso(&R.con_imagen);
    SUELTA(R.lista);
    SUELTA(R.disp);
    free(R.vertices);
    R.vertices = NULL;
    R.n = 0;
    R.pendiente = R.cambiante = false;
    R.temporal = 0;
}
static bool dxr_mano(unsigned causa) {
    if (mal(ID3D12Device_GetDeviceRemovedReason(G.disp), "la tarjeta dejó de responder")) return false;
    dxr_soltar();
    // A mano un empate puede salir distinto: no se mezclan cuadros de los dos modos.
    olvidar_vecinos();
    R.nota = causa;
    return true;
}
static bool dxr_memoria(void) {
    if (en_vuelo) { snprintf(motivo, sizeof motivo, "sin memoria para los rayos"); return false; }
    return R.disp && dxr_mano(SIN_MEMORIA);
}
// Si falló Close, la orden nunca salió y la lista ya no se puede reusar.
static bool dxr_reintentar(void) {
    if (G.cierre != E_OUTOFMEMORY || !dxr_memoria()) return false;
    SUELTA(G.lista);
    return !mal(ID3D12CommandAllocator_Reset(G.mem), "no se pudo reusar la memoria de órdenes") &&
        !mal(ID3D12Device_CreateCommandList(G.disp, 0, D3D12_COMMAND_LIST_TYPE_COMPUTE, G.mem, NULL,
            &IID_ID3D12GraphicsCommandList, (void **)&G.lista), "no se pudo crear la lista de órdenes");
}
static bool dxr_abrir(void) {
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 opciones = {0};
    D3D12_FEATURE_DATA_SHADER_MODEL modelo = {D3D_SHADER_MODEL_6_5};
    if (FAILED(ID3D12Device_CheckFeatureSupport(G.disp, D3D12_FEATURE_D3D12_OPTIONS5, &opciones, sizeof opciones)) ||
        opciones.RaytracingTier < D3D12_RAYTRACING_TIER_1_1) return dxr_mano(SIN_NIVEL);
    if (FAILED(ID3D12Device_CheckFeatureSupport(G.disp, D3D12_FEATURE_SHADER_MODEL, &modelo, sizeof modelo)) ||
        modelo.HighestShaderModel < D3D_SHADER_MODEL_6_5) return dxr_mano(SIN_MODELO);
    D3D12_FEATURE_DATA_D3D12_OPTIONS1 enteros = {0};
    if (FAILED(ID3D12Device_CheckFeatureSupport(G.disp, D3D12_FEATURE_D3D12_OPTIONS1, &enteros, sizeof enteros)) ||
        !enteros.Int64ShaderOps) return dxr_mano(SIN_ENTEROS);
    if (FAILED(ID3D12Device_QueryInterface(G.disp, &IID_ID3D12Device5, (void **)&R.disp)) ||
        FAILED(ID3D12GraphicsCommandList_QueryInterface(G.lista, &IID_ID3D12GraphicsCommandList4, (void **)&R.lista))) return dxr_mano(SIN_PROGRAMA);
    return true;
}

static Vertices dxr_vertices(const void *plano) {
    TrianguloPlano g;
    memcpy(&g, plano, sizeof g);
    Vertices t;
    for (int j = 0; j < 3; j++) {
        t.p[j] = g.p[j];
        t.b[j] = g.p[j] + g.u[j];
        t.c[j] = g.p[j] + g.v[j];
    }
    return t;
}
static void dxr_huella(uint64_t h[2], const Vertices *t) {
    uint32_t x[9];
    memcpy(x, t, sizeof x);
    for (int i = 0; i < 9; i++) {
        h[0] = (h[0] ^ x[i]) * UINT64_C(0x100000001b3);
        h[1] = (h[1] + x[i] + 1) * UINT64_C(0x9e3779b97f4a7c15);
        h[1] ^= h[1] >> 29;
    }
}
static void dxr_soltar_vertices(void) {
    // La piel se entrega completa. No recorrer nueve componentes por cara para reconocerla.
    R.sin_huella = G.liquido;
    if (!R.sin_huella) {
        R.huella[0] = R.huella[1] = UINT64_C(0xcbf29ce484222325);
        for (size_t i = 0; i < R.n; i++) dxr_huella(R.huella, &R.vertices[i]);
    }
    free(R.vertices);
    R.vertices = NULL;
}
// Antes de cambiar una pieza suelta: los vértices que ya se soltaron salen de la lista que está en la tarjeta.
static bool dxr_reponer(Caja *lista) {
    if (!R.disp || !R.n) return true;
    R.cambiante = true;
    if (R.vertices) return true;
    uint8_t *planos = malloc(R.n * sizeof(TrianguloPlano));
    R.vertices = malloc(R.n * sizeof(Vertices));
    bool bien = planos && R.vertices && g_leer(lista, planos, R.n * sizeof(TrianguloPlano));
    for (size_t i = 0; bien && i < R.n; i++) R.vertices[i] = dxr_vertices(planos + i * sizeof(TrianguloPlano));
    free(planos);
    if (bien) return true;
    free(R.vertices);
    R.vertices = NULL;
    return dxr_memoria();
}

// Se conserva la geometría, sin id ni material. Una subida idéntica no invalida la malla.
static bool dxr_recibir(size_t desde, const void *datos, size_t n, bool completa) {
    if (!R.disp) return true;
    if (completa && (n != R.n || (!R.vertices && R.sin_huella))) {
        if (!n || n > D3D12_RAYTRACING_MAX_PRIMITIVES_PER_BOTTOM_LEVEL_ACCELERATION_STRUCTURE) return dxr_mano(SIN_MALLA);
        free(R.vertices);
        R.vertices = malloc(n * sizeof(Vertices));
        if (!R.vertices) return dxr_memoria();
        R.n = n;
        R.pendiente = true;
    }
    if (desde > R.n || n > R.n - desde) return dxr_mano(SIN_MALLA);
    if (!R.vertices) {
        // Un cambio suelto pasa antes por dxr_reponer.
        if (!completa) return dxr_mano(SIN_MALLA);
        uint64_t h[2] = {UINT64_C(0xcbf29ce484222325), UINT64_C(0xcbf29ce484222325)};
        for (size_t i = 0; i < n; i++) {
            Vertices t = dxr_vertices((const uint8_t *)datos + i * sizeof(TrianguloPlano));
            dxr_huella(h, &t);
        }
        if (!R.pendiente && !memcmp(h, R.huella, sizeof h)) return true;
        R.vertices = malloc(R.n * sizeof(Vertices));
        if (!R.vertices) return dxr_memoria();
        R.pendiente = true;
    }
    for (size_t i = 0; i < n; i++) {
        Vertices t = dxr_vertices((const uint8_t *)datos + i * sizeof(TrianguloPlano));
        if (!R.pendiente && memcmp(&R.vertices[desde + i], &t, sizeof t)) R.pendiente = true;
        R.vertices[desde + i] = t;
    }
    return true;
}

static uint64_t alinear_as(uint64_t bytes) {
    uint64_t a = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT;
    return (bytes + a - 1) / a * a;
}
static bool dxr_resultado(Caja *c, uint64_t bytes) {
    c->r = reservar(alinear_as(bytes), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
    c->bytes = c->r ? alinear_as(bytes) : 0;
    return c->r != NULL;
}
static void dxr_construir(D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS entrada, Caja destino, ID3D12Resource *temporal) {
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC d = {
        .Inputs = entrada,
        .DestAccelerationStructureData = ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)destino.r),
        .ScratchAccelerationStructureData = temporal ? ID3D12Resource_GetGPUVirtualAddress(temporal) : 0
    };
    if (entrada.Flags & D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE)
        d.SourceAccelerationStructureData = d.DestAccelerationStructureData;
    ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure(R.lista, &d, 0, NULL);
    // Ordena tanto el resultado como la reutilización del temporal.
    D3D12_RESOURCE_BARRIER b = {.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV, .UAV = {NULL}};
    ID3D12GraphicsCommandList_ResourceBarrier(G.lista, 1, &b);
}
static bool dxr_armar(void) {
    g_soltar(&R.malla);
    g_soltar(&R.mundo);
    D3D12_RAYTRACING_GEOMETRY_DESC geometria = {
        .Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES,
        .Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE,
        .Triangles = {.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT, .VertexCount = (UINT)(R.n * 3), .VertexBuffer = {.StrideInBytes = 12}}
    };
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS malla = {
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL,
        .Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE,
        .NumDescs = 1, .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY, .pGeometryDescs = &geometria
    };
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS mundo = {
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL,
        .NumDescs = 1, .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY
    };
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO a = {0}, b = {0};
    ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(R.disp, &malla, &a);
    ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(R.disp, &mundo, &b);
    if (!a.ResultDataMaxSizeInBytes || !b.ResultDataMaxSizeInBytes) return dxr_mano(SIN_MALLA);
    R.temporal = alinear_as(a.ScratchDataSizeInBytes > b.ScratchDataSizeInBytes ? a.ScratchDataSizeInBytes : b.ScratchDataSizeInBytes);
    uint64_t bytes = sizeof(D3D12_RAYTRACING_INSTANCE_DESC) + R.n * sizeof(Vertices);
    if (!cabe_video(0, alinear_as(a.ResultDataMaxSizeInBytes) + alinear_as(b.ResultDataMaxSizeInBytes) +
                       R.temporal + bytes)) return dxr_memoria();
    if (!dxr_resultado(&R.malla, a.ResultDataMaxSizeInBytes) || !dxr_resultado(&R.mundo, b.ResultDataMaxSizeInBytes)) return dxr_memoria();

    D3D12_RAYTRACING_INSTANCE_DESC instancia = {
        .Transform = {{1,0,0,0},{0,1,0,0},{0,0,1,0}}, .InstanceMask = 255,
        .AccelerationStructure = ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)R.malla.r)
    };
    // La piel ya subió sus triángulos. Reutilizar la subida tras su valla evita
    // reservar y liberar otros 36 MB por millón de triángulos en cada cuadro.
    ID3D12Resource *sube;
    if (G.liquido) {
        if (!g_subida(bytes)) return dxr_memoria();
        sube = G.sube;
        ID3D12Resource_AddRef(sube);
    } else sube = reservar(bytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    ID3D12Resource *temporal = R.temporal ? reservar(R.temporal, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS) : NULL;
    void *p = NULL;
    D3D12_RANGE nada = {0, 0};
    if (!sube || (R.temporal && !temporal) || FAILED(ID3D12Resource_Map(sube, 0, &nada, &p))) {
        SUELTA(sube); SUELTA(temporal);
        return dxr_memoria();
    }
    memcpy(p, &instancia, sizeof instancia);
    memcpy((uint8_t *)p + sizeof instancia, R.vertices, bytes - sizeof instancia);
    ID3D12Resource_Unmap(sube, 0, NULL);
    // El constructor vuelve a leer vértices dispersos. En mallas grandes
    // conviene cruzar PCIe una vez, en orden, y construir desde memoria local.
    ID3D12Resource *local = NULL;
    if (G.liquido && bytes >= (1u << 20)) {
        uint64_t concedida, libre;
        if (g_memoria(&concedida, &libre) && libre >= bytes + 500000000 + 65536)
            local = intentar_reserva(bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COPY_DEST);
        if (local) {
            ID3D12GraphicsCommandList_CopyBufferRegion(G.lista, local, 0, sube, 0, bytes);
            D3D12_RESOURCE_BARRIER cambio = {.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
                .Transition = {local, 0, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE}};
            ID3D12GraphicsCommandList_ResourceBarrier(G.lista, 1, &cambio);
        }
    }
    mundo.InstanceDescs = ID3D12Resource_GetGPUVirtualAddress((local ? local : sube));
    geometria.Triangles.VertexBuffer.StartAddress = mundo.InstanceDescs + sizeof instancia;
    dxr_construir(malla, R.malla, temporal);
    dxr_construir(mundo, R.mundo, temporal);
    bool bien = g_envia();
    SUELTA(local);
    SUELTA(sube); SUELTA(temporal);
    if (!bien) return dxr_reintentar();
    if (!R.cambiante) dxr_soltar_vertices();
    R.pendiente = false;
    R.veces++;
    return true;
}
#include "piezas.inc"

static bool dxr_preparar(void) {
    if (!R.disp) return true;
    if (!R.n) return dxr_mano(SIN_MALLA);
    if (!R.pendiente) return true;
    if (!R.vertices) return dxr_memoria();
    uint64_t inicio = ahora();
    bool bien = P.n ? piezas_armar() : dxr_armar();
    R.armar_us += ahora() - inicio;
    return bien;
}
