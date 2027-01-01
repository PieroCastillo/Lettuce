/*
Created by @PieroCastillo on 2026-12-28
*/
#ifndef LETTUCE_QUIMERA_TYPES_INTERNAL_HPP
#define LETTUCE_QUIMERA_TYPES_INTERNAL_HPP

// project headers
#include "../Core/api.hpp"
#include "../Core/basicTypes.hpp"
#include "properties.hpp"

using namespace Lettuce::Core;

namespace Lettuce::Quimera
{
    enum class GeometryHeap : uint32_t
    {
        Implicit = 0,
        Font = 1,
    };

    enum class BrushHeap : uint32_t
    {
        SolidColor = 0,
        Reveal = 1,
    };

    struct DrawCommand
    {
        uint32_t layoutIdx;
        uint32_t geometryIdx;
        uint32_t brushIdx;
        uint32_t zOrder;
        // [ 1 bit (clipped) | 1 bit (ignoreTransform) |  1 bit (stroke) | ... | 4 bit (effect heap) | 4 bit (brush heap) | 4 bit (geometry heap)]
        uint32_t flags;
        float strokeWidth;
        float reserved2;
        float reserved3;
    };

    inline uint32_t DrawCommandPackFlags(uint32_t geometryHeap, uint32_t brushHeap, uint32_t effectHeap, bool isStroke, bool ignoreTransform, bool clipped)
    {
        return (geometryHeap & 0xF) |
            ((brushHeap & 0xF) << 4) |
            ((effectHeap & 0xF) << 8) |
            (uint32_t(isStroke) << 29) |
            (uint32_t(ignoreTransform) << 30) |
            (uint32_t(clipped) << 31);
    }

    struct TextureRegistry
    {
        std::vector<TextureView> slots;
        std::vector<uint32_t> freeIndices;

        auto push_back(TextureView texture) -> uint32_t
        {
            uint32_t index;

            if (!freeIndices.empty())
            {
                index = freeIndices.back();
                freeIndices.pop_back();

                slots[index] = texture;
            }
            else
            {
                index = slots.size();
                slots.push_back(texture);
            }

            return index;
        }

        void Remove(uint32_t index)
        {
            slots[index] = {};
            freeIndices.push_back(index);
        }
    };
};
#endif // LETTUCE_QUIMERA_TYPES_INTERNAL_HPP