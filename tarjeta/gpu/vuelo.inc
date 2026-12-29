// G.mem es el turno actual. La lista (también vista por R.lista) se puede
// reiniciar en vuelo con otro allocator. La memoria sólo tras SU valla.
enum { TURNOS = 3, PASO_AJUSTE = 256 };
static struct {
    ID3D12CommandAllocator *otras[TURNOS - 1];
    ID3D12Resource *ajustes;
    void *base;
    uint64_t fin[TURNOS], caminos[TURNOS], presupuesto[TURNOS];
    unsigned primero, pendientes, pico;
    uint64_t cierres, reciclados, en_rango;
    bool trazando, cerrada, vigilando;
} vuelo;
static BOOL WINAPI interrumpir(DWORD tipo) {
    if (tipo != CTRL_C_EVENT && tipo != CTRL_BREAK_EVENT) return FALSE;
    detener(1);
    return TRUE;
}
static void dejar_de_vigilar(void) {
    if (vuelo.vigilando) SetConsoleCtrlHandler(interrumpir, FALSE);
    vuelo.vigilando = false;
}

static void soltar_vuelo(void) {
    dejar_de_vigilar();
    if (vuelo.base) ID3D12Resource_Unmap(vuelo.ajustes, 0, NULL);
    SUELTA(vuelo.ajustes);
    for (unsigned i = 0; i < TURNOS - 1; i++) SUELTA(vuelo.otras[i]);
    memset(&vuelo, 0, sizeof vuelo);
}
static void abrir_vuelo(void) {
    for (unsigned i = 0; i < TURNOS - 1; i++)
        if (FAILED(ID3D12Device_CreateCommandAllocator(G.disp, D3D12_COMMAND_LIST_TYPE_COMPUTE,
            &IID_ID3D12CommandAllocator, (void **)&vuelo.otras[i]))) goto fallo;
    D3D12_RANGE nada = {0, 0};
    vuelo.ajustes = reservar(TURNOS * PASO_AJUSTE, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    if (vuelo.ajustes && SUCCEEDED(ID3D12Resource_Map(vuelo.ajustes, 0, &nada, &vuelo.base))) return;
fallo:
    soltar_vuelo();
}

// Si el controlador no señaliza, invalidar el dispositivo antes de soltar recursos.
static bool perdida(void) {
    ID3D12Device5 *d = NULL;
    if (SUCCEEDED(ID3D12Device_GetDeviceRemovedReason(G.disp)) &&
        SUCCEEDED(ID3D12Device_QueryInterface(G.disp, &IID_ID3D12Device5, (void **)&d))) {
        ID3D12Device5_RemoveDevice(d);
        SUELTA(d);
    }
    return false;
}
static bool esperar(ID3D12Fence *valla, uint64_t fin) {
    if (ID3D12Fence_GetCompletedValue(valla) < fin) {
        if (mal(ID3D12Fence_SetEventOnCompletion(valla, fin, G.aviso), "no se pudo esperar a la tarjeta"))
            return perdida();
        uint64_t inicio = instante();
        DWORD resultado = WaitForSingleObject(G.aviso, 20000);
        if (etapas.activa) etapas.espera += ahora() - inicio;
        if (resultado != WAIT_OBJECT_0) {
            snprintf(motivo, sizeof motivo, "la tarjeta tardó demasiado");
            return perdida();
        }
    }
    return !mal(ID3D12Device_GetDeviceRemovedReason(G.disp), "la tarjeta dejó de responder")
        && ID3D12Fence_GetCompletedValue(valla) != UINT64_MAX;
}
static bool reiniciar(void) {
    return !mal(ID3D12CommandAllocator_Reset(G.mem), "no se pudo reusar la memoria") &&
        !mal(ID3D12GraphicsCommandList_Reset(G.lista, G.mem, NULL), "no se pudo reusar la orden");
}
static bool enlazar_copia(void);
static bool g_envia(void) {
    G.cierre = ID3D12GraphicsCommandList_Close(G.lista);
    if (mal(G.cierre, "la orden quedó mal armada")) return false;
    if (!enlazar_copia()) return false;
    ID3D12CommandList *una = (ID3D12CommandList *)G.lista;
    al_enviar();
    ID3D12CommandQueue_ExecuteCommandLists(G.cola, 1, &una);
    if (mal(ID3D12CommandQueue_Signal(G.cola, G.valla, ++G.van), "la tarjeta no recibió la orden"))
        return perdida();
    if (!vuelo.trazando) return esperar(G.valla, G.van) && reiniciar();
    if (!vuelo.pendientes) vuelo.primero = G.turno;
    vuelo.cerrada = true;
    vuelo.fin[G.turno] = G.van;
    if (++vuelo.pendientes > vuelo.pico) vuelo.pico = vuelo.pendientes;
    return true;
}
