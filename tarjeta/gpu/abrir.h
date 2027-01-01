// Abre la biblioteca de la tarjeta mientras el programa corre: sin ella el programa funciona igual, en el procesador.
#if defined(__linux__) && defined(__has_include)
#if __has_include(<webgpu/webgpu.h>) && __has_include(<webgpu/wgpu.h>)
#define HAY_TARJETA 1
#endif
#endif
#ifndef HAY_TARJETA
#define HAY_TARJETA 0
#endif
#if HAY_TARJETA
#include <dlfcn.h>
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>
#define FUNCIONES(X) \
    X(wgpuAdapterGetInfo) X(wgpuAdapterGetLimits) X(wgpuAdapterInfoFreeMembers) X(wgpuAdapterRelease) \
    X(wgpuAdapterRequestDevice) X(wgpuBindGroupLayoutRelease) X(wgpuBindGroupRelease) X(wgpuBufferGetConstMappedRange) \
    X(wgpuBufferMapAsync) X(wgpuBufferRelease) X(wgpuBufferUnmap) X(wgpuCommandBufferRelease) \
    X(wgpuCommandEncoderBeginComputePass) X(wgpuCommandEncoderClearBuffer) X(wgpuCommandEncoderCopyBufferToBuffer) X(wgpuCommandEncoderFinish) \
    X(wgpuCommandEncoderRelease) X(wgpuComputePassEncoderDispatchWorkgroups) X(wgpuComputePassEncoderEnd) X(wgpuComputePassEncoderRelease) \
    X(wgpuComputePassEncoderSetBindGroup) X(wgpuComputePassEncoderSetPipeline) X(wgpuComputePipelineGetBindGroupLayout) X(wgpuComputePipelineRelease) \
    X(wgpuCreateInstance) X(wgpuDeviceCreateBindGroup) X(wgpuDeviceCreateBuffer) X(wgpuDeviceCreateCommandEncoder) \
    X(wgpuDeviceCreateComputePipeline) X(wgpuDeviceCreateSampler) X(wgpuDeviceCreateShaderModule) X(wgpuDeviceCreateTexture) \
    X(wgpuDeviceGetQueue) X(wgpuDevicePoll) X(wgpuDeviceRelease) X(wgpuInstanceProcessEvents) \
    X(wgpuInstanceRelease) X(wgpuInstanceRequestAdapter) X(wgpuQueueRelease) X(wgpuQueueSubmit) \
    X(wgpuQueueWriteBuffer) X(wgpuQueueWriteTexture) X(wgpuShaderModuleRelease) X(wgpuTextureCreateView) X(wgpuTextureViewRelease) X(wgpuTextureRelease) X(wgpuSamplerRelease)
#define OPCIONALES(X) X(wgpuAdapterHasFeature) X(wgpuDeviceCreateQuerySet) X(wgpuQuerySetRelease) X(wgpuCommandEncoderResolveQuerySet) X(wgpuQueueGetTimestampPeriod)
#define X(f) static __typeof__(&f) p_##f;
FUNCIONES(X)
OPCIONALES(X)
#undef X
static bool cargar(void) {
    static void *l;
    if (l) return true;
    l = dlopen("libwgpu_native.so", RTLD_NOW | RTLD_LOCAL);
    if (!l) return false;
#define X(f) if (!(p_##f = (__typeof__(&f))dlsym(l, #f))) { dlclose(l); l = NULL; return false; }
    FUNCIONES(X)
#undef X
#define X(f) p_##f = (__typeof__(&f))dlsym(l, #f);
    OPCIONALES(X)
#undef X
    return true;
}
#define wgpuAdapterGetInfo p_wgpuAdapterGetInfo
#define wgpuAdapterGetLimits p_wgpuAdapterGetLimits
#define wgpuAdapterInfoFreeMembers p_wgpuAdapterInfoFreeMembers
#define wgpuAdapterRelease p_wgpuAdapterRelease
#define wgpuAdapterRequestDevice p_wgpuAdapterRequestDevice
#define wgpuBindGroupLayoutRelease p_wgpuBindGroupLayoutRelease
#define wgpuBindGroupRelease p_wgpuBindGroupRelease
#define wgpuBufferGetConstMappedRange p_wgpuBufferGetConstMappedRange
#define wgpuBufferMapAsync p_wgpuBufferMapAsync
#define wgpuBufferRelease p_wgpuBufferRelease
#define wgpuBufferUnmap p_wgpuBufferUnmap
#define wgpuCommandBufferRelease p_wgpuCommandBufferRelease
#define wgpuCommandEncoderBeginComputePass p_wgpuCommandEncoderBeginComputePass
#define wgpuCommandEncoderClearBuffer p_wgpuCommandEncoderClearBuffer
#define wgpuCommandEncoderCopyBufferToBuffer p_wgpuCommandEncoderCopyBufferToBuffer
#define wgpuCommandEncoderFinish p_wgpuCommandEncoderFinish
#define wgpuCommandEncoderRelease p_wgpuCommandEncoderRelease
#define wgpuComputePassEncoderDispatchWorkgroups p_wgpuComputePassEncoderDispatchWorkgroups
#define wgpuComputePassEncoderEnd p_wgpuComputePassEncoderEnd
#define wgpuComputePassEncoderRelease p_wgpuComputePassEncoderRelease
#define wgpuComputePassEncoderSetBindGroup p_wgpuComputePassEncoderSetBindGroup
#define wgpuComputePassEncoderSetPipeline p_wgpuComputePassEncoderSetPipeline
#define wgpuComputePipelineGetBindGroupLayout p_wgpuComputePipelineGetBindGroupLayout
#define wgpuComputePipelineRelease p_wgpuComputePipelineRelease
#define wgpuCreateInstance p_wgpuCreateInstance
#define wgpuDeviceCreateBindGroup p_wgpuDeviceCreateBindGroup
#define wgpuDeviceCreateBuffer p_wgpuDeviceCreateBuffer
#define wgpuDeviceCreateCommandEncoder p_wgpuDeviceCreateCommandEncoder
#define wgpuDeviceCreateComputePipeline p_wgpuDeviceCreateComputePipeline
#define wgpuDeviceCreateSampler p_wgpuDeviceCreateSampler
#define wgpuDeviceCreateShaderModule p_wgpuDeviceCreateShaderModule
#define wgpuDeviceCreateTexture p_wgpuDeviceCreateTexture
#define wgpuDeviceGetQueue p_wgpuDeviceGetQueue
#define wgpuDevicePoll p_wgpuDevicePoll
#define wgpuDeviceRelease p_wgpuDeviceRelease
#define wgpuInstanceProcessEvents p_wgpuInstanceProcessEvents
#define wgpuInstanceRelease p_wgpuInstanceRelease
#define wgpuInstanceRequestAdapter p_wgpuInstanceRequestAdapter
#define wgpuQueueRelease p_wgpuQueueRelease
#define wgpuQueueSubmit p_wgpuQueueSubmit
#define wgpuQueueWriteBuffer p_wgpuQueueWriteBuffer
#define wgpuQueueWriteTexture p_wgpuQueueWriteTexture
#define wgpuShaderModuleRelease p_wgpuShaderModuleRelease
#define wgpuTextureCreateView p_wgpuTextureCreateView
#define wgpuTextureViewRelease p_wgpuTextureViewRelease
#define wgpuTextureRelease p_wgpuTextureRelease
#define wgpuSamplerRelease p_wgpuSamplerRelease
#endif
