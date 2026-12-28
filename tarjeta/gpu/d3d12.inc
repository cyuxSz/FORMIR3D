// Lo que pide `luz.inc`, con el Direct3D 12 que ya trae Windows. Los programas vienen compilados en `programas.inc`.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "programas.inc"

#define SUELTA(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)
typedef struct { void *r; uint64_t bytes; } Caja;
typedef struct { ID3D12PipelineState *paso; bool mapa; } Paso;
typedef struct { const void *datos; size_t bytes; } Codigo;
#define CODIGO(nombre, ...) ((Codigo){dx_##nombre, sizeof dx_##nombre})

static struct {
    ID3D12Device *disp; ID3D12CommandQueue *cola; ID3D12CommandAllocator *mem; ID3D12GraphicsCommandList *lista;
    ID3D12Fence *valla; HANDLE aviso; uint64_t van; ID3D12RootSignature *firma; ID3D12CommandSignature *indirecto;
    ID3D12DescriptorHeap *vistas, *copia; // Lugar 0: la imagen de los pasos con `mapa`. Lugar 1: lo que se borra.
    ID3D12Resource *sube, *baja, *tex; uint64_t sube_bytes, baja_bytes;
    HRESULT cierre;
    char nombre[200];
} G;
static char motivo[600];

uint64_t ft_motivo(uint8_t *out, size_t cabe) { size_t n = strlen(motivo); if (n > cabe) n = cabe; memcpy(out, motivo, n); return n; }
static uint64_t ahora(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (uint64_t)(t.QuadPart / f.QuadPart) * 1000000u + (uint64_t)(t.QuadPart % f.QuadPart) * 1000000u / (uint64_t)f.QuadPart; }
static bool mal(HRESULT hr, const char *que) {
    if (SUCCEEDED(hr)) return false;
    snprintf(motivo, sizeof motivo, "%s (0x%08lx)", que, (unsigned long)hr);
    return true;
}
static void g_cerrar(void) {
    SUELTA(G.sube); SUELTA(G.baja); SUELTA(G.tex); SUELTA(G.vistas); SUELTA(G.copia); SUELTA(G.indirecto); SUELTA(G.firma); SUELTA(G.valla);
    SUELTA(G.lista); SUELTA(G.mem); SUELTA(G.cola); SUELTA(G.disp);
    if (G.aviso) CloseHandle(G.aviso);
    memset(&G, 0, sizeof G);
}
// Manda lo que hay en la lista, espera a que acabe y la deja lista para lo que sigue.
static bool g_envia(void) {
    G.cierre = ID3D12GraphicsCommandList_Close(G.lista);
    if (mal(G.cierre, "la orden quedó mal armada")) return false;
    ID3D12CommandList *una = (ID3D12CommandList *)G.lista;
    ID3D12CommandQueue_ExecuteCommandLists(G.cola, 1, &una);
    if (mal(ID3D12CommandQueue_Signal(G.cola, G.valla, ++G.van), "la tarjeta no recibió la orden")) return false;
    if (ID3D12Fence_GetCompletedValue(G.valla) < G.van) {
        if (mal(ID3D12Fence_SetEventOnCompletion(G.valla, G.van, G.aviso), "no se pudo esperar a la tarjeta")) return false;
        if (WaitForSingleObject(G.aviso, 20000) != WAIT_OBJECT_0) { snprintf(motivo, sizeof motivo, "la tarjeta tardó demasiado"); return false; }
    }
    if (mal(ID3D12Device_GetDeviceRemovedReason(G.disp), "la tarjeta dejó de responder")) return false;
    return !mal(ID3D12CommandAllocator_Reset(G.mem), "no se pudo reusar la orden") && !mal(ID3D12GraphicsCommandList_Reset(G.lista, G.mem, NULL), "no se pudo reusar la orden");
}
static ID3D12Resource *reservar(uint64_t bytes, D3D12_HEAP_TYPE donde, D3D12_RESOURCE_STATES e) {
    D3D12_HEAP_PROPERTIES h = {.Type = donde, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    D3D12_RESOURCE_DESC d = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = (bytes + 3) / 4 * 4, .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc = {1, 0}, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR, .Flags = donde == D3D12_HEAP_TYPE_DEFAULT ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE};
    ID3D12Resource *r = NULL;
    if (mal(ID3D12Device_CreateCommittedResource(G.disp, &h, D3D12_HEAP_FLAG_NONE, &d, e, NULL, &IID_ID3D12Resource, (void **)&r), "no cabe en la memoria de la tarjeta")) return NULL;
    return r;
}
static bool dxr_memoria(void);
static ID3D12Resource *bloque(uint64_t bytes, D3D12_HEAP_TYPE donde) {
    D3D12_RESOURCE_STATES e = donde == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : donde == D3D12_HEAP_TYPE_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_COMMON;
    ID3D12Resource *r = reservar(bytes, donde, e);
    if (!r && dxr_memoria()) r = reservar(bytes, donde, e);
    return r;
}
static bool g_abrir(void) {
    if (G.disp) return true;
    IDXGIFactory6 *f = NULL;
    if (mal(CreateDXGIFactory2(0, &IID_IDXGIFactory6, (void **)&f), "Windows no da la lista de tarjetas")) return false;
    IDXGIAdapter1 *a = NULL;
    for (UINT i = 0; !G.disp && SUCCEEDED(IDXGIFactory6_EnumAdapterByGpuPreference(f, i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, &IID_IDXGIAdapter1, (void **)&a)); i++) {
        DXGI_ADAPTER_DESC1 d;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a, &d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && SUCCEEDED(D3D12CreateDevice((IUnknown *)a, D3D_FEATURE_LEVEL_12_0, &IID_ID3D12Device, (void **)&G.disp)))
            WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, G.nombre, sizeof G.nombre, NULL, NULL);
        SUELTA(a);
    }
    SUELTA(f);
    if (!G.disp) { snprintf(motivo, sizeof motivo, "no hay una tarjeta con Direct3D 12"); return false; }
    D3D12_COMMAND_QUEUE_DESC q = {.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE};
    D3D12_DESCRIPTOR_HEAP_DESC v = {.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, .NumDescriptors = 2, .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE}, c = {.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, .NumDescriptors = 1};
    G.aviso = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!G.aviso || mal(ID3D12Device_CreateCommandQueue(G.disp, &q, &IID_ID3D12CommandQueue, (void **)&G.cola), "no se pudo crear la cola")
        || mal(ID3D12Device_CreateCommandAllocator(G.disp, q.Type, &IID_ID3D12CommandAllocator, (void **)&G.mem), "no se pudo crear la memoria de órdenes")
        || mal(ID3D12Device_CreateCommandList(G.disp, 0, q.Type, G.mem, NULL, &IID_ID3D12GraphicsCommandList, (void **)&G.lista), "no se pudo crear la lista de órdenes")
        || mal(ID3D12Device_CreateFence(G.disp, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&G.valla), "no se pudo crear la valla")
        || mal(ID3D12Device_CreateDescriptorHeap(G.disp, &v, &IID_ID3D12DescriptorHeap, (void **)&G.vistas), "no se pudieron crear las vistas")
        || mal(ID3D12Device_CreateDescriptorHeap(G.disp, &c, &IID_ID3D12DescriptorHeap, (void **)&G.copia), "no se pudieron crear las vistas")
        || mal(ID3D12Device_CreateRootSignature(G.disp, 0, dx_exponer, sizeof dx_exponer, &IID_ID3D12RootSignature, (void **)&G.firma), "no se pudo leer la firma del programa")) { g_cerrar(); return false; }
    return true;
}
static void g_soltar(Caja *c) { SUELTA(c->r); c->bytes = 0; }
static bool g_caja(Caja *c, uint64_t bytes) { c->r = bloque(bytes, D3D12_HEAP_TYPE_DEFAULT); c->bytes = c->r ? bytes : 0; return c->r != NULL; }
static bool g_subida(uint64_t bytes) {
    if (bytes <= G.sube_bytes) return true;
    SUELTA(G.sube); G.sube = bloque(bytes, D3D12_HEAP_TYPE_UPLOAD); G.sube_bytes = G.sube ? bytes : 0;
    return G.sube != NULL;
}
static bool g_poner(Caja *c, uint64_t desde, const void *datos, uint64_t bytes) {
    if (!g_subida(bytes)) return false;
    void *p = NULL; D3D12_RANGE nada = {0, 0}, todo = {0, (SIZE_T)bytes};
    if (mal(ID3D12Resource_Map(G.sube, 0, &nada, &p), "no se pudo subir")) return false;
    memcpy(p, datos, bytes);
    ID3D12Resource_Unmap(G.sube, 0, &todo);
    ID3D12GraphicsCommandList_CopyBufferRegion(G.lista, (ID3D12Resource *)c->r, desde, G.sube, 0, bytes);
    return g_envia();
}
static bool g_borrar(Caja *c) {
    D3D12_UNORDERED_ACCESS_VIEW_DESC u = {.Format = DXGI_FORMAT_R32_TYPELESS, .ViewDimension = D3D12_UAV_DIMENSION_BUFFER, .Buffer = {.NumElements = (UINT)(c->bytes / 4), .Flags = D3D12_BUFFER_UAV_FLAG_RAW}};
    D3D12_CPU_DESCRIPTOR_HANDLE a, b; D3D12_GPU_DESCRIPTOR_HANDLE g;
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(G.vistas, &a);
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(G.copia, &b);
    ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(G.vistas, &g);
    UINT paso = ID3D12Device_GetDescriptorHandleIncrementSize(G.disp, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    a.ptr += paso; g.ptr += paso;
    ID3D12Device_CreateUnorderedAccessView(G.disp, (ID3D12Resource *)c->r, NULL, &u, a);
    ID3D12Device_CreateUnorderedAccessView(G.disp, (ID3D12Resource *)c->r, NULL, &u, b);
    ID3D12GraphicsCommandList_SetDescriptorHeaps(G.lista, 1, &G.vistas);
    const UINT ceros[4] = {0, 0, 0, 0};
    ID3D12GraphicsCommandList_ClearUnorderedAccessViewUint(G.lista, g, b, (ID3D12Resource *)c->r, ceros, 0, NULL);
    return g_envia();
}
static bool g_bajada(uint64_t bytes) {
    if (bytes > G.baja_bytes) { SUELTA(G.baja); G.baja = bloque(bytes, D3D12_HEAP_TYPE_READBACK); G.baja_bytes = G.baja ? bytes : 0; if (!G.baja) return false; }
    return true;
}
static bool g_leer_desde(Caja *c, void *out, uint64_t bytes, uint64_t desde) {
    if (!g_bajada(bytes)) return false;
    ID3D12GraphicsCommandList_CopyBufferRegion(G.lista, G.baja, 0, (ID3D12Resource *)c->r, desde, bytes);
    if (!g_envia()) return false;
    void *p = NULL; D3D12_RANGE todo = {0, (SIZE_T)bytes}, nada = {0, 0};
    if (mal(ID3D12Resource_Map(G.baja, 0, &todo, &p), "no se pudo bajar")) return false;
    memcpy(out, p, bytes);
    ID3D12Resource_Unmap(G.baja, 0, &nada);
    return true;
}
static bool g_leer(Caja *c, void *out, uint64_t bytes) { return g_leer_desde(c, out, bytes, 0); }
static void g_soltar_paso(Paso *p) { SUELTA(p->paso); }
static bool g_paso(Paso *p, const char *nombre, Codigo c) {
    (void)nombre;
    D3D12_COMPUTE_PIPELINE_STATE_DESC d = {.pRootSignature = G.firma, .CS = {c.datos, c.bytes}};
    return !mal(ID3D12Device_CreateComputePipelineState(G.disp, &d, &IID_ID3D12PipelineState, (void **)&p->paso), "no se pudo preparar el programa");
}
// Una imagen cuadrada para los pasos con `mapa`. El lado es múltiplo de 64: así cada renglón queda alineado.
static __attribute__((unused)) bool g_mapa(const uint32_t *pix, uint32_t lado) {
    D3D12_HEAP_PROPERTIES h = {.Type = D3D12_HEAP_TYPE_DEFAULT, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    D3D12_RESOURCE_DESC d = {.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, .Width = lado, .Height = lado, .DepthOrArraySize = 1, .MipLevels = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0}};
    uint64_t bytes = (uint64_t)lado * lado * 4;
    if (mal(ID3D12Device_CreateCommittedResource(G.disp, &h, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&G.tex), "no cabe el mapa") || !g_subida(bytes)) return false;
    void *p = NULL; D3D12_RANGE nada = {0, 0};
    if (mal(ID3D12Resource_Map(G.sube, 0, &nada, &p), "no se pudo subir")) return false;
    memcpy(p, pix, bytes);
    ID3D12Resource_Unmap(G.sube, 0, NULL);
    D3D12_TEXTURE_COPY_LOCATION de = {.pResource = G.sube, .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = {0, {DXGI_FORMAT_R8G8B8A8_UNORM, lado, lado, 1, lado * 4}}}, a = {.pResource = G.tex, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    ID3D12GraphicsCommandList_CopyTextureRegion(G.lista, &a, 0, 0, 0, &de, NULL);
    D3D12_RESOURCE_BARRIER b = {.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, .Transition = {G.tex, 0, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE}};
    ID3D12GraphicsCommandList_ResourceBarrier(G.lista, 1, &b);
    if (!g_envia()) return false;
    D3D12_CPU_DESCRIPTOR_HANDLE v;
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(G.vistas, &v);
    ID3D12Device_CreateShaderResourceView(G.disp, G.tex, NULL, v);
    return true;
}
// La firma lleva las listas que se leen en 0 a 6, las que se escriben en 7 a 9, los ajustes en 10, cuántos son en 11 y la imagen en 12.
static bool g_lanzar(Paso *p, Caja *const cajas[8], const void *ajustes, uint32_t n, uint32_t x, uint32_t y, Caja *orden) {
    if (orden && !G.indirecto) {
        D3D12_INDIRECT_ARGUMENT_DESC arg = {.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH};
        D3D12_COMMAND_SIGNATURE_DESC firma = {.ByteStride = sizeof(D3D12_DISPATCH_ARGUMENTS), .NumArgumentDescs = 1, .pArgumentDescs = &arg};
        if (mal(ID3D12Device_CreateCommandSignature(G.disp, &firma, NULL, &IID_ID3D12CommandSignature,
            (void **)&G.indirecto), "no se pudo preparar el envío indirecto")) return false;
    }
    ID3D12GraphicsCommandList *l = G.lista;
    if (ajustes) {
        void *m = NULL; D3D12_RANGE nada = {0, 0};
        if (!g_subida(256) || mal(ID3D12Resource_Map(G.sube, 0, &nada, &m), "no se pudo subir")) return false;
        memcpy(m, ajustes, 192);
        ID3D12Resource_Unmap(G.sube, 0, NULL);
    }
    ID3D12GraphicsCommandList_SetDescriptorHeaps(l, 1, &G.vistas);
    ID3D12GraphicsCommandList_SetPipelineState(l, p->paso);
    ID3D12GraphicsCommandList_SetComputeRootSignature(l, G.firma);
    for (UINT i = 0; i < 8; i++) {
        if (!cajas[i]) continue;
        D3D12_GPU_VIRTUAL_ADDRESS d = ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)cajas[i]->r);
        if (i < 7) ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(l, i, d);
        if (i == 2 || i == 6 || i == 7) ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(l, i == 2 ? 7 : i == 6 ? 8 : 9, d);
    }
    if (ajustes) ID3D12GraphicsCommandList_SetComputeRootConstantBufferView(l, 10, ID3D12Resource_GetGPUVirtualAddress(G.sube));
    ID3D12GraphicsCommandList_SetComputeRoot32BitConstant(l, 11, n, 0);
    if (p->mapa) { D3D12_GPU_DESCRIPTOR_HANDLE g; ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(G.vistas, &g); ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(l, 12, g); }
    // Cada lista se espera en g_envia. Los buffers vuelven a COMMON entre listas.
    if (orden) ID3D12GraphicsCommandList_ExecuteIndirect(l, G.indirecto, 1, (ID3D12Resource *)orden->r, 0, NULL, 0);
    else ID3D12GraphicsCommandList_Dispatch(l, x, y, 1);
    return g_envia();
}
static bool g_correr(Paso *p, Caja *const cajas[8], const void *ajustes, uint32_t n, uint32_t x, uint32_t y) {
    return g_lanzar(p, cajas, ajustes, n, x, y, NULL);
}
static __attribute__((unused)) const char *g_nombre(void) { return G.nombre; }

// La prueba de rayos sueltos solo corre en Linux.
uint64_t ft_nombre(uint64_t h, uint8_t *out, size_t cabe) { (void)h; (void)out; (void)cabe; return 0; }
void ft_cerrar(uint64_t h) { (void)h; }
uint64_t ft_abrir(void) { snprintf(motivo, sizeof motivo, "la prueba de rayos sueltos solo corre en Linux"); return 0; }
uint32_t ft_escena(uint64_t h, const void *r, size_t n, const void *t, size_t m) { (void)h; (void)r; (void)n; (void)t; (void)m; return 0; }
uint32_t ft_trazar(uint64_t h, const void *r, size_t n, void *out, size_t cabe, uint32_t t, uint32_t v) { (void)h; (void)r; (void)n; (void)out; (void)cabe; (void)t; (void)v; return 0; }
uint64_t ft_medida(uint64_t h, uint32_t c) { (void)h; (void)c; return 0; }
