// Abre la tarjeta gráfica sin ventana y le da trabajo: con wgpu-native v29 en Linux y con Direct3D 12 en Windows.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "abrir.h"
#if HAY_TARJETA

#define TEXTO(...) #__VA_ARGS__
#include "rayos.inc"
#include "modo.inc"
#include "materia.inc"
#include "brillos.inc"
#include "procesos.inc"
#include "cielo.inc"
#include "planeta.inc"
#include "capas.inc"
#include "camino.inc"

typedef struct {
    WGPUInstance instancia; WGPUAdapter adaptador; WGPUDevice disp; WGPUQueue cola;
    WGPUShaderModule codigo; WGPUComputePipeline paso[2];
    WGPUBuffer ramas, triangulos;
    uint64_t bytes, tubo_us, subir_us, rayos_us, correr_us, bajar_us;
    char nombre[200];
} Tarjeta;

static char motivo[600];
static bool fallo;

static uint64_t ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
static void nota(const char *que, WGPUStringView m) {
    snprintf(motivo, sizeof motivo, "%s: %.*s", que, m.data ? (int)(m.length == WGPU_STRLEN ? strlen(m.data) : m.length) : 0, m.data ? m.data : "");
    fallo = true;
}
static void al_adaptador(WGPURequestAdapterStatus s, WGPUAdapter a, WGPUStringView m, void *u, void *v) { (void)v; if (s == WGPURequestAdapterStatus_Success) *(WGPUAdapter *)u = a; else nota("adaptador", m); }
static void al_dispositivo(WGPURequestDeviceStatus s, WGPUDevice d, WGPUStringView m, void *u, void *v) { (void)v; if (s == WGPURequestDeviceStatus_Success) *(WGPUDevice *)u = d; else nota("dispositivo", m); }
static void al_error(WGPUDevice const *d, WGPUErrorType t, WGPUStringView m, void *u, void *v) { (void)d; (void)t; (void)u; (void)v; if (!fallo) nota("error", m); }
static void al_leer(WGPUMapAsyncStatus s, WGPUStringView m, void *u, void *v) { (void)v; *(int *)u = s == WGPUMapAsyncStatus_Success ? 1 : 2; if (s != WGPUMapAsyncStatus_Success) nota("leer", m); }

uint64_t ft_motivo(uint8_t *out, size_t cabe) { size_t n = strlen(motivo); if (n > cabe) n = cabe; memcpy(out, motivo, n); return n; }
uint64_t ft_nombre(uint64_t h, uint8_t *out, size_t cabe) { Tarjeta *t = (Tarjeta *)(uintptr_t)h; size_t n = strlen(t->nombre); if (n > cabe) n = cabe; memcpy(out, t->nombre, n); return n; }

void ft_cerrar(uint64_t h) {
    Tarjeta *t = (Tarjeta *)(uintptr_t)h;
    if (!t) return;
    if (t->ramas) wgpuBufferRelease(t->ramas);
    if (t->triangulos) wgpuBufferRelease(t->triangulos);
    for (int i = 0; i < 2; i++) if (t->paso[i]) wgpuComputePipelineRelease(t->paso[i]);
    if (t->codigo) wgpuShaderModuleRelease(t->codigo);
    if (t->cola) wgpuQueueRelease(t->cola);
    if (t->disp) wgpuDeviceRelease(t->disp);
    if (t->adaptador) wgpuAdapterRelease(t->adaptador);
    if (t->instancia) wgpuInstanceRelease(t->instancia);
    free(t);
}

