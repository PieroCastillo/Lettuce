module LettuceQuimera;

__include "funcs.part.slang";
__include "types.part.slang";

Texture2D<float4> sampledTextures[];
SamplerState samplers[];
RWTexture2D<float4> storageTextures[];

const static uint computeNumThreadsX = 32;
const static uint tileSize = 16;
const static uint tileMaxCommands = 32;
const static uint samplerDefaultIndex = 0;
const static uint samplerSdfIndex = 1;

[[vk::push_constant]]
PushConstants pc;

struct VSOutput
{
    float4 clipPos : SV_Position;
    float2 localPos;
    float2 uv;
    int drawCommandIdx;
};

struct PSOutput
{
    float4 color : SV_Target0;
    uint32_t pick : SV_Target1;
};

[require(compute, spirv_1_6)]
[numthreads(computeNumThreadsX, 1, 1)]
void preprocessMain(uint3 gid: SV_DispatchThreadID)
{
    var surfaceData = reinterpret<Ptr<SurfaceData>>(pc.surfaceDataAddr)[0];

    var drawCmds = reinterpret<Ptr<DrawCommand>>(pc.drawCommandsAddr);
    var layouts = reinterpret<Ptr<TransformStorage>>(pc.layoutsAddr);
    var transforms = reinterpret<Ptr<float3x3>>(pc.scratchTransformsAddr);
    var invTransforms = reinterpret<Ptr<float3x3>>(pc.scratchInvTransformsAddr);

    uint i = gid.x;

    if (i >= surfaceData.drawCommandCount)
        return;

    var cmd = drawCmds[i];
    var layout = layouts[cmd.layoutIdx];

    // var invTransform = InverseTransform2D(layout.position, layout.scale, layout.skew, layout.anchorPoint, layout.rotation);

    // transforms[cmd.layoutIdx] = invTransform;
    // invTransforms[cmd.layoutIdx] = InvertMatrix(invTransform);
}

[require(vertex, spirv_1_6)]
[shader("vertex")]
VSOutput vertMain(uint vertexID: SV_VertexID, uint instanceID: SV_InstanceID)
{
    var surfaceData = reinterpret<Ptr<SurfaceData>>(pc.surfaceDataAddr)[0];
    var drawCmds = reinterpret<Ptr<DrawCommand>>(pc.drawCommandsAddr);
    var layouts = reinterpret<Ptr<TransformStorage>>(pc.layoutsAddr);
    var glyphInstances = reinterpret<Ptr<GlyphInstanceStorage>>(pc.glyphInstancesAddr);
    var glyphs = reinterpret<Ptr<GlyphGeometryStorage>>(pc.glyphGeometriesAddr);

    var drawCmd = drawCmds[instanceID];
    var layout = layouts[drawCmd.layoutIdx];

    uint brushHeap, geometryHeap, effectHeap;
    bool ignoreTransform, clipped, isStroke;

    UnpackDrawCommandFlags(drawCmd.flags, geometryHeap, brushHeap, effectHeap, isStroke, ignoreTransform, clipped);

    float2 corners[6] = {
        float2(-0.5, 0.5),
        float2(0.5, 0.5),
        float2(0.5, -0.5),

        float2(-0.5, 0.5),
        float2(0.5, -0.5),
        float2(-0.5, -0.5),
    };

    float2 uvs[6] = {
        float2(0.0, 1.0), // Bottom-Left  (-0.5,  0.5)
        float2(1.0, 1.0), // Bottom-Right ( 0.5,  0.5)
        float2(1.0, 0.0), // Top-Right    ( 0.5, -0.5)

        float2(0.0, 1.0), // Bottom-Left  (-0.5,  0.5)
        float2(1.0, 0.0), // Top-Right    ( 0.5, -0.5)
        float2(0.0, 0.0), // Top-Left     (-0.5, -0.5)
    };
    var localPos = corners[vertexID % 6];
    var expandedPos = localPos;
    var uv = uvs[vertexID % 6];
    var expandedUv = uv;

    float s, c;
    sincos(layout.rotation, s, c);

    var rot = float2x2(c, -s, s, c);
    var skew = float2x2(1, layout.skew.y, layout.skew.x, 1);

    float2 surfPos;
    if (geometryHeap == 1)
    {
        var glyphInst = glyphInstances[drawCmd.geometryIdx];
        var glyph = glyphs[glyphInst.glyphIdx];
        var offsetX = glyphInst.offsetX;
        var offsetY = glyphInst.offsetY;

        var glyphSize = float2(glyph.bitmapWidth, glyph.bitmapHeight);
        var glyphOffset = float2(offsetX + glyph.bitmapLeft, offsetY - glyph.bitmapTop);

        expandedUv += isStroke ? (uv - 0.5) * (2.0 * drawCmd.strokeWidth / glyphSize) : 0;
        var localTextPos = (expandedUv * glyphSize) + glyphOffset;

        var local = localTextPos - layout.anchorPoint;
        local = mul(skew, local);
        local = mul(rot, local);

        surfPos = (local * layout.scale) + layout.position;
    }
    else
    {
        expandedPos = localPos;
        expandedPos += isStroke ? sign(localPos) * drawCmd.strokeWidth : 0;

        var local = expandedPos - layout.anchorPoint;
        local = mul(skew, local);
        local = mul(rot, local);

        // normalized local coords to surface coords
        surfPos = (local * layout.scale) + (0.5 * layout.scale) + layout.position;
    }

    // surface coords to vulkan NDC
    var clip = mul(float2x2(2 * rcp(surfaceData.width), 0, 0, 2 * rcp(surfaceData.height)), surfPos) - float2(1);

    VSOutput output;
    output.localPos = expandedPos;
    output.uv = expandedUv;
    // if there is any zOrder bug, you need to check here
    var z = 1 - (float(drawCmd.zOrder) / 65535.0);
    output.clipPos = float4(clip, z, 1);
    output.drawCommandIdx = instanceID;

    return output;
}

