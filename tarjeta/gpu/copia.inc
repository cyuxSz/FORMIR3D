// Una sola subida pendiente. Mientras la cola lee G.sube, la CPU puede
// convertir los vértices y preparar la lista siguiente sin otra copia en RAM.
static struct {
    ID3D12CommandQueue *cola;
    ID3D12CommandAllocator *mem;
    ID3D12GraphicsCommandList *lista;
    ID3D12Fence *valla;
    ID3D12Resource *destino;
    uint64_t van, subidas, bajadas;
    bool enlazada;
} copia;

static uint64_t alinear_copia(uint64_t n) {
    return copia.cola ? (n + 15) & ~UINT64_C(15) : n;
}
static bool recoger_copia(void) {
    if (!copia.destino) return true;
    bool bien = esperar(copia.valla, copia.van);
    SUELTA(copia.destino);
    return bien;
}
static void soltar_copia(void) {
    recoger_copia();
    SUELTA(copia.lista); SUELTA(copia.mem);
    SUELTA(copia.cola); SUELTA(copia.valla);
}
static void abrir_copia(void) {
    copia.van = 0;
    D3D12_COMMAND_QUEUE_DESC q = {.Type = D3D12_COMMAND_LIST_TYPE_COPY};
    if (FAILED(ID3D12Device_CreateCommandQueue(G.disp, &q, &IID_ID3D12CommandQueue, (void **)&copia.cola)) ||
        FAILED(ID3D12Device_CreateFence(G.disp, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&copia.valla)) ||
        FAILED(ID3D12Device_CreateCommandAllocator(G.disp, q.Type, &IID_ID3D12CommandAllocator, (void **)&copia.mem)) ||
        FAILED(ID3D12Device_CreateCommandList(G.disp, 0, q.Type, copia.mem, NULL,
            &IID_ID3D12GraphicsCommandList, (void **)&copia.lista))) soltar_copia();
}
static bool enlazar_copia(void) {
    if (!copia.destino || copia.enlazada) return true;
    if (FAILED(ID3D12CommandQueue_Wait(G.cola, copia.valla, copia.van))) {
        if (!recoger_copia()) return false;
        soltar_copia();
    }
    copia.enlazada = true;
    return true;
}

// El productor anterior ya cerró su tanda. Los buffers vuelven a COMMON
// entre ejecuciones. La lectura termina antes de Map, la subida al reusar
// el staging o al consumirla desde COMPUTE.
static bool transferir(ID3D12Resource *destino, uint64_t desde, ID3D12Resource *origen,
                       uint64_t en, uint64_t bytes, bool subir) {
    if (!recoger_copia()) return false;
    if (copia.cola && !((desde | en | bytes) & 15)) {
        if (!copia.van || (SUCCEEDED(ID3D12CommandAllocator_Reset(copia.mem)) &&
            SUCCEEDED(ID3D12GraphicsCommandList_Reset(copia.lista, copia.mem, NULL)))) {
            ID3D12GraphicsCommandList_CopyBufferRegion(copia.lista, destino, desde, origen, en, bytes);
            if (SUCCEEDED(ID3D12GraphicsCommandList_Close(copia.lista))) {
                ID3D12CommandList *lista = (ID3D12CommandList *)copia.lista;
                registrar_envio();
                ID3D12CommandQueue_ExecuteCommandLists(copia.cola, 1, &lista);
                if (mal(ID3D12CommandQueue_Signal(copia.cola, copia.valla, ++copia.van),
                        "no se pudo confirmar la copia")) return perdida();
                if (!subir) {
                    copia.bajadas++;
                    return esperar(copia.valla, copia.van);
                }
                copia.subidas++;
                copia.enlazada = false;
                ID3D12Resource_AddRef(destino);
                copia.destino = destino;
                return true;
            }
        }
        // Aún no se envió nada. Reintentar una vez por la cola original.
        soltar_copia();
    }
    ID3D12GraphicsCommandList_CopyBufferRegion(G.lista, destino, desde, origen, en, bytes);
    return g_envia();
}
