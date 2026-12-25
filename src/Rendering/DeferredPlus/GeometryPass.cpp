// standard headers
#include <array>
#include <memory_resource>
#include <string>
#include <stdexcept>

// project headers
#include "Lettuce/helper.hpp"
#include "Lettuce/Core/api.hpp"
#include "Lettuce/Foundations/Loader.hpp"
#include "Lettuce/Rendering/DeferredPlus/GeometryPass.hpp"

using namespace Lettuce::Core;
using namespace Lettuce::Rendering;
using namespace Lettuce::Rendering::DeferredPlus;

GeometryPass::GeometryPass(const GeometryPassDesc& desc)
{
    Create(desc);
}

GeometryPass::~GeometryPass()
{
    Destroy();
}

GeometryPass::GeometryPass(GeometryPass&& other) noexcept
    : BasePass(std::exchange(other.m_device, nullptr), std::move(other.m_descriptorTable)),
    m_maxInstancedClusters(std::move(other.m_maxInstancedClusters)),
    pRecordBuild(std::move(other.pRecordBuild)),
    pPass(std::move(other.pPass)),
    m_indirect(std::move(other.m_indirect)),
    m_indirectCommands(std::move(other.m_indirectCommands)),
    m_records(std::move(other.m_records)),
    m_recordHeaderAddr(std::move(other.m_recordHeaderAddr))
{
}

GeometryPass& GeometryPass::operator=(GeometryPass&& other) noexcept
{
    if (this != &other)
    {
        Destroy();

        m_device = std::exchange(other.m_device, nullptr);
        m_descriptorTable = std::move(other.m_descriptorTable);
        m_maxInstancedClusters = std::move(other.m_maxInstancedClusters);

        pRecordBuild = std::move(other.pRecordBuild);
        pCulling = std::move(other.pCulling);
        pPass = std::move(other.pPass);
        m_indirect = std::move(other.m_indirect);
        m_indirectCommands = std::move(other.m_indirectCommands);
        m_records = std::move(other.m_records);
        m_recordHeaderAddr = std::move(other.m_recordHeaderAddr);
    }

    return *this;
}

/*
struct DrawRecordStorage
{
    uint32_t recordCount;
    uint32_t capacity;
    DrawRecord records[];
};
*/
void GeometryPass::Create(const GeometryPassDesc& desc)
{
    if (m_device)
        throw std::logic_error("GeometryPass::Create cannot be called from initizalized Device.");

    m_device = &desc.device;
    m_descriptorTable = desc.descriptorTable;
    m_maxInstancedClusters = desc.maxInstancedClusters;

    try
    {
        // load spv
        auto path = std::string("./shaders/DeferredPlus/GeometryPass.spv");
        auto shader = Loader::LoadSpirv(m_device, path);

        auto formats = std::array{ Format::Raw_RGBA32_SFloat, Format::Atomic_R32_UInt };

        ComputePipelineDesc compDesc = {
            .compEntryPoint = "buildDrawRecordsMain",
            .compShaderBinary = shader,
            .descriptorTable = desc.descriptorTable,
        };
        pRecordBuild = m_device->CreatePipeline(compDesc);

        compDesc.compEntryPoint = "buildCommandsMain";
        pCulling = m_device->CreatePipeline(compDesc);

        PrimitiveShadingPipelineDesc pipelineDesc = {
            .fragmentShadingRate = false,
            .vertEntryPoint = "vertMain",
            .fragEntryPoint = "fragMain",
            .vertShaderBinary = shader,
            .fragShaderBinary = shader,
            .colorAttachmentFormats = formats,
            .depthStencilAttachmentFormat = Format::Universal_Depth_D32_SFloat,
            .descriptorTable = desc.descriptorTable,
        };
        pPass = m_device->CreatePipeline(pipelineDesc);
        m_indirect = m_device->CreateIndirectCommandList({ IndirectType::Draw, desc.maxInstancedClusters, 0 });
        m_indirectCommands = m_device->GetIndirectCommandListView(m_indirect);

        auto size = (2 * sizeof(uint32_t)) + (sizeof(DrawRecord) * desc.maxInstancedClusters);
        m_records = m_device->CreateMemoryView({ size, true });

        m_recordHeaderAddr = m_device->GetMemoryViewInfo(m_records).cpuAddress;
        ((uint32_t*)m_recordHeaderAddr)[1] = desc.maxInstancedClusters; // capacity

        m_device->Destroy(shader);
    }
    catch (...)
    {
        throw;
    }
}

