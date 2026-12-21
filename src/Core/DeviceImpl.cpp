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


// Debug Callback :D (smile face because I don't like this syntax :p)
static VKAPI_ATTR VkBool32 VKAPI_CALL deviceImpl_debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT      messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT             messageTypes,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData)
{
    constexpr std::string_view COLOR_RESET = "\033[0m";
    constexpr std::string_view COLOR_YELLOW = "\033[1;33m";
    constexpr std::string_view COLOR_RED = "\033[1;31m";
    constexpr std::string_view COLOR_WHITE = "\033[0;37m";

    // Warning
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    {
        std::println("{}[WARNING] {}{}{}", COLOR_YELLOW, COLOR_WHITE, pCallbackData->pMessage, COLOR_RESET);
    }
    // Error
    else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
    {
        std::println("{}[ERROR] {}{}{}", COLOR_RED, COLOR_WHITE, pCallbackData->pMessage, COLOR_RESET);
    }

    return VK_FALSE;
}

void DeviceImpl::Create(const DeviceDesc& createInfo)
{
    featureMap = std::make_unique<FeatureMapVk>();
    setupInstance(createInfo);
    selectGPU(createInfo);
    setupFeaturesExtensions();
    setupDevice();
    setupAllocators();
    featureMap.reset();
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
        .pfnUserCallback = &deviceImpl_debugCallback,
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
    uint32_t gpuCount = 0;
    vkEnumeratePhysicalDevices(m_instance, &gpuCount, nullptr);

    if (gpuCount == 0)
        throw std::runtime_error("No Vulkan physical devices found");

    std::vector<VkPhysicalDevice> gpus(gpuCount);
    vkEnumeratePhysicalDevices(m_instance, &gpuCount, gpus.data());

    VkPhysicalDevice dedicatedGPU = VK_NULL_HANDLE;
    VkPhysicalDevice integratedGPU = VK_NULL_HANDLE;

    for (auto gpu : gpus)
    {
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(gpu, &props);

        DebugPrint("[DEVICE]", "Found GPU: {} ({})", props.deviceName, static_cast<int>(props.deviceType));

        switch (props.deviceType)
        {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            if (dedicatedGPU == VK_NULL_HANDLE)
                dedicatedGPU = gpu;
            break;

        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            if (integratedGPU == VK_NULL_HANDLE)
                integratedGPU = gpu;
            break;

        default:
            break;
        }
    }

    if (createInfo.preferDedicated)
        m_physicalDevice = dedicatedGPU != VK_NULL_HANDLE ? dedicatedGPU : integratedGPU;
    else
        m_physicalDevice = integratedGPU != VK_NULL_HANDLE ? integratedGPU : dedicatedGPU;

    if (m_physicalDevice == VK_NULL_HANDLE)
        throw std::runtime_error("No suitable hardware Vulkan GPU found");

    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(m_physicalDevice, &props);

    DebugPrint("[DEVICE]", "Selected GPU: {}", props.deviceName);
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
    next = &featureMap->deviceFault;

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

        featureMap->deviceGeneratedCommands.deviceGeneratedCommands = VK_TRUE;
        appendFeature(featureMap->deviceGeneratedCommands);

        requestedExtensionsNames.push_back(VK_EXT_DEVICE_GENERATED_COMMANDS_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME))
    {
        features.GraphicsPipelineLibrary = true;

        featureMap->graphicsPipelineLibrary.graphicsPipelineLibrary = VK_TRUE;
        appendFeature(featureMap->graphicsPipelineLibrary);

        requestedExtensionsNames.push_back(VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME))
    {
        features.DynamicRenderingLocalRead = true;

        featureMap->dynamicRenderingLocalRead.dynamicRenderingLocalRead = VK_TRUE;
        appendFeature(featureMap->dynamicRenderingLocalRead);

        requestedExtensionsNames.push_back(VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_MAINTENANCE_5_EXTENSION_NAME))
    {
        features.Maintenance5 = true;

        featureMap->maintenance5.maintenance5 = VK_TRUE;
        featureMap->maintenance5.pNext = next;
        next = &featureMap->maintenance5;

        requestedExtensionsNames.push_back(VK_KHR_MAINTENANCE_5_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_KHR_COMPUTE_SHADER_DERIVATIVES_EXTENSION_NAME))
    {
        features.NeuralShading = true;

        featureMap->cooperativeMatrix.cooperativeMatrix = VK_TRUE;
        appendFeature(featureMap->cooperativeMatrix);

        requestedExtensionsNames.push_back(VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME);

        featureMap->computeShaderDerivatives.computeDerivativeGroupLinear = VK_TRUE;
        featureMap->computeShaderDerivatives.computeDerivativeGroupQuads = VK_TRUE;
        appendFeature(featureMap->computeShaderDerivatives);

        requestedExtensionsNames.push_back(VK_KHR_COMPUTE_SHADER_DERIVATIVES_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME))
    {
        featureMap->unifiedLayouts.unifiedImageLayouts = VK_TRUE;
        appendFeature(featureMap->unifiedLayouts);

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

        featureMap->fragmentShadingRate.pipelineFragmentShadingRate = VK_TRUE;
        appendFeature(featureMap->fragmentShadingRate);

        requestedExtensionsNames.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    }

    if (exists(availableExtensionsNames, VK_EXT_MESH_SHADER_EXTENSION_NAME))
    {
        features.MeshShading = true;

        featureMap->meshShader.taskShader = VK_TRUE;
        featureMap->meshShader.meshShader = VK_TRUE;
        // TODO: amd does not support this feature :p
        featureMap->meshShader.meshShaderQueries = VK_TRUE;
        appendFeature(featureMap->meshShader);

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

        accelerationStructure.accelerationStructure = VK_TRUE;
        // accelerationStructure.accelerationStructureIndirectBuild = VK_TRUE; // linux RTX A400 does not support this feature
        // accelerationStructure.descriptorBindingAccelerationStructureUpdateAfterBind = VK_TRUE;
        accelerationStructure.pNext = next;
        next = &accelerationStructure;
        requestedExtensionsNames.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);

        rayTracingPipeline.rayTracingPipeline = VK_TRUE;
        rayTracingPipeline.rayTracingPipelineTraceRaysIndirect = VK_TRUE;
        rayTracingPipeline.rayTraversalPrimitiveCulling = VK_TRUE;
        rayTracingPipeline.pNext = next;
        next = &rayTracingPipeline;
        requestedExtensionsNames.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);

        rayQuery.rayQuery = VK_TRUE;
        rayQuery.pNext = next;
        next = &rayQuery;
        requestedExtensionsNames.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);

        rayTracingMaintenance1.rayTracingMaintenance1 = VK_TRUE;
        rayTracingMaintenance1.rayTracingPipelineTraceRaysIndirect2 = VK_TRUE;
        rayTracingMaintenance1.pNext = next;
        next = &rayTracingMaintenance1;
        requestedExtensionsNames.push_back(VK_KHR_RAY_TRACING_MAINTENANCE_1_EXTENSION_NAME);

        opacityMicromap.micromap = VK_TRUE;
        opacityMicromap.micromapHostCommands = VK_FALSE;
        opacityMicromap.pNext = next;
        next = &opacityMicromap;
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

        rayTracingInvocationReorder.rayTracingInvocationReorder = VK_TRUE;
        rayTracingInvocationReorder.pNext = next;
        next = &rayTracingInvocationReorder;
        requestedExtensionsNames.push_back(VK_NV_RAY_TRACING_INVOCATION_REORDER_EXTENSION_NAME);

        rayTracingLinearSweptSpheres.linearSweptSpheres = VK_TRUE;
        rayTracingLinearSweptSpheres.spheres = VK_TRUE;
        rayTracingLinearSweptSpheres.pNext = next;
        next = &rayTracingLinearSweptSpheres;
        requestedExtensionsNames.push_back(VK_NV_RAY_TRACING_LINEAR_SWEPT_SPHERES_EXTENSION_NAME);

        clusterAccelerationStructure.clusterAccelerationStructure = VK_TRUE;
        clusterAccelerationStructure.pNext = next;
        next = &clusterAccelerationStructure;
        requestedExtensionsNames.push_back(VK_NV_CLUSTER_ACCELERATION_STRUCTURE_EXTENSION_NAME);

        partitionedAccelerationStructure.partitionedAccelerationStructure = VK_TRUE;
        partitionedAccelerationStructure.pNext = next;
        next = &partitionedAccelerationStructure;
        requestedExtensionsNames.push_back(VK_NV_PARTITIONED_ACCELERATION_STRUCTURE_EXTENSION_NAME);
    }

    // other NV extensions
    if (exists(availableExtensionsNames, VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME) &&
        exists(availableExtensionsNames, VK_NV_COOPERATIVE_MATRIX_2_EXTENSION_NAME))
    {
        features.NeuralShadingNV = true;

        cooperativeVector.cooperativeVector = VK_TRUE;
        cooperativeVector.cooperativeVectorTraining = VK_TRUE;
        cooperativeVector.pNext = next;
        next = &cooperativeVector;
        requestedExtensionsNames.push_back(VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME);

        cooperativeMatrix2.cooperativeMatrixBlockLoads = VK_TRUE;
        cooperativeMatrix2.cooperativeMatrixConversions = VK_TRUE;
        cooperativeMatrix2.cooperativeMatrixFlexibleDimensions = VK_TRUE;
        cooperativeMatrix2.cooperativeMatrixPerElementOperations = VK_TRUE;
        cooperativeMatrix2.cooperativeMatrixTensorAddressing = VK_TRUE;
        cooperativeMatrix2.cooperativeMatrixWorkgroupScope = VK_TRUE;
        cooperativeMatrix2.pNext = next;
        next = &cooperativeMatrix2;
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