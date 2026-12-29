// Dibuja la vista 3D con Direct3D 12 en una textura que la ventana muestra tal cual, sin copiarla por la RAM.
// Usa el dispositivo y la cola de la ventana. Lo que se acuerda con ella está en `ui_gpu_bind_external_texture`
// (parches/0.0.24-7-textura-propia.patch). Fuera de Windows no hace nada y lo dice.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static char why[160];

// Copia el motivo del último fallo y devuelve cuántos bytes ocupa.
uint64_t fg_why(uint8_t *out, size_t cap) {
    size_t n = strlen(why);
    if (n > cap) n = cap;
    memcpy(out, why, n);
    return n;
}

#ifndef _WIN32

uint64_t fg_open(uint64_t queue) { (void)queue; snprintf(why, sizeof why, "solo hay Direct3D 12 en Windows"); return 0; }
uint32_t fg_mesh(uint64_t h, const float *p, size_t np, const float *n, size_t nn, const uint32_t *c, size_t nc, const uint32_t *l, size_t nl,
                 const uint32_t *t, size_t nt, const uint8_t *s, size_t ns, const uint32_t *k, size_t nk, uint32_t flat) {
    (void)h; (void)p; (void)np; (void)n; (void)nn; (void)c; (void)nc; (void)l; (void)nl; (void)t; (void)nt; (void)s; (void)ns; (void)k; (void)nk; (void)flat;
    return 0;
}
uint64_t fg_draw(uint64_t h, uint64_t queue, uint32_t w, uint32_t t, const float *sheet, size_t len, const float *seats, size_t nseats, uint32_t parts) {
    (void)h; (void)queue; (void)w; (void)t; (void)sheet; (void)len; (void)seats; (void)nseats; (void)parts;
    return 0;
}
uint64_t fg_read(uint64_t h, uint8_t *out, size_t cap) { (void)h; (void)out; (void)cap; return 0; }
uint64_t fg_bytes(uint64_t h) { (void)h; return 0; }
uint64_t fg_micros(uint64_t h) { (void)h; return 0; }
uint32_t fg_same(uint64_t h, uint64_t queue) { (void)h; (void)queue; return 0; }
uint32_t fg_live(void) { return 0; }
uint32_t fg_ready(uint64_t queue) { (void)queue; snprintf(why, sizeof why, "solo hay Direct3D 12 en Windows"); return 0; }
uint32_t fg_break(uint64_t h) { (void)h; return 0; }
void fg_limit(uint64_t h, uint32_t most) { (void)h; (void)most; }
void fg_close(uint64_t h) { (void)h; }
void fg_plain(void) {}

#else

#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <stdlib.h>
#include "sombras.inc"

#define SIDE_MAX 16384u
#define PARTS 7 // Puntos, normales, esquinas, aristas, aristas suaves, sombra y cara de cada triángulo.
#define BACK 60  // Dónde empieza el color de fondo en `sheet`.
#define SEAT 16  // Números por copia en `Solid.seats`.
#define SHEET 164 // Números de `Solid.sheet`; detrás van cuatro enteros.
#define FLOOR 1u // Lo que pide `fg_draw`: el suelo y la tapa del corte.
#define CAP 2u
#define GLASS 4u
#define PASS (2 + PARTS) // Lugares en la firma de los shaders, después de los datos, las listas y las copias.
#define HEADS (3 + PARTS)
#define SHARDS (4 + PARTS)
#define SHARDS_MAX (32u << 20) // 512 MB.
#define DROP(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)

typedef struct {
    ID3D12CommandQueue *queue; // De la ventana, con referencia propia.
    ID3D12Device *device;
    ID3D12CommandAllocator *alloc;
    ID3D12GraphicsCommandList *cmd;
    ID3D12DescriptorHeap *views;
    ID3D12Fence *fence;
    HANDLE done;
    uint64_t sent;
    ID3D12RootSignature *root;
    ID3D12PipelineState *faces, *both, *cap, *lines, *floor;
    ID3D12PipelineState *glass, *glass_both, *threads, *blend; // Lo transparente: caras, caras con un corte de frente, aristas y mezcla.
    ID3D12DescriptorHeap *deeps;
    ID3D12Resource *sheet;     // Datos del cuadro. Se reescriben sin más porque cada dibujo espera a la GPU.
    uint8_t *sheet_at;
    ID3D12Resource *seats;     // Dónde va cada copia. También se reescribe en cada dibujo; crece cuando hace falta.
    uint8_t *seats_at;
    uint64_t seats_cap;
    ID3D12Resource *heads, *shards, *tally; // Solo mientras haya algo transparente: último pedazo por píxel, pedazos y cuántos fueron.
    uint32_t shards_cap, shards_max, heads_w, heads_h;
    ID3D12Resource *mesh;      // Toda la pieza en un solo bloque; `at` dice dónde empieza cada lista.
    uint64_t at[PARTS], mesh_bytes;
    uint32_t corners, edges, turns, flat;
    ID3D12Resource *deep;      // Siempre en DEPTH_WRITE.
    ID3D12Resource *tex;       // Entre dibujos queda en PIXEL_SHADER_RESOURCE.
    uint32_t w, h;
    uint64_t micros;
} Gpu;

