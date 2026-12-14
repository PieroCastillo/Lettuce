// standard headers
#include <vector>
#include <iostream>
#include <print>

// external headers
#include <volk.h>
#include <vk_mem_alloc.h>

// project headers
#include "Lettuce/Core/DeviceImpl.hpp"

using namespace Lettuce::Core;

auto exists(const std::vector<std::string>& list, const char* key) -> bool
{
    return std::find_if(list.begin(), list.end(),
        [&](const std::string& s) {
            return s == key;   // comparación por contenido
        }) != list.end();
}

#define COLOR_RESET   "\033[0m"
#define COLOR_YELLOW  "\033[1;33m"
#define COLOR_RED     "\033[1;31m"
#define COLOR_WHITE   "\033[0;37m"

// Debug Callback :D (smile face because I don't like this syntax :p)
static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT      messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT             messageTypes,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData)
{
    // Warning
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        std::cout << COLOR_YELLOW << "[WARNING] " << COLOR_WHITE
            << pCallbackData->pMessage << COLOR_RESET << std::endl;
    }
    // Error
    else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        std::cout << COLOR_RED << "[ERROR] " << COLOR_WHITE
            << pCallbackData->pMessage << COLOR_RESET << std::endl;
    }
    // // Info or verbose messages
    // else {
    //     std::cout << COLOR_WHITE << pCallbackData->pMessage << COLOR_RESET << std::endl;
    // }

    return VK_FALSE;
}

void DeviceImpl::Create(const DeviceDesc& createInfo)
{
    setupInstance(createInfo);
    selectGPU(createInfo);
    setupFeaturesExtensions();
    setupDevice();
    setupAllocators();
}

void DeviceImpl::Release()
{
    handleResult(vkDeviceWaitIdle(m_device));
    vkDestroyCommandPool(m_device, m_copyCmdAlloc, nullptr);
    vmaDestroyAllocator(m_allocator);
    vkDestroySemaphore(m_device, graphicsSemaphore, nullptr);
    vkDestroySemaphore(m_device, computeSemaphore, nullptr);
    vkDestroySemaphore(m_device, transferSemaphore, nullptr);
    vkDestroyDevice(m_device, nullptr);
    if (m_messenger != VK_NULL_HANDLE)
        vkDestroyDebugUtilsMessengerEXT(m_instance, m_messenger, nullptr);
    vkDestroyInstance(m_instance, nullptr);
    volkFinalize();
}

void DeviceImpl::setupInstance(const DeviceDesc& createInfo)
{
    VkResult res;
    try
    {
        res = volkInitialize();
    }
    catch (...)
    {
        std::cerr << "Volk initialization failed: " << res << std::endl;
        throw LettuceException(LettuceResult::InitializationFailed);
    }

    // create info about app & engine
    VkApplicationInfo appInfo = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Lettuce Application",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "Lettuce Rendering Library",
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };

    std::vector<const char*> instanceExtensions = {
        VK_KHR_SURFACE_EXTENSION_NAME,
#if defined(WIN32_) || defined(_WIN32) || defined(WIN32)
        VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
#elifdef __linux__
        VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME,
#endif
    };

    std::array<const char*, 1> layers = {
        "VK_LAYER_KHRONOS_validation",
    };

    VkDebugUtilsMessengerCreateInfoEXT messengerCI = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        // give messages about behaviours that may cause bugs or crashes
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        // performance and validation messages are priority
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = &debugCallback,
    };

    VkInstanceCreateInfo instanceCI = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &appInfo,
    };

    if (createInfo.requestValidationLayers)
    {
        instanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        instanceCI.pNext = &messengerCI;
        instanceCI.enabledLayerCount = (uint32_t)layers.size();
        instanceCI.ppEnabledLayerNames = layers.data();
    }

    // add extensions here due to possible vector reallocation
    // causing dangling pointer (te perdono por todo ASAN)
    instanceCI.enabledExtensionCount = (uint32_t)instanceExtensions.size();
    instanceCI.ppEnabledExtensionNames = instanceExtensions.data();

    handleResult(vkCreateInstance(&instanceCI, nullptr, &m_instance));
    volkLoadInstanceOnly(m_instance);

    if (createInfo.requestValidationLayers)
        handleResult(vkCreateDebugUtilsMessengerEXT(m_instance, &messengerCI, nullptr, &m_messenger));
}

