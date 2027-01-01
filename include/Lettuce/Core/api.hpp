/*
Created by @PieroCastillo on 2025-12-26
*/
#ifndef LETTUCE_CORE_API_HPP
#define LETTUCE_CORE_API_HPP

// standard headers
#include <array>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <variant>

// project headers
#include "basicTypes.hpp"
#include "enableBitMask.hpp"
#include "formats.hpp"

// external libs
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Lettuce::Core
{
    struct MemoryViewTag {};
    struct TextureViewTag {};
    struct SamplerTag {};
    struct ShaderBinaryTag {};
    struct PipelineTag {};
    struct DescriptorTableTag {};
    struct IndirectCommandListTag {};
    struct SwapchainTag {};
    struct CommandAllocatorTag {};
    struct QueryHeapTag{};
    struct WaitTokenTag {};

    using MemoryView = Handle<MemoryViewTag>;
    using TextureView = Handle<TextureViewTag>;
    using Sampler = Handle<SamplerTag>;
    using ShaderBinary = Handle<ShaderBinaryTag>;
    using Pipeline = Handle<PipelineTag>;
    using DescriptorTable = Handle<DescriptorTableTag>;
    using IndirectCommandList = Handle<IndirectCommandListTag>;
    using Swapchain = Handle<SwapchainTag>;
    using CommandAllocator = Handle<CommandAllocatorTag>;
    using QueryHeap = Handle<QueryHeapTag>;
    using WaitToken = Handle<WaitTokenTag>;

    // Enums
    enum class Format : uint8_t;
    enum class Filter : uint8_t { Nearest, Linear };
    enum class SamplerAddressMode : uint8_t { Repeat, ClampToEdge, ClampToBorder, MirroredRepeat };
    enum class CompareOp : uint8_t { Never, Less, Equal, LessOrEqual, Greater, NotEqual, GreaterOrEqual, Always };
    enum class PipelineBindPoint : uint8_t { Graphics, Compute, RayTracing, Count };
    enum class PipelineType : uint8_t { PrimitiveShading, Mesh, Compute, RayTracing };
    enum class PipelineAccess : uint8_t
    {
        None  = 0,
        Read  = 1 << 0,
        Write = 1 << 1,
    };

    enum class PipelineStage : uint32_t
    {
        None                  = 0,
        DrawIndirect          = 1u << 0,
        TaskShader            = 1u << 1,
        MeshShader            = 1u << 2,
        VertexShader          = 1u << 3,
        FragmentShader        = 1u << 4,
        EarlyFragmentTests    = 1u << 5,
        LateFragmentTests     = 1u << 6,
        ColorAttachmentOutput = 1u << 7,
        ComputeShader         = 1u << 8,
        Copy                  = 1u << 9,
        Blit                  = 1u << 10,
        Resolve               = 1u << 11,
        Clear                 = 1u << 12,
        RayTracingShader      = 1u << 13,
        CommandPreprocess     = 1u << 14,
    };
    enum class BlendMode : uint16_t { None, StandardAlphaBlending, MaxBlending, Count };
    enum class LoadOp : uint8_t { Load, Clear, None, Count };

    enum class QueueType : uint8_t { Graphics, Compute, Copy };
    enum class RenderTargetType : uint16_t { ColorRGB_R32UInt, ColorRGB_sRGB, ColorRGBA_sRGB, Depth_D32, Depth_D16 };
    enum class IndirectType : uint8_t { Draw, DrawMesh, Dispatch }; // TraceRays, DeviceGenerated

    // enable flags
    template <> struct EnableBitMaskOperators<PipelineAccess> : std::true_type {};
    template <> struct EnableBitMaskOperators<PipelineStage> : std::true_type {};

    // Resources
    struct MemoryViewInfo
    {
        uint64_t size;
        uint8_t* cpuAddress;
        uint64_t gpuAddress;
        uint64_t alignment;
    };

    struct TextureViewInfo
    {
        uint64_t size;
        uint32_t width;
        uint32_t height;
        uint64_t alignment;
    };

    // Descriptions
    struct ColorClear
    {
        std::array<float, 4> value;
    };

    struct DepthStencilClear
    {
        float depth;
        uint32_t stencil;
    };

    using ClearValue = std::variant<ColorClear, DepthStencilClear>;

    struct Size
    {
        uint32_t width;
        uint32_t height;
    };

    struct MemoryViewDesc
    {
        uint64_t size;
        bool cpuVisible;
        bool sparseResident;
    };

    struct TextureViewDesc
    {
        uint32_t width;
        uint32_t height;
        uint32_t depth;
        Format format;
        uint32_t mipCount;
        uint32_t layerCount;
        bool isCubeMap;
        bool cpuVisible;
        bool sparseResident;
    };

    struct RenderTargetDesc
    {
        uint32_t width;
        uint32_t height;
        RenderTargetType type;
        ClearValue defaultClearValue;
        bool cpuVisible;
    };

    struct SamplerDesc
    {
        Filter magFilter;
        Filter minFilter;
        Filter mipmap;
        SamplerAddressMode addressModeU;
        SamplerAddressMode addressModeV;
        SamplerAddressMode addressModeW;
        float anisotropy;
        bool depthCompare;
    };

    struct ShaderBinaryDesc
    {
        std::span<uint32_t> bytecode;
    };

    struct MeshShadingPipelineDesc
    {
        bool fragmentShadingRate;
        std::optional<std::string_view> taskEntryPoint;
        std::string_view meshEntryPoint;
        std::string_view fragEntryPoint;
        std::optional<ShaderBinary>  taskShaderBinary;
        ShaderBinary  meshShaderBinary;
        ShaderBinary  fragShaderBinary;
        std::span<Format> colorAttachmentFormats;
        std::optional<Format> depthStencilAttachmentFormat;
        DescriptorTable  descriptorTable;
    };

    struct PrimitiveShadingPipelineDesc
    {
        bool fragmentShadingRate;
        std::string_view vertEntryPoint;
        std::string_view fragEntryPoint;
        ShaderBinary  vertShaderBinary;
        ShaderBinary  fragShaderBinary;
        std::span<Format> colorAttachmentFormats;
        std::optional<Format> depthStencilAttachmentFormat;
        DescriptorTable  descriptorTable;
    };

    struct ComputePipelineDesc
    {
        std::string_view compEntryPoint;
        ShaderBinary  compShaderBinary;
        DescriptorTable  descriptorTable;
    };

    struct DescriptorTableDesc
    {
        uint32_t sampledImageDescriptorCount;
        uint32_t samplerDescriptorCount;
        uint32_t storageImageDescriptorCount;
    };

    struct IndirectCommandListDesc
    {
        IndirectType type;
        uint32_t maxCount;
        uint32_t userDataSize;
    };

    struct SwapchainDesc
    {
        bool clipped;
        bool requestAlpha;
        void* windowPtr;
        void* applicationPtr;
        ColorClear targetColor;
    };

    struct BarrierDesc
    {
        PipelineAccess srcAccess;
        PipelineStage srcStage;
        PipelineAccess dstAccess;
        PipelineStage dstStage;
    };

    struct AttachmentDesc
    {
        TextureView renderTarget;
        LoadOp loadOp;
        BlendMode blendMode;
    };

    struct RenderPassDesc
    {
        uint32_t width, height;
        std::span<const AttachmentDesc> colorAttachments;
        std::optional<const AttachmentDesc> depthStencilAttachment;
        std::optional<uint32_t> presentAttachmentIdx;
    };

    struct DeviceDesc
    {
        bool preferDedicated;
        bool requestValidationLayers;
    };

    struct CommandAllocatorDesc
    {
        QueueType queueType;
    };

    struct QueryHeapDesc
    {
        PipelineBindPoint bindPoint;
        uint32_t maxQueryCount;
    };

    struct Device;
    struct CommandBuffer;

    struct CommandBufferSubmitDesc
    {
        QueueType queueType;
        std::span<std::span<CommandBuffer>> commandBuffers;
        std::optional<Swapchain> presentSwapchain;
    };

    struct PushResourceDescriptorsDesc
    {
        std::span<const std::pair<uint32_t, TextureView>> sampledTextures;
        std::span<const std::pair<uint32_t, Sampler>> samplers;
        std::span<const std::pair<uint32_t, TextureView>> storageTextures;
        DescriptorTable  descriptorTable;
    };

    struct ClearTextureDesc
    {
        TextureView texture;
        ColorClear color;
        uint32_t baseLevel, levelCount, baseLayer, layerCount;
    };

    struct MemoryToMemoryCopy
    {
        MemoryView srcMemory;
        MemoryView dstMemory;
        uint64_t size;
        uint32_t srcOffset;
        uint32_t dstOffset;
    };

    struct MemoryToTextureCopy
    {
        MemoryView srcMemory;
        TextureView dstTexture;
        uint32_t srcOffset;
        uint32_t mipmapLevel;
        uint32_t layerBaseLevel;
        uint32_t layerCount;
        uint32_t x, y, width, height;
    };

    struct TextureToMemoryCopy
    {
        TextureView srcTexture;
        MemoryView dstMemory;
        uint32_t mipmapLevel;
        uint32_t layerBaseLevel;
        uint32_t layerCount;
        uint32_t x, y, width, height;
        uint32_t dstOffset;
    };

    struct TextureToTextureCopy
    {
        TextureView srcTexture;
        TextureView dstTexture;
        uint32_t srcLayer;
        uint32_t dstLayer;
        uint32_t srcX, srcY;
        uint32_t dstX, dstY;
        uint32_t width, height;
    };

    struct PushAllocationBinding
    {
        MemoryView memory;
        uint64_t byteOffset = 0;

        PushAllocationBinding(MemoryView m) : memory(m) {}
        PushAllocationBinding(MemoryView m, uint64_t offset) : memory(m), byteOffset(offset) {}
    };

    struct PushAllocationsDesc
    {
        std::span<const PushAllocationBinding> allocations;
        DescriptorTable descriptorTable;
    };
    
    struct QueryRecord
    {
        QueryHeap query;
        uint32_t index;
    };

    struct ExecuteIndirectDesc
    {
        IndirectCommandList indirectCommandList;
        uint32_t offset;
        uint32_t maxDrawCount;
        std::optional<QueryRecord> query = std::nullopt;
    };

    struct SparseMemoryBind
    {
        MemoryView srcMemory;
        uint32_t srcOffset;
        uint32_t dstOffset;
    };

    struct SparseTextureBind
    {
        uint32_t dstTileCoordX;
        uint32_t dstTileCoordY;
        uint32_t dstTileCountX;
        uint32_t dstTileCountY;
        MemoryView srcMemory;
        uint32_t srcOffset;
    };

    struct QueryResults
    {
        double ellapsedTime; // nanoseconds
        uint64_t computeShaderInvocations;
        uint64_t vertexShaderInvocations;
        uint64_t taskShaderInvocations;
        uint64_t meshShaderInvocations;
        uint64_t clippingInvocations;
        uint64_t clippingPrimitives;
        uint64_t fragmentShaderInvocations;
    };

    struct DeviceImpl;
    struct CommandBufferImpl { DeviceImpl* device; uint64_t handle; std::optional<TextureView> currentPresentTarget; };

    struct Device {
    private:
        DeviceImpl* impl = nullptr;
    public:
        Device() noexcept = default;
        explicit Device(const DeviceDesc& desc);

        ~Device();

        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;

        Device(Device&&) noexcept;
        Device& operator=(Device&&) noexcept;

        void Create(const DeviceDesc&);
        void Destroy() noexcept;
        [[nodiscard]] bool IsValid() const noexcept { return impl != nullptr; }

        void WaitFor(QueueType);
        void WaitFor(WaitToken);

        auto SupportMeshShader() -> bool;
        auto SupportNeuralShading() -> bool;
        auto SupportNeuralShadingNV() -> bool;
        auto SupportRayTracing() -> bool;
        auto SupportRayTracingNV() -> bool;
        auto SupportFragmentShadingRate() -> bool;
        auto QueryPreferredThreadCount() -> uint32_t;

        // MemoryView
        auto CreateMemoryView(const MemoryViewDesc&) -> MemoryView;
        void Destroy(MemoryView);

        // TextureView
        auto CreateTextureView(const TextureViewDesc&) -> TextureView;
        auto CreateTextureView(const RenderTargetDesc&) -> TextureView;
        void Destroy(TextureView);

        auto GetMemoryViewInfo(MemoryView) const -> MemoryViewInfo;
        auto GetResourceInfo(TextureView) const -> TextureViewInfo;

        // Sampler 
        auto CreateSampler(const SamplerDesc&) -> Sampler;
        void Destroy(Sampler);

        // Shader Binary 
        auto CreateShader(const ShaderBinaryDesc&) -> ShaderBinary;
        void Destroy(ShaderBinary);

        // Pipeline 
        auto CreatePipeline(const PrimitiveShadingPipelineDesc&) -> Pipeline;
        auto CreatePipeline(const MeshShadingPipelineDesc&) -> Pipeline;
        auto CreatePipeline(const ComputePipelineDesc&) -> Pipeline;
        void Destroy(Pipeline);

        // Descriptor Table
        auto CreateDescriptorTable(const DescriptorTableDesc&) -> DescriptorTable;
        void Destroy(DescriptorTable);

        void PushResourceDescriptors(const PushResourceDescriptorsDesc&);

        // Indirect Set
        auto CreateIndirectCommandList(const IndirectCommandListDesc&) -> IndirectCommandList;
        void Destroy(IndirectCommandList);

        auto GetIndirectCommandListView(IndirectCommandList) -> MemoryView;

        // Swapchain
        auto CreateSwapchain(const SwapchainDesc&) -> Swapchain;
        void Destroy(Swapchain);

        auto NextFrame(Swapchain, uint32_t desiredWidth, uint32_t desiredHeight) -> Size;
        void DisplayFrame(Swapchain);
        auto GetRenderTargetFormat(Swapchain) -> Format;
        auto GetCurrentRenderTarget(Swapchain) const -> TextureView;
        auto GetFrameCount(Swapchain) -> uint32_t;

        // Command Allocator
        auto CreateCommandAllocator(const CommandAllocatorDesc&) -> CommandAllocator;
        void Destroy(CommandAllocator);

        void Reset(CommandAllocator);
        auto AllocateCommandBuffer(CommandAllocator) -> CommandBuffer;

        void Submit(const CommandBufferSubmitDesc&);
        [[nodiscard]] auto SubmitAsync(const CommandBufferSubmitDesc&) -> WaitToken;

        // Query Heap
        auto CreateQueryHeap(const QueryHeapDesc&) -> QueryHeap;
        void Destroy(QueryHeap);

        auto GetResult(QueryHeap, PipelineType, uint32_t index) -> QueryResults;

        // sparse resources
        [[nodiscard]] auto SparseBindAsync(QueueType, MemoryView, std::span<const SparseMemoryBind>) -> WaitToken;
        [[nodiscard]] auto SparseBindAsync(QueueType, TextureView, std::span<const SparseTextureBind>) -> WaitToken;
        [[nodiscard]] auto SparseBindAsync(QueueType queue, MemoryView view, std::initializer_list<SparseMemoryBind> binds) -> WaitToken { return SparseBindAsync(queue, view, binds); }
        [[nodiscard]] auto SparseBindAsync(QueueType queue, TextureView view, std::initializer_list<SparseTextureBind> binds) -> WaitToken { return SparseBindAsync(queue, view, binds); }

        [[nodiscard]] auto GetImplementation() noexcept -> DeviceImpl* { return impl; }
    };

    struct CommandBuffer
    {
    private:
        friend class Device;
        CommandBufferImpl impl;
        explicit CommandBuffer(CommandBufferImpl cmdImpl) : impl(cmdImpl) {}
    public:

        void MemoryCopy(const MemoryToMemoryCopy&);
        void MemoryCopy(const MemoryToTextureCopy&);
        // Copy from offset[x,y], range[width, height] of the TextureView to the start of the buffer
        void MemoryCopy(const TextureToMemoryCopy&);
        void MemoryCopy(const TextureToTextureCopy&);
        void Fill(MemoryView view, uint32_t offset, uint32_t value, uint32_t count);

        void ClearTexture(const ClearTextureDesc&);

        void BeginRendering(const RenderPassDesc&);
        void EndRendering();

        void BindPipeline(Pipeline);
        void BindDescriptorTable(DescriptorTable, PipelineBindPoint);
        void PushAllocations(const PushAllocationsDesc&);

        void Draw(uint32_t vertexCount, uint32_t instanceCount, std::optional<QueryRecord> = std::nullopt);
        void DrawMesh(uint32_t x, uint32_t y, uint32_t z, std::optional<QueryRecord> = std::nullopt);
        void ExecuteIndirect(const ExecuteIndirectDesc&);
        void Dispatch(uint32_t x, uint32_t y, uint32_t z, std::optional<QueryRecord> = std::nullopt);

        void Barrier(std::span<const BarrierDesc> barriers);
        void Barrier(std::initializer_list<BarrierDesc> barriers) { Barrier(std::span(barriers.begin(), barriers.end())); }

        void ResetCount(IndirectCommandList);
        void ResetQueryHeap(QueryHeap);

        [[nodiscard]] auto GetImplementation() noexcept -> CommandBufferImpl* { return &impl; }
    };
}
#endif // LETTUCE_CORE_API_HPP