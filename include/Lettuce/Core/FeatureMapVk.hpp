/*
Created by @PieroCastillo on 2026-12-20
*/
#ifndef LETTUCE_CORE_FEATURE_MAP_VK_HPP
#define LETTUCE_CORE_FEATURE_MAP_VK_HPP

// project headers
#include "common.hpp"

namespace Lettuce::Core
{
    struct FeatureMapVk
    {
        FeatureMapVk();
        // physical device features structs
        // required features/extensions
        VkPhysicalDeviceVulkan11Features gpuFeatures11 = {};
        VkPhysicalDeviceVulkan12Features gpuFeatures12 = {};
        VkPhysicalDeviceVulkan13Features gpuFeatures13 = {};
        VkPhysicalDeviceDescriptorBufferFeaturesEXT descriptorBuffer = {};
        VkPhysicalDeviceDynamicRenderingUnusedAttachmentsFeaturesEXT dynamicRenderingUnusedAttachments = {};
        VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR fragmentShaderBarycentrics = {};
        VkPhysicalDeviceExtendedDynamicState3FeaturesEXT extendedDynamicState3 = {};
        VkPhysicalDeviceShaderAtomicFloatFeaturesEXT shaderAtomicFloat = {};
        VkPhysicalDeviceFaultFeaturesKHR deviceFault = {};
        // recommended features/extensions
        VkPhysicalDeviceDeviceGeneratedCommandsFeaturesEXT deviceGeneratedCommands = {};
        VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT graphicsPipelineLibrary = {};
        VkPhysicalDeviceDynamicRenderingLocalReadFeaturesKHR dynamicRenderingLocalRead = {};
        VkPhysicalDeviceMaintenance5FeaturesKHR maintenance5 = {};
        VkPhysicalDeviceCooperativeMatrixFeaturesKHR cooperativeMatrix = {};
        VkPhysicalDeviceComputeShaderDerivativesFeaturesKHR computeShaderDerivatives = {};
        VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR unifiedLayouts = {};

        // optional features/extensions
        VkPhysicalDeviceFragmentShadingRateFeaturesKHR fragmentShadingRate = {};
        VkPhysicalDeviceMeshShaderFeaturesEXT meshShader = {};

        // raytracing extensions
        VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructure = {};
        VkPhysicalDeviceRayQueryFeaturesKHR rayQuery = {};
        VkPhysicalDeviceRayTracingPipelineFeaturesKHR rayTracingPipeline = {};
        VkPhysicalDeviceRayTracingMaintenance1FeaturesKHR rayTracingMaintenance1 = {};
        VkPhysicalDeviceOpacityMicromapFeaturesEXT opacityMicromap = {};
        VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR rayTracingPositionFetch = {};

        // raytracing NV extensions
        VkPhysicalDeviceRayTracingInvocationReorderFeaturesNV rayTracingInvocationReorder = {};
        VkPhysicalDeviceRayTracingLinearSweptSpheresFeaturesNV rayTracingLinearSweptSpheres = {};
        VkPhysicalDeviceClusterAccelerationStructureFeaturesNV clusterAccelerationStructure = {};
        VkPhysicalDevicePartitionedAccelerationStructureFeaturesNV partitionedAccelerationStructure = {};

        // other NV extensions
        VkPhysicalDeviceCooperativeVectorFeaturesNV cooperativeVector = {};
        VkPhysicalDeviceCooperativeMatrix2FeaturesNV cooperativeMatrix2 = {};
    };
};
#endif // LETTUCE_CORE_FEATURE_MAP_VK_HPP