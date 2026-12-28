// La luz completa: un solo dispositivo para todo el proceso, listas que se vuelven a llenar y un buffer donde se suman las muestras.
#define LISTAS 7
// Lo que mide un elemento de cada lista: ramas, triángulos, normales, pintadas, marcos, lámparas y claros.
static const uint64_t MIDE[LISTAS] = {64, 48, 48, 112, 80, 64, 32};
#define AJUSTES 192u
// Lo que dura un envío, para no congelar la tarjeta.
#define ENVIO_US 80000u

static struct {
    Tarjeta *t; WGPUShaderModule codigo; WGPUComputePipeline paso;
    WGPUBuffer lista[LISTAS], suma, ajustes, leer; uint64_t cabe[LISTAS], puntos, de_leer;
    WGPUBindGroup grupo; bool cambio; uint64_t por_envio;
    uint64_t abrir_us, subir_us, trazar_us, bajar_us, envios;
} L;

void ft_luz_cerrar(void) {
    if (!L.t) return;
    for (int i = 0; i < LISTAS; i++) if (L.lista[i]) wgpuBufferRelease(L.lista[i]);
    if (L.grupo) wgpuBindGroupRelease(L.grupo);
    if (L.suma) wgpuBufferRelease(L.suma);
    if (L.leer) wgpuBufferRelease(L.leer);
    if (L.ajustes) wgpuBufferRelease(L.ajustes);
    if (L.paso) wgpuComputePipelineRelease(L.paso);
    if (L.codigo) wgpuShaderModuleRelease(L.codigo);
    ft_cerrar((uint64_t)(uintptr_t)L.t);
    memset(&L, 0, sizeof L);
}
uint32_t ft_luz_abrir(void) {
    if (L.t) { L.abrir_us = 0; return 1; }
    uint64_t t0 = ahora();
    L.t = abrir();
    if (!L.t) return 0;
    L.codigo = programa(L.t, (const char *const[]){RAYOS, MATERIA, CAMINO}, 3);
    if (L.codigo && !fallo) L.paso = paso_de(L.t, L.codigo, "exponer");
    L.ajustes = caja(L.t, AJUSTES, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
    wgpuDevicePoll(L.t->disp, true, NULL);
    if (fallo || !L.paso || !L.ajustes) { ft_luz_cerrar(); return 0; }
    L.por_envio = 1u << 18; L.abrir_us = ahora() - t0;
    return 1;
}
// Empieza un cuadro: borra lo que se midió y lo que se sumó.
uint32_t ft_luz_empezar(uint32_t ancho, uint32_t alto) {
    fallo = false;
    uint64_t puntos = (uint64_t)ancho * alto, bytes = puntos * 44;
    L.subir_us = L.trazar_us = L.bajar_us = L.envios = 0;
    if (puntos != L.puntos) {
        if (L.suma) wgpuBufferRelease(L.suma);
        L.suma = caja(L.t, bytes, WGPUBufferUsage_Storage | WGPUBufferUsage_CopySrc | WGPUBufferUsage_CopyDst);
        L.puntos = L.suma ? puntos : 0; L.cambio = true;
        if (!L.suma || fallo) return 0;
    }
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(L.t->disp, NULL);
    wgpuCommandEncoderClearBuffer(enc, L.suma, 0, bytes);
    WGPUCommandBuffer orden = wgpuCommandEncoderFinish(enc, NULL);
    if (!fallo) wgpuQueueSubmit(L.t->cola, 1, &orden);
    wgpuCommandBufferRelease(orden); wgpuCommandEncoderRelease(enc);
    return !fallo;
}
static uint32_t llenar(uint32_t cual, const void *datos, size_t n) {
    uint64_t t0 = ahora(), bytes = n * MIDE[cual], pide = bytes ? bytes : MIDE[cual];
    if (pide > L.cabe[cual]) {
        if (L.lista[cual]) wgpuBufferRelease(L.lista[cual]);
        L.lista[cual] = caja(L.t, pide, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
        L.cabe[cual] = L.lista[cual] ? pide : 0; L.cambio = true;
        if (!L.lista[cual] || fallo) return 0;
    }
    if (bytes) wgpuQueueWriteBuffer(L.t->cola, L.lista[cual], 0, datos, bytes);
    L.subir_us += ahora() - t0;
    return !fallo;
}
uint32_t ft_luz_ramas(const void *d, size_t n) { return llenar(0, d, n); }
uint32_t ft_luz_triangulos(const void *d, size_t n) { return llenar(1, d, n); }
uint32_t ft_luz_normales(const void *d, size_t n) { return llenar(2, d, n); }
uint32_t ft_luz_pintadas(const void *d, size_t n) { return llenar(3, d, n); }
uint32_t ft_luz_marcos(const void *d, size_t n) { return llenar(4, d, n); }
uint32_t ft_luz_lamparas(const void *d, size_t n) { return llenar(5, d, n); }
uint32_t ft_luz_claros(const void *d, size_t n) { return llenar(6, d, n); }

// Suma las muestras que piden los ajustes. Las reparte en envíos cortos: varias muestras de toda la imagen, o una por franjas.
uint32_t ft_luz_trazar(const void *ajustes, size_t n) {
    if (n != 1 || !L.t || !L.suma) { snprintf(motivo, sizeof motivo, "falta preparar la imagen"); return 0; }
    uint32_t a[AJUSTES / 4];
    memcpy(a, ajustes, sizeof a);
    const uint32_t ancho = a[16], alto = a[17], van = a[18], cuantas = a[19];
    uint64_t t0 = ahora();
    if (L.cambio || !L.grupo) {
        if (L.grupo) wgpuBindGroupRelease(L.grupo);
        WGPUBindGroupEntry e[LISTAS + 2];
        for (uint32_t i = 0; i < LISTAS + 2; i++) { e[i] = (WGPUBindGroupEntry)WGPU_BIND_GROUP_ENTRY_INIT; e[i].binding = i; e[i].buffer = i < LISTAS ? L.lista[i] : i == LISTAS ? L.suma : L.ajustes; e[i].size = WGPU_WHOLE_SIZE; }
        WGPUBindGroupLayout forma = wgpuComputePipelineGetBindGroupLayout(L.paso, 0);
        WGPUBindGroupDescriptor gd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
        gd.layout = forma; gd.entryCount = LISTAS + 2; gd.entries = e;
        L.grupo = wgpuDeviceCreateBindGroup(L.t->disp, &gd);
        wgpuBindGroupLayoutRelease(forma);
        if (!L.grupo || fallo) return 0;
        L.cambio = false;
    }
    uint32_t k = 0, fila = 0;
    while (k < cuantas && !fallo) {
        uint64_t imagen = (uint64_t)ancho * alto; uint32_t filas = alto, muestras = 1;
        if (fila == 0 && L.por_envio >= imagen) { uint64_t m = L.por_envio / imagen; muestras = m < cuantas - k ? (uint32_t)m : cuantas - k; }
        else { uint64_t f = L.por_envio / ancho / 8 * 8; if (f < 8) f = 8; filas = f < alto - fila ? (uint32_t)f : alto - fila; }
        a[18] = van + k; a[19] = muestras; a[20] = fila; a[21] = filas;
        uint64_t t1 = ahora();
        wgpuQueueWriteBuffer(L.t->cola, L.ajustes, 0, a, sizeof a);
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(L.t->disp, NULL);
        WGPUComputePassEncoder p = wgpuCommandEncoderBeginComputePass(enc, NULL);
        wgpuComputePassEncoderSetPipeline(p, L.paso);
        wgpuComputePassEncoderSetBindGroup(p, 0, L.grupo, 0, NULL);
        wgpuComputePassEncoderDispatchWorkgroups(p, (ancho + 7) / 8, (filas + 7) / 8, 1);
        wgpuComputePassEncoderEnd(p);
        WGPUCommandBuffer orden = wgpuCommandEncoderFinish(enc, NULL);
        if (!fallo) wgpuQueueSubmit(L.t->cola, 1, &orden);
        wgpuDevicePoll(L.t->disp, true, NULL);
        wgpuComputePassEncoderRelease(p); wgpuCommandBufferRelease(orden); wgpuCommandEncoderRelease(enc);
        uint64_t us = ahora() - t1, hecho = (uint64_t)ancho * filas * muestras;
        // El siguiente envío se ajusta a lo que tardó este, sin crecer de golpe.
        uint64_t otro = hecho * ENVIO_US / (us ? us : 1);
        if (otro > L.por_envio * 3) otro = L.por_envio * 3;
        L.por_envio = otro < 4096 ? 4096 : otro;
        L.envios++;
        fila += filas;
        if (fila >= alto) { fila = 0; k += muestras; }
    }
    L.trazar_us += ahora() - t0;
    return !fallo;
}
uint32_t ft_luz_bajar(float *out, size_t n) {
    uint64_t t0 = ahora(), bytes = L.puntos * 44;
    if (n * 4 != bytes || !bytes) { snprintf(motivo, sizeof motivo, "la imagen no mide lo mismo"); return 0; }
    if (bytes != L.de_leer) { if (L.leer) wgpuBufferRelease(L.leer); L.leer = caja(L.t, bytes, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst); L.de_leer = L.leer ? bytes : 0; }
    if (!L.leer || fallo) return 0;
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(L.t->disp, NULL);
    wgpuCommandEncoderCopyBufferToBuffer(enc, L.suma, 0, L.leer, 0, bytes);
    WGPUCommandBuffer orden = wgpuCommandEncoderFinish(enc, NULL);
    int listo = 0;
    if (!fallo) {
        wgpuQueueSubmit(L.t->cola, 1, &orden);
        WGPUBufferMapCallbackInfo cm = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        cm.mode = WGPUCallbackMode_AllowSpontaneous; cm.callback = al_leer; cm.userdata1 = &listo;
        wgpuBufferMapAsync(L.leer, WGPUMapMode_Read, 0, bytes, cm);
        for (int i = 0; i < 1000 && !listo; i++) wgpuDevicePoll(L.t->disp, true, NULL);
        const void *x = listo == 1 ? wgpuBufferGetConstMappedRange(L.leer, 0, bytes) : NULL;
        if (x) { memcpy(out, x, bytes); wgpuBufferUnmap(L.leer); } else fallo = true;
    }
    wgpuCommandBufferRelease(orden); wgpuCommandEncoderRelease(enc);
    L.bajar_us += ahora() - t0;
    return !fallo;
}
// En microsegundos: 0 abrir, 1 subir, 2 trazar, 3 bajar. 4 bytes en la tarjeta, 5 envíos.
uint64_t ft_luz_medida(uint32_t cual) {
    uint64_t bytes = L.puntos * 44 + L.de_leer;
    for (int i = 0; i < LISTAS; i++) bytes += L.cabe[i];
    uint64_t v[6] = {L.abrir_us, L.subir_us, L.trazar_us, L.bajar_us, bytes, L.envios};
    return cual < 6 ? v[cual] : 0;
}
