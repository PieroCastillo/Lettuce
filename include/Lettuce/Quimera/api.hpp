/*
Created by @PieroCastillo on 2026-06-29
*/
#ifndef LETTUCE_QUIMERA_API_HPP
#define LETTUCE_QUIMERA_API_HPP

#include <chrono>
#include <cstdint>
#include <span>
#include <string>

#include "../Core/api.hpp"
#include "colors.hpp"

using namespace Lettuce::Core;

namespace Lettuce::Quimera
{
    struct LayoutTag {};
    struct GeometryTag {};
    struct FontTag {};
    struct BrushTag {};
    struct LightTag {};

    using Layout = Handle<LayoutTag>;
    using Geometry = Handle<GeometryTag>;
    using Font = Handle<FontTag>;
    using Brush = Handle<BrushTag>;
    using Light = Handle<LightTag>;

    struct Size { float w, h; };
    struct Rect { float x, y, w, h; };
    struct Extend { uint32_t x, y, w, h; };

    enum class LayoutProperties
    {
        Position,
        Scale,
        Skew,
        AnchorPoint,
        Rotation,
    };

    enum class ImplicitGeometryProperties
    {
        LeftTop,
        LeftBottom,
        RightTop,
        RightBottom,
    };

    enum class SolidColorBrushProperties
    {
        Color,
    };

    struct LayoutDesc
    {
        float2 position;
        float2 scale;
        float2 skew;
        float2 anchorPoint;
        float rotation;
    };
    
    struct ImplicitGeometryDesc
    {
        float leftTopCornerRadious;
        float leftBottomCornerRadious;
        float rightTopCornerRadious;
        float rightBottomCornerRadious;
    };
    
    struct SolidColorBrushDesc
    {
        float4 color;
    };

    struct FontDesc
    {
        std::span<const uint8_t> fontData;
    };

    
    struct Glyph
    {
        Font font;
        float offsetX;
        float offsetY;
        uint32_t glyphID;
    };

    struct SurfaceDesc
    {
        Device& device;
        uint32_t maxImplicitGeometries;
        uint32_t maxGlyphInstances;
        uint32_t maxBrushes;
        uint32_t maxDrawCommands;
        Format colorOutputFormat;
    };

    struct SurfacePassRecordDesc
    {
        TextureView rtColorOutput;
        TextureView rtDepth;
        TextureView rtPick; // FORMAT: Atomic_R32_UInt
        Extend renderArea;
        LoadOp rtLoadOp;
    };

    struct SurfaceImpl;
    struct SurfacePass;
    struct Surface
    {
    private:
        friend class SurfacePass;
        SurfaceImpl* impl = nullptr;
    public:
        Surface() noexcept = default;
        explicit Surface(const SurfaceDesc& desc);

        ~Surface();

        Surface(const Surface&) = delete;
        Surface& operator=(const Surface&) = delete;

        Surface(Surface&&) noexcept;
        Surface& operator=(Surface&&) noexcept;

        void Create(const SurfaceDesc&);
        void Destroy() noexcept;
        [[nodiscard]] bool IsValid() const noexcept { return impl != nullptr; }

        auto CreateGeometry(const ImplicitGeometryDesc&) -> Geometry;
        auto CreateFont(const FontDesc&) -> Font;
        auto CreateBrush(const SolidColorBrushDesc&) -> Brush;
        auto CreateLayout(const LayoutDesc&) -> Layout;

        void Destroy(Font);
   
        void LoadGlyphs(CommandAllocator copyCmdAlloc, Font font, std::span<const uint32_t> glyphIDs);

        void Update(Layout obj, LayoutProperties prop, float4 target);
        void Update(Geometry obj, ImplicitGeometryProperties prop, float4 target);
        void Update(Brush obj, SolidColorBrushProperties prop, float4 target);

        void EmitDraw(uint32_t zOrder, Geometry geometry, Brush brush, Layout layout);
        void EmitDraw(uint32_t zOrder, std::span<const Glyph> text, Brush brush, Layout baseLayout);
        void EmitDrawOutline(uint32_t zOrder, float strokeWidth, Geometry geometry, Brush brush, Layout layout);
        void EmitDrawOutline(uint32_t zOrder, float strokeWidth, std::span<const Glyph> text, Brush brush, Layout baseLayout);

        [[nodiscard]] auto GetImplementation() noexcept -> SurfaceImpl* { return impl; }
    };

    struct SurfacePass
    {
    private:
        Surface* surfPtr;
    public:
        explicit SurfacePass(Surface& surface) : surfPtr(&surface) {}

        void Record(CommandBuffer&, const SurfacePassRecordDesc&);
    };
};
#endif // LETTUCE_QUIMERA_API_HPP