void DeviceImpl::selectGPU(const DeviceDesc& createInfo)
{
    uint32_t gpuCount;
    vkEnumeratePhysicalDevices(m_instance, &gpuCount, nullptr);
    std::vector<VkPhysicalDevice> gpus(gpuCount);
    vkEnumeratePhysicalDevices(m_instance, &gpuCount, gpus.data());

    VkPhysicalDeviceProperties2 props2 = {};
    for (auto gpu : gpus)
    {
        props2 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        };
        vkGetPhysicalDeviceProperties2(gpu, &props2);

        m_physicalDevice = gpu;

        if (props2.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU & !createInfo.preferDedicated)
            break;

        if (props2.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU & createInfo.preferDedicated)
            break;
    }
    std::println("Selected GPU name: {}", props2.properties.deviceName);
}

void DeviceImpl::setupFeaturesExtensions()
{
    uint32_t extPropsCount;
    vkEnumerateDeviceExtensionProperties(m_physicalDevice, nullptr, &extPropsCount, nullptr);
    std::vector<VkExtensionProperties> extProps(extPropsCount);
    vkEnumerateDeviceExtensionProperties(m_physicalDevice, nullptr, &extPropsCount, extProps.data());

    for (const auto& extProp : extProps)
    {
        availableExtensionsNames.emplace_back(extProp.extensionName);
    }

    // required features/extensions
    gpuFeatures11.variablePointersStorageBuffer = VK_TRUE;
    gpuFeatures11.variablePointers = VK_TRUE;
    gpuFeatures11.shaderDrawParameters = VK_TRUE;

    gpuFeatures12.samplerMirrorClampToEdge = VK_TRUE;
    gpuFeatures12.drawIndirectCount = VK_TRUE;
    gpuFeatures12.storageBuffer8BitAccess = VK_TRUE;
    gpuFeatures12.uniformAndStorageBuffer8BitAccess = VK_TRUE;
    gpuFeatures12.storagePushConstant8 = VK_FALSE;
    gpuFeatures12.shaderBufferInt64Atomics = VK_TRUE;
    gpuFeatures12.shaderSharedInt64Atomics = VK_TRUE;
    gpuFeatures12.shaderFloat16 = VK_TRUE;
    gpuFeatures12.shaderInt8 = VK_TRUE;
    gpuFeatures12.descriptorIndexing = VK_TRUE;
    gpuFeatures12.shaderInputAttachmentArrayDynamicIndexing = VK_TRUE;
    gpuFeatures12.shaderUniformTexelBufferArrayDynamicIndexing = VK_TRUE;
    gpuFeatures12.shaderStorageTexelBufferArrayDynamicIndexing = VK_TRUE;
    gpuFeatures12.shaderUniformBufferArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.shaderStorageBufferArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.shaderStorageImageArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.shaderInputAttachmentArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.shaderUniformTexelBufferArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.shaderStorageTexelBufferArrayNonUniformIndexing = VK_TRUE;
    gpuFeatures12.descriptorBindingUniformBufferUpdateAfterBind = VK_TRUE;
    gpuFeatures12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    gpuFeatures12.descriptorBindingStorageImageUpdateAfterBind = VK_TRUE;
    gpuFeatures12.descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE;
    gpuFeatures12.descriptorBindingUniformTexelBufferUpdateAfterBind = VK_TRUE;
    gpuFeatures12.descriptorBindingStorageTexelBufferUpdateAfterBind = VK_TRUE;
    gpuFeatures12.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
    gpuFeatures12.descriptorBindingPartiallyBound = VK_TRUE;
    gpuFeatures12.descriptorBindingVariableDescriptorCount = VK_TRUE;
    gpuFeatures12.runtimeDescriptorArray = VK_TRUE;
    gpuFeatures12.samplerFilterMinmax = VK_TRUE;
    gpuFeatures12.scalarBlockLayout = VK_TRUE;
    gpuFeatures12.uniformBufferStandardLayout = VK_TRUE;
    gpuFeatures12.timelineSemaphore = VK_TRUE;
    gpuFeatures12.bufferDeviceAddress = VK_TRUE;
    gpuFeatures12.vulkanMemoryModel = VK_TRUE;
    gpuFeatures12.vulkanMemoryModelDeviceScope = VK_TRUE;
    gpuFeatures12.vulkanMemoryModelAvailabilityVisibilityChains = VK_FALSE;
    gpuFeatures12.pNext = &gpuFeatures11;

    gpuFeatures13.inlineUniformBlock = VK_TRUE;
    gpuFeatures13.descriptorBindingInlineUniformBlockUpdateAfterBind = VK_TRUE;
    gpuFeatures13.shaderDemoteToHelperInvocation = VK_TRUE;
    gpuFeatures13.shaderTerminateInvocation = VK_TRUE;
    gpuFeatures13.synchronization2 = VK_TRUE;
    gpuFeatures13.dynamicRendering = VK_TRUE;
    gpuFeatures13.shaderIntegerDotProduct = VK_TRUE;
    gpuFeatures13.maintenance4 = VK_TRUE;
    gpuFeatures13.pNext = &gpuFeatures12;

    descriptorBufferFeature.descriptorBuffer = VK_TRUE;
    descriptorBufferFeature.descriptorBufferCaptureReplay = VK_FALSE;
    descriptorBufferFeature.descriptorBufferImageLayoutIgnored = VK_FALSE;
    descriptorBufferFeature.descriptorBufferPushDescriptors = VK_TRUE;
    descriptorBufferFeature.pNext = &gpuFeatures13;

    dynamicRenderingUnusedAttachmentsFeature.dynamicRenderingUnusedAttachments = VK_TRUE;
    dynamicRenderingUnusedAttachmentsFeature.pNext = &descriptorBufferFeature;

    fragmentShaderBarycentricsFeature.fragmentShaderBarycentric = VK_TRUE;
    fragmentShaderBarycentricsFeature.pNext = &dynamicRenderingUnusedAttachmentsFeature;

    extendedDynamicState3Feature.extendedDynamicState3ColorBlendEnable = VK_TRUE;
    extendedDynamicState3Feature.extendedDynamicState3ColorBlendEquation = VK_TRUE;
    extendedDynamicState3Feature.pNext = &fragmentShaderBarycentricsFeature;

    shaderAtomicFloatFeature.shaderBufferFloat32Atomics = VK_TRUE;
    shaderAtomicFloatFeature.shaderSharedFloat32AtomicAdd = VK_TRUE;
    shaderAtomicFloatFeature.shaderSharedFloat32Atomics = VK_TRUE;
    shaderAtomicFloatFeature.pNext = &extendedDynamicState3Feature;

    deviceFaultFeature.deviceFault = VK_TRUE;
    deviceFaultFeature.pNext = &shaderAtomicFloatFeature;

    next = &deviceFaultFeature;

    requestedExtensionsNames.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_GOOGLE_HLSL_FUNCTIONALITY1_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_GOOGLE_USER_TYPE_EXTENSION_NAME);

    requestedExtensionsNames.push_back(VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
    // requestedExtensionsNames.push_back(VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_EXT_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_EXT_EXTENDED_DYNAMIC_STATE_3_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_EXT_LOAD_STORE_OP_NONE_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_EXT_SHADER_ATOMIC_FLOAT_EXTENSION_NAME);
    requestedExtensionsNames.push_back(VK_KHR_DEVICE_FAULT_EXTENSION_NAME);

    // recommended features/extensions
    if (exists(availableExtensionsNames, VK_EXT_DEVICE_GENERATED_COMMANDS_EXTENSION_NAME))
    {
        features.DeviceGeneratedCommands = true;

        deviceGeneratedCommandsFeature.deviceGeneratedCommands = VK_TRUE;
        deviceGeneratedCommandsFeature.pNext = next;
        next = &deviceGeneratedCommandsFeature;

        requestedExtensionsNames.push_back(VK_EXT_DEVICE_GENERATED_COMMANDS_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME))
    {
        features.GraphicsPipelineLibrary = true;

        graphicsPipelineLibraryFeature.graphicsPipelineLibrary = VK_TRUE;
        graphicsPipelineLibraryFeature.pNext = next;
        next = &graphicsPipelineLibraryFeature;

        requestedExtensionsNames.push_back(VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME))
    {
        features.DynamicRenderingLocalRead = true;

        dynamicRenderingLocalReadFeature.dynamicRenderingLocalRead = VK_TRUE;
        dynamicRenderingLocalReadFeature.pNext = next;
        next = &dynamicRenderingLocalReadFeature;

        requestedExtensionsNames.push_back(VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_MAINTENANCE_5_EXTENSION_NAME))
    {
        features.Maintenance5 = true;

        maintenance5Feature.maintenance5 = VK_TRUE;
        maintenance5Feature.pNext = next;
        next = &maintenance5Feature;

        requestedExtensionsNames.push_back(VK_KHR_MAINTENANCE_5_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_KHR_COMPUTE_SHADER_DERIVATIVES_EXTENSION_NAME))
    {
        features.NeuralShading = true;

        cooperativeMatrixFeature.cooperativeMatrix = VK_TRUE;
        cooperativeMatrixFeature.pNext = next;
        next = &cooperativeMatrixFeature;

        requestedExtensionsNames.push_back(VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME);

        computeShaderDerivativesFeature.computeDerivativeGroupLinear = VK_TRUE;
        computeShaderDerivativesFeature.computeDerivativeGroupQuads = VK_TRUE;
        computeShaderDerivativesFeature.pNext = next;
        next = &computeShaderDerivativesFeature;

        requestedExtensionsNames.push_back(VK_KHR_COMPUTE_SHADER_DERIVATIVES_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME))
    {
        unifiedLayoutsFeature.unifiedImageLayouts = VK_TRUE;
        unifiedLayoutsFeature.pNext = next;
        next = &unifiedLayoutsFeature;

        requestedExtensionsNames.push_back(VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME))
    {
        requestedExtensionsNames.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
    }

    // optional features/extensions
    if (exists(availableExtensionsNames, VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME))
    {
        features.FragmentShadingRate = true;

        fragmentShadingRateFeature.pipelineFragmentShadingRate = VK_TRUE;
        fragmentShadingRateFeature.pNext = next;
        next = &fragmentShadingRateFeature;
        requestedExtensionsNames.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_EXT_MESH_SHADER_EXTENSION_NAME))
    {
        features.MeshShading = true;

        meshShaderFeature.taskShader = VK_TRUE;
        meshShaderFeature.meshShader = VK_TRUE;
        // TODO: amd does not support this feature :p
        meshShaderFeature.meshShaderQueries = VK_TRUE;
        meshShaderFeature.pNext = next;
        next = &meshShaderFeature;
        requestedExtensionsNames.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);
    }

    /*
    // raytracing extensions
    if (exists(availableExtensionsNames, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)&&
        exists(availableExtensionsNames, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_KHR_RAY_TRACING_MAINTENANCE_1_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_EXT_OPACITY_MICROMAP_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME))
    {
        features.RayTracing = true;

        accelerationStructureFeature.accelerationStructure = VK_TRUE;
        // accelerationStructureFeature.accelerationStructureIndirectBuild = VK_TRUE; // linux RTX A400 does not support this feature
        // accelerationStructureFeature.descriptorBindingAccelerationStructureUpdateAfterBind = VK_TRUE;
        accelerationStructureFeature.pNext = next;
        next = &accelerationStructureFeature;
        requestedExtensionsNames.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);

        rayTracingPipelineFeature.rayTracingPipeline = VK_TRUE;
        rayTracingPipelineFeature.rayTracingPipelineTraceRaysIndirect = VK_TRUE;
        rayTracingPipelineFeature.rayTraversalPrimitiveCulling = VK_TRUE;
        rayTracingPipelineFeature.pNext = next;
        next = &rayTracingPipelineFeature;
        requestedExtensionsNames.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);

        rayQueryFeature.rayQuery = VK_TRUE;
        rayQueryFeature.pNext = next;
        next = &rayQueryFeature;
        requestedExtensionsNames.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);

        rayTracingMaintenance1Feature.rayTracingMaintenance1 = VK_TRUE;
        rayTracingMaintenance1Feature.rayTracingPipelineTraceRaysIndirect2 = VK_TRUE;
        rayTracingMaintenance1Feature.pNext = next;
        next = &rayTracingMaintenance1Feature;
        requestedExtensionsNames.push_back(VK_KHR_RAY_TRACING_MAINTENANCE_1_EXTENSION_NAME);

        opacityMicromapFeature.micromap = VK_TRUE;
        opacityMicromapFeature.micromapHostCommands = VK_FALSE;
        opacityMicromapFeature.pNext = next;
        next = &opacityMicromapFeature;
        requestedExtensionsNames.push_back(VK_EXT_OPACITY_MICROMAP_EXTENSION_NAME);

        rayTracingPositionFetch.rayTracingPositionFetch = VK_TRUE;
        rayTracingPositionFetch.pNext = next;
        next = &rayTracingPositionFetch;
        requestedExtensionsNames.push_back(VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME);
    }

    // raytracing NV extensions
    if (exists(availableExtensionsNames, VK_NV_RAY_TRACING_INVOCATION_REORDER_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_NV_RAY_TRACING_LINEAR_SWEPT_SPHERES_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_NV_CLUSTER_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_NV_PARTITIONED_ACCELERATION_STRUCTURE_EXTENSION_NAME))
    {
        features.RayTracingNV = true;

        rayTracingInvocationReorderFeature.rayTracingInvocationReorder = VK_TRUE;
        rayTracingInvocationReorderFeature.pNext = next;
        next = &rayTracingInvocationReorderFeature;
        requestedExtensionsNames.push_back(VK_NV_RAY_TRACING_INVOCATION_REORDER_EXTENSION_NAME);

        rayTracingLinearSweptSpheresFeature.linearSweptSpheres = VK_TRUE;
        rayTracingLinearSweptSpheresFeature.spheres = VK_TRUE;
        rayTracingLinearSweptSpheresFeature.pNext = next;
        next = &rayTracingLinearSweptSpheresFeature;
        requestedExtensionsNames.push_back(VK_NV_RAY_TRACING_LINEAR_SWEPT_SPHERES_EXTENSION_NAME);

        clusterAccelerationStructureFeature.clusterAccelerationStructure = VK_TRUE;
        clusterAccelerationStructureFeature.pNext = next;
        next = &clusterAccelerationStructureFeature;
        requestedExtensionsNames.push_back(VK_NV_CLUSTER_ACCELERATION_STRUCTURE_EXTENSION_NAME);

        partitionedAccelerationStructureFeature.partitionedAccelerationStructure = VK_TRUE;
        partitionedAccelerationStructureFeature.pNext = next;
        next = &partitionedAccelerationStructureFeature;
        requestedExtensionsNames.push_back(VK_NV_PARTITIONED_ACCELERATION_STRUCTURE_EXTENSION_NAME);
    }

    // other NV extensions
    if (exists(availableExtensionsNames, VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_NV_COOPERATIVE_MATRIX_2_EXTENSION_NAME))
    {
        features.NeuralShadingNV = true;

        cooperativeVectorFeature.cooperativeVector = VK_TRUE;
        cooperativeVectorFeature.cooperativeVectorTraining = VK_TRUE;
        cooperativeVectorFeature.pNext = next;
        next = &cooperativeVectorFeature;
        requestedExtensionsNames.push_back(VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME);

        cooperativeMatrix2Feature.cooperativeMatrixBlockLoads = VK_TRUE;
        cooperativeMatrix2Feature.cooperativeMatrixConversions = VK_TRUE;
        cooperativeMatrix2Feature.cooperativeMatrixFlexibleDimensions = VK_TRUE;
        cooperativeMatrix2Feature.cooperativeMatrixPerElementOperations = VK_TRUE;
        cooperativeMatrix2Feature.cooperativeMatrixTensorAddressing = VK_TRUE;
        cooperativeMatrix2Feature.cooperativeMatrixWorkgroupScope = VK_TRUE;
        cooperativeMatrix2Feature.pNext = next;
        next = &cooperativeMatrix2Feature;
        requestedExtensionsNames.push_back(VK_NV_COOPERATIVE_MATRIX_2_EXTENSION_NAME);
    }

    /*
        new feature? : linuxDRM
        VK_KHR_external_memory_fd
        VK_KHR_external_semaphore_fd
        VK_EXT_external_memory_dma_buf
        VK_EXT_image_drm_format_modifier
        VK_EXT_physical_device_drm
        VK_EXT_queue_family_foreign
     */
}

