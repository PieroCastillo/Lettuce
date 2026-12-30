/*
Created by @PieroCastillo on 2026-12-28
*/
#ifndef LETTUCE_QUIMERA_PROPERTIES_HPP
#define LETTUCE_QUIMERA_PROPERTIES_HPP

// project headers
#include "../Core/basicTypes.hpp"
#include "../Quimera/api.hpp"
#include "typesAccessData.hpp"
#include "typesStorage.hpp"

namespace Lettuce::Quimera
{
    enum class Properties : uint32_t
    {
        Layout_Position,
        Layout_Scale,
        Layout_Skew,
        Layout_AnchorPoint,
        Layout_Rotation,
        Geometry_Implicit_LeftTop,
        Geometry_Implicit_LeftBottom,
        Geometry_Implicit_RightTop,
        Geometry_Implicit_RightBottom,
        Brush_Solid_Color,
    };

    constexpr Properties toProperty(SolidColorBrushProperties property) noexcept
    {
        switch (property)
        {
        case SolidColorBrushProperties::Color:
            return Properties::Brush_Solid_Color;
        }

        std::unreachable();
    }

    constexpr Properties toProperty(LayoutProperties property) noexcept
    {
        switch (property)
        {
        case LayoutProperties::Position:    return Properties::Layout_Position;
        case LayoutProperties::Scale:       return Properties::Layout_Scale;
        case LayoutProperties::Skew:        return Properties::Layout_Skew;
        case LayoutProperties::AnchorPoint: return Properties::Layout_AnchorPoint;
        case LayoutProperties::Rotation:    return Properties::Layout_Rotation;
        }

        std::unreachable();
    }

    constexpr Properties toProperty(ImplicitGeometryProperties property) noexcept
    {
        switch (property)
        {
        case ImplicitGeometryProperties::LeftTop:     return Properties::Geometry_Implicit_LeftTop;
        case ImplicitGeometryProperties::LeftBottom:  return Properties::Geometry_Implicit_LeftBottom;
        case ImplicitGeometryProperties::RightTop:    return Properties::Geometry_Implicit_RightTop;
        case ImplicitGeometryProperties::RightBottom: return Properties::Geometry_Implicit_RightBottom;
        }

        std::unreachable();
    }


    constexpr uint32_t getByteOffset(Properties prop)
    {
        switch (prop)
        {
        case Properties::Brush_Solid_Color: return offsetof(SolidColorBrushStorage, color);
        case Properties::Layout_Position: return offsetof(TransformStorage, position);
        case Properties::Layout_Scale: return offsetof(TransformStorage, scale);
        case Properties::Layout_Skew: return offsetof(TransformStorage, skew);
        case Properties::Layout_AnchorPoint:return offsetof(TransformStorage, anchorPoint);
        case Properties::Layout_Rotation: return offsetof(TransformStorage, rotation);
        case Properties::Geometry_Implicit_LeftTop: return offsetof(ImplicitGeometryStorage, ctl);
        case Properties::Geometry_Implicit_LeftBottom: return offsetof(ImplicitGeometryStorage, cbl);
        case Properties::Geometry_Implicit_RightTop: return offsetof(ImplicitGeometryStorage, ctr);
        case Properties::Geometry_Implicit_RightBottom: return offsetof(ImplicitGeometryStorage, cbr);
        default: std::unreachable();
        }
    }

    constexpr uint32_t getCount(Properties prop)
    {
        switch (prop)
        {
        case Properties::Brush_Solid_Color:
            return 4;
        case Properties::Layout_Position:
        case Properties::Layout_Scale:
        case Properties::Layout_Skew:
        case Properties::Layout_AnchorPoint:
            return 2;
        case Properties::Layout_Rotation:
        case Properties::Geometry_Implicit_LeftTop:
        case Properties::Geometry_Implicit_LeftBottom:
        case Properties::Geometry_Implicit_RightTop:
        case Properties::Geometry_Implicit_RightBottom:
            return 1;
        default: std::unreachable();
        }
    }
}
#endif // LETTUCE_QUIMERA_PROPERTIES_HPP