// Testigo que cada textura y cada malla lleva dentro: Direct3D lo suelta al destruirla de verdad, así que sus
// referencias dicen cuántas siguen vivas, también las que solo conserva la ventana.
static LONG live;
static ULONG STDMETHODCALLTYPE mark_add(IUnknown *u) { (void)u; return (ULONG)InterlockedIncrement(&live); }
static ULONG STDMETHODCALLTYPE mark_release(IUnknown *u) { (void)u; return (ULONG)InterlockedDecrement(&live); }
static HRESULT STDMETHODCALLTYPE mark_query(IUnknown *u, REFIID id, void **out) {
    static const GUID unknown = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    *out = NULL;
    if (memcmp(id, &unknown, sizeof unknown) != 0) return E_NOINTERFACE;
    *out = u;
    mark_add(u);
    return S_OK;
}
static IUnknownVtbl mark_calls = { .QueryInterface = mark_query, .AddRef = mark_add, .Release = mark_release };
static IUnknown mark = { .lpVtbl = &mark_calls };
static const GUID MARK_KEY = { 0x6f1d3a52, 0x8c47, 0x4e0b, { 0x9a, 0x35, 0x71, 0xc2, 0x5e, 0x08, 0xd4, 0x16 } };

// Las letras a color de Windows (ClearType) guardan otras copias de todas las letras: decenas de MB. Sin ellas se suavizan en gris.
// Si alguien ya eligió, se respeta.
void fg_plain(void) {
    if (!GetEnvironmentVariableA("BLOOD_UI_CLEARTYPE", NULL, 0)) SetEnvironmentVariableA("BLOOD_UI_CLEARTYPE", "0");
}

uint32_t fg_live(void) { return (uint32_t)InterlockedCompareExchange(&live, 0, 0); }

// Guarda el motivo si `hr` es un fallo.
static int bad(HRESULT hr, const char *what) {
    if (SUCCEEDED(hr)) return 0;
    snprintf(why, sizeof why, "%s (0x%08lx)", what, (unsigned long)hr);
    return 1;
}

static Gpu *of(uint64_t h) { return (Gpu *)(uintptr_t)h; }

static void drop_glass(Gpu *g) {
    DROP(g->heads);
    DROP(g->shards);
    DROP(g->tally);
    g->shards_cap = 0;
}

void fg_close(uint64_t h) {
    Gpu *g = of(h);
    if (!g) return;
    // `fg_draw` ya esperó a su lista de órdenes; la ventana conserva su propia referencia a la textura.
    drop_glass(g);
    DROP(g->tex);
    DROP(g->deep);
    DROP(g->mesh);
    DROP(g->sheet);
    DROP(g->seats);
    DROP(g->blend);
    DROP(g->threads);
    DROP(g->glass_both);
    DROP(g->glass);
    DROP(g->floor);
    DROP(g->lines);
    DROP(g->cap);
    DROP(g->both);
    DROP(g->faces);
    DROP(g->root);
    DROP(g->fence);
    DROP(g->deeps);
    DROP(g->views);
    DROP(g->cmd);
    DROP(g->alloc);
    DROP(g->device);
    DROP(g->queue);
    if (g->done) CloseHandle(g->done);
    free(g);
}

static D3D12_RESOURCE_DESC plain(uint64_t bytes) {
    return (D3D12_RESOURCE_DESC){ .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = bytes, .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1,
        .SampleDesc = { 1, 0 }, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR };
}

static ID3D12Resource *make(Gpu *g, D3D12_HEAP_TYPE kind, const D3D12_RESOURCE_DESC *d, D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE *clear, const char *what) {
    D3D12_HEAP_PROPERTIES heap = { .Type = kind, .CreationNodeMask = 1, .VisibleNodeMask = 1 };
    ID3D12Resource *r = NULL;
    if (bad(ID3D12Device_CreateCommittedResource(g->device, &heap, D3D12_HEAP_FLAG_NONE, d, state, clear, &IID_ID3D12Resource, (void **)&r), what)) return NULL;
    if (kind == D3D12_HEAP_TYPE_DEFAULT && bad(ID3D12Resource_SetPrivateDataInterface(r, &MARK_KEY, &mark), what)) DROP(r);
    return r;
}

static int begin(Gpu *g) {
    return !bad(ID3D12CommandAllocator_Reset(g->alloc), "no se pudo reutilizar la memoria de órdenes")
        && !bad(ID3D12GraphicsCommandList_Reset(g->cmd, g->alloc, NULL), "no se pudo reutilizar la lista de órdenes");
}

