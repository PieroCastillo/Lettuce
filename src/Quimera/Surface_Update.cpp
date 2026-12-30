// standard headers
#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <utility>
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

void Surface::Update(Layout obj, LayoutProperties objProp, float4 target)
{
    auto prop = toProperty(objProp);
    auto layout = impl->layouts.get(obj);
    auto baseAddr = impl->bLayouts.data();
    auto elementSize = sizeof(TransformStorage);
    auto elementIdx = layout.layoutIdx;
    auto addr = baseAddr + (elementSize * elementIdx) + getByteOffset(prop);
    memcpy(addr, &target, getCount(prop) * sizeof(float));
}

void Surface::Update(Geometry obj, ImplicitGeometryProperties objProp, float4 target)
{
    if (impl->geometries.get(obj).geometryHeapIdx != (uint32_t)GeometryHeap::Implicit) [[unlikely]]
        throw std::logic_error("obj IS NOT an Implicit Geometry");

    auto prop = toProperty(objProp);

    auto geom = impl->geometries.get(obj);
    auto baseAddr = impl->bImplicitGeometry.data();
    auto elementSize = sizeof(ImplicitGeometryStorage);
    auto elementIdx = geom.geometryIdx;
    auto addr = baseAddr + (elementSize * elementIdx) + getByteOffset(prop);
    memcpy(addr, &target, getCount(prop) * sizeof(float));
}

void Surface::Update(Brush obj, SolidColorBrushProperties objProp, float4 target)
{
    if (impl->brushes.get(obj).brushHeapIdx != (uint32_t)BrushHeap::SolidColor) [[unlikely]]
        throw std::logic_error("obj IS NOT an Solid Color Brush");

    auto prop = toProperty(objProp);
    auto brush = impl->brushes.get(obj);
    auto baseAddr = impl->bSolidColorBrush.data();
    auto elementSize = sizeof(SolidColorBrushStorage);
    auto elementIdx = brush.brushIdx;
    auto addr = baseAddr + (elementSize * elementIdx) + getByteOffset(prop);
    memcpy(addr, &target, getCount(prop) * sizeof(float));
}