// Solo el dispositivo; cada quien prepara su programa.
static Tarjeta *abrir(void) {
    fallo = false;
    if (!cargar()) { snprintf(motivo, sizeof motivo, "falta libwgpu_native.so"); return NULL; }
    Tarjeta *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->instancia = wgpuCreateInstance(NULL);
    if (!t->instancia) { snprintf(motivo, sizeof motivo, "no abre la biblioteca"); ft_cerrar((uint64_t)(uintptr_t)t); return NULL; }
    WGPURequestAdapterOptions pide = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    pide.powerPreference = WGPUPowerPreference_HighPerformance;
    pide.backendType = WGPUBackendType_Vulkan;
    WGPURequestAdapterCallbackInfo ca = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    ca.mode = WGPUCallbackMode_AllowSpontaneous; ca.callback = al_adaptador; ca.userdata1 = &t->adaptador;
    wgpuInstanceRequestAdapter(t->instancia, &pide, ca);
    for (int i = 0; i < 1000 && !t->adaptador && !fallo; i++) { wgpuInstanceProcessEvents(t->instancia); nanosleep(&(struct timespec){0, 1000000}, NULL); }
    if (!t->adaptador) { ft_cerrar((uint64_t)(uintptr_t)t); return NULL; }
    WGPUAdapterInfo dice = WGPU_ADAPTER_INFO_INIT;
    if (wgpuAdapterGetInfo(t->adaptador, &dice) == WGPUStatus_Success) {
        snprintf(t->nombre, sizeof t->nombre, "%.*s | %.*s | tipo %d", (int)dice.device.length, dice.device.data, (int)dice.description.length, dice.description.data, (int)dice.adapterType);
        wgpuAdapterInfoFreeMembers(dice);
    }
    WGPULimits lim = WGPU_LIMITS_INIT;
    wgpuAdapterGetLimits(t->adaptador, &lim);
    WGPULimits quiere = WGPU_LIMITS_INIT;
    quiere.maxStorageBufferBindingSize = lim.maxStorageBufferBindingSize; quiere.maxBufferSize = lim.maxBufferSize;
    WGPUDeviceDescriptor dd = WGPU_DEVICE_DESCRIPTOR_INIT;
    dd.requiredLimits = &quiere; dd.uncapturedErrorCallbackInfo.callback = al_error;
    WGPURequestDeviceCallbackInfo cd = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    cd.mode = WGPUCallbackMode_AllowSpontaneous; cd.callback = al_dispositivo; cd.userdata1 = &t->disp;
    wgpuAdapterRequestDevice(t->adaptador, &dd, cd);
    for (int i = 0; i < 1000 && !t->disp && !fallo; i++) { wgpuInstanceProcessEvents(t->instancia); nanosleep(&(struct timespec){0, 1000000}, NULL); }
    if (!t->disp) { ft_cerrar((uint64_t)(uintptr_t)t); return NULL; }
    t->cola = wgpuDeviceGetQueue(t->disp);
    return t;
}
// Deja del texto lo que le toca al programa: ver `modo.inc`.
static size_t elegir_modo(char *s, size_t n) {
    bool completo = strstr(s, "const COMPLETO") != NULL, va = true;
    bool capas = strstr(s, "const CON_CAPAS") != NULL, incluir = true;
    size_t j = 0;
    for (size_t i = 0; i < n;) {
        if (!strncmp(s + i, "@cap ", 5)) { incluir = capas; i += 5; continue; }
        if (!strncmp(s + i, "@csin ", 6)) { incluir = !capas; i += 6; continue; }
        if (!strncmp(s + i, "@cfin", 5)) { incluir = true; i += 5; continue; }
        if (!strncmp(s + i, "@si ", 4)) { va = completo; i += 4; }
        else if (!strncmp(s + i, "@no ", 4)) { va = !completo; i += 4; }
        else if (!strncmp(s + i, "@fin", 4)) { va = true; i += 4; }
        else { if (va && incluir) s[j++] = s[i]; i++; }
    }
    s[j] = 0;
    return j;
}
// Junta los textos en un programa.
static WGPUShaderModule programa(Tarjeta *t, const char *const *textos, int n) {
    size_t largo = 0, va = 0;
    for (int i = 0; i < n; i++) largo += strlen(textos[i]) + 1;
    char *todo = malloc(largo + 1);
    if (!todo) return NULL;
    for (int i = 0; i < n; i++) { size_t m = strlen(textos[i]); memcpy(todo + va, textos[i], m); va += m; todo[va++] = '\n'; }
    todo[va] = 0;
    va = elegir_modo(todo, va);
    WGPUShaderSourceWGSL w = WGPU_SHADER_SOURCE_WGSL_INIT;
    w.code = (WGPUStringView){todo, va};
    WGPUShaderModuleDescriptor md = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    md.nextInChain = &w.chain;
    WGPUShaderModule m = wgpuDeviceCreateShaderModule(t->disp, &md);
    free(todo);
    return m;
}
static WGPUComputePipeline paso_de(Tarjeta *t, WGPUShaderModule m, const char *cual) {
    WGPUComputePipelineDescriptor pd = WGPU_COMPUTE_PIPELINE_DESCRIPTOR_INIT;
    pd.compute.module = m; pd.compute.entryPoint = (WGPUStringView){cual, strlen(cual)};
    return wgpuDeviceCreateComputePipeline(t->disp, &pd);
}