// Manda la lista de órdenes y espera a que la GPU termine.
static int finish(Gpu *g) {
    if (bad(ID3D12GraphicsCommandList_Close(g->cmd), "Direct3D no aceptó el dibujo")) return 0;
    ID3D12CommandList *lists[1] = { (ID3D12CommandList *)g->cmd };
    ID3D12CommandQueue_ExecuteCommandLists(g->queue, 1, lists);
    g->sent++;
    if (bad(ID3D12CommandQueue_Signal(g->queue, g->fence, g->sent), "la cola no respondió")) return 0;
    // Si el dispositivo se pierde, la valla salta a su valor máximo y la espera termina.
    if (SUCCEEDED(ID3D12Fence_SetEventOnCompletion(g->fence, g->sent, g->done))) WaitForSingleObject(g->done, INFINITE);
    else while (ID3D12Fence_GetCompletedValue(g->fence) < g->sent) SwitchToThread();
    return !bad(ID3D12Device_GetDeviceRemovedReason(g->device), "la GPU dejó de responder");
}

// Las formas de pintar: caras, tapa del corte, aristas encima y suelo donde no hubo pieza.
static int make_pipes(Gpu *g) {
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {
        .pRootSignature = g->root, .SampleMask = UINT_MAX, .PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
        .NumRenderTargets = 1, .RTVFormats = { DXGI_FORMAT_B8G8R8A8_UNORM }, .DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT, .SampleDesc = { 1, 0 },
    };
    d.VS = (D3D12_SHADER_BYTECODE){ cara_vs, sizeof cara_vs };
    d.PS = (D3D12_SHADER_BYTECODE){ cara_ps, sizeof cara_ps };
    d.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    d.RasterizerState = (D3D12_RASTERIZER_DESC){ .FillMode = D3D12_FILL_MODE_SOLID, .CullMode = D3D12_CULL_MODE_BACK, .FrontCounterClockwise = TRUE, .DepthClipEnable = TRUE };
    d.DepthStencilState = (D3D12_DEPTH_STENCIL_DESC){ .DepthEnable = TRUE, .DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL, .DepthFunc = D3D12_COMPARISON_FUNC_LESS };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->faces), "no se pudieron preparar las caras")) return 0;
    // Con un corte de frente también se pintan las caras por dentro: donde una queda a la vista, el esténcil vale 1 y ahí va la tapa.
    D3D12_DEPTH_STENCIL_DESC plain_depth = d.DepthStencilState;
    d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    d.DepthStencilState.StencilEnable = TRUE;
    d.DepthStencilState.StencilReadMask = d.DepthStencilState.StencilWriteMask = 0xFF;
    d.DepthStencilState.FrontFace = (D3D12_DEPTH_STENCILOP_DESC){ D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_ZERO, D3D12_COMPARISON_FUNC_ALWAYS };
    d.DepthStencilState.BackFace = (D3D12_DEPTH_STENCILOP_DESC){ D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_REPLACE, D3D12_COMPARISON_FUNC_ALWAYS };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->both), "no se pudieron preparar las caras del corte")) return 0;
    d.VS = (D3D12_SHADER_BYTECODE){ suelo_vs, sizeof suelo_vs };
    d.PS = (D3D12_SHADER_BYTECODE){ tapa_ps, sizeof tapa_ps };
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    d.DepthStencilState.FrontFace = d.DepthStencilState.BackFace = (D3D12_DEPTH_STENCILOP_DESC){ D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_COMPARISON_FUNC_EQUAL };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->cap), "no se pudo preparar la tapa del corte")) return 0;
    d.DepthStencilState = plain_depth;
    d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    // Una arista pegada a la cámara queda apenas delante del plano cercano: se conserva.
    d.RasterizerState.DepthClipEnable = FALSE;
    d.VS = (D3D12_SHADER_BYTECODE){ linea_vs, sizeof linea_vs };
    d.PS = (D3D12_SHADER_BYTECODE){ linea_ps, sizeof linea_ps };
    d.BlendState.RenderTarget[0] = (D3D12_RENDER_TARGET_BLEND_DESC){ .BlendEnable = TRUE,
        .SrcBlend = D3D12_BLEND_SRC_ALPHA, .DestBlend = D3D12_BLEND_INV_SRC_ALPHA, .BlendOp = D3D12_BLEND_OP_ADD,
        .SrcBlendAlpha = D3D12_BLEND_ZERO, .DestBlendAlpha = D3D12_BLEND_ONE, .BlendOpAlpha = D3D12_BLEND_OP_ADD, .RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->lines), "no se pudieron preparar las aristas")) return 0;
    d.BlendState.RenderTarget[0].BlendEnable = FALSE;
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    d.VS = (D3D12_SHADER_BYTECODE){ suelo_vs, sizeof suelo_vs };
    d.PS = (D3D12_SHADER_BYTECODE){ suelo_ps, sizeof suelo_ps };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->floor), "no se pudo preparar el suelo")) return 0;
    // La mezcla cubre toda la imagen y no mira la profundidad; las otras tres solo anotan pedazos por delante de lo opaco.
    d.PS = (D3D12_SHADER_BYTECODE){ capas_ps, sizeof capas_ps };
    d.DepthStencilState.DepthEnable = FALSE;
    d.BlendState.RenderTarget[0].BlendEnable = TRUE;
    d.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->blend), "no se pudo preparar la mezcla")) return 0;
    d.BlendState.RenderTarget[0] = (D3D12_RENDER_TARGET_BLEND_DESC){ 0 };
    d.DepthStencilState.DepthEnable = TRUE;
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    d.VS = (D3D12_SHADER_BYTECODE){ linea_vs, sizeof linea_vs };
    d.PS = (D3D12_SHADER_BYTECODE){ hilo_ps, sizeof hilo_ps };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->threads), "no se pudieron preparar las aristas transparentes")) return 0;
    d.RasterizerState.DepthClipEnable = TRUE;
    d.VS = (D3D12_SHADER_BYTECODE){ cara_vs, sizeof cara_vs };
    d.PS = (D3D12_SHADER_BYTECODE){ vidrio_ps, sizeof vidrio_ps };
    if (bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->glass_both), "no se pudieron preparar las caras transparentes")) return 0;
    d.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
    return !bad(ID3D12Device_CreateGraphicsPipelineState(g->device, &d, &IID_ID3D12PipelineState, (void **)&g->glass), "no se pudieron preparar las caras transparentes");
}

