// Dibujo de prueba con Direct3D 12 en una textura que la ventana muestra tal cual, sin copiarla por la RAM.
// Usa el dispositivo y la cola de la ventana. Lo que se acuerda con ella está en `ui_gpu_bind_external_texture`
// (parches/0.0.22-7-textura-propia.patch). Fuera de Windows no hace nada y lo dice.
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
uint64_t fg_draw(uint64_t h, uint64_t queue, uint32_t w, uint32_t t) { (void)h; (void)queue; (void)w; (void)t; return 0; }
uint64_t fg_micros(uint64_t h) { (void)h; return 0; }
uint32_t fg_same(uint64_t h, uint64_t queue) { (void)h; (void)queue; return 0; }
uint32_t fg_live(void) { return 0; }
void fg_close(uint64_t h) { (void)h; }

#else

#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <stdlib.h>

#define SIDE_MAX 16384u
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
    ID3D12Resource *tex;       // Entre dibujos queda en PIXEL_SHADER_RESOURCE.
    uint32_t w, h;
    uint64_t micros;
} Gpu;

// Testigo que cada textura lleva dentro: Direct3D lo suelta al destruirla de verdad, así que sus
// referencias dicen cuántas texturas siguen vivas, también las que solo conserva la ventana.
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

uint32_t fg_live(void) { return (uint32_t)InterlockedCompareExchange(&live, 0, 0); }

// Guarda el motivo si `hr` es un fallo.
static int bad(HRESULT hr, const char *what) {
    if (SUCCEEDED(hr)) return 0;
    snprintf(why, sizeof why, "%s (0x%08lx)", what, (unsigned long)hr);
    return 1;
}

static Gpu *of(uint64_t h) { return (Gpu *)(uintptr_t)h; }

void fg_close(uint64_t h) {
    Gpu *g = of(h);
    if (!g) return;
    // `fg_draw` ya esperó a su lista de órdenes; la ventana conserva su propia referencia a la textura.
    DROP(g->tex);
    DROP(g->fence);
    DROP(g->views);
    DROP(g->cmd);
    DROP(g->alloc);
    DROP(g->device);
    DROP(g->queue);
    if (g->done) CloseHandle(g->done);
    free(g);
}

