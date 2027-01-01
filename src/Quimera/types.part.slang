implementing LettuceQuimera;

/* lib structs */

struct SurfaceData
{
    uint32_t width;
    uint32_t height;
    uint32_t drawCommandCount;
    uint32_t layoutCount;
    float4 mouse; // current X, current Y, last X, last Y
    float4 vTime; // linear time, delta time, sinTime, cosTime
    float frameRate;
};

struct ImplicitGeometryStorage
{
    float ctl, ctr, cbl, cbr; // corners
};

struct GlyphInstanceStorage
{
    uint32_t glyphIdx;
    float offsetX;
    float offsetY;
    float reserved;
};

struct GlyphGeometryStorage
{
    uint32_t descriptorIdx;
    // normalized values
    float bitmapTop;
    float bitmapLeft;
    float bitmapWidth;
    float bitmapHeight;
};

struct SolidColorBrushStorage
{
    float4 color;
};

struct RevealBrushStorage
{
    float4 baseColor;
    float4 revealColor;
    float radius;
};

struct TransformStorage
{
    float2 position;
    float2 scale;
    float2 skew;
    float2 anchorPoint;
    float rotation;
    float reserved1;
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

// shader only structs
struct TileMemory
{
    uint32_t drawCommandId;
};

struct PushConstants
{
    uint64_t surfaceDataAddr;
    uint64_t scratchTransformsAddr;
    uint64_t scratchInvTransformsAddr;
    uint64_t drawCommandsAddr;
    uint64_t glyphInstancesAddr;
    uint64_t layoutsAddr;
    uint64_t implicitGeometriesAddr;
    uint64_t glyphGeometriesAddr;
    uint64_t solidColorBrushesAddr;
    uint64_t revealBrushesAddr;
};