uint64_t fg_open(uint64_t queue) {
    if (!queue) { snprintf(why, sizeof why, "la ventana no da su cola de Direct3D 12"); return 0; }
    Gpu *g = calloc(1, sizeof *g);
    if (!g) { snprintf(why, sizeof why, "falta memoria"); return 0; }
    g->shards_max = SHARDS_MAX;
    g->queue = (ID3D12CommandQueue *)(uintptr_t)queue;
    ID3D12CommandQueue_AddRef(g->queue);
    D3D12_DESCRIPTOR_HEAP_DESC views = { .Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV, .NumDescriptors = 1 };
    D3D12_DESCRIPTOR_HEAP_DESC deeps = { .Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV, .NumDescriptors = 1 };
    D3D12_RESOURCE_DESC sheet = plain((SHEET + 8) * 4); // Los cuatro últimos quedan en cero, para poner en cero la cuenta de pedazos.
    D3D12_RANGE none = { 0, 0 };
    if (bad(ID3D12CommandQueue_GetDevice(g->queue, &IID_ID3D12Device, (void **)&g->device), "la cola no da su dispositivo")
        || bad(ID3D12Device_CreateCommandAllocator(g->device, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator, (void **)&g->alloc), "no se pudo crear la memoria de órdenes")
        || bad(ID3D12Device_CreateCommandList(g->device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, g->alloc, NULL, &IID_ID3D12GraphicsCommandList, (void **)&g->cmd), "no se pudo crear la lista de órdenes")
        || bad(ID3D12GraphicsCommandList_Close(g->cmd), "no se pudo cerrar la lista de órdenes")
        || bad(ID3D12Device_CreateDescriptorHeap(g->device, &views, &IID_ID3D12DescriptorHeap, (void **)&g->views), "no se pudo crear la vista")
        || bad(ID3D12Device_CreateDescriptorHeap(g->device, &deeps, &IID_ID3D12DescriptorHeap, (void **)&g->deeps), "no se pudo crear la vista de profundidad")
        || bad(ID3D12Device_CreateRootSignature(g->device, 0, cara_vs, sizeof cara_vs, &IID_ID3D12RootSignature, (void **)&g->root), "no se pudo leer la firma de los shaders")
        || !make_pipes(g)
        || !(g->sheet = make(g, D3D12_HEAP_TYPE_UPLOAD, &sheet, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, "falta memoria para los datos del cuadro"))
        || bad(ID3D12Resource_Map(g->sheet, 0, &none, (void **)&g->sheet_at), "no se pudieron abrir los datos del cuadro")
        || !memset(g->sheet_at, 0, (SHEET + 8) * 4)
        || bad(ID3D12Device_CreateFence(g->device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&g->fence), "no se pudo crear la valla")) {
        fg_close((uint64_t)(uintptr_t)g);
        return 0;
    }
    g->done = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!g->done) {
        snprintf(why, sizeof why, "no se pudo crear el aviso de fin");
        fg_close((uint64_t)(uintptr_t)g);
        return 0;
    }
    return (uint64_t)(uintptr_t)g;
}

