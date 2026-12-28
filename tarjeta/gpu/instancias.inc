// Un buffer de resultados para todas las BLAS. El controlador alinea cada
// estructura a 256 bytes; reservar un recurso por pieza costaría páginas enteras.
#if __has_include("grupos.inc")
#include "grupos.inc"
#define CON_GRUPOS 1
#endif

typedef struct { uint32_t base, caras, flexible; } Rango;
typedef struct {
    float x[3]; uint32_t malla;
    float y[3]; uint32_t id;
    float z[3]; uint32_t normal;
    float o[3]; uint32_t base;
    float centro[3]; uint32_t n4;
    float origen[3]; uint32_t n5;
} MarcoLocal;
_Static_assert(sizeof(MarcoLocal) == 96, "Marco de grupos.hlsl");
typedef struct { Rango rango; uint64_t lugar; } MallaLocal;
static struct {
    Paso paso;
    MallaLocal *mallas;
    size_t n, piezas, tintas, palabras;
    Caja temporal;
    ID3D12Resource *lista;
    uint64_t sin_compactar, actualizadas, subidos;
    bool activa, pendiente;
} D;

static void dejar_grupos(void) {
    free(D.mallas);
    SUELTA(D.lista);
    g_soltar(&D.temporal);
    g_soltar_paso(&D.paso);
    memset(&D, 0, sizeof D);
}
static uint64_t direccion(Caja c) {
    return ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)c.r);
}
static void ordenar_as(void) {
    D3D12_RESOURCE_BARRIER b = {.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV, .UAV = {NULL}};
    ID3D12GraphicsCommandList_ResourceBarrier(G.lista, 1, &b);
}
typedef D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS EntradaAS;
typedef D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO MedidasAS;
#define OPCION_AS(x) D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_##x

static EntradaAS entrada_local(Rango r, uint64_t puntos, D3D12_RAYTRACING_GEOMETRY_DESC *g) {
    *g = (D3D12_RAYTRACING_GEOMETRY_DESC){
        .Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES,
        .Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE,
        .Triangles = {.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT, .VertexCount = 3 * r.caras,
                      .VertexBuffer = {.StartAddress = puntos + 36ull * r.base, .StrideInBytes = 12}}
    };
    return (EntradaAS){.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL,
        .Flags = OPCION_AS(ALLOW_COMPACTION) | OPCION_AS(PREFER_FAST_TRACE) | (r.flexible ? OPCION_AS(ALLOW_UPDATE) : 0),
        .NumDescs = 1, .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY, .pGeometryDescs = g};
}
static EntradaAS entrada_mundo(size_t n) {
    return (EntradaAS){.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL,
        .NumDescs = (UINT)n, .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY};
}
static void armar_local(EntradaAS entrada, uint64_t destino, bool actualizar) {
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC d = {
        .Inputs = entrada, .DestAccelerationStructureData = destino,
        .SourceAccelerationStructureData = actualizar ? destino : 0,
        .ScratchAccelerationStructureData = direccion(D.temporal)
    };
    if (actualizar) d.Inputs.Flags |= OPCION_AS(PERFORM_UPDATE);
    ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure(R.lista, &d, 0, NULL);
    ordenar_as();
    R.procesados += entrada.pGeometryDescs->Triangles.VertexCount / 3;
    if (actualizar) D.actualizadas++; else R.blas++;
}

static bool compactar(uint64_t puntos) {
    Caja inicial = {0}, medidas = {0};
    uint64_t bytes = D.n * sizeof(uint64_t);
    uint64_t *tamanos = malloc(bytes);
    bool bien = false;
    if (!tamanos || !dxr_resultado(&inicial, D.sin_compactar) ||
        !(medidas.r = reservar(bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS))) goto fin;
    for (size_t i = 0; i < D.n; i++) {
        D3D12_RAYTRACING_GEOMETRY_DESC g;
        EntradaAS e = entrada_local(D.mallas[i].rango, puntos, &g);
        uint64_t origen = direccion(inicial) + D.mallas[i].lugar;
        armar_local(e, origen, false);
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC info = {
            .DestBuffer = direccion(medidas) + i * 8,
            .InfoType = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_COMPACTED_SIZE
        };
        ID3D12GraphicsCommandList4_EmitRaytracingAccelerationStructurePostbuildInfo(R.lista, &info, 1, &origen);
    }
    D3D12_RESOURCE_BARRIER b = {.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition = {medidas.r, 0, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE}};
    ID3D12GraphicsCommandList_ResourceBarrier(G.lista, 1, &b);
    // La bajada ya está reservada antes de grabar las órdenes.
    if (!g_leer(&medidas, tamanos, bytes)) goto fin;
    uint64_t total = 0;
    for (size_t i = 0; i < D.n; i++) {
        if (!tamanos[i] || tamanos[i] > D.sin_compactar) goto fin;
        total += alinear_as(tamanos[i]);
    }
    if (!dxr_resultado(&R.malla, total)) goto fin;
    uint64_t lugar = 0;
    for (size_t i = 0; i < D.n; i++) {
        ID3D12GraphicsCommandList4_CopyRaytracingAccelerationStructure(R.lista,
            direccion(R.malla) + lugar, direccion(inicial) + D.mallas[i].lugar,
            D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT);
        D.mallas[i].lugar = lugar;
        lugar += alinear_as(tamanos[i]);
    }
    ordenar_as();
    bien = g_envia();
fin:
    free(tamanos);
    g_soltar(&inicial);
    g_soltar(&medidas);
    return bien;
}