[shader("fragment")]
PSOutput fragMain(VSOutput input, float4 fragCoord: SV_Position)
{
    var surfaceData = reinterpret<Ptr<SurfaceData>>(pc.surfaceDataAddr)[0];
    var drawCmds = reinterpret<Ptr<DrawCommand>>(pc.drawCommandsAddr);
    var implicitGeometries = reinterpret<Ptr<ImplicitGeometryStorage>>(pc.implicitGeometriesAddr);
    var solidColorBrushes = reinterpret<Ptr<SolidColorBrushStorage>>(pc.solidColorBrushesAddr);
    var revealBrushes = reinterpret<Ptr<RevealBrushStorage>>(pc.revealBrushesAddr);
    var glyphInstances = reinterpret<Ptr<GlyphInstanceStorage>>(pc.glyphInstancesAddr);
    var glyphs = reinterpret<Ptr<GlyphGeometryStorage>>(pc.glyphGeometriesAddr);

    var drawCmd = drawCmds[input.drawCommandIdx];

    uint brushHeap, geometryHeap, effectHeap;
    bool ignoreTransform, clipped, isStroke;
    const var pixelCoord = fragCoord.xy;

    UnpackDrawCommandFlags(drawCmd.flags, geometryHeap, brushHeap, effectHeap, isStroke, ignoreTransform, clipped);

    PSOutput output;

    if (brushHeap == 0)
    {
        var brush = solidColorBrushes[drawCmd.brushIdx];
        output.color = brush.color;
    }
    else if (brushHeap == 1)
    {
        var brush = revealBrushes[drawCmd.brushIdx];
        output.color = EvalRevealBrush(pixelCoord, surfaceData, brush);
    }
    else
    {
        discard;
    }

    output.pick = (input.drawCommandIdx + 1) | (1 << 31); // first zero

    switch (geometryHeap)
    {
    case 0:
    {
        var sd = EvalImplicitSDF(input.localPos, implicitGeometries[drawCmd.geometryIdx]);
        var pixelScale = length(float2(ddx(sd), ddy(sd)));

        if (isStroke ? (sd < 0 || sd > drawCmd.strokeWidth * pixelScale) : (sd > 0))
            discard;
    }
    break;
    case 1:
    {
        var glyphInst = glyphInstances[drawCmd.geometryIdx];
        var glyph = glyphs[glyphInst.glyphIdx];
        var sd = sampledTextures[NonUniformResourceIndex(glyph.descriptorIdx)].Sample(samplers[samplerSdfIndex], input.uv).x;
        var pixelScale = length(float2(ddx(sd), ddy(sd)));

        var width = max(fwidth(sd), 1e-6) * 0.75;
        var modAlpha = isStroke ? drawCmd.strokeWidth * pixelScale : 0;
        var strokeThreshold = 0.5 - modAlpha;
        var alpha = 0.0;
        if (isStroke)
        {
            var outer = smoothstep(strokeThreshold - width, strokeThreshold + width, sd);
            var inner = smoothstep(0.5 - width, 0.5 + width, sd);

            alpha = outer * (1.0 - inner);
        }
        else
        {
            alpha = smoothstep(0.5 - width, 0.5 + width, sd);
        }

        // needs hardware color blending enable
        output.color.w = alpha;
        // debug: output.color = float4(sd, sd, sd, alpha);
    }
    break;
    default:
        discard;
    }

    return output;
}