// 1 si la cola de la ventana responde. Tras perderse el dispositivo tarda un cuadro o más en tener otra.
uint32_t fg_ready(uint64_t queue) {
    ID3D12Device *d = NULL;
    if (!queue) { snprintf(why, sizeof why, "la ventana no da su cola de Direct3D 12"); return 0; }
    if (bad(ID3D12CommandQueue_GetDevice((ID3D12CommandQueue *)(uintptr_t)queue, &IID_ID3D12Device, (void **)&d), "la cola no da su dispositivo")) return 0;
    HRESULT gone = ID3D12Device_GetDeviceRemovedReason(d);
    DROP(d);
    return !bad(gone, "se perdió la tarjeta gráfica");
}

// Cambia el tope de pedazos transparentes. Solo para las pruebas.
void fg_limit(uint64_t h, uint32_t most) { Gpu *g = of(h); if (g) g->shards_max = most; }

// Quita el dispositivo como si fallara la tarjeta. Solo para las pruebas.
uint32_t fg_break(uint64_t h) {
    Gpu *g = of(h);
    ID3D12Device5 *d = NULL;
    if (!g || FAILED(ID3D12Device_QueryInterface(g->device, &IID_ID3D12Device5, (void **)&d))) return 0;
    ID3D12Device5_RemoveDevice(d);
    DROP(d);
    return 1;
}

// 1 si la ventana sigue con el mismo dispositivo y este responde. `queue` no puede repetirse: `g` conserva la suya.
uint32_t fg_same(uint64_t h, uint64_t queue) {
    Gpu *g = of(h);
    return g && (uint64_t)(uintptr_t)g->queue == queue && ID3D12Device_GetDeviceRemovedReason(g->device) == S_OK;
}

// Sube la pieza a la memoria de video y suelta la anterior. Las listas llegan contadas en elementos, no en números.
uint32_t fg_mesh(uint64_t handle, const float *pts, size_t npts, const float *normals, size_t nnormals, const uint32_t *corners, size_t ncorners,
                 const uint32_t *lines, size_t nlines, const uint32_t *turns, size_t nturns, const uint8_t *cover, size_t ncover, const uint32_t *skin, size_t nskin, uint32_t flat) {
    Gpu *g = of(handle);
    if (!g) return 0;
    const void *from[PARTS] = { pts, normals, corners, lines, turns, cover, skin };
    uint64_t size[PARTS] = { npts * 12ull, nnormals * 12ull, ncorners * 8ull, nlines * 4ull, nturns * 16ull, ncover, nskin * 4ull };
    uint64_t all = 0;
    DROP(g->mesh);
    g->corners = g->edges = g->turns = 0;
    // Las listas vacías también necesitan una dirección válida.
    for (int i = 0; i < PARTS; i++) { g->at[i] = all; all += (size[i] + 15) / 16 * 16 + 16; }
    if (ncorners > UINT_MAX || nlines / 2 + nturns > UINT_MAX || all > (uint64_t)UINT_MAX) { snprintf(why, sizeof why, "la pieza no cabe en la tarjeta gráfica"); return 0; }
    D3D12_RESOURCE_DESC d = plain(all);
    ID3D12Resource *mesh = make(g, D3D12_HEAP_TYPE_DEFAULT, &d, D3D12_RESOURCE_STATE_COMMON, NULL, "falta memoria de video para la pieza");
    ID3D12Resource *ferry = mesh ? make(g, D3D12_HEAP_TYPE_UPLOAD, &d, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, "falta memoria para subir la pieza") : NULL;
    D3D12_RANGE none = { 0, 0 };
    uint8_t *to = NULL;
    int ok = ferry && !bad(ID3D12Resource_Map(ferry, 0, &none, (void **)&to), "no se pudo abrir la memoria para subir la pieza");
    if (ok) {
        memset(to, 0, all);
        for (int i = 0; i < PARTS; i++) if (size[i]) memcpy(to + g->at[i], from[i], size[i]);
        ID3D12Resource_Unmap(ferry, 0, NULL);
        ok = begin(g);
    }
    if (ok) {
        // Un búfer pasa solo de COMMON a lo que haga falta y vuelve al terminar la lista.
        ID3D12GraphicsCommandList_CopyBufferRegion(g->cmd, mesh, 0, ferry, 0, all);
        ok = finish(g);
    }
    DROP(ferry);
    if (!ok) { DROP(mesh); return 0; }
    g->mesh = mesh;
    g->mesh_bytes = all;
    g->corners = (uint32_t)ncorners;
    g->edges = (uint32_t)(nlines / 2);
    g->turns = (uint32_t)nturns;
    g->flat = flat;
    return 1;
}

