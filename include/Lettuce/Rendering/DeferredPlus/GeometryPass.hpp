/*
Created by @PieroCastillo on 2026-12-14
*/
#ifndef LETTUCE_RENDERING_GEOMETRY_PASS_HPP
#define LETTUCE_RENDERING_GEOMETRY_PASS_HPP

#include "../../Core/api.hpp"
#include "../../Foundations/api.hpp"
#include "../BasePass.hpp"
#include "../types.hpp"

using namespace Lettuce::Foundations;

namespace Lettuce::Rendering::DeferredPlus
{
    struct GeometryPassDesc
    {
        Device& device;
        DescriptorTable descriptorTable;
        uint32_t maxInstancedClusters;
    };

    struct GeometryPassRecordDesc
    {
        uint32_t fbWidth;
        uint32_t fbHeight;
        // input
        GpuSpan<SceneViewData> sceneViewData;
        GpuSpan<float3> positions;
        GpuSpan<float3> normals;
        GpuSpan<uint8_t> indices;
        GpuSpan<ClusterStorage> clusters;
        GpuSpan<MeshStorage> meshes;
        GpuSpan<InstanceStorage> culledInstances;
        // output
        TextureView rtColorOutput; // FORMAT: Raw_RGBA32_SFloat
        TextureView rtDepth;
        TextureView rtPick; // FORMAT: Atomic_R32_UInt
        bool clearColorOutput = true;
    };

    class GeometryPass : public BasePass
    {
    private:
        Pipeline pRecordBuild;
        Pipeline pCulling;
        Pipeline pPass;
        IndirectCommandList m_indirect;
        MemoryView m_indirectCommands;
        MemoryView m_records;
        HostAddress m_recordHeaderAddr;
        uint32_t m_maxInstancedClusters;
    public:
        GeometryPass() noexcept = default;
        explicit GeometryPass(const GeometryPassDesc&);

        ~GeometryPass();

        GeometryPass(const GeometryPass&) = delete;
        GeometryPass& operator=(const GeometryPass&) = delete;

        GeometryPass(GeometryPass&&) noexcept;
        GeometryPass& operator=(GeometryPass&&) noexcept;

        void Create(const GeometryPassDesc&);
        void Destroy();

        void Record(CommandBuffer&, const GeometryPassRecordDesc&);
    };
};
#endif // LETTUCE_RENDERING_GEOMETRY_PASS_HPP