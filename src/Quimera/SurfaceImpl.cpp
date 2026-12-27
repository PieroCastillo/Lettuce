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
#include "Lettuce/Quimera/SurfaceImpl.hpp"
#include "Lettuce/Quimera/api.hpp"

using namespace Lettuce::Quimera;
using namespace Lettuce::Core;

void SurfaceImpl::Create(const SurfaceDesc& desc)
{
    pDevice = &desc.device;
    m_startTime = std::chrono::steady_clock::now();

    std::vector<uint32_t> shadersBuffer;
    auto path = std::string("./shaders/Quimera/comp.surface.spv");
    auto shadersFile = std::ifstream(path, std::ios::ate | std::ios::binary);
    if (!shadersFile) throw std::runtime_error(path + " does not exist");
    auto fileSize = (uint32_t)shadersFile.tellg();
    shadersBuffer.resize(fileSize / sizeof(uint32_t));
    shadersFile.seekg(0);
    shadersFile.read((char*)shadersBuffer.data(), fileSize);

    // initialize buffers / memory views
    surfaceData = GpuUniquePtr<SurfaceData>(desc.device);
    // same count as layouts
    vScratchTransforms = GpuStorageVector<float3x3>(desc.device, desc.maxDrawCommands);
    vScratchInvTransforms = GpuStorageVector<float3x3>(desc.device, desc.maxDrawCommands);

    bDrawCommands = GpuMappedVector<DrawCommand>(*pDevice, desc.maxDrawCommands);
    bGlyphInstance = GpuMappedVector<GlyphInstanceStorage>(*pDevice, desc.maxGlyphInstances);
    bLayouts = GpuPoolAllocator<TransformStorage>(*pDevice, desc.maxDrawCommands);
    bImplicitGeometry = GpuPoolAllocator<ImplicitGeometryStorage>(*pDevice, desc.maxImplicitGeometries);
    bGlyphGeometry = GpuPoolAllocator<GlyphGeometryStorage>(*pDevice, desc.maxGlyphInstances);
    bSolidColorBrush = GpuPoolAllocator<SolidColorBrushStorage>(*pDevice, desc.maxBrushes);

    dtSurface = pDevice->CreateDescriptorTable({ 10000, 10, 10000 });

    auto shaderBin = pDevice->CreateShader({ shadersBuffer });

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

    bSolidColorBrush.reset();
    bGlyphGeometry.reset();
    bGlyphInstance.reset();
    bImplicitGeometry.reset();
    bLayouts.reset();
    bDrawCommands.reset();
}