static int make_texture(Gpu *g, uint32_t w, uint32_t h, const float back[4]) {
    // Si la ventana todavía muestra la anterior, vive hasta que reciba la nueva.
    DROP(g->tex);
    DROP(g->deep);
    // Sin tipo fijo: aquí se escriben los colores tal cual y la ventana los lee como sRGB.
    D3D12_RESOURCE_DESC d = {
        .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, .Width = w, .Height = h, .DepthOrArraySize = 1, .MipLevels = 1,
        .Format = DXGI_FORMAT_B8G8R8A8_TYPELESS, .SampleDesc = { 1, 0 }, .Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
    };
    D3D12_CLEAR_VALUE clear = { .Format = DXGI_FORMAT_B8G8R8A8_UNORM };
    memcpy(clear.Color, back, sizeof clear.Color);
    if (!(g->tex = make(g, D3D12_HEAP_TYPE_DEFAULT, &d, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear, "no se pudo crear la textura"))) return 0;
    d.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    d.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
    D3D12_CLEAR_VALUE empty = { .Format = DXGI_FORMAT_D24_UNORM_S8_UINT, .DepthStencil = { 1, 0 } };
    if (!(g->deep = make(g, D3D12_HEAP_TYPE_DEFAULT, &d, D3D12_RESOURCE_STATE_DEPTH_WRITE, &empty, "no se pudo crear la profundidad"))) { DROP(g->tex); return 0; }
    g->w = w;
    g->h = h;
    return 1;
}

// Memoria para `count` pedazos transparentes y para el último de cada píxel. Nueva, llega en ceros.
static int make_glass(Gpu *g, uint32_t w, uint32_t h, uint64_t count) {
    if (count > SHARDS_MAX) count = SHARDS_MAX;
    if (g->heads && g->heads_w == w && g->heads_h == h && g->shards_cap >= count) return 1;
    drop_glass(g);
    D3D12_RESOURCE_DESC heads = plain(4 + (uint64_t)w * h * 4), shards = plain(count * 16), tally = plain(4);
    heads.Flags = shards.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    if (!(g->heads = make(g, D3D12_HEAP_TYPE_DEFAULT, &heads, D3D12_RESOURCE_STATE_COMMON, NULL, "falta memoria de video para la transparencia"))
        || !(g->shards = make(g, D3D12_HEAP_TYPE_DEFAULT, &shards, D3D12_RESOURCE_STATE_COMMON, NULL, "falta memoria de video para la transparencia"))
        || !(g->tally = make(g, D3D12_HEAP_TYPE_READBACK, &tally, D3D12_RESOURCE_STATE_COPY_DEST, NULL, "falta memoria para la transparencia"))) { drop_glass(g); return 0; }
    g->shards_cap = (uint32_t)count;
    g->heads_w = w;
    g->heads_h = h;
    return 1;
}

static void turn_buffer(Gpu *g, ID3D12Resource *r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    D3D12_RESOURCE_BARRIER b = { .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION };
    b.Transition = (D3D12_RESOURCE_TRANSITION_BARRIER){ r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to };
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, 1, &b);
}

// Junta lo transparente en una pasada, lo mezcla en otra y deja en `tally` cuántos pedazos hubo.
static void draw_glass(Gpu *g, UINT copies, UINT strokes, int cut) {
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstant(g->cmd, PASS, 1, 0);
    ID3D12GraphicsCommandList_SetGraphicsRootUnorderedAccessView(g->cmd, HEADS, ID3D12Resource_GetGPUVirtualAddress(g->heads));
    ID3D12GraphicsCommandList_SetGraphicsRootUnorderedAccessView(g->cmd, SHARDS, ID3D12Resource_GetGPUVirtualAddress(g->shards));
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_SetPipelineState(g->cmd, cut ? g->glass_both : g->glass);
    ID3D12GraphicsCommandList_DrawInstanced(g->cmd, g->corners, copies, 0, 0);
    if (strokes) {
        ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ID3D12GraphicsCommandList_SetPipelineState(g->cmd, g->threads);
        ID3D12GraphicsCommandList_DrawInstanced(g->cmd, 4, strokes, 0, 0);
        ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }
    // La mezcla empieza cuando ya están todos los pedazos.
    D3D12_RESOURCE_BARRIER wait = { .Type = D3D12_RESOURCE_BARRIER_TYPE_UAV };
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, 1, &wait);
    ID3D12GraphicsCommandList_SetPipelineState(g->cmd, g->blend);
    ID3D12GraphicsCommandList_DrawInstanced(g->cmd, 3, 1, 0, 0);
    turn_buffer(g, g->heads, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
    ID3D12GraphicsCommandList_CopyBufferRegion(g->cmd, g->tally, 0, g->heads, 0, 4);
    turn_buffer(g, g->heads, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    ID3D12GraphicsCommandList_CopyBufferRegion(g->cmd, g->heads, 0, g->sheet, (SHEET + 4) * 4, 4);
}

static void turn(Gpu *g, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    D3D12_RESOURCE_BARRIER b = { .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION };
    b.Transition.pResource = g->tex;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, 1, &b);
}