static bool preparar_locales(const Rango *rangos, size_t n, size_t piezas, uint64_t puntos, size_t caras) {
    D.mallas = calloc(n, sizeof *D.mallas);
    if (!D.mallas || !g_bajada(n * 8) || !R.disp) return false;
    D.n = n;
    D.piezas = piezas;
    EntradaAS mundo = entrada_mundo(piezas);
    MedidasAS b = {0};
    ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(R.disp, &mundo, &b);
    if (!b.ResultDataMaxSizeInBytes || !dxr_resultado(&R.mundo, b.ResultDataMaxSizeInBytes)) return false;
    R.temporal = b.ScratchDataSizeInBytes;
    for (size_t i = 0; i < n; i++) {
        Rango r = rangos[i];
        if (!r.caras || r.base != R.n || r.caras > caras - R.n ||
            r.caras > D3D12_RAYTRACING_MAX_PRIMITIVES_PER_BOTTOM_LEVEL_ACCELERATION_STRUCTURE) return false;
        R.n += r.caras;
        D3D12_RAYTRACING_GEOMETRY_DESC g;
        EntradaAS e = entrada_local(r, puntos, &g);
        MedidasAS a = {0};
        ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(R.disp, &e, &a);
        if (!a.ResultDataMaxSizeInBytes) return false;
        D.mallas[i] = (MallaLocal){r, D.sin_compactar};
        D.sin_compactar += alinear_as(a.ResultDataMaxSizeInBytes);
        if (a.ScratchDataSizeInBytes > R.temporal) R.temporal = a.ScratchDataSizeInBytes;
        if (a.UpdateScratchDataSizeInBytes > R.temporal) R.temporal = a.UpdateScratchDataSizeInBytes;
    }
    if (R.n != caras) return false;
    R.temporal = alinear_as(R.temporal ? R.temporal : 256);
    D.temporal.r = reservar(R.temporal, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    D.temporal.bytes = R.temporal;
    D.lista = reservar(piezas * sizeof(D3D12_RAYTRACING_INSTANCE_DESC), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    return D.temporal.r && D.lista && compactar(puntos);
}

static bool preparar_instancias(const MarcoLocal *m, size_t n) {
    if (n != D.piezas) return false;
    D3D12_RAYTRACING_INSTANCE_DESC *lista;
    D3D12_RANGE nada = {0, 0};
    if (FAILED(ID3D12Resource_Map(D.lista, 0, &nada, (void **)&lista))) return false;
    bool bien = true;
    for (size_t i = 0; i < n; i++) {
        if (m[i].malla >= D.n) { bien = false; break; }
        MallaLocal a = D.mallas[m[i].malla];
        if (m[i].base != a.rango.base || (uint64_t)m[i].id + a.rango.caras > D.tintas ||
            m[i].normal < D.tintas || (uint64_t)m[i].normal + 9ull * a.rango.caras > D.palabras) { bien = false; break; }
        D3D12_RAYTRACING_INSTANCE_DESC d = {.InstanceID = (UINT)i, .InstanceMask = 255,
            .AccelerationStructure = direccion(R.malla) + a.lugar};
        for (int j = 0; j < 3; j++) {
            d.Transform[j][0] = m[i].x[j];
            d.Transform[j][1] = m[i].y[j];
            d.Transform[j][2] = m[i].z[j];
            d.Transform[j][3] = m[i].origen[j];
        }
        lista[i] = d;
    }
    ID3D12Resource_Unmap(D.lista, 0, NULL);
    D.pendiente = bien;
    return bien;
}
static bool armar_instancias(void) {
    if (!D.pendiente) return true;
    uint64_t inicio = ahora();
    EntradaAS e = entrada_mundo(D.piezas);
    e.InstanceDescs = ID3D12Resource_GetGPUVirtualAddress(D.lista);
    dxr_construir(e, R.mundo, D.temporal.r);
    if (!g_envia()) return false;
    R.armar_us += ahora() - inicio;
    R.veces++;
    D.pendiente = false;
    return true;
}
