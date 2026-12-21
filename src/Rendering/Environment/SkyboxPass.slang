module LettuceRendering;

__include "../shaderShared/std.part.slang";

TextureCube<float4> sampledTextures[];
SamplerState samplers[];
RWTexture2D<float4> storageTextures[];

struct PushConstants
{
    uint64_t sceneViewDataAddr;
};

struct VSOutput
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

struct PSOutput
{
    float4 colorOutput : SV_Target0;
};

[[vk::push_constant]]
PushConstants pc;

[shader("vertex")]
VSOutput vertMain(uint vertexID: SV_VulkanVertexID)
{
    VSOutput output;
    
    // fullscreen triangle
    float2 p = float2((vertexID << 1) & 2,vertexID & 2);
    output.position = float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0),0.0,1.0);
    output.uv = p;
    return output;
}

[shader("fragment")]
PSOutput fragMain(VSOutput input)
{
    var sceneViewData = std.loadAddr<std.SceneViewData>(pc.sceneViewDataAddr)[0];

    float2 ndc;
    ndc.x = input.uv.x * 2.0 - 1.0;
    ndc.y = 1.0 - input.uv.y * 2.0;

    // Reconstruct world-space position at far plane
    float4 worldPosition = mul(sceneViewData.invViewProj, float4(ndc, 1.0, 1.0));

    worldPosition.xyz /= worldPosition.w;

    // Camera-independent skybox direction
    float3 rayDirection = normalize(worldPosition.xyz - sceneViewData.cameraPosition);

    float3 skyColor = sampledTextures[NonUniformResourceIndex(sceneViewData.skyboxTextureIdx)].Sample(samplers[0], rayDirection).rgb;

    PSOutput output;
    output.colorOutput = float4(skyColor, 1.0);

    return output;
}