// Dibuja la pieza en todos sus lugares con un solo envío por tipo de trazo, espera a la GPU y devuelve la textura (ID3D12Resource), prestada; 0 si algo falla y 1 si hay demasiadas capas transparentes. `sheet` es `Solid.sheet`.
// La espera permite reutilizar la lista de órdenes y medir; la ventana no la necesita, porque usa la misma cola.
uint64_t fg_draw(uint64_t handle, uint64_t queue, uint32_t w, uint32_t h, const float *sheet, size_t len, const float *seats, size_t nseats, uint32_t parts) {
    Gpu *g = of(handle);
    if (!g || !fg_same(handle, queue)) { snprintf(why, sizeof why, "la ventana cambió de dispositivo o la GPU dejó de responder"); return 0; }
    if (w == 0 || h == 0 || w > SIDE_MAX || h > SIDE_MAX) { snprintf(why, sizeof why, "tamaño imposible: %ux%u", w, h); return 0; }
    if (!g->mesh || len != SHEET) { snprintf(why, sizeof why, "falta la pieza o sobran datos"); return 0; }
    uint64_t copies = nseats / SEAT, strokes = (uint64_t)g->edges + g->turns;
    if (copies == 0 || strokes * copies > UINT_MAX) { snprintf(why, sizeof why, "demasiadas copias o ninguna"); return 0; }
    LARGE_INTEGER rate, t0, t1;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&t0);
    float back[4] = { sheet[BACK] / 255, sheet[BACK + 1] / 255, sheet[BACK + 2] / 255, 1 };
    if ((!g->tex || g->w != w || g->h != h) && !make_texture(g, w, h, back)) return 0;
    if (nseats * 4 > g->seats_cap) {
        D3D12_RESOURCE_DESC d = plain(nseats * 4);
        D3D12_RANGE none = { 0, 0 };
        DROP(g->seats);
        g->seats_cap = 0;
        if (!(g->seats = make(g, D3D12_HEAP_TYPE_UPLOAD, &d, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, "falta memoria para las copias"))
            || bad(ID3D12Resource_Map(g->seats, 0, &none, (void **)&g->seats_at), "no se pudieron abrir las copias")) return 0;
        g->seats_cap = nseats * 4;
    }
    memcpy(g->seats_at, seats, nseats * 4);
    uint32_t counts[4] = { g->edges, g->flat, strokes ? (uint32_t)strokes : 1, g->shards_cap };
    int glass = (parts & GLASS) && g->corners;
    if (!glass) drop_glass(g);
    else if (!make_glass(g, w, h, (uint64_t)w * h * 2)) return 0;
    memcpy(g->sheet_at, sheet, SHEET * 4);
