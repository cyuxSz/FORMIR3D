// Lo que pide `luz.inc`, con wgpu: cajas de memoria y pasos de cómputo. Cada paso se espera hasta que acaba.
typedef struct { void *r; uint64_t bytes; } Caja;
typedef struct { WGPUShaderModule codigo; WGPUComputePipeline paso; bool mapa; bool azul; } Paso;
typedef struct { const char *textos[12]; int n; } Codigo;
#define CODIGO(nombre, ...) ((Codigo){{__VA_ARGS__}, (int)(sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))})
static Tarjeta *G;
static WGPUBuffer g_ajustes, g_baja;
static uint64_t g_baja_bytes;
static WGPUTexture g_tex;
static WGPUTextureView g_vista;
static WGPUSampler g_lee;
static WGPUQuerySet consultas;
static Caja marcas;
static void g_reloj(void) {
    if (!reloj.pedir) return;
    WGPUQuerySetDescriptor d = WGPU_QUERY_SET_DESCRIPTOR_INIT;
    d.type = WGPUQueryType_Timestamp;
    d.count = 2;
    consultas = p_wgpuDeviceCreateQuerySet(G->disp, &d);
    marcas.bytes = MAX_MARCAS * PASO_MARCA;
    marcas.r = caja(G, marcas.bytes, WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc);
    if (!consultas || !marcas.r || fallo) reloj.pedir = false;
}
static Caja g_azul_caja;