void DeviceImpl::setupDevice()
{
    // Get queue families
    uint32_t queueFamiliesCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &queueFamiliesCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamiliesVec(queueFamiliesCount);
    vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &queueFamiliesCount, queueFamiliesVec.data());

    constexpr uint32_t InvalidFamily = VK_QUEUE_FAMILY_IGNORED;

    uint32_t graphicsQueueFamilyIndex = InvalidFamily;
    uint32_t computeQueueFamilyIndex = InvalidFamily;
    uint32_t transferQueueFamilyIndex = InvalidFamily;

    // Graphics: any family supporting graphics
    for (uint32_t i = 0; i < queueFamiliesCount; ++i)
    {
        const auto& family = queueFamiliesVec[i];

        if (family.queueCount > 0 && (family.queueFlags & VK_QUEUE_GRAPHICS_BIT))
        {
            graphicsQueueFamilyIndex = i;
            break;
        }
    }

    if (graphicsQueueFamilyIndex == InvalidFamily)
        throw std::runtime_error("No graphics queue family available");

    // Compute: prefer a family without graphics
    for (uint32_t i = 0; i < queueFamiliesCount; ++i)
    {
        const auto& family = queueFamiliesVec[i];

        if (family.queueCount > 0 &&
            (family.queueFlags & VK_QUEUE_COMPUTE_BIT) &&
            !(family.queueFlags & VK_QUEUE_GRAPHICS_BIT))
        {
            computeQueueFamilyIndex = i;
            break;
        }
    }

    // Fallback: graphics family, if it supports compute
    if (computeQueueFamilyIndex == InvalidFamily && (queueFamiliesVec[graphicsQueueFamilyIndex].queueFlags & VK_QUEUE_COMPUTE_BIT))
        computeQueueFamilyIndex = graphicsQueueFamilyIndex;

    if (computeQueueFamilyIndex == InvalidFamily)
        throw std::runtime_error("No compute queue family available");

    // Transfer: prefer a dedicated transfer-only family
    for (uint32_t i = 0; i < queueFamiliesCount; ++i)
    {
        const auto& family = queueFamiliesVec[i];

        if (family.queueCount > 0 && (family.queueFlags & VK_QUEUE_TRANSFER_BIT) && !(family.queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)))
        {
            transferQueueFamilyIndex = i;
            break;
        }
    }

    // Fallback: any transfer-capable family
    if (transferQueueFamilyIndex == InvalidFamily)
    {
        for (uint32_t i = 0; i < queueFamiliesCount; ++i)
        {
            const auto& family = queueFamiliesVec[i];

            if (family.queueCount > 0 && (family.queueFlags & VK_QUEUE_TRANSFER_BIT))
            {
                transferQueueFamilyIndex = i;
                break;
            }
        }
    }

    // Graphics and compute queues also support transfer operations according to Vulkan's implicit queue capability rules
    if (transferQueueFamilyIndex == InvalidFamily)
    {
        if (queueFamiliesVec[graphicsQueueFamilyIndex].queueFlags & VK_QUEUE_GRAPHICS_BIT)
            transferQueueFamilyIndex = graphicsQueueFamilyIndex;
        else
            throw std::runtime_error("No transfer queue family available");
    }

    // Create one VkDeviceQueueCreateInfo per unique family
    std::vector<VkDeviceQueueCreateInfo> queueCIs;

    float priority = 1.0f;

    std::vector<uint32_t> familyIndices = { graphicsQueueFamilyIndex,computeQueueFamilyIndex,transferQueueFamilyIndex };
    for (const auto familyIndex : familyIndices)
    {
        const auto it = std::ranges::find_if(queueCIs, [familyIndex](const VkDeviceQueueCreateInfo& info)
            {
                return info.queueFamilyIndex == familyIndex;
            }
        );

        if (it != queueCIs.end())
            continue;

        queueCIs.push_back({
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = familyIndex,
            .queueCount = 1,
            .pQueuePriorities = &priority,
            });
    };

    VkPhysicalDeviceFeatures features = {
        .multiDrawIndirect = VK_TRUE,
        .drawIndirectFirstInstance = VK_TRUE,
        .samplerAnisotropy = VK_TRUE,
        .textureCompressionBC = VK_TRUE,
        .pipelineStatisticsQuery = VK_TRUE,
        .fragmentStoresAndAtomics = VK_TRUE,
        .shaderFloat64 = VK_TRUE,
        .shaderInt64 = VK_TRUE,
        .shaderInt16 = VK_TRUE,
        .shaderResourceResidency = VK_TRUE,
        .sparseBinding = VK_TRUE,
        .sparseResidencyBuffer = VK_TRUE,
        .sparseResidencyImage2D = VK_TRUE,
        .sparseResidencyAliased = VK_TRUE,
    };

    VkPhysicalDeviceFeatures2 deviceFeatures2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = next,
        .features = features,
    };

    VkDeviceCreateInfo deviceCI = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &deviceFeatures2,
        .queueCreateInfoCount = (uint32_t)queueCIs.size(),
        .pQueueCreateInfos = queueCIs.data(),
        .enabledExtensionCount = (uint32_t)requestedExtensionsNames.size(),
        .ppEnabledExtensionNames = requestedExtensionsNames.data(),
    };
    handleResult(vkCreateDevice(m_physicalDevice, &deviceCI, nullptr, &m_device));
    volkLoadDevice(m_device);

    // get queues
    vkGetDeviceQueue(m_device, graphicsQueueFamilyIndex, 0, &m_graphicsQueue);
    vkGetDeviceQueue(m_device, computeQueueFamilyIndex, 0, &m_computeQueue);
    vkGetDeviceQueue(m_device, transferQueueFamilyIndex, 0, &m_transferQueue);

    VkPhysicalDeviceSubgroupProperties subgroupProps =
    {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
    };

    VkPhysicalDeviceDescriptorBufferPropertiesEXT dbProps =
    {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT,
        .pNext = &subgroupProps,
    };

    VkPhysicalDeviceProperties2 props2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        .pNext = &dbProps,
    };
    vkGetPhysicalDeviceProperties2(m_physicalDevice, &props2);

    props.sampledImageDescriptorSize = dbProps.sampledImageDescriptorSize;
    props.samplerDescriptorSize = dbProps.samplerDescriptorSize;
    props.storageImageDescriptorSize = dbProps.storageImageDescriptorSize;
    props.graphicsQueueFamilyIdx = graphicsQueueFamilyIndex;
    props.computeQueueFamilyIdx = computeQueueFamilyIndex;
    props.transferQueueFamilyIdx = transferQueueFamilyIndex;
    props.maxSamplerAnisotropy = props2.properties.limits.maxSamplerAnisotropy;
    props.maxPushAllocationsCount = props2.properties.limits.maxPushConstantsSize / sizeof(uint64_t);
    props.preferredThreadCount = subgroupProps.subgroupSize;
    props.timestampPeriod = props2.properties.limits.timestampPeriod;

    graphicsCurrentValue = 0;
    computeCurrentValue = 0;
    transferCurrentValue = 0;

    VkSemaphoreTypeCreateInfo semTypeCI = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
        .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
        .initialValue = 0,
    };
    VkSemaphoreCreateInfo semCI = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
        .pNext = &semTypeCI,
    };
    handleResult(vkCreateSemaphore(m_device, &semCI, nullptr, &graphicsSemaphore));
    handleResult(vkCreateSemaphore(m_device, &semCI, nullptr, &computeSemaphore));
    handleResult(vkCreateSemaphore(m_device, &semCI, nullptr, &transferSemaphore));
}

