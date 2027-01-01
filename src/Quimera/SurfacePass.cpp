// standard headers
#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <memory_resource>
#include <numbers>
#include <ranges>
#include <span>
#include <vector>

// project headers
#include "Lettuce/helper.hpp"
#include "Lettuce/Core/common.hpp"
#include "Lettuce/Core/api.hpp"
#include "Lettuce/Quimera/SurfaceImpl.hpp"
#include "Lettuce/Quimera/api.hpp"
#include "Lettuce/Quimera/properties.hpp"

using namespace Lettuce::Quimera;
using namespace Lettuce::Core;

SurfacePass::SurfacePass(Surface& surface) : surfPtr(&surface)
{
    m_start = clock::now();
    m_last = m_start;
}

void SurfacePass::Record(CommandBuffer& cmd, const SurfacePassRecordDesc& desc)
{
    auto* surfImpl = surfPtr->impl;

    // tick
    auto now = clock::now();
    auto nowSec = std::chrono::duration_cast<std::chrono::duration<float>>(now - m_start).count();
    auto deltaSec = std::chrono::duration_cast<std::chrono::duration<float>>(now - m_last).count();
    m_last = now;
    constexpr double WrapPeriod = 1000 * 2 * std::numbers::pi_v<double>;
    float shaderTime = static_cast<float>(std::fmod(nowSec, WrapPeriod));

    // sort commands by depth
    auto& drawCmds = surfImpl->vDrawCommands;
    std::ranges::stable_sort(drawCmds, std::ranges::less{}, &DrawCommand::zOrder);
    auto drawCmdCount = (uint32_t)drawCmds.size();

    auto& glyphInstances = surfImpl->vGlyphInstances;

    // avoid UB
    if (drawCmds.size() >= surfImpl->bDrawCommands.capacity())
        return;

    // copy commands
    memcpy(surfImpl->bDrawCommands.data(), drawCmds.data(), drawCmds.size() * sizeof(DrawCommand));
    memcpy(surfImpl->bGlyphInstance.data(), glyphInstances.data(), glyphInstances.size() * sizeof(GlyphInstanceStorage));

    // clear immediate render info for the next frame
    surfImpl->vDrawCommands.clear();
    surfImpl->vGlyphInstances.clear();

    // set render target
    // if (surfImpl->twLastRenderTarget != desc.rtColorOutput) [[likely]]
    // {
    //     auto stgTextures = std::array{
    //         std::make_pair(0u, desc.rtColorOutput),
    //     };
    //     PushResourceDescriptorsDesc pushResDesc = {
    //         .storageTextures = std::span(stgTextures),
    //         .descriptorTable = surfImpl->dtSurface,
    //     };
    //     surfImpl->pDevice->PushResourceDescriptors(pushResDesc);

    //     surfImpl->twLastRenderTarget = desc.rtColorOutput;
    // }

    // set width & height
    *(surfImpl->surfaceData) = SurfaceData{
        .width = static_cast<uint32_t>(desc.renderArea.w),
        .height = static_cast<uint32_t>(desc.renderArea.h),
        .drawCommandCount = drawCmdCount,
        .layoutCount = (uint32_t)(surfImpl->bLayouts.size() / sizeof(TransformStorage)),
        .mouse = { desc.currentMousePos, desc.lastPressedMousePos },
        .vTime = { shaderTime, deltaSec, std::sinf(nowSec), std::cos(nowSec) },
    };

    std::array<std::byte, sizeof(PushAllocationBinding) * 9> buffer;
    std::pmr::monotonic_buffer_resource pool{ buffer.data(), buffer.size() };
    auto allocs = std::pmr::vector<PushAllocationBinding>{ {
        surfImpl->surfaceData.getView(),
        surfImpl->vScratchTransforms.getView(),
        surfImpl->vScratchInvTransforms.getView(),
        surfImpl->bDrawCommands.getView(),
        surfImpl->bGlyphInstance.getView(),
        surfImpl->bLayouts.getView(),
        surfImpl->bImplicitGeometry.getView(),
        surfImpl->bGlyphGeometry.getView(),
        surfImpl->bSolidColorBrush.getView(),
        surfImpl->bRevealBrush.getView(),
    }, &pool };

    BarrierDesc bCompVert[] = { {
        .srcAccess = PipelineAccess::Write,
        .srcStage = PipelineStage::ComputeShader,
        .dstAccess = PipelineAccess::Read,
        .dstStage = PipelineStage::VertexShader,
    }, };

    AttachmentDesc colorAttachment[2] = { {
        .renderTarget = desc.rtColorOutput,
        .loadOp = desc.rtLoadOp,
        .blendMode = BlendMode::StandardAlphaBlending,
    },
    {
        .renderTarget = desc.rtPick,
        .loadOp = LoadOp::Load,
        .blendMode = BlendMode::None, // why you want to blend??? it makes no sense
    } };
    AttachmentDesc depthAttachment = {
        .renderTarget = desc.rtDepth,
        .loadOp = LoadOp::Clear,
    };

    RenderPassDesc renderPassDesc = {
        .width = desc.renderArea.w,
        .height = desc.renderArea.h,
        .colorAttachments = std::span(colorAttachment),
        .depthStencilAttachment = depthAttachment,
        .presentAttachmentIdx = 0,
    };

    // cmd->BindDescriptorTable(surfImpl->dtSurface, PipelineBindPoint::Compute);
    // cmd->BindPipeline(surfImpl->pPreprocess);
    // cmd->PushAllocations({ allocs, surfImpl->dtSurface });
    // cmd->Dispatch(((drawCmdCount + 31) / 32), 1, 1);

    // cmd->Barrier(bCompVert);

    cmd.BeginRendering(renderPassDesc);
    cmd.BindDescriptorTable(surfImpl->dtSurface, PipelineBindPoint::Graphics);
    cmd.BindPipeline(surfImpl->pRasterCommands);
    cmd.PushAllocations({ allocs, surfImpl->dtSurface });
    cmd.Draw(6, drawCmdCount);
    cmd.EndRendering();
}