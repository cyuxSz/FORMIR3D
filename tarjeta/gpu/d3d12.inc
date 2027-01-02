// Lo que pide `luz.inc`, con el Direct3D 12 que ya trae Windows. Los programas vienen compilados en `programas.inc`.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "programas.inc"
#if __has_include("programas-imagen.inc")
#include "programas-imagen.inc"
#endif
#include "cache.inc"

#define SUELTA(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)
typedef struct { void *r; uint64_t bytes; } Caja;
typedef struct { ID3D12PipelineState *paso; bool mapa; bool azul; } Paso;
typedef struct { const void *datos; size_t bytes; } Codigo;
#define CODIGO(nombre, ...) ((Codigo){dx_##nombre, sizeof dx_##nombre})

static struct {
    ID3D12Device *disp; ID3D12CommandQueue *cola; ID3D12CommandAllocator *mem; ID3D12GraphicsCommandList *lista;
    ID3D12Fence *valla; HANDLE aviso; uint64_t van; ID3D12RootSignature *firma;
    ID3D12DescriptorHeap *vistas, *copia; // Lugar 0: la imagen de los pasos con `mapa`. Lugar 1: lo que se borra.
    ID3D12Resource *sube, *baja, *tex; uint64_t sube_bytes, baja_bytes; unsigned sube_ocio;
    ID3D12QueryHeap *reloj;
    ID3D12Resource *marcas;
    UINT64 frecuencia;
    bool regular;
    unsigned turno;
    uint64_t anterior, maximo;
    Caja azul;
    HRESULT cierre;
    char nombre[200];
    bool liquido;
    bool programada; // Windows la imita con el procesador.
    IDXGIAdapter3 *adaptador; // Solo para preguntar cuánta memoria de vídeo queda.
} G;
static char motivo[600];

uint64_t ft_motivo(uint8_t *out, size_t cabe) { size_t n = strlen(motivo); if (n > cabe) n = cabe; memcpy(out, motivo, n); return n; }
static uint64_t ahora(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (uint64_t)(t.QuadPart / f.QuadPart) * 1000000u + (uint64_t)(t.QuadPart % f.QuadPart) * 1000000u / (uint64_t)f.QuadPart; }
static bool mal(HRESULT hr, const char *que) {
    if (SUCCEEDED(hr)) return false;
    snprintf(motivo, sizeof motivo, "%s (0x%08lx)", que, (unsigned long)hr);
    return true;
}
static void soltar_vuelo(void);
static void soltar_copia(void);
static void g_cerrar(void) {
    soltar_copia();
    soltar_vuelo();
    SUELTA(G.reloj); SUELTA(G.marcas);
    SUELTA(G.azul.r); G.azul.bytes = 0;
    SUELTA(G.sube); SUELTA(G.baja); SUELTA(G.tex); SUELTA(G.vistas); SUELTA(G.copia); SUELTA(G.firma); SUELTA(G.valla);
    SUELTA(G.lista); SUELTA(G.mem); SUELTA(G.cola); SUELTA(G.disp); SUELTA(G.adaptador);
    if (G.aviso) CloseHandle(G.aviso);
    memset(&G, 0, sizeof G);
}
static bool g_memoria(uint64_t *concedida, uint64_t *libre);
static ID3D12Resource *intentar_reserva(uint64_t bytes, D3D12_HEAP_TYPE donde, D3D12_RESOURCE_STATES e) {
    if (G.liquido && donde == D3D12_HEAP_TYPE_DEFAULT) {
        uint64_t concedida, libre;
        uint64_t paginas = (bytes + 65535u) & ~UINT64_C(65535);
        if (!g_memoria(&concedida, &libre) || libre < paginas + UINT64_C(500000000)) {
            snprintf(motivo, sizeof motivo, "sin presupuesto local para el líquido y 0.5 GB de margen");
            return NULL;
        }
    }
    D3D12_HEAP_PROPERTIES h = {.Type = donde, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    D3D12_RESOURCE_DESC d = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = (bytes + 3) / 4 * 4, .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc = {1, 0}, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR, .Flags = donde == D3D12_HEAP_TYPE_DEFAULT ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE};
    ID3D12Resource *r = NULL;
    uint64_t inicio = instante();
    HRESULT hr = ID3D12Device_CreateCommittedResource(G.disp, &h, D3D12_HEAP_FLAG_NONE, &d, e, NULL, &IID_ID3D12Resource, (void **)&r);
    if (etapas.activa) etapas.reservas += ahora() - inicio;
    if (mal(hr, "no cabe en la memoria de la tarjeta")) return NULL;
    return r;
}
// Los cuadros vecinos guardados son lo primero que se suelta: sin ellos solo se vuelve a trazar.
static bool ceder_vecino(void);
static void olvidar_vecinos(void);
static ID3D12Resource *reservar(uint64_t bytes, D3D12_HEAP_TYPE donde, D3D12_RESOURCE_STATES e) {
    ID3D12Resource *r = intentar_reserva(bytes, donde, e);
    while (!r && ceder_vecino()) r = intentar_reserva(bytes, donde, e);
    return r;
}
#include "vuelo.inc"
#include "copia.inc"
// Lo que Windows concede a este programa en la tarjeta y lo que aún no usa. Baja cuando otro programa pide memoria.
static bool g_memoria(uint64_t *concedida, uint64_t *libre) {
    DXGI_QUERY_VIDEO_MEMORY_INFO m = {0};
    if (!G.adaptador || FAILED(IDXGIAdapter3_QueryVideoMemoryInfo(G.adaptador, 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &m)) || !m.Budget) return false;
    *concedida = m.Budget;
    *libre = m.Budget > m.CurrentUsage ? m.Budget - m.CurrentUsage : 0;
    return true;
}

