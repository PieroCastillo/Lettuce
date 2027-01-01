// standard headers
#include <iostream>
#include <fstream>
#include <memory>
#include <memory_resource>
#include <span>
#include <vector>

// project headers
#include "Lettuce/helper.hpp"
#include "Lettuce/Core/api.hpp"
#include "Lettuce/Foundations/api.hpp"
#include "Lettuce/Quimera/SurfaceImpl.hpp"
#include "Lettuce/Quimera/api.hpp"

using namespace Lettuce::Quimera;
using namespace Lettuce::Core;

void SurfaceImpl::Create(const SurfaceDesc& desc)
{
    pDevice = &desc.device;

    // initialize vectors and Gpu buffers
    surfaceData = GpuUniquePtr<SurfaceData>(desc.device);
    vDrawCommands.reserve(desc.maxDrawCommands);
    vGlyphInstances.reserve(desc.maxGlyphInstances);
    // same count as layouts
    vScratchTransforms = GpuStorageVector<float3x3>(desc.device, desc.maxDrawCommands);
    vScratchInvTransforms = GpuStorageVector<float3x3>(desc.device, desc.maxDrawCommands);

    bDrawCommands = GpuMappedVector<DrawCommand>(*pDevice, desc.maxDrawCommands);
    bGlyphInstance = GpuMappedVector<GlyphInstanceStorage>(*pDevice, desc.maxGlyphInstances);
    bLayouts = GpuPoolAllocator<TransformStorage>(*pDevice, desc.maxDrawCommands);
    bImplicitGeometry = GpuPoolAllocator<ImplicitGeometryStorage>(*pDevice, desc.maxImplicitGeometries);
    bGlyphGeometry = GpuPoolAllocator<GlyphGeometryStorage>(*pDevice, desc.maxGlyphInstances);
    bSolidColorBrush = GpuPoolAllocator<SolidColorBrushStorage>(*pDevice, desc.maxBrushes);
    bRevealBrush = GpuPoolAllocator<RevealBrushStorage>(*pDevice, desc.maxBrushes);

    dtSurface = pDevice->CreateDescriptorTable({ 10000, 10, 10000 });

    auto path = std::string("./shaders/Quimera/comp.surface.spv");
    auto shaderBin = Lettuce::Foundations::Loader::LoadSpirv(pDevice, path);

    // pPreprocess = pDevice->CreatePipeline({ "preprocessMain", shaderBin, dtSurface });

    auto formats = std::array{ desc.colorOutputFormat, Format::Atomic_R32_UInt };
    PrimitiveShadingPipelineDesc graphicsDesc = {
        .fragmentShadingRate = false,
        .vertEntryPoint = "vertMain",
        .fragEntryPoint = "fragMain",
        .vertShaderBinary = shaderBin,
        .fragShaderBinary = shaderBin,
        .colorAttachmentFormats = formats,
        .descriptorTable = dtSurface,
    };
    pRasterCommands = pDevice->CreatePipeline(graphicsDesc);

    pDevice->Destroy(shaderBin);

    // sampler config
    samplerDefault = pDevice->CreateSampler({
        Filter::Linear, Filter::Linear, Filter::Linear,
        SamplerAddressMode::Repeat,  SamplerAddressMode::Repeat,  SamplerAddressMode::Repeat,
        1.0f, false });
    samplerSdf = pDevice->CreateSampler({
        Filter::Linear, Filter::Linear, Filter::Nearest,
        SamplerAddressMode::ClampToEdge,  SamplerAddressMode::ClampToEdge,  SamplerAddressMode::ClampToEdge,
        1.0f, false });

    std::array<std::pair<uint32_t, Sampler>, 2> samplers;
    samplers[0] = { 0, samplerDefault };
    samplers[1] = { 1, samplerSdf };

    // push texture descriptors
    PushResourceDescriptorsDesc pushDesc = {
        .samplers = std::span(samplers),
        .descriptorTable = dtSurface,
    };
    pDevice->PushResourceDescriptors(pushDesc);

    auto error = FT_Init_FreeType(&fontLib);
    DebugAssert(error == FT_Err_Ok, "FreeType Error");
}

void SurfaceImpl::Destroy()
{
    FT_Done_FreeType(fontLib);

    pDevice->Destroy(samplerSdf);
    pDevice->Destroy(samplerDefault);

    pDevice->Destroy(pRasterCommands);
    //pDevice->Destroy(pPreprocess);

    pDevice->Destroy(dtSurface);

    bRevealBrush.reset();
    bSolidColorBrush.reset();
    bGlyphGeometry.reset();
    bGlyphInstance.reset();
    bImplicitGeometry.reset();
    bLayouts.reset();
    bDrawCommands.reset();
}