void DeviceImpl::setupAllocators()
{
    assert(m_instance != VK_NULL_HANDLE);
    assert(m_physicalDevice != VK_NULL_HANDLE);
    assert(m_device != VK_NULL_HANDLE);

    VmaAllocatorCreateInfo allocatorCI = {
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT | VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT,
        .physicalDevice = m_physicalDevice,
        .device = m_device,
        .instance = m_instance,
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };
    VmaVulkanFunctions vkFuncs;
    handleResult(vmaImportVulkanFunctionsFromVolk(&allocatorCI, &vkFuncs));
    allocatorCI.pVulkanFunctions = &vkFuncs;

    handleResult(vmaCreateAllocator(&allocatorCI, &m_allocator));

    VkCommandPoolCreateInfo cmdPoolCI = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
        .queueFamilyIndex = props.graphicsQueueFamilyIdx,
    };
    handleResult(vkCreateCommandPool(m_device, &cmdPoolCI, nullptr, &m_copyCmdAlloc));
}

void DeviceImpl::setDebugName(VkObjectType type, uint64_t handle, const std::string& name)
{
    if (isDebug())
    {
        VkDebugUtilsObjectNameInfoEXT nameInfo = {
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
            .objectType = type,
            .objectHandle = handle,
            .pObjectName = name.c_str(),
        };
        handleResult(vkSetDebugUtilsObjectNameEXT(m_device, &nameInfo));
    }
}