uint64_t fg_open(uint64_t queue) {
    if (!queue) { snprintf(why, sizeof why, "la ventana no da su cola de Direct3D 12"); return 0; }
    Gpu *g = calloc(1, sizeof *g);
    if (!g) { snprintf(why, sizeof why, "falta memoria"); return 0; }
    g->queue = (ID3D12CommandQueue *)(uintptr_t)queue;
    ID3D12CommandQueue_AddRef(g->queue);
    D3D12_DESCRIPTOR_HEAP_DESC views = { .Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV, .NumDescriptors = 1 };
    if (bad(ID3D12CommandQueue_GetDevice(g->queue, &IID_ID3D12Device, (void **)&g->device), "la cola no da su dispositivo")
        || bad(ID3D12Device_CreateCommandAllocator(g->device, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator, (void **)&g->alloc), "no se pudo crear la memoria de órdenes")
        || bad(ID3D12Device_CreateCommandList(g->device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, g->alloc, NULL, &IID_ID3D12GraphicsCommandList, (void **)&g->cmd), "no se pudo crear la lista de órdenes")
        || bad(ID3D12GraphicsCommandList_Close(g->cmd), "no se pudo cerrar la lista de órdenes")
        || bad(ID3D12Device_CreateDescriptorHeap(g->device, &views, &IID_ID3D12DescriptorHeap, (void **)&g->views), "no se pudo crear la vista")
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

// 1 si la ventana sigue con el mismo dispositivo y este responde. `queue` no puede repetirse: `g` conserva la suya.
uint32_t fg_same(uint64_t h, uint64_t queue) {
    Gpu *g = of(h);
    return g && (uint64_t)(uintptr_t)g->queue == queue && ID3D12Device_GetDeviceRemovedReason(g->device) == S_OK;
}

static int make_texture(Gpu *g, uint32_t w, uint32_t h, const float back[4]) {
    // Si la ventana todavía muestra la anterior, vive hasta que reciba la nueva.
    DROP(g->tex);
    D3D12_HEAP_PROPERTIES heap = { .Type = D3D12_HEAP_TYPE_DEFAULT, .CreationNodeMask = 1, .VisibleNodeMask = 1 };
    // Sin tipo fijo: aquí se escriben los colores tal cual y la ventana los lee como sRGB.
    D3D12_RESOURCE_DESC d = {
        .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, .Width = w, .Height = h, .DepthOrArraySize = 1, .MipLevels = 1,
        .Format = DXGI_FORMAT_B8G8R8A8_TYPELESS, .SampleDesc = { 1, 0 }, .Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
    };
    D3D12_CLEAR_VALUE clear = { .Format = DXGI_FORMAT_B8G8R8A8_UNORM };
    memcpy(clear.Color, back, sizeof clear.Color);
    if (bad(ID3D12Device_CreateCommittedResource(g->device, &heap, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            &clear, &IID_ID3D12Resource, (void **)&g->tex), "no se pudo crear la textura")) return 0;
    if (bad(ID3D12Resource_SetPrivateDataInterface(g->tex, &MARK_KEY, &mark), "no se pudo marcar la textura")) { DROP(g->tex); return 0; }
    g->w = w;
    g->h = h;
    return 1;
}

static void turn(Gpu *g, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    D3D12_RESOURCE_BARRIER b = { .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION };
    b.Transition.pResource = g->tex;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, 1, &b);
}

// Dibuja un fondo y dos rectángulos, espera a la GPU y devuelve la textura (ID3D12Resource), prestada; 0 si algo falla.
// La espera permite reutilizar la lista de órdenes y medir; la ventana no la necesita, porque usa la misma cola.
uint64_t fg_draw(uint64_t handle, uint64_t queue, uint32_t w, uint32_t h) {
    static const float back[4] = { 24 / 255.0f, 64 / 255.0f, 160 / 255.0f, 1 };
    static const float orange[4] = { 240 / 255.0f, 140 / 255.0f, 32 / 255.0f, 1 };
    static const float green[4] = { 40 / 255.0f, 180 / 255.0f, 90 / 255.0f, 1 };
    Gpu *g = of(handle);
    if (!g || !fg_same(handle, queue)) { snprintf(why, sizeof why, "la ventana cambió de dispositivo o la GPU dejó de responder"); return 0; }
    if (w == 0 || h == 0 || w > SIDE_MAX || h > SIDE_MAX) { snprintf(why, sizeof why, "tamaño imposible: %ux%u", w, h); return 0; }
    LARGE_INTEGER rate, t0, t1;
    QueryPerformanceFrequency(&rate);
    QueryPerformanceCounter(&t0);
    if ((!g->tex || g->w != w || g->h != h) && !make_texture(g, w, h, back)) return 0;
    if (bad(ID3D12CommandAllocator_Reset(g->alloc), "no se pudo reutilizar la memoria de órdenes")
        || bad(ID3D12GraphicsCommandList_Reset(g->cmd, g->alloc, NULL), "no se pudo reutilizar la lista de órdenes")) return 0;
    D3D12_CPU_DESCRIPTOR_HANDLE view;
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(g->views, &view);
    D3D12_RENDER_TARGET_VIEW_DESC vd = { .Format = DXGI_FORMAT_B8G8R8A8_UNORM, .ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D };
    ID3D12Device_CreateRenderTargetView(g->device, g->tex, &vd, view);
    // Las mismas fracciones que comprueba `revisar_captura.py`.
    LONG x = (LONG)w, y = (LONG)h;
    D3D12_RECT left = { x / 8, y / 8, x / 2, y / 2 }, right = { x * 5 / 8, y / 4, x * 7 / 8, y * 3 / 4 };
    turn(g, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12GraphicsCommandList_ClearRenderTargetView(g->cmd, view, back, 0, NULL);
    // Una ventana mínima puede dejar un rectángulo sin área, y Direct3D no lo admite.
    if (left.right > left.left && left.bottom > left.top) ID3D12GraphicsCommandList_ClearRenderTargetView(g->cmd, view, orange, 1, &left);
    if (right.right > right.left && right.bottom > right.top) ID3D12GraphicsCommandList_ClearRenderTargetView(g->cmd, view, green, 1, &right);
    turn(g, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (bad(ID3D12GraphicsCommandList_Close(g->cmd), "Direct3D no aceptó el dibujo")) return 0;
    ID3D12CommandList *lists[1] = { (ID3D12CommandList *)g->cmd };
    ID3D12CommandQueue_ExecuteCommandLists(g->queue, 1, lists);
    g->sent++;
    if (bad(ID3D12CommandQueue_Signal(g->queue, g->fence, g->sent), "la cola no respondió")) return 0;
    // Si el dispositivo se pierde, la valla salta a su valor máximo y la espera termina.
    if (SUCCEEDED(ID3D12Fence_SetEventOnCompletion(g->fence, g->sent, g->done))) WaitForSingleObject(g->done, INFINITE);
    else while (ID3D12Fence_GetCompletedValue(g->fence) < g->sent) SwitchToThread();
    if (bad(ID3D12Device_GetDeviceRemovedReason(g->device), "la GPU dejó de responder")) return 0;
    QueryPerformanceCounter(&t1);
    g->micros = (uint64_t)((t1.QuadPart - t0.QuadPart) * 1000000 / rate.QuadPart);
    return (uint64_t)(uintptr_t)g->tex;
}

uint64_t fg_micros(uint64_t h) { Gpu *g = of(h); return g ? g->micros : 0; }

#endif
