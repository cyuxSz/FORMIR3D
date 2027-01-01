// Sólo una entrada de generación. Los aciertos y las sombras siguen usando RayQuery.
#include "ordenar.inc"
typedef struct {
    ID3D12StateObject *estado;
    ID3D12Resource *tabla;
    bool intento;
} Orden;
static Orden ordenes[8];

static void ser_soltar(void) {
    for (unsigned i = 0; i < 8; i++) {
        SUELTA(ordenes[i].tabla);
        SUELTA(ordenes[i].estado);
        ordenes[i].intento = false;
    }
}

static bool ser_disponible(void) {
    // ABI de SM 6.9 y D3D12_FEATURE_DATA_D3D12_OPTIONS22, también con headers 26100.
    D3D12_FEATURE_DATA_SHADER_MODEL modelo = {(D3D_SHADER_MODEL)0x69};
    struct { BOOL ShaderExecutionReorderingActuallyReorders, vistas; UINT grupos, mallas; } opciones = {0};
    return SUCCEEDED(ID3D12Device_CheckFeatureSupport(G.disp, D3D12_FEATURE_SHADER_MODEL, &modelo, sizeof modelo)) &&
        modelo.HighestShaderModel >= (D3D_SHADER_MODEL)0x69 &&
        SUCCEEDED(ID3D12Device_CheckFeatureSupport(G.disp, (D3D12_FEATURE)65, &opciones, sizeof opciones)) &&
        opciones.ShaderExecutionReorderingActuallyReorders;
}

static Orden *ser_preparar(unsigned indice) {
    Orden *o = &ordenes[indice];
    if (o->intento) return o->tabla ? o : NULL;
    o->intento = true;
    if (!ser_disponible()) return NULL;

    Codigo c = bibliotecas[indice];
    D3D12_DXIL_LIBRARY_DESC lib = {.DXILLibrary = {c.datos, c.bytes}};
    D3D12_GLOBAL_ROOT_SIGNATURE global = {G.firma};
    D3D12_RAYTRACING_SHADER_CONFIG shader = {0, 8};
    D3D12_RAYTRACING_PIPELINE_CONFIG config = {1};
    D3D12_STATE_SUBOBJECT partes[] = {
        {D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY, &lib},
        {D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE, &global},
        {D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG, &shader},
        {D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG, &config}
    };
    D3D12_STATE_OBJECT_DESC desc = {D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE, 4, partes};
    ID3D12StateObjectProperties *props = NULL;
    void *destino = NULL;
    D3D12_RANGE nada = {0, 0};
    if (FAILED(ID3D12Device5_CreateStateObject(R.disp, &desc, &IID_ID3D12StateObject, (void **)&o->estado))) return NULL;
    if (FAILED(ID3D12StateObject_QueryInterface(o->estado, &IID_ID3D12StateObjectProperties, (void **)&props))) goto fallo;
    const void *id = ID3D12StateObjectProperties_GetShaderIdentifier(props, L"ordenar");
    if (!id) goto fallo;
    o->tabla = reservar(D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    if (!o->tabla || FAILED(ID3D12Resource_Map(o->tabla, 0, &nada, &destino))) goto fallo;
    memcpy(destino, id, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);
    ID3D12Resource_Unmap(o->tabla, 0, NULL);
    SUELTA(props);
    return o;
fallo:
    SUELTA(props);
    SUELTA(o->tabla);
    SUELTA(o->estado);
    return NULL;
}

static bool ser_correr(Orden *o, Caja *const cajas[8], const uint32_t *a) {
    if (!g_vincular(NULL, cajas, a, 0)) return false;
    D3D12_DISPATCH_RAYS_DESC d = {
        .RayGenerationShaderRecord = {ID3D12Resource_GetGPUVirtualAddress(o->tabla), D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES},
        .Width = a[16], .Height = a[21], .Depth = 1
    };
    ID3D12GraphicsCommandList4_SetPipelineState1(R.lista, o->estado);
    marcar(0);
    ID3D12GraphicsCommandList4_DispatchRays(R.lista, &d);
    marcar(1);
    return g_envia();
}