again:
    counts[3] = g->shards_cap;
    memcpy(g->sheet_at + SHEET * 4, counts, sizeof counts);
    if (!begin(g)) return 0;
    D3D12_CPU_DESCRIPTOR_HANDLE view, deep;
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(g->views, &view);
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(g->deeps, &deep);
    D3D12_RENDER_TARGET_VIEW_DESC vd = { .Format = DXGI_FORMAT_B8G8R8A8_UNORM, .ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D };
    ID3D12Device_CreateRenderTargetView(g->device, g->tex, &vd, view);
    ID3D12Device_CreateDepthStencilView(g->device, g->deep, NULL, deep);
    D3D12_VIEWPORT port = { 0, 0, (float)w, (float)h, 0, 1 };
    D3D12_RECT whole = { 0, 0, (LONG)w, (LONG)h };
    turn(g, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12GraphicsCommandList_ClearRenderTargetView(g->cmd, view, back, 0, NULL);
    ID3D12GraphicsCommandList_ClearDepthStencilView(g->cmd, deep, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1, 0, 0, NULL);
    ID3D12GraphicsCommandList_OMSetRenderTargets(g->cmd, 1, &view, FALSE, &deep);
    ID3D12GraphicsCommandList_RSSetViewports(g->cmd, 1, &port);
    ID3D12GraphicsCommandList_RSSetScissorRects(g->cmd, 1, &whole);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(g->cmd, g->root);
    ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(g->cmd, 0, ID3D12Resource_GetGPUVirtualAddress(g->sheet));
    D3D12_GPU_VIRTUAL_ADDRESS base = ID3D12Resource_GetGPUVirtualAddress(g->mesh);
    for (UINT i = 0; i < PARTS; i++) ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(g->cmd, 1 + i, base + g->at[i]);
    ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(g->cmd, 1 + PARTS, ID3D12Resource_GetGPUVirtualAddress(g->seats));
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstant(g->cmd, PASS, 0, 0);
    ID3D12GraphicsCommandList_OMSetStencilRef(g->cmd, 1);
    if (g->corners) {
        ID3D12GraphicsCommandList_SetPipelineState(g->cmd, parts & CAP ? g->both : g->faces);
        ID3D12GraphicsCommandList_DrawInstanced(g->cmd, g->corners, (UINT)copies, 0, 0);
    }
    if (parts & CAP) {
        ID3D12GraphicsCommandList_SetPipelineState(g->cmd, g->cap);
        ID3D12GraphicsCommandList_DrawInstanced(g->cmd, 3, 1, 0, 0);
    }
    if (parts & FLOOR) {
        ID3D12GraphicsCommandList_SetPipelineState(g->cmd, g->floor);
        ID3D12GraphicsCommandList_DrawInstanced(g->cmd, 3, 1, 0, 0);
    }
    if (strokes) {
        ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ID3D12GraphicsCommandList_SetPipelineState(g->cmd, g->lines);
        ID3D12GraphicsCommandList_DrawInstanced(g->cmd, 4, (UINT)(strokes * copies), 0, 0);
    }
    if (glass) draw_glass(g, (UINT)copies, (UINT)(strokes * copies), (parts & CAP) != 0);
    turn(g, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (!finish(g)) return 0;
    if (glass) {
        uint32_t *tally = NULL, count;
        if (bad(ID3D12Resource_Map(g->tally, 0, NULL, (void **)&tally), "no se pudo leer la cuenta de la transparencia")) return 0;
        count = *tally;
        ID3D12Resource_Unmap(g->tally, 0, NULL);
        // Pasado el tope, este cuadro lo dibuja el procesador, que no pierde ninguno. La tarjeta sigue sirviendo para los demás.
        if (count > g->shards_max) { snprintf(why, sizeof why, "hay demasiadas capas transparentes para la tarjeta gráfica"); return 1; }
        // No cupieron todos: se repite con lugar de sobra.
        if (count > g->shards_cap) {
            if (!make_glass(g, w, h, count + count / 4)) return 0;
            goto again;
        }
    }
    QueryPerformanceCounter(&t1);
    g->micros = (uint64_t)((t1.QuadPart - t0.QuadPart) * 1000000 / rate.QuadPart);
    return (uint64_t)(uintptr_t)g->tex;
}

// Copia la última imagen a `out` (azul, verde, rojo y opacidad) para compararla en las pruebas. Devuelve los bytes escritos.
uint64_t fg_read(uint64_t handle, uint8_t *out, size_t cap) {
    Gpu *g = of(handle);
    if (!g || !g->tex || cap < (uint64_t)g->w * g->h * 4) return 0;
    uint32_t pitch = (g->w * 4 + 255) / 256 * 256;
    D3D12_RESOURCE_DESC d = plain((uint64_t)pitch * g->h);
    ID3D12Resource *back = make(g, D3D12_HEAP_TYPE_READBACK, &d, D3D12_RESOURCE_STATE_COPY_DEST, NULL, "falta memoria para leer la imagen");
    uint8_t *px = NULL;
    uint64_t n = 0;
    if (back && begin(g)) {
        D3D12_TEXTURE_COPY_LOCATION from = { .pResource = g->tex, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
        D3D12_TEXTURE_COPY_LOCATION to = { .pResource = back, .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
        to.PlacedFootprint.Footprint = (D3D12_SUBRESOURCE_FOOTPRINT){ DXGI_FORMAT_B8G8R8A8_TYPELESS, g->w, g->h, 1, pitch };
        turn(g, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE);
        ID3D12GraphicsCommandList_CopyTextureRegion(g->cmd, &to, 0, 0, 0, &from, NULL);
        turn(g, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        if (finish(g) && !bad(ID3D12Resource_Map(back, 0, NULL, (void **)&px), "no se pudo leer la imagen")) {
            for (uint32_t y = 0; y < g->h; y++) memcpy(out + (size_t)y * g->w * 4, px + (size_t)y * pitch, (size_t)g->w * 4);
            ID3D12Resource_Unmap(back, 0, NULL);
            n = (uint64_t)g->w * g->h * 4;
        }
    }
    DROP(back);
    return n;
}

// Memoria de video de la pieza, la imagen, la profundidad y lo transparente, en bytes.
uint64_t fg_bytes(uint64_t h) {
    Gpu *g = of(h);
    if (!g) return 0;
    return (g->mesh ? g->mesh_bytes : 0) + (g->tex ? (uint64_t)g->w * g->h * 8 : 0)
        + (g->heads ? 4 + (uint64_t)g->heads_w * g->heads_h * 4 + (uint64_t)g->shards_cap * 16 : 0);
}

uint64_t fg_micros(uint64_t h) { Gpu *g = of(h); return g ? g->micros : 0; }

#endif