static void g_cerrar(void) {
    if (consultas) p_wgpuQuerySetRelease(consultas);
    consultas = NULL;
    if (marcas.r) wgpuBufferRelease((WGPUBuffer)marcas.r);
    marcas.r = NULL;
    if (g_azul_caja.r) wgpuBufferRelease((WGPUBuffer)g_azul_caja.r);
    g_azul_caja.r = NULL; g_azul_caja.bytes = 0;
    if (g_ajustes) wgpuBufferRelease(g_ajustes);
    if (g_baja) wgpuBufferRelease(g_baja);
    if (g_vista) wgpuTextureViewRelease(g_vista);
    if (g_tex) wgpuTextureRelease(g_tex);
    if (g_lee) wgpuSamplerRelease(g_lee);
    g_ajustes = g_baja = NULL; g_vista = NULL; g_tex = NULL; g_lee = NULL; g_baja_bytes = 0;
    ft_cerrar((uint64_t)(uintptr_t)G); G = NULL;
}
static bool g_abrir(void) {
    if (!G) G = abrir();
    if (!G) return false;
    if (g_ajustes) return true;
    g_ajustes = caja(G, 192, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
    if (g_ajustes && !fallo) return true;
    g_cerrar();
    return false;
}
static void g_soltar(Caja *c) { if (c->r) wgpuBufferRelease((WGPUBuffer)c->r); c->r = NULL; c->bytes = 0; }
static bool g_caja(Caja *c, uint64_t bytes) {
    fallo = false;
    c->r = caja(G, bytes, WGPUBufferUsage_Storage | WGPUBufferUsage_CopySrc | WGPUBufferUsage_CopyDst);
    c->bytes = c->r ? bytes : 0;
    return c->r && !fallo;
}
static bool g_poner(Caja *c, uint64_t desde, const void *datos, uint64_t bytes) { fallo = false; wgpuQueueWriteBuffer(G->cola, (WGPUBuffer)c->r, desde, datos, bytes); return !fallo; }
static bool g_envia(WGPUCommandEncoder enc) {
    WGPUCommandBuffer orden = wgpuCommandEncoderFinish(enc, NULL);
    al_enviar();
    if (orden && !fallo) wgpuQueueSubmit(G->cola, 1, &orden);
    uint64_t inicio = inicio_espera();
    wgpuDevicePoll(G->disp, true, NULL);
    fin_espera(inicio);
    if (orden) wgpuCommandBufferRelease(orden);
    wgpuCommandEncoderRelease(enc);
    return !fallo;
}
// Aquí no hay a quién preguntarle cuánta memoria queda.
static bool g_memoria(uint64_t *concedida, uint64_t *libre) { (void)concedida; (void)libre; return false; }
static __attribute__((unused)) bool g_caja_opcional(Caja *c, uint64_t bytes) {
    if (g_caja(c, bytes)) return true;
    g_soltar(c);
    fallo = false;
    return false;
}
// Entre dos cajas distintas.
static __attribute__((unused)) bool g_copiar(Caja *a, uint64_t en, Caja *de, uint64_t desde, uint64_t bytes) {
    fallo = false;
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(G->disp, NULL);
    wgpuCommandEncoderCopyBufferToBuffer(enc, (WGPUBuffer)de->r, desde, (WGPUBuffer)a->r, en, bytes);
    return g_envia(enc);
}
static bool g_borrar(Caja *c) {
    fallo = false;
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(G->disp, NULL);
    wgpuCommandEncoderClearBuffer(enc, (WGPUBuffer)c->r, 0, c->bytes);
    return g_envia(enc);
}
static void g_limitar_lectura(uint64_t tope) {
    if (g_baja_bytes > tope) {
        wgpuBufferRelease(g_baja);
        g_baja = NULL; g_baja_bytes = 0;
    }
}
static bool leer_trozo(Caja *c, uint64_t desde, void *out, uint64_t bytes) {
    if (!c || !c->r || !out || !bytes || bytes % 4u || desde % 4u || desde > c->bytes || bytes > c->bytes - desde) {
        snprintf(motivo, sizeof motivo, "lectura fuera del búfer");
        return false;
    }
    fallo = false;
    if (bytes > g_baja_bytes) { if (g_baja) wgpuBufferRelease(g_baja); g_baja = caja(G, bytes, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst); g_baja_bytes = g_baja ? bytes : 0; }
    if (!g_baja || fallo) {
        if (g_baja) wgpuBufferRelease(g_baja);
        g_baja = NULL; g_baja_bytes = 0;
        return false;
    }
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(G->disp, NULL);
    wgpuCommandEncoderCopyBufferToBuffer(enc, (WGPUBuffer)c->r, desde, g_baja, 0, bytes);
    if (!g_envia(enc)) return false;
    int listo = 0;
    WGPUBufferMapCallbackInfo cm = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    cm.mode = WGPUCallbackMode_AllowSpontaneous; cm.callback = al_leer; cm.userdata1 = &listo;
    wgpuBufferMapAsync(g_baja, WGPUMapMode_Read, 0, bytes, cm);
    for (int i = 0; i < 1000 && !listo; i++) wgpuDevicePoll(G->disp, true, NULL);
    const void *x = listo == 1 ? wgpuBufferGetConstMappedRange(g_baja, 0, bytes) : NULL;
    if (!x) {
        if (listo == 1) wgpuBufferUnmap(g_baja);
        return false;
    }
    memcpy(out, x, bytes);
    wgpuBufferUnmap(g_baja);
    return true;
}
// Baja por trozos: así la memoria del controlador no crece con la imagen.
static bool g_leer_desde(Caja *c, uint64_t desde, void *out, uint64_t bytes) {
    if (!bytes) return leer_trozo(c, desde, out, bytes);
    for (uint64_t va = 0, n; va < bytes; va += n) {
        n = bytes - va < TROZO_BAJADA ? bytes - va : TROZO_BAJADA;
        if (!leer_trozo(c, desde + va, out ? (uint8_t *)out + va : NULL, n)) return false;
    }
    return true;
}
static bool g_leer(Caja *c, void *out, uint64_t bytes) { return g_leer_desde(c, 0, out, bytes); }
static void g_soltar_paso(Paso *p) { if (p->paso) wgpuComputePipelineRelease(p->paso); if (p->codigo) wgpuShaderModuleRelease(p->codigo); memset(p, 0, sizeof *p); }
static bool g_azul(const void *datos, uint64_t bytes) {
    g_soltar(&g_azul_caja);
    return g_caja(&g_azul_caja, bytes) && g_poner(&g_azul_caja, 0, datos, bytes);
}
static bool g_paso(Paso *p, const char *nombre, Codigo c) {
    fallo = false;
    p->codigo = programa(G, c.textos, c.n);
    if (p->codigo && !fallo) p->paso = paso_de(G, p->codigo, nombre);
    wgpuDevicePoll(G->disp, true, NULL);
    return p->paso && !fallo;
}
static void g_tiempos(void) {
    size_t bytes = reloj.n * PASO_MARCA;
    uint64_t *p = malloc(bytes);
    if (!p) { reloj.parcial = true; return; }
    if (g_leer(&marcas, p, bytes)) sumar_marcas(p, p_wgpuQueueGetTimestampPeriod(G->cola) / 1000.0);
    else reloj.parcial = true;
    free(p);
}
// Una imagen cuadrada para los pasos con `mapa`.
static __attribute__((unused)) bool g_mapa(const uint32_t *pix, uint32_t lado) {
    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    td.size = (WGPUExtent3D){lado, lado, 1}; td.format = WGPUTextureFormat_RGBA8Unorm;
    if (!(g_tex = wgpuDeviceCreateTexture(G->disp, &td))) return false;
    WGPUTexelCopyTextureInfo a = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT; a.texture = g_tex;
    WGPUTexelCopyBufferLayout como = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT; como.bytesPerRow = lado * 4; como.rowsPerImage = lado;
    WGPUExtent3D mide = {lado, lado, 1};
    wgpuQueueWriteTexture(G->cola, &a, pix, (size_t)lado * lado * 4, &como, &mide);
    g_vista = wgpuTextureCreateView(g_tex, NULL);
    WGPUSamplerDescriptor sd = WGPU_SAMPLER_DESCRIPTOR_INIT;
    sd.addressModeU = WGPUAddressMode_Repeat; sd.addressModeV = WGPUAddressMode_Repeat; sd.magFilter = WGPUFilterMode_Linear; sd.minFilter = WGPUFilterMode_Linear;
    g_lee = wgpuDeviceCreateSampler(G->disp, &sd);
    manda(G);
    return g_vista && g_lee && !fallo;
}
// `cajas[i]` va en el lugar `i`; las que el paso no usa van en NULL. `n` son los elementos, para Direct3D: aquí el programa ya lo sabe.
static bool g_correr(Paso *p, Caja *const cajas[8], const void *ajustes, uint32_t n, uint32_t x, uint32_t y) {
    (void)n;
    fallo = false;
    WGPUBindGroupEntry e[12]; uint32_t k = 0;
    for (int i = 0; i < 12; i++) e[i] = (WGPUBindGroupEntry)WGPU_BIND_GROUP_ENTRY_INIT;
    for (uint32_t i = 0; i < 8; i++) if (cajas[i]) { e[k].binding = i; e[k].buffer = (WGPUBuffer)cajas[i]->r; e[k].size = WGPU_WHOLE_SIZE; k++; }
    if (p->mapa) { e[k].binding = 3; e[k++].textureView = g_vista; e[k].binding = 4; e[k++].sampler = g_lee; }
    if (ajustes) { wgpuQueueWriteBuffer(G->cola, g_ajustes, 0, ajustes, 192); e[k].binding = 8; e[k].buffer = g_ajustes; e[k].size = WGPU_WHOLE_SIZE; k++; }
    if (p->azul && g_azul_caja.r) { e[k].binding = 9; e[k].buffer = (WGPUBuffer)g_azul_caja.r; e[k].size = WGPU_WHOLE_SIZE; k++; }
    WGPUBindGroupLayout forma = wgpuComputePipelineGetBindGroupLayout(p->paso, 0);
    WGPUBindGroupDescriptor gd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    gd.layout = forma; gd.entryCount = k; gd.entries = e;
    WGPUBindGroup grupo = wgpuDeviceCreateBindGroup(G->disp, &gd);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(G->disp, NULL);
    bool medir = reloj.pedir && envios.medir && reloj.n < MAX_MARCAS;
    WGPUPassTimestampWrites tiempos = WGPU_PASS_TIMESTAMP_WRITES_INIT;
    tiempos.querySet = consultas;
    tiempos.beginningOfPassWriteIndex = 0;
    tiempos.endOfPassWriteIndex = 1;
    WGPUComputePassDescriptor desc = WGPU_COMPUTE_PASS_DESCRIPTOR_INIT;
    desc.timestampWrites = &tiempos;
    WGPUComputePassEncoder c = wgpuCommandEncoderBeginComputePass(enc, medir ? &desc : NULL);
    wgpuComputePassEncoderSetPipeline(c, p->paso);
    wgpuComputePassEncoderSetBindGroup(c, 0, grupo, 0, NULL);
    wgpuComputePassEncoderDispatchWorkgroups(c, x, y, 1);
    wgpuComputePassEncoderEnd(c);
    wgpuComputePassEncoderRelease(c);
    if (medir) p_wgpuCommandEncoderResolveQuerySet(enc, consultas, 0, 2, (WGPUBuffer)marcas.r, reloj.n++ * PASO_MARCA);
    bool bien = g_envia(enc);
    wgpuBindGroupRelease(grupo); wgpuBindGroupLayoutRelease(forma);
    return bien;
}
static __attribute__((unused)) const char *g_nombre(void) { return G->nombre; }
