/*
Created by @PieroCastillo on 2026-05-29
*/
#ifndef LETTUCE_QUIMERA_SURFACE_IMPL_HPP
#define LETTUCE_QUIMERA_SURFACE_IMPL_HPP

// standard headers
#include <atomic>
#include <chrono>
#include <mutex>
#include <unordered_map>

// project headers
#include "../Core/api.hpp"
#include "../Core/ResourcePool.hpp"
#include "../Foundations/api.hpp"
#include "../Quimera/api.hpp"
#include "Channel.hpp"
#include "properties.hpp"
#include "typesAccessData.hpp"
#include "typesInternal.hpp"
#include "typesStorage.hpp"

// external headers
#include "freetype/freetype.h"
#include "harfbuzz/hb.h"

using namespace Lettuce::Foundations;

namespace Lettuce::Quimera
{
    struct SurfaceImpl
    {
        Device* pDevice = nullptr;

        DescriptorTable dtSurface;
        TextureRegistry sampledImgRegistry;

        Pipeline pPreprocess;
        Pipeline pRasterCommands;

        ResourcePool<Geometry, GeometryAccessData> geometries;
        ResourcePool<Font, FontAccessData> fonts;
        ResourcePool<Brush, BrushAccessData> brushes;
        ResourcePool<Layout, LayoutAccessData> layouts;

        GpuUniquePtr<SurfaceData> surfaceData;

        GpuStorageVector<float3x3> vScratchTransforms;
        GpuStorageVector<float3x3> vScratchInvTransforms;

        GpuMappedVector<DrawCommand> bDrawCommands;
        GpuMappedVector<GlyphInstanceStorage> bGlyphInstance;
        GpuPoolAllocator<TransformStorage> bLayouts;
        GpuPoolAllocator<ImplicitGeometryStorage> bImplicitGeometry;
        GpuPoolAllocator<GlyphGeometryStorage> bGlyphGeometry;
        GpuPoolAllocator<SolidColorBrushStorage> bSolidColorBrush;
        GpuPoolAllocator<RevealBrushStorage> bRevealBrush;

        std::vector<GlyphInstanceStorage> vGlyphInstances;
        std::vector<DrawCommand> vDrawCommands;

        Sampler samplerDefault;
        Sampler samplerSdf;
        TextureView twLastRenderTarget;

        // font manager
        FT_Library fontLib;

        void Create(const SurfaceDesc&);
        void Destroy();
    };
};
#endif // LETTUCE_QUIMERA_SURFACE_IMPL_HPP