/*
Created by @PieroCastillo on 2025-07-20
*/
#ifndef LETTUCE_CORE_DEVICE_IMPL_HPP
#define LETTUCE_CORE_DEVICE_IMPL_HPP

// standard headers
#include <concepts>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

// project headers
#include "api.hpp"
#include "common.hpp"
#include "FeatureMapVk.hpp"
#include "HelperStructs.hpp"
#include "ResourcePool.hpp"

namespace Lettuce::Core
{
    struct Features
    {
        bool FragmentShadingRate;
        bool MeshShading;
        bool DeviceGeneratedCommands;
        bool GraphicsPipelineLibrary;
        bool DynamicRenderingLocalRead;
        bool Maintenance5;
        bool RayTracing;
        bool RayTracingNV;
        bool NeuralShading;
        bool NeuralShadingNV;
    };

    struct Properties
    {
        uint32_t sampledImageDescriptorSize;
        uint32_t samplerDescriptorSize;
        uint32_t storageImageDescriptorSize;
        uint32_t graphicsQueueFamilyIdx;
        uint32_t computeQueueFamilyIdx;
        uint32_t transferQueueFamilyIdx;
        uint32_t maxPushAllocationsCount;
        float maxSamplerAnisotropy;
        uint32_t preferredThreadCount;
        float timestampPeriod;
    };

    enum class DeviceQueueType
    {
        Graphics,
        Compute,
        Transfer,
    };

    class DeviceImpl
    {
    public:
        VkDevice m_device = VK_NULL_HANDLE;
        VkInstance m_instance = VK_NULL_HANDLE;
        VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
        VkQueue m_graphicsQueue;
        VkQueue m_computeQueue;
        VkQueue m_transferQueue;
        VmaAllocator m_allocator;
        std::mutex m_copyCmdMtx;
        VkCommandPool m_copyCmdAlloc;

        VkSemaphore graphicsSemaphore, computeSemaphore, transferSemaphore;
        uint64_t graphicsCurrentValue, computeCurrentValue, transferCurrentValue;

        bool supportBufferUsage2;
        VkDebugUtilsMessengerEXT m_messenger = VK_NULL_HANDLE;
        std::vector<std::string> availableExtensionsNames;
        std::vector<char*> availableLayersNames;
        std::vector<const char*> requestedExtensionsNames;
        std::vector<const char*> requestedLayersNames;
        void* next = nullptr;
        std::unordered_multimap<DeviceQueueType, VkQueue> queues;

        Features features;
        Properties props;

        ResourcePool<MemoryView, MemoryViewVK> memories;
        ResourcePool<TextureView, TextureVK> textures;
        ResourcePool<Sampler, VkSampler> samplers;
        ResourcePool<ShaderBinary, VkShaderModule> shaders;
        ResourcePool<Pipeline, PipelineVK> pipelines;
        ResourcePool<DescriptorTable, DescriptorTableVK> descriptorTables;
        ResourcePool<IndirectCommandList, IndirectCommandListVK> IndirectCommandLists;
        ResourcePool<Swapchain, SwapchainVK> swapchains;
        ResourcePool<CommandAllocator, CommandAllocatorVK> commandAllocators;
        ResourcePool<QueryHeap, QueryHeapVK> queryHeaps;
        ResourcePool<WaitToken, WaitTokenVK> waitTokens;

        // physical device features structs
        std::unique_ptr<FeatureMapVk> featureMap;

        void setDebugName(VkObjectType type, uint64_t handle, const std::string& name);
        void appendFeature(auto& feature)
        {
            feature.pNext = next;
            next = &feature;
        };
        auto exists(const std::vector<std::string>& list, const char* key) -> bool
        {
            return std::find_if(list.begin(), list.end(), [&](const std::string& s) { return s == key; }) != list.end();
        }

        void setupInstance(const DeviceDesc& createInfo);
        void selectGPU(const DeviceDesc& createInfo);
        void setupFeaturesExtensions();
        void setupDevice();
        void setupAllocators();
        void layoutTransition(VkImage image, VkImageAspectFlags aspect, uint32_t levelCount, uint32_t layerCount);
        void layoutTransitionCmd(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect, uint32_t levelCount, uint32_t layerCount);

        void Create(const DeviceDesc& createInfo);
        void Release();

        bool isDebug() { return true; };
    };
}
#endif // LETTUCE_CORE_DEVICE_IMPL_HPP