void GeometryPass::Destroy()
{
    if (!m_device)
        return;

    m_device->Destroy(m_records);
    m_device->Destroy(m_indirect);
    m_device->Destroy(pPass);
    m_device->Destroy(pCulling);
    m_device->Destroy(pRecordBuild);

    m_device = nullptr;
    m_descriptorTable = {};
    m_maxInstancedClusters = 0;
    pRecordBuild = {};
    pCulling = {};
    pPass = {};
    m_indirect = {};
    m_indirectCommands = {};
    m_records = {};
    m_recordHeaderAddr = {};
}

void GeometryPass::Record(CommandBuffer& cmd, const GeometryPassRecordDesc& desc)
{
    BarrierDesc bCompComp = {
        .srcAccess = PipelineAccess::Write,
        .srcStage = PipelineStage::ComputeShader,
        .dstAccess = PipelineAccess::Read,
        .dstStage = PipelineStage::ComputeShader,
    };

    BarrierDesc bClearClear = {
        .srcAccess = PipelineAccess::Write,
        .srcStage = PipelineStage::Clear,
        .dstAccess = PipelineAccess::Write,
        .dstStage = PipelineStage::Clear,
    };

    BarrierDesc bClearComp = {
        .srcAccess = PipelineAccess::Write,
        .srcStage = PipelineStage::Clear,
        .dstAccess = PipelineAccess::Read,
        .dstStage = PipelineStage::ComputeShader,
    };

    BarrierDesc bCompInd = {
        .srcAccess = PipelineAccess::Write,
        .srcStage = PipelineStage::ComputeShader,
        .dstAccess = PipelineAccess::Read,
        .dstStage = PipelineStage::DrawIndirect | PipelineStage::VertexShader,
    };

    AttachmentDesc colorAttachments[2] = {
    {
        .renderTarget = desc.rtColorOutput,
        .loadOp = desc.clearColorOutput ? LoadOp::Clear : LoadOp::Load,
    },
    {
        .renderTarget = desc.rtPick,
        .loadOp = LoadOp::Load,
    }
    };
    AttachmentDesc depthAttachment = {
        .renderTarget = desc.rtDepth,
        .loadOp = LoadOp::Clear,
    };

    RenderPassDesc renderPassDesc = {
        .width = desc.fbWidth,
        .height = desc.fbHeight,
        .colorAttachments = std::span(colorAttachments),
        .depthStencilAttachment = depthAttachment,
    };
    std::array<std::byte, sizeof(PushAllocationBinding) * 9> buffer;
    std::pmr::monotonic_buffer_resource pool{ buffer.data(), buffer.size() };
    auto allocs = std::pmr::vector<PushAllocationBinding>{ {
        desc.sceneViewData.getView(),
        m_indirectCommands,
        desc.positions.getView(),
        desc.normals.getView(),
        desc.indices.getView(),
        desc.clusters.getView(),
        desc.meshes.getView(),
        desc.instances.getView(),
        m_records,
    }, &pool };

    PushAllocationsDesc pushAllocs = {
        .allocations = allocs,
        .descriptorTable = m_descriptorTable,
    };

    constexpr uint32_t computeNumThreadsX = 32;
    uint32_t instancesGroupCountX = (desc.instances.size() + computeNumThreadsX - 1) / computeNumThreadsX;
    uint32_t recordsGroupCountX = (m_maxInstancedClusters + computeNumThreadsX - 1) / computeNumThreadsX;

    cmd.Fill(m_records, 0, 0, 1); // drawRecordStorage.size = 0
    cmd.Barrier({ bClearClear });
    cmd.Fill(m_records, 4, m_maxInstancedClusters, 1); // drawRecordStorage.capacity = m_maxInstancedClusters
    cmd.Fill(m_indirectCommands, 0, 0, 1); // drawCmdStorage.size = 0
    
    cmd.Barrier({ bClearComp });

    cmd.BindPipeline(pRecordBuild);
    cmd.BindDescriptorTable(m_descriptorTable, PipelineBindPoint::Compute);
    cmd.PushAllocations(pushAllocs);
    cmd.Dispatch(instancesGroupCountX, 1, 1);

    cmd.Barrier({ bCompComp });

    cmd.BindPipeline(pCulling);
    cmd.BindDescriptorTable(m_descriptorTable, PipelineBindPoint::Compute);
    cmd.PushAllocations(pushAllocs);
    cmd.Dispatch(recordsGroupCountX, 1, 1);

    cmd.Barrier({ bCompInd });

    cmd.BeginRendering(renderPassDesc);
    cmd.BindPipeline(pPass);
    cmd.BindDescriptorTable(m_descriptorTable, PipelineBindPoint::Graphics);
    cmd.PushAllocations(pushAllocs);
    cmd.ExecuteIndirect({ m_indirect, 0, m_maxInstancedClusters });
    cmd.EndRendering();
}