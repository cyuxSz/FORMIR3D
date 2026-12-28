// Prueba de los materiales en la tarjeta: abre igual que `tarjeta/gpu/tarjeta.c` y corre un programa aparte.
#include "tarjeta.c"
#include "materia.inc"

static const char *const PRUEBA = TEXTO(
struct Punto { q: vec3f, cual: u32, mira: vec3f, sube: f32, color: vec3f, canto: f32, metal: f32, aspereza: f32, n0: u32, n1: u32 }
struct Sale { color: vec3f, metal: f32, aspereza: f32, alto: f32, solo: f32, n: f32 }
@group(0) @binding(0) var<storage, read> hechas: array<Hecha>;
@group(0) @binding(1) var<storage, read> puntos: array<Punto>;
@group(0) @binding(2) var<storage, read_write> salen: array<Sale>;
@group(0) @binding(3) var mapa: texture_2d<f32>;
@group(0) @binding(4) var lee: sampler;
@group(0) @binding(5) var<storage, read> entran: array<vec4u>;
@group(0) @binding(6) var<storage, read_write> numeros_salen: array<vec4u>;
const VECES: u32 = 16u;
fn mueve(i: u32) -> vec3f { return vec3f(0.37, 0.21, 0.13) * f32(i); }
fn base(p: Punto) -> Toca { return Toca(p.color, p.metal, p.aspereza, 0.0); }
@compute @workgroup_size(64) fn comparar(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; let m = hechas[p.cual];
  let t = en(m, base(p), p.q, p.mira, p.sube, p.canto, false);
  salen[id.x] = Sale(t.color, t.metal, t.aspereza, t.alto, en(m, base(p), p.q, p.mira, p.sube, p.canto, true).alto, 0.0);
}
@compute @workgroup_size(64) fn completo(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; let m = hechas[p.cual]; var suma = vec3f(0.0); var alto = 0.0;
  for (var i = 0u; i < VECES; i++) {
    let q = p.q + mueve(i); let t = en(m, base(p), q, p.mira, p.sube, p.canto, false);
    suma += t.color * t.aspereza;
    alto += en(m, base(p), q + m.u * 0.05, p.mira, p.sube, p.canto, true).alto - en(m, base(p), q + m.v * 0.05, p.mira, p.sube, p.canto, true).alto + t.alto;
  }
  salen[id.x] = Sale(suma, alto, 0.0, 0.0, 0.0, 0.0);
}
@compute @workgroup_size(64) fn sencillo(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; let m = hechas[p.cual]; var suma = vec3f(0.0);
  for (var i = 0u; i < VECES; i++) { let t = en(m, base(p), p.q + mueve(i), p.mira, p.sube, p.canto, false); suma += t.color * t.aspereza; }
  salen[id.x] = Sale(suma, 0.0, 0.0, 0.0, 0.0, 0.0);
}
@compute @workgroup_size(64) fn de_mapa(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; var suma = vec4f(0.0);
  for (var i = 0u; i < VECES; i++) {
    let q = (p.q + mueve(i)) * 0.0025 + 0.5;
    suma += textureSampleLevel(mapa, lee, q.xy, 0.0) * textureSampleLevel(mapa, lee, q.xy + 0.25, 0.0);
  }
  salen[id.x] = Sale(suma.xyz, suma.w, 0.0, 0.0, 0.0, 0.0);
}
@compute @workgroup_size(64) fn numeros(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&entran)) { return; }
  let e = entran[id.x];
  numeros_salen[id.x] = vec4u(revolver(e.xy), par_entero(e.xy, e.z, e.w));
}
);

#define LADO 4096u
static WGPUShaderModule modulo_m;
static WGPUComputePipeline pasos_m[5];
static WGPUTexture tex_m;
static WGPUTextureView vista_m;
static WGPUSampler lee_m;

uint32_t ft_materia_abrir(uint64_t h) {
    Tarjeta *t = (Tarjeta *)(uintptr_t)h;
    fallo = false;
    uint64_t t0 = ahora();
    size_t a = strlen(MATERIA), b = strlen(PRUEBA);
    char *todo = malloc(a + b + 2);
    if (!todo) return 0;
    memcpy(todo, MATERIA, a); todo[a] = '\n'; memcpy(todo + a + 1, PRUEBA, b + 1);
    WGPUShaderSourceWGSL w = WGPU_SHADER_SOURCE_WGSL_INIT;
    w.code = (WGPUStringView){todo, a + b + 1};
    WGPUShaderModuleDescriptor md = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    md.nextInChain = &w.chain;
    modulo_m = wgpuDeviceCreateShaderModule(t->disp, &md);
    const char *cual[5] = {"comparar", "completo", "sencillo", "de_mapa", "numeros"};
    for (int i = 0; i < 5 && modulo_m && !fallo; i++) {
        WGPUComputePipelineDescriptor pd = WGPU_COMPUTE_PIPELINE_DESCRIPTOR_INIT;
        pd.compute.module = modulo_m; pd.compute.entryPoint = (WGPUStringView){cual[i], strlen(cual[i])};
        pasos_m[i] = wgpuDeviceCreateComputePipeline(t->disp, &pd);
    }
    free(todo);
    if (fallo) return 0;
    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    td.size = (WGPUExtent3D){LADO, LADO, 1}; td.format = WGPUTextureFormat_RGBA8Unorm;
    tex_m = wgpuDeviceCreateTexture(t->disp, &td);
    // Con números al azar: una imagen vacía se comprime y saldría más rápida de lo que es.
    uint32_t *pix = malloc((size_t)LADO * LADO * 4), x = 2463534242u;
    if (!pix || !tex_m) { free(pix); return 0; }
    for (size_t i = 0; i < (size_t)LADO * LADO; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; pix[i] = x; }
    WGPUTexelCopyTextureInfo a_donde = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT; a_donde.texture = tex_m;
    WGPUTexelCopyBufferLayout como = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT; como.bytesPerRow = LADO * 4; como.rowsPerImage = LADO;
    WGPUExtent3D mide = {LADO, LADO, 1};
    wgpuQueueWriteTexture(t->cola, &a_donde, pix, (size_t)LADO * LADO * 4, &como, &mide);
    free(pix);
    vista_m = wgpuTextureCreateView(tex_m, NULL);
    WGPUSamplerDescriptor sd = WGPU_SAMPLER_DESCRIPTOR_INIT;
    sd.addressModeU = WGPUAddressMode_Repeat; sd.addressModeV = WGPUAddressMode_Repeat; sd.magFilter = WGPUFilterMode_Linear; sd.minFilter = WGPUFilterMode_Linear;
    lee_m = wgpuDeviceCreateSampler(t->disp, &sd);
    manda(t);
    t->tubo_us = ahora() - t0;
    return !fallo;
}