void DeviceImpl::layoutTransition(VkImage image, VkImageAspectFlags aspect, uint32_t levelCount, uint32_t layerCount)
{
    auto lock = std::lock_guard(m_copyCmdMtx);

    VkCommandBufferAllocateInfo cmdAllocI = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = m_copyCmdAlloc,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    VkCommandBuffer cmd;
    handleResult(vkAllocateCommandBuffers(m_device, &cmdAllocI, &cmd));
    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    handleResult(vkBeginCommandBuffer(cmd, &beginInfo));

    layoutTransitionCmd(cmd, image, aspect, levelCount, layerCount);
    handleResult(vkEndCommandBuffer(cmd));

    VkCommandBufferSubmitInfo cmdSubmit = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = cmd,
        .deviceMask = 0,
    };
    VkSubmitInfo2 submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 0,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmdSubmit,
        .signalSemaphoreInfoCount = 0,
    };
    handleResult(vkQueueSubmit2(m_graphicsQueue, 1, &submit, VK_NULL_HANDLE));
    handleResult(vkQueueWaitIdle(m_graphicsQueue));

    vkFreeCommandBuffers(m_device, m_copyCmdAlloc, 1, &cmd);
}

void DeviceImpl::layoutTransitionCmd(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect, uint32_t levelCount, uint32_t layerCount)
{
    VkImageMemoryBarrier2 imgBar = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = 0,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_GENERAL,
        .image = image,
        .subresourceRange = { aspect, 0, levelCount, 0, layerCount },
    };

    VkDependencyInfo depInfo = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &imgBar,
    };
    vkCmdPipelineBarrier2(cmd, &depInfo);
}