static void g_reloj(void) {
    if (!reloj.pedir && !G.regular) return;
    D3D12_QUERY_HEAP_DESC d = {.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP, .Count = 2};
    if (FAILED(ID3D12CommandQueue_GetTimestampFrequency(G.cola, &G.frecuencia)) || !G.frecuencia ||
        FAILED(ID3D12Device_CreateQueryHeap(G.disp, &d, &IID_ID3D12QueryHeap, (void **)&G.reloj)) ||
        !(G.marcas = reservar((G.regular ? TURNOS : MAX_MARCAS) * PASO_MARCA, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST)))
        G.regular = reloj.pedir = false;
}
static void marcar(UINT indice) {
    if (!G.regular && (!reloj.pedir || !envios.medir || reloj.n >= MAX_MARCAS)) return;
    ID3D12GraphicsCommandList_EndQuery(G.lista, G.reloj, D3D12_QUERY_TYPE_TIMESTAMP, indice);
    if (indice) ID3D12GraphicsCommandList_ResolveQueryData(G.lista, G.reloj, D3D12_QUERY_TYPE_TIMESTAMP, 0, 2,
        G.marcas, (G.regular ? G.turno : reloj.n++) * PASO_MARCA);
}
static void g_tiempos(void) {
    D3D12_RANGE todo = {0, reloj.n * PASO_MARCA}, nada = {0, 0};
    void *p = NULL;
    if (FAILED(ID3D12Resource_Map(G.marcas, 0, &todo, &p))) { reloj.parcial = true; return; }
    sumar_marcas(p, 1.0e6 / G.frecuencia);
    ID3D12Resource_Unmap(G.marcas, 0, &nada);
}
static bool dxr_memoria(void);
static ID3D12Resource *bloque(uint64_t bytes, D3D12_HEAP_TYPE donde) {
    D3D12_RESOURCE_STATES e = donde == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : donde == D3D12_HEAP_TYPE_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_COMMON;
    ID3D12Resource *r = reservar(bytes, donde, e);
    if (!r && dxr_memoria()) r = reservar(bytes, donde, e);
    return r;
}
// Sólo se intenta cargar Agility al pedir SER. Con el sistema antiguo se conserva D3D12CreateDevice.
static bool pedir_ser;
static HRESULT crear_dispositivo(IUnknown *a) {
#if __has_include("ordenar.inc")
    if (pedir_ser) {
        typedef HRESULT (WINAPI *Obtener)(REFCLSID, REFIID, void **);
        Obtener obtener = (Obtener)(void *)GetProcAddress(GetModuleHandleW(L"d3d12.dll"), "D3D12GetInterface");
        ID3D12SDKConfiguration1 *config = NULL;
        ID3D12DeviceFactory *fabrica = NULL;
        if (obtener && SUCCEEDED(obtener(&CLSID_D3D12SDKConfiguration, &IID_ID3D12SDKConfiguration1, (void **)&config))) {
            HRESULT hr = ID3D12SDKConfiguration1_CreateDeviceFactory(config, 619, ".\\D3D12\\", &IID_ID3D12DeviceFactory, (void **)&fabrica);
            SUELTA(config);
            if (SUCCEEDED(hr)) {
                hr = ID3D12DeviceFactory_CreateDevice(fabrica, a, D3D_FEATURE_LEVEL_12_0, &IID_ID3D12Device, (void **)&G.disp);
                SUELTA(fabrica);
                if (SUCCEEDED(hr)) return hr;
            }
        }
    }
#endif
    return D3D12CreateDevice(a, D3D_FEATURE_LEVEL_12_0, &IID_ID3D12Device, (void **)&G.disp);
}
static bool g_abrir(void) {
    if (G.disp) return true;
    IDXGIFactory6 *f = NULL;
    if (mal(CreateDXGIFactory2(0, &IID_IDXGIFactory6, (void **)&f), "Windows no da la lista de tarjetas")) return false;
    IDXGIAdapter1 *a = NULL;
    for (UINT i = 0; !G.disp && SUCCEEDED(IDXGIFactory6_EnumAdapterByGpuPreference(f, i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, &IID_IDXGIAdapter1, (void **)&a)); i++) {
        DXGI_ADAPTER_DESC1 d;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a, &d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && SUCCEEDED(crear_dispositivo((IUnknown *)a))) {
            identificar_equipo(a, &d);
            WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, G.nombre, sizeof G.nombre, NULL, NULL);
            // El adaptador básico de Microsoft no siempre trae la bandera SOFTWARE.
            G.programada = d.VendorId == 0x1414 && d.DeviceId == 0x8c;
            if (FAILED(IDXGIAdapter1_QueryInterface(a, &IID_IDXGIAdapter3, (void **)&G.adaptador))) G.adaptador = NULL;
        }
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
static bool g_caja(Caja *c, uint64_t bytes) { c->r = bloque(alinear_copia(bytes), D3D12_HEAP_TYPE_DEFAULT); c->bytes = c->r ? bytes : 0; return c->r != NULL; }
// Una caja de la que se puede prescindir: si no cabe, nadie más pierde la suya.
static __attribute__((unused)) bool g_caja_opcional(Caja *c, uint64_t bytes) {
    c->r = intentar_reserva(bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
    c->bytes = c->r ? bytes : 0;
    return c->r != NULL;
}
// Entre dos cajas distintas. Un envío por copia: al acabar, las dos vuelven a COMMON sin barreras.
static __attribute__((unused)) bool g_copiar(Caja *a, uint64_t en, Caja *de, uint64_t desde, uint64_t bytes) {
    ID3D12GraphicsCommandList_CopyBufferRegion(G.lista, (ID3D12Resource *)a->r, en, (ID3D12Resource *)de->r, desde, bytes);
    return g_envia();
}
static bool g_subida(uint64_t bytes) {
    if (!recoger_copia()) return false;
    // La subida de una escena grande no se queda ocupando RAM si ya solo pasan cosas chicas.
    G.sube_ocio = bytes > G.sube_bytes / 4 ? 0 : G.sube_ocio + 1;
    if (G.sube_bytes > 16u << 20 && G.sube_ocio >= 64) { SUELTA(G.sube); G.sube_bytes = 0; G.sube_ocio = 0; }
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
    return transferir(c->r, desde, G.sube, 0, bytes, true);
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
static void g_limitar_lectura(uint64_t tope) {
    if (G.baja_bytes > alinear_copia(tope)) { SUELTA(G.baja); G.baja_bytes = 0; }
}
static bool g_bajada(uint64_t bytes) {
    bytes = alinear_copia(bytes < TROZO_BAJADA ? bytes : TROZO_BAJADA);
    if (bytes > G.baja_bytes) { SUELTA(G.baja); G.baja = bloque(bytes, D3D12_HEAP_TYPE_READBACK); G.baja_bytes = G.baja ? bytes : 0; if (!G.baja) return false; }
    return true;
}
// Baja por trozos: así la memoria del controlador no crece con la imagen.
static bool g_leer_desde(Caja *c, uint64_t desde, void *out, uint64_t bytes) {
    if (!c || !c->r || !out || !bytes || bytes % 4u || desde % 4u || desde > c->bytes || bytes > c->bytes - desde) {
        snprintf(motivo, sizeof motivo, "lectura fuera del búfer");
        return false;
    }
    if (FAILED(G.cierre) || !g_bajada(bytes)) return false;
    for (uint64_t va = 0, n; va < bytes; va += n) {
        n = bytes - va < TROZO_BAJADA ? bytes - va : TROZO_BAJADA;
        if (!transferir(G.baja, 0, c->r, desde + va, alinear_copia(n), false)) return false;
        void *p = NULL; D3D12_RANGE todo = {0, (SIZE_T)n}, nada = {0, 0};
        if (mal(ID3D12Resource_Map(G.baja, 0, &todo, &p), "no se pudo bajar")) return false;
        memcpy((uint8_t *)out + va, p, n);
        ID3D12Resource_Unmap(G.baja, 0, &nada);
    }
    return true;
}
static bool g_leer(Caja *c, void *out, uint64_t bytes) { return g_leer_desde(c, 0, out, bytes); }
static void g_soltar_paso(Paso *p) { SUELTA(p->paso); }
static bool g_azul(const void *datos, uint64_t bytes) {
    g_soltar(&G.azul);
    return g_caja(&G.azul, bytes) && g_poner(&G.azul, 0, datos, bytes);
}
static bool g_paso(Paso *p, const char *nombre, Codigo c) {
    (void)nombre;
    D3D12_COMPUTE_PIPELINE_STATE_DESC d = {.pRootSignature = G.firma, .CS = {c.datos, c.bytes}};
    return !mal(crear_paso(G.disp, &d, &p->paso), "no se pudo preparar el programa");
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
// La firma lleva las listas que se leen en 0 a 6, las que se escriben en 7 a 9, los ajustes en 10, cuántos son en 11, la imagen en 12 y la tabla azul en 13.
static bool g_vincular(Paso *p, Caja *const cajas[8], const void *ajustes, uint32_t n) {
    ID3D12GraphicsCommandList *l = G.lista;
    D3D12_GPU_VIRTUAL_ADDRESS cbv = 0;
    if (ajustes && vuelo.trazando) {
        size_t lugar = G.turno * PASO_AJUSTE;
        memcpy((uint8_t *)vuelo.base + lugar, ajustes, 192);
        cbv = ID3D12Resource_GetGPUVirtualAddress(vuelo.ajustes) + lugar;
    } else if (ajustes) {
        void *m = NULL; D3D12_RANGE nada = {0, 0};
        if (!g_subida(256) || mal(ID3D12Resource_Map(G.sube, 0, &nada, &m), "no se pudo subir")) return false;
        memcpy(m, ajustes, 192);
        ID3D12Resource_Unmap(G.sube, 0, NULL);
        cbv = ID3D12Resource_GetGPUVirtualAddress(G.sube);
    }
    ID3D12GraphicsCommandList_SetDescriptorHeaps(l, 1, &G.vistas);
    if (p) ID3D12GraphicsCommandList_SetPipelineState(l, p->paso);
    ID3D12GraphicsCommandList_SetComputeRootSignature(l, G.firma);
    for (UINT i = 0; i < 8; i++) {
        if (!cajas[i]) continue;
        D3D12_GPU_VIRTUAL_ADDRESS d = ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)cajas[i]->r);
        if (i < 7) ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(l, i, d);
        if (i == 2 || i == 6 || i == 7) ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(l, i == 2 ? 7 : i == 6 ? 8 : 9, d);
    }
    if (ajustes) ID3D12GraphicsCommandList_SetComputeRootConstantBufferView(l, 10, cbv);
    ID3D12GraphicsCommandList_SetComputeRoot32BitConstant(l, 11, n, 0);
    if (p && p->mapa) { D3D12_GPU_DESCRIPTOR_HANDLE g; ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(G.vistas, &g); ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(l, 12, g); }
#ifdef FORMIR_MUESTREO_GPU
    if (G.azul.r) ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(l, 13, ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)G.azul.r));