// Modo 0 compara, 1 a 3 miden, 4 números. `out` recibe el resultado del último paso.
uint32_t ft_materia(uint64_t h, const void *hechas, size_t nh, const void *puntos, size_t np, void *out, size_t no, uint32_t modo) {
    Tarjeta *t = (Tarjeta *)(uintptr_t)h;
    fallo = false;
    uint64_t entra = modo == 4 ? 16 : 64, sale = modo == 4 ? 16 : 32;
    if (modo > 4 || np == 0 || no < np || np > 64u * 65535u) { snprintf(motivo, sizeof motivo, "tamaño fuera de rango"); return 0; }
    WGPUBuffer bh = caja(t, nh * 80, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
    WGPUBuffer bp = caja(t, np * entra, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
    WGPUBuffer bs = caja(t, np * sale, WGPUBufferUsage_Storage | WGPUBufferUsage_CopySrc);
    WGPUBuffer bl = caja(t, np * sale, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst);
    wgpuQueueWriteBuffer(t->cola, bh, 0, hechas, nh * 80);
    wgpuQueueWriteBuffer(t->cola, bp, 0, puntos, np * entra);
    WGPUBindGroupEntry e[4]; uint32_t n = 0;
    for (int i = 0; i < 4; i++) e[i] = (WGPUBindGroupEntry)WGPU_BIND_GROUP_ENTRY_INIT;
    #define PON(b, x) do { e[n].binding = b; e[n].buffer = x; e[n].size = WGPU_WHOLE_SIZE; n++; } while (0)
    if (modo == 4) { PON(5, bp); PON(6, bs); }
    else {
        if (modo != 3) PON(0, bh);
        PON(1, bp); PON(2, bs);
        if (modo == 3) { e[n].binding = 3; e[n].textureView = vista_m; n++; e[n].binding = 4; e[n].sampler = lee_m; n++; }
    }
    WGPUBindGroupLayout forma = wgpuComputePipelineGetBindGroupLayout(pasos_m[modo], 0);
    WGPUBindGroupDescriptor gd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    gd.layout = forma; gd.entryCount = n; gd.entries = e;
    WGPUBindGroup grupo = wgpuDeviceCreateBindGroup(t->disp, &gd);
    manda(t);
    uint64_t t0 = ahora();
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(t->disp, NULL);
    WGPUComputePassEncoder p = wgpuCommandEncoderBeginComputePass(enc, NULL);
    wgpuComputePassEncoderSetPipeline(p, pasos_m[modo]);
    wgpuComputePassEncoderSetBindGroup(p, 0, grupo, 0, NULL);
    wgpuComputePassEncoderDispatchWorkgroups(p, (uint32_t)((np + 63) / 64), 1, 1);
    wgpuComputePassEncoderEnd(p);
    WGPUCommandBuffer orden = wgpuCommandEncoderFinish(enc, NULL);
    if (!fallo) wgpuQueueSubmit(t->cola, 1, &orden);
    wgpuDevicePoll(t->disp, true, NULL);
    t->correr_us = ahora() - t0;
    WGPUCommandEncoder en2 = wgpuDeviceCreateCommandEncoder(t->disp, NULL);
    wgpuCommandEncoderCopyBufferToBuffer(en2, bs, 0, bl, 0, np * sale);
    WGPUCommandBuffer or2 = wgpuCommandEncoderFinish(en2, NULL);
    if (!fallo) {
        int listo = 0;
        wgpuQueueSubmit(t->cola, 1, &or2);
        WGPUBufferMapCallbackInfo cm = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        cm.mode = WGPUCallbackMode_AllowSpontaneous; cm.callback = al_leer; cm.userdata1 = &listo;
        wgpuBufferMapAsync(bl, WGPUMapMode_Read, 0, np * sale, cm);
        for (int i = 0; i < 1000 && !listo; i++) wgpuDevicePoll(t->disp, true, NULL);
        const void *x = listo == 1 ? wgpuBufferGetConstMappedRange(bl, 0, np * sale) : NULL;
        if (x) { memcpy(out, x, np * sale); wgpuBufferUnmap(bl); } else fallo = true;
    }
    wgpuComputePassEncoderRelease(p); wgpuCommandBufferRelease(or2); wgpuCommandEncoderRelease(en2); wgpuCommandBufferRelease(orden); wgpuCommandEncoderRelease(enc);
    wgpuBindGroupRelease(grupo); wgpuBindGroupLayoutRelease(forma);
    wgpuBufferRelease(bh); wgpuBufferRelease(bp); wgpuBufferRelease(bs); wgpuBufferRelease(bl);
    return !fallo;
}