uint64_t ft_abrir(void) {
    Tarjeta *t = abrir();
    if (!t) return 0;
    uint64_t t0 = ahora();
    t->codigo = programa(t, (const char *const[]){RAYOS, PASOS}, 2);
    if (t->codigo && !fallo) t->paso[0] = paso_de(t, t->codigo, "cercano");
    if (t->codigo && !fallo) t->paso[1] = paso_de(t, t->codigo, "tapado");
    wgpuDevicePoll(t->disp, true, NULL);
    t->tubo_us = ahora() - t0;
    if (fallo || !t->paso[0] || !t->paso[1]) { ft_cerrar((uint64_t)(uintptr_t)t); return 0; }
    return (uint64_t)(uintptr_t)t;
}

static WGPUBuffer caja(Tarjeta *t, uint64_t bytes, WGPUBufferUsage uso) {
    WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
    d.size = bytes; d.usage = uso;
    return wgpuDeviceCreateBuffer(t->disp, &d);
}
static void manda(Tarjeta *t) { wgpuQueueSubmit(t->cola, 0, NULL); wgpuDevicePoll(t->disp, true, NULL); }

uint32_t ft_escena(uint64_t h, const void *ramas, size_t n, const void *tri, size_t m) {
    Tarjeta *t = (Tarjeta *)(uintptr_t)h;
    fallo = false;
    uint64_t t0 = ahora();
    if (t->ramas) wgpuBufferRelease(t->ramas);
    if (t->triangulos) wgpuBufferRelease(t->triangulos);
    t->ramas = caja(t, n * 64, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
    t->triangulos = caja(t, m * 48, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
    if (!t->ramas || !t->triangulos || fallo) return 0;
    wgpuQueueWriteBuffer(t->cola, t->ramas, 0, ramas, n * 64);
    wgpuQueueWriteBuffer(t->cola, t->triangulos, 0, tri, m * 48);
    manda(t);
    t->subir_us = ahora() - t0;
    t->bytes = n * 64 + m * 48;
    return !fallo;
}

// Traza los `n` rayos `veces` veces, para medir algo más largo que la espera, y devuelve la última.
uint32_t ft_trazar(uint64_t h, const void *rayos, size_t n, void *out, size_t cabe, uint32_t tapado, uint32_t veces) {
    Tarjeta *t = (Tarjeta *)(uintptr_t)h;
    fallo = false;
    if (n == 0 || cabe < n || n > 64u * 65535u || tapado > 1) { snprintf(motivo, sizeof motivo, "cantidad de rayos fuera de rango"); return 0; }
    uint64_t t0 = ahora();
    WGPUBuffer br = caja(t, n * 32, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst);
    WGPUBuffer bt = caja(t, n * 8, WGPUBufferUsage_Storage | WGPUBufferUsage_CopySrc);
    WGPUBuffer bl = caja(t, n * 8, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst);
    if (br) wgpuQueueWriteBuffer(t->cola, br, 0, rayos, n * 32);
    manda(t);
    uint64_t t1 = ahora();
    WGPUBindGroupEntry e[4];
    WGPUBuffer b[4] = {t->ramas, t->triangulos, br, bt};
    for (uint32_t i = 0; i < 4; i++) { e[i] = (WGPUBindGroupEntry)WGPU_BIND_GROUP_ENTRY_INIT; e[i].binding = i; e[i].buffer = b[i]; e[i].size = WGPU_WHOLE_SIZE; }
    WGPUBindGroupLayout forma = wgpuComputePipelineGetBindGroupLayout(t->paso[tapado], 0);
    WGPUBindGroupDescriptor gd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    gd.layout = forma; gd.entryCount = 4; gd.entries = e;
    WGPUBindGroup grupo = wgpuDeviceCreateBindGroup(t->disp, &gd);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(t->disp, NULL);
    for (uint32_t i = 0; i < veces; i++) {
        WGPUComputePassEncoder p = wgpuCommandEncoderBeginComputePass(enc, NULL);
        wgpuComputePassEncoderSetPipeline(p, t->paso[tapado]);
        wgpuComputePassEncoderSetBindGroup(p, 0, grupo, 0, NULL);
        wgpuComputePassEncoderDispatchWorkgroups(p, (uint32_t)((n + 63) / 64), 1, 1);
        wgpuComputePassEncoderEnd(p);
        wgpuComputePassEncoderRelease(p);
    }
    WGPUCommandBuffer orden = wgpuCommandEncoderFinish(enc, NULL);
    if (!fallo) wgpuQueueSubmit(t->cola, 1, &orden);
    wgpuDevicePoll(t->disp, true, NULL);
    uint64_t t2 = ahora();
    WGPUCommandEncoder en2 = wgpuDeviceCreateCommandEncoder(t->disp, NULL);
    wgpuCommandEncoderCopyBufferToBuffer(en2, bt, 0, bl, 0, n * 8);
    WGPUCommandBuffer or2 = wgpuCommandEncoderFinish(en2, NULL);
    int listo = 0;
    if (!fallo) {
        wgpuQueueSubmit(t->cola, 1, &or2);
        WGPUBufferMapCallbackInfo cm = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        cm.mode = WGPUCallbackMode_AllowSpontaneous; cm.callback = al_leer; cm.userdata1 = &listo;
        wgpuBufferMapAsync(bl, WGPUMapMode_Read, 0, n * 8, cm);
        for (int i = 0; i < 1000 && !listo; i++) wgpuDevicePoll(t->disp, true, NULL);
        const void *x = listo == 1 ? wgpuBufferGetConstMappedRange(bl, 0, n * 8) : NULL;
        if (x) { memcpy(out, x, n * 8); wgpuBufferUnmap(bl); } else fallo = true;
    }
    uint64_t t3 = ahora();
    t->rayos_us = t1 - t0; t->correr_us = t2 - t1; t->bajar_us = t3 - t2;
    wgpuCommandBufferRelease(or2); wgpuCommandEncoderRelease(en2); wgpuCommandBufferRelease(orden); wgpuCommandEncoderRelease(enc);
    wgpuBindGroupRelease(grupo); wgpuBindGroupLayoutRelease(forma);
    wgpuBufferRelease(br); wgpuBufferRelease(bt); wgpuBufferRelease(bl);
    return !fallo;
}

// 0 bytes de la escena, 1 preparar el programa, 2 subir la escena, 3 subir rayos, 4 correr, 5 bajar. Lo demás en microsegundos.
uint64_t ft_medida(uint64_t h, uint32_t cual) {
    Tarjeta *t = (Tarjeta *)(uintptr_t)h;
    uint64_t v[6] = {t->bytes, t->tubo_us, t->subir_us, t->rayos_us, t->correr_us, t->bajar_us};
    return cual < 6 ? v[cual] : 0;
}

#include "wgpu.inc"
#include "luz.inc"
#elif defined(_WIN32)
#include "d3d12.inc"
#include "dxr.inc"
#include "luz.inc"
#else
#include "sin.inc"
#endif
