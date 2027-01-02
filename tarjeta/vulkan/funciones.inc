typedef struct {
    PFN_vkDestroyDevice DestroyDevice;
    PFN_vkGetDeviceQueue GetDeviceQueue;
    PFN_vkCreateBuffer CreateBuffer;
    PFN_vkDestroyBuffer DestroyBuffer;
    PFN_vkGetBufferMemoryRequirements GetBufferMemoryRequirements;
    PFN_vkAllocateMemory AllocateMemory;
    PFN_vkFreeMemory FreeMemory;
    PFN_vkBindBufferMemory BindBufferMemory;
    PFN_vkMapMemory MapMemory;
    PFN_vkUnmapMemory UnmapMemory;
    PFN_vkGetBufferDeviceAddress GetBufferDeviceAddress;
    PFN_vkCreateShaderModule CreateShaderModule;
    PFN_vkDestroyShaderModule DestroyShaderModule;
    PFN_vkCreateDescriptorSetLayout CreateDescriptorSetLayout;
    PFN_vkDestroyDescriptorSetLayout DestroyDescriptorSetLayout;
    PFN_vkCreatePipelineLayout CreatePipelineLayout;
    PFN_vkDestroyPipelineLayout DestroyPipelineLayout;
    PFN_vkCreatePipelineCache CreatePipelineCache;
    PFN_vkGetPipelineCacheData GetPipelineCacheData;
    PFN_vkDestroyPipelineCache DestroyPipelineCache;
    PFN_vkCreateComputePipelines CreateComputePipelines;
    PFN_vkDestroyPipeline DestroyPipeline;
    PFN_vkCreateDescriptorPool CreateDescriptorPool;
    PFN_vkDestroyDescriptorPool DestroyDescriptorPool;
    PFN_vkAllocateDescriptorSets AllocateDescriptorSets;
    PFN_vkUpdateDescriptorSets UpdateDescriptorSets;
    PFN_vkCreateCommandPool CreateCommandPool;
    PFN_vkDestroyCommandPool DestroyCommandPool;
    PFN_vkAllocateCommandBuffers AllocateCommandBuffers;
    PFN_vkBeginCommandBuffer BeginCommandBuffer;
    PFN_vkEndCommandBuffer EndCommandBuffer;
    PFN_vkCmdPipelineBarrier CmdPipelineBarrier;
    PFN_vkCmdBindPipeline CmdBindPipeline;
    PFN_vkCmdBindDescriptorSets CmdBindDescriptorSets;
    PFN_vkCmdCopyBuffer CmdCopyBuffer;
    PFN_vkCmdFillBuffer CmdFillBuffer;
    PFN_vkInvalidateMappedMemoryRanges InvalidateMappedMemoryRanges;
    PFN_vkCmdDispatch CmdDispatch;
    PFN_vkQueueSubmit QueueSubmit;
    PFN_vkCreateFence CreateFence;
    PFN_vkDestroyFence DestroyFence;
    PFN_vkWaitForFences WaitForFences;
    PFN_vkGetAccelerationStructureBuildSizesKHR GetAccelerationStructureBuildSizesKHR;
    PFN_vkCreateAccelerationStructureKHR CreateAccelerationStructureKHR;
    PFN_vkDestroyAccelerationStructureKHR DestroyAccelerationStructureKHR;
    PFN_vkGetAccelerationStructureDeviceAddressKHR GetAccelerationStructureDeviceAddressKHR;
    PFN_vkCmdBuildAccelerationStructuresKHR CmdBuildAccelerationStructuresKHR;
    PFN_vkResetFences ResetFences;
    PFN_vkResetCommandBuffer ResetCommandBuffer;
    PFN_vkDeviceWaitIdle DeviceWaitIdle;
} VkDisp;

static bool cargar_disp(PFN_vkGetDeviceProcAddr get_proc, VkDevice dev, VkDisp *fn) {
#define CARGA(n) do { \
    fn->n = (PFN_vk##n)get_proc(dev, "vk" #n); \
    if (!fn->n) { fprintf(stderr, "Falta el símbolo de dispositivo vk%s\n", #n); return false; } \
} while (0)
    CARGA(DestroyDevice);
    CARGA(GetDeviceQueue);
    CARGA(CreateBuffer);
    CARGA(DestroyBuffer);
    CARGA(GetBufferMemoryRequirements);
    CARGA(AllocateMemory);
    CARGA(FreeMemory);
    CARGA(BindBufferMemory);
    CARGA(MapMemory);
    CARGA(UnmapMemory);
    CARGA(GetBufferDeviceAddress);
    CARGA(CreateShaderModule);
    CARGA(DestroyShaderModule);
    CARGA(CreateDescriptorSetLayout);
    CARGA(DestroyDescriptorSetLayout);
    CARGA(CreatePipelineLayout);
    CARGA(DestroyPipelineLayout);
    CARGA(CreatePipelineCache);
    CARGA(GetPipelineCacheData);
    CARGA(DestroyPipelineCache);
    CARGA(CreateComputePipelines);
    CARGA(DestroyPipeline);
    CARGA(CreateDescriptorPool);
    CARGA(DestroyDescriptorPool);
    CARGA(AllocateDescriptorSets);
    CARGA(UpdateDescriptorSets);
    CARGA(CreateCommandPool);
    CARGA(DestroyCommandPool);
    CARGA(AllocateCommandBuffers);
    CARGA(BeginCommandBuffer);
    CARGA(EndCommandBuffer);
    CARGA(CmdPipelineBarrier);
    CARGA(CmdBindPipeline);
    CARGA(CmdBindDescriptorSets);
    CARGA(CmdCopyBuffer);
    CARGA(CmdFillBuffer);
    CARGA(InvalidateMappedMemoryRanges);
    CARGA(CmdDispatch);
    CARGA(QueueSubmit);
    CARGA(CreateFence);
    CARGA(DestroyFence);
    CARGA(WaitForFences);
    CARGA(GetAccelerationStructureBuildSizesKHR);
    CARGA(CreateAccelerationStructureKHR);
    CARGA(DestroyAccelerationStructureKHR);
    CARGA(GetAccelerationStructureDeviceAddressKHR);
    CARGA(CmdBuildAccelerationStructuresKHR);
    CARGA(ResetFences);
    CARGA(ResetCommandBuffer);
    CARGA(DeviceWaitIdle);
#undef CARGA
    return true;
}

static bool tiene_extension(const VkExtensionProperties *exts, uint32_t n, const char *nombre) {
    for (uint32_t i = 0; i < n; i++) {
        if (strcmp(exts[i].extensionName, nombre) == 0) return true;
    }
    return false;
}

static int prioridad_tarjeta(VkPhysicalDeviceType t) {
    switch (t) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
        case VK_PHYSICAL_DEVICE_TYPE_CPU: return 1;
        default: return 0;
    }
}
