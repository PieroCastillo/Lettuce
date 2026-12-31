// standard headers
#include <algorithm>
#include <array>
#include <memory>
#include <memory_resource>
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

void Surface::EmitDraw(uint32_t zOrder, Geometry geometry, Brush brush, Layout layout)
{
    const auto& geoInfo = impl->geometries.get(geometry);
    const auto& brushInfo = impl->brushes.get(brush);
    const auto& layoutInfo = impl->layouts.get(layout);

    auto flags = DrawCommandPackFlags(geoInfo.geometryHeapIdx, brushInfo.brushHeapIdx, 0, false, false, false);

    impl->vDrawCommands.push_back(DrawCommand{ layoutInfo.layoutIdx, geoInfo.geometryIdx, brushInfo.brushIdx, zOrder, flags });
}

void Surface::EmitDraw(uint32_t zOrder, std::span<const Glyph> text, Brush brush, Layout baseLayout)
{
    const auto& brushInfo = impl->brushes.get(brush);
    const auto& layoutInfo = impl->layouts.get(baseLayout);

    for (const auto& glyph : text)
    {
        auto& fontInfo = impl->fonts.get(glyph.font);

        /* ignore white spaces */
        auto it = fontInfo.glyphIdxDataMap.find(glyph.glyphID);
        if (it == fontInfo.glyphIdxDataMap.end())
            continue;

        auto flags = DrawCommandPackFlags((uint32_t)GeometryHeap::Font, brushInfo.brushHeapIdx, 0, false, false, false);

        auto glyphInstanceIdx = (uint32_t)impl->vGlyphInstances.size();
        auto instance = GlyphInstanceStorage{
            .glyphIdx = fontInfo.glyphIdxDataMap[glyph.glyphID].storageIdx,
            .offsetX = glyph.offsetX,
            .offsetY = glyph.offsetY,
        };
        impl->vGlyphInstances.push_back(instance);

        auto drawCmd = DrawCommand{
            .layoutIdx = layoutInfo.layoutIdx,
            .geometryIdx = glyphInstanceIdx,
            .brushIdx = brushInfo.brushIdx,
            .zOrder = zOrder,
            .flags = flags,
        };
        impl->vDrawCommands.push_back(drawCmd);
    }
}

void Surface::EmitDrawOutline(uint32_t zOrder, float stroke, Geometry geometry, Brush brush, Layout layout)
{
    const auto& geoInfo = impl->geometries.get(geometry);
    const auto& brushInfo = impl->brushes.get(brush);
    const auto& layoutInfo = impl->layouts.get(layout);

    auto flags = DrawCommandPackFlags(geoInfo.geometryHeapIdx, brushInfo.brushHeapIdx, 0, true, false, false);

    impl->vDrawCommands.push_back(DrawCommand{ layoutInfo.layoutIdx, geoInfo.geometryIdx, brushInfo.brushIdx, zOrder, flags, stroke });
}

void Surface::EmitDrawOutline(uint32_t zOrder, float stroke, std::span<const Glyph> text, Brush brush, Layout baseLayout)
{
    const auto& brushInfo = impl->brushes.get(brush);
    const auto& layoutInfo = impl->layouts.get(baseLayout);

    for (const auto& glyph : text)
    {
        auto& fontInfo = impl->fonts.get(glyph.font);

        /* ignore white spaces */
        auto it = fontInfo.glyphIdxDataMap.find(glyph.glyphID);
        if (it == fontInfo.glyphIdxDataMap.end())
            continue;

        auto flags = DrawCommandPackFlags((uint32_t)GeometryHeap::Font, brushInfo.brushHeapIdx, 0, true, false, false);

        auto glyphInstanceIdx = (uint32_t)impl->vGlyphInstances.size();
        auto instance = GlyphInstanceStorage{
            .glyphIdx = fontInfo.glyphIdxDataMap[glyph.glyphID].storageIdx,
            .offsetX = glyph.offsetX,
            .offsetY = glyph.offsetY,
        };
        impl->vGlyphInstances.push_back(instance);

        auto drawCmd = DrawCommand{
            .layoutIdx = layoutInfo.layoutIdx,
            .geometryIdx = glyphInstanceIdx,
            .brushIdx = brushInfo.brushIdx,
            .zOrder = zOrder,
            .flags = flags,
            .strokeWidth = stroke,
        };
        impl->vDrawCommands.push_back(drawCmd);
    }
}