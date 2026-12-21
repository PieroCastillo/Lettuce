// standard headers
#include <array>
#include <string>
#include <stdexcept>

// project headers
#include "Lettuce/helper.hpp"
#include "Lettuce/Core/api.hpp"
#include "Lettuce/Foundations/Loader.hpp"
#include "Lettuce/Rendering/Environment/SkyboxPass.hpp"

using namespace Lettuce::Core;
using namespace Lettuce::Rendering;
using namespace Lettuce::Rendering::Environment;

SkyboxPass::SkyboxPass(const SkyboxPassDesc& desc)
{
    Create(desc);
}

SkyboxPass::~SkyboxPass()
{
    Destroy();
}

SkyboxPass::SkyboxPass(SkyboxPass&& other) noexcept
    : BasePass(std::exchange(other.m_device, nullptr), std::move(other.m_descriptorTable)),
    pPass(std::move(other.pPass))
{
}

SkyboxPass& SkyboxPass::operator=(SkyboxPass&& other) noexcept
{
    if (this != &other)
    {
        Destroy();

        m_device = std::exchange(other.m_device, nullptr);
        m_descriptorTable = std::move(other.m_descriptorTable);

        pPass = std::move(other.pPass);
    }

    return *this;
}

void SkyboxPass::Create(const SkyboxPassDesc& desc)
{
    if (m_device)
        throw std::logic_error("SkyboxPass::Create cannot be called from initizalized Device.");

    m_device = &desc.device;
    m_descriptorTable = desc.descriptorTable;

    try
    {
        // load spv
        auto path = std::string("./shaders/Environment/SkyboxPass.spv");
        auto shader = Loader::LoadSpirv(m_device, path);

        auto formats = std::array{ desc.colorOutputFormat };

        PrimitiveShadingPipelineDesc pipelineDesc = {
            .fragmentShadingRate = false,
            .vertEntryPoint = "vertMain",
            .fragEntryPoint = "fragMain",
            .vertShaderBinary = shader,
            .fragShaderBinary = shader,
            .colorAttachmentFormats = formats,
            .descriptorTable = desc.descriptorTable,
        };
        pPass = m_device->CreatePipeline(pipelineDesc);

        m_device->Destroy(shader);
    }
    catch (...)
    {
        throw;
    }
}

void SkyboxPass::Destroy()
{
    if (!m_device)
        return;

    m_device->Destroy(pPass);

    m_device = nullptr;
    m_descriptorTable = {};
    pPass = {};
}

void SkyboxPass::Record(CommandBuffer& cmd, const SkyboxPassRecordDesc& desc)
{
    AttachmentDesc colorAttachments[1] = {
    {
        .renderTarget = desc.rtColorOutput,
        .loadOp = LoadOp::None,
    }
    };

    RenderPassDesc renderPassDesc = {
        .width = desc.fbWidth,
        .height = desc.fbHeight,
        .colorAttachments = std::span(colorAttachments),
        .presentAttachmentIdx = 0,
    };

    auto allocs = std::array<PushAllocationBinding, 1> {
        desc.sceneViewData.getView(),
    };

    PushAllocationsDesc pushAllocs = {
        .allocations = allocs,
        .descriptorTable = m_descriptorTable,
    };

    cmd.BeginRendering(renderPassDesc);

    cmd.BindPipeline(pPass);
    cmd.BindDescriptorTable(m_descriptorTable, PipelineBindPoint::Graphics);
    cmd.PushAllocations(pushAllocs);
    cmd.Draw(3, 1);

    cmd.EndRendering();
}