#endif
    return true;
}
static bool g_correr(Paso *p, Caja *const cajas[8], const void *ajustes, uint32_t n, uint32_t x, uint32_t y) {
    if (!g_vincular(p, cajas, ajustes, n)) return false;
    marcar(0);
    ID3D12GraphicsCommandList_Dispatch(G.lista, x, y, 1);
    marcar(1);
    return g_envia();
}
static __attribute__((unused)) const char *g_nombre(void) { return G.nombre; }

// La prueba de rayos sueltos solo corre en Linux.
uint64_t ft_nombre(uint64_t h, uint8_t *out, size_t cabe) { (void)h; (void)out; (void)cabe; return 0; }
void ft_cerrar(uint64_t h) { (void)h; }
uint64_t ft_abrir(void) { snprintf(motivo, sizeof motivo, "la prueba de rayos sueltos solo corre en Linux"); return 0; }
uint32_t ft_escena(uint64_t h, const void *r, size_t n, const void *t, size_t m) { (void)h; (void)r; (void)n; (void)t; (void)m; return 0; }
uint32_t ft_trazar(uint64_t h, const void *r, size_t n, void *out, size_t cabe, uint32_t t, uint32_t v) { (void)h; (void)r; (void)n; (void)out; (void)cabe; (void)t; (void)v; return 0; }
uint64_t ft_medida(uint64_t h, uint32_t c) { (void)h; (void)c; return 0; }
