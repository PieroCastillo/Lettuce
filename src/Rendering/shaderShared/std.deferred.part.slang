implementing LettuceRendering;

__include "std.constants.part.slang";
__include "std.procedural.part.slang";
__include "std.quat.part.slang";
__include "std.packing.part.slang";

namespace std
{
struct DeferredPSOutput
{
    float4 gbufferOutput : SV_Target0;
    uint pickOutput : SV_Target1;
};

DeferredPSOutput deferredFragBase(DeferredVSOutput input)
{
    var uvDdx = ddx(input.uv);
    var uvDdy = ddy(input.uv);

    var lenDdx = length(uvDdx);
    var lenDdy = length(uvDdy);

    // avoid atan2 UB for degenerate UVs.
    var angleX = atan2(uvDdx.y, uvDdx.x);
    var angleY = atan2(uvDdy.y, uvDdy.x);

    // tangent rebuild
    var N = normalize(input.worldNormal);
    var T = input.worldTangent.xyz;

    T = normalize(T - N * dot(N, T)); // gram schmidt orthogonalization

    var handedness = input.worldTangent.w < 0.0 ? -1.0 : 1.0;
    var B = normalize(cross(N, T)) * handedness;
    var tangentQuaternion = tbnToQuaternion(T, B, N);

    // gbuffer compression
    var packedUV = packUV(input.uv);
    var packedDerivatives = packDerivatives(min(lenDdx, 65504.0), min(lenDdy, 65504.0));
    var packedRotationMaterial = packRotationMaterial(angleX, angleY, input.materialID);
    var packedTangent = packTangent(tangentQuaternion);

    // material render target output
    DeferredPSOutput output;
    output.gbufferOutput = float4(0.5, 0.3, 0.4, 1);//float4(asfloat(packedUV), asfloat(packedDerivatives), asfloat(packedRotationMaterial), asfloat(packedTangent));
    output.pickOutput = input.pickID;

    return output;
}
};