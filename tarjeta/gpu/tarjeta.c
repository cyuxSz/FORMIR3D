// Abre la tarjeta gráfica sin ventana y le da trabajo: con wgpu-native v29 en Linux y con Direct3D 12 en Windows.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "abrir.h"
#include "calor.inc"
#if HAY_TARJETA || defined(_WIN32)
#if __has_include(<vulkan/vulkan.h>)
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#if defined(VK_VERSION_1_3) && defined(VK_KHR_ray_query) && defined(VK_EXT_memory_budget)
#define HAY_VULKAN 1
#endif
#endif
#endif
#ifndef _WIN32
void ft_luz_salida(const uint8_t *ruta, size_t n) { (void)ruta; (void)n; }
#endif
#if HAY_TARJETA || defined(_WIN32)
// De la valla observada en CPU al siguiente submit dentro de la misma tanda.
static struct {
    bool medir;
    uint64_t fin, hueco, pausas, pausa, entre, puntos, llamadas;
} envios;
// Dos marcas por envío. Un bloque por tanda, con la alineación de WebGPU.
#define MAX_MARCAS 4096u
#define PASO_MARCA 256u
static struct {
    bool pedir, parcial; // Parcial: algún envío quedó sin medir y el total no vale.
    unsigned n;
    double activo, huecos;
    uint64_t medidos;
} reloj;
static void sumar_marcas(const uint64_t *p, double us) {
    uint64_t fin = 0;
    for (unsigned i = 0; i < reloj.n; i++, p += PASO_MARCA / 8) {
        if (p[1] < p[0] || p[0] < fin) { reloj.parcial = true; break; }
        if (i) reloj.huecos += (p[0] - fin) * us;
        reloj.activo += (p[1] - p[0]) * us;
        reloj.medidos++;
        fin = p[1];
    }
}
// Lo más que se baja de una vez. Es múltiplo de 16, como pide la cola de copia.
#define TROZO_BAJADA (UINT64_C(8) << 20)
static uint64_t ahora(void);
#include "etapas.inc"
static void al_enviar(void) {
    registrar_envio();
    if (!envios.medir) return;
    if (envios.fin) {
        envios.hueco += ahora() - envios.fin;
        envios.pausas += envios.pausa;
        envios.entre++;
    }
    envios.fin = 0;
}
#endif
#if HAY_TARJETA

#define TEXTO(...) #__VA_ARGS__
#include "rayos.inc"
#include "vuelta.inc"
#include "modo.inc"
#include "materia.inc"
#include "materia_rapida.inc"
#include "brillos.inc"
#include "procesos.inc"
#include "cine.inc"
#include "planeta.inc"
#include "cielo.inc"
#include "humo.inc"
static const char *const caminos[] = {
#include "escenas.inc"
#define BREVE
#include "escenas.inc"
#undef BREVE
#define CONTAR
#define ESCENA 0
#include "camino.inc"
,
#define BREVE
#include "camino.inc"
#undef BREVE
#undef CONTAR
,
// El completo con los interruptores de los materiales.
#define RAPIDA
#include "camino.inc"
#undef RAPIDA
,
// El amplio con humo.
#define HUMO
#include "camino.inc"
#undef HUMO
,
// El amplio con imágenes y capas de material.
#define RAPIDA
#define IMAGEN
#include "camino.inc"
#undef IMAGEN
#undef RAPIDA
#undef ESCENA
};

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

#include "espera.inc"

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
    esperar_apertura(t, false);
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
    // El programa de luz lee nueve listas y lo de fábrica son ocho.
    quiere.maxStorageBuffersPerShaderStage = lim.maxStorageBuffersPerShaderStage;
    WGPUDeviceDescriptor dd = WGPU_DEVICE_DESCRIPTOR_INIT;
    WGPUFeatureName marcas = WGPUFeatureName_TimestampQuery;
    if (reloj.pedir && p_wgpuAdapterHasFeature && p_wgpuDeviceCreateQuerySet && p_wgpuQuerySetRelease &&
        p_wgpuCommandEncoderResolveQuerySet && p_wgpuQueueGetTimestampPeriod && p_wgpuAdapterHasFeature(t->adaptador, marcas)) {
        dd.requiredFeatureCount = 1;
        dd.requiredFeatures = &marcas;
    } else reloj.pedir = false;
    dd.requiredLimits = &quiere; dd.uncapturedErrorCallbackInfo.callback = al_error;
    WGPURequestDeviceCallbackInfo cd = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    cd.mode = WGPUCallbackMode_AllowSpontaneous; cd.callback = al_dispositivo; cd.userdata1 = &t->disp;
    wgpuAdapterRequestDevice(t->adaptador, &dd, cd);
    esperar_apertura(t, true);
    if (!t->disp) { ft_cerrar((uint64_t)(uintptr_t)t); return NULL; }
    t->cola = wgpuDeviceGetQueue(t->disp);
    return t;
}
// Deja del texto lo que le toca al programa: ver `modo.inc`.
static size_t elegir_modo(char *s, size_t n) {
    bool completo = strstr(s, "const COMPLETO") != NULL, va = true;
    bool amplio = strstr(s, "const AMPLIO") != NULL, usar = true;
    bool dibujo = strstr(s, "const DIBUJO") != NULL;
    size_t j = 0;
    for (size_t i = 0; i < n;) {
        if (!strncmp(s + i, "@si ", 4)) { va = completo; i += 4; }
        else if (!strncmp(s + i, "@no ", 4)) { va = !completo; i += 4; }
        else if (!strncmp(s + i, "@dib ", 5)) { va = completo || dibujo; i += 5; }
        else if (!strncmp(s + i, "@medio ", 7)) { va = dibujo; i += 7; }
        else if (!strncmp(s + i, "@base ", 6)) { va = !completo && !dibujo; i += 6; }
        else if (!strncmp(s + i, "@amplio ", 8)) { usar = amplio; i += 8; }
        // @normal@group conserva exactamente la separación de los enlaces originales.
        else if (!strncmp(s + i, "@normal@", 8)) { usar = !amplio; i += 7; }
        else if (!strncmp(s + i, "@normal ", 8)) { usar = !amplio; i += 8; }
        else if (!strncmp(s + i, "@finA", 5)) { usar = true; i += 5; }
        else if (!strncmp(s + i, "@fin", 4)) { va = true; i += 4; }
        else { if (va && usar) s[j++] = s[i]; i++; }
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
    uint64_t inicio = instante();
    WGPUBuffer b = wgpuDeviceCreateBuffer(t->disp, &d);
    if (etapas.activa) etapas.reservas += ahora() - inicio;
    return b;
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

#include "video.inc"
#include "azul.inc"
#include "revelar_gpu.inc"
#include "wgpu.inc"
#include "solape.inc"
#include "sensor.inc"
static void soltar_video(void);
static bool ceder_vecino(void);
static void soltar_revelar(void);
static void soltar_curvas(void);
static void nuevo_revelado(uint32_t w, uint32_t h, bool video);
static uint64_t bytes_revelado(void);
#include "luz.inc"
#elif defined(_WIN32)
#include "azul.inc"
#ifndef TEXTO
#define TEXTO(...) #__VA_ARGS__
#endif
#include "vuelta.inc"
#include "d3d12.inc"
static bool cabe_video(uint64_t crecimiento, uint64_t extra);
#include "dxr.inc"
#include "solape.inc"
#include "sensor.inc"
static void soltar_video(void);
#if __has_include("ordenar.inc")
#define HAY_SER 1
#include "ser.inc"
#endif
#if __has_include("variantes.inc")
#include "variantes.inc"
#endif
static void soltar_revelar(void);
static void soltar_curvas(void);
static void nuevo_revelado(uint32_t w, uint32_t h, bool video);
static uint64_t bytes_revelado(void);
#include "luz.inc"
#else
#include "sin.inc"
void ft_etapas(uint32_t empezar) { (void)empezar; }
#include "solape.inc"
#endif
#include "limpiar.inc"
#include "revelar.inc"
#include "curvas.inc"
#include "interrupcion.inc"
#include "ajeno.inc"
