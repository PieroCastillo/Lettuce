/*
Created by @PieroCastillo on 2026-10-25
*/
#ifndef LETTUCE_QUIMERA_TYPES_ACCESS_DATA_HPP
#define LETTUCE_QUIMERA_TYPES_ACCESS_DATA_HPP

// standard headers
#include <memory>
#include <unordered_map>
#include <utility>

// project headers
#include "../Core/basicTypes.hpp"

// external headers
#include "freetype/freetype.h"
#include "harfbuzz/hb.h"

namespace Lettuce::Quimera
{
    struct SurfaceData
    {
        uint32_t width;
        uint32_t height;
        uint32_t drawCommandCount;
        uint32_t layoutCount;
        float4 mouse; // current X, current Y, last X, last Y
        float4 vTime; // linear time, delta time, sinTime, cosTime
    };

    struct GeometryAccessData
    {
        uint32_t geometryIdx;
        uint32_t geometryHeapIdx;
    };

    struct GlyphAccessData
    {
        TextureView texture;
        uint32_t descriptorIdx;
        uint32_t storageIdx;
    };

    struct FontAccessData
    {
        std::unique_ptr<uint8_t[]> fontData;
        FT_Face fontFace;
        hb_font_t* hbFont;
        // key: glyphID, data: TextureView | DescriptorIdx
        std::unordered_map<uint32_t, GlyphAccessData> glyphIdxDataMap;
    };

    struct BrushAccessData
    {
        uint32_t brushIdx;
        uint32_t brushHeapIdx;
    };

    struct LayoutAccessData
    {
        uint32_t layoutIdx;
    };
};
#endif // LETTUCE_QUIMERA_TYPES_ACCESS_DATA_HPP