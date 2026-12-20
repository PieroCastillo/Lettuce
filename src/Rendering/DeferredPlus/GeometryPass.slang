module LettuceRendering;

__include "../shaderShared/std.part.slang";
__include "../shaderShared/std.shapes.part.slang";
__include "../shaderShared/std.shapes.gen.part.slang";
__include "../shaderShared/std.procedural.part.slang";

const static uint computeNumThreadsX = 32;
const static uint maxTriangles = 126;
const static uint maxIndices = maxTriangles * 3;

Texture2D<float4> sampledTextures[];
SamplerState samplers[];
RWTexture2D<float4> storageTextures[];

struct PushConstants
{
    uint64_t sceneViewDataAddr;
    uint64_t indirectCommandsAddr;
    uint64_t positionsBufferAddr;
    uint64_t indexBufferAddr;
    uint64_t clusterStorageAddr;
    uint64_t meshStorageAddr;
    uint64_t instanceStorageAddr;
};

uint hash_u32(uint x)
{
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    x ^= x >> 16;
    return x;
}

float hash_to_float01(uint x)
{
    return (hash_u32(x) & 0x00FFFFFF) / 16777216.0;
}

float3 make_random_color(uint id)
{
    float r0 = hash_to_float01(id * 3u + 0u);
    float r1 = hash_to_float01(id * 3u + 1u);
    float r2 = hash_to_float01(id * 3u + 2u);
    return float3(r0, r1, r2);
}

[[vk::push_constant]]
PushConstants pc;

[require(compute, spirv_1_6)]
[numthreads(computeNumThreadsX, 1, 1)]
void buildCommandsMain(uint3 gid: SV_DispatchThreadID,
                       uint3 lid: SV_GroupThreadID,
                       uint3 groupId: SV_GroupID)
{
    var idx = gid.x;

    // thread check
    var sceneViewData = std.loadAddr<std.SceneViewData>(pc.sceneViewDataAddr)[0];
    if (idx >= sceneViewData.instanceCount)
    {
        return;
    }

    // in
    var instance = std.loadAddr<std.InstanceStorage>(pc.instanceStorageAddr)[idx];
    var mesh = std.loadAddr<std.MeshStorage>(pc.meshStorageAddr)[instance.meshIdx];
    var cluster = std.loadAddr<std.ClusterStorage>(pc.clusterStorageAddr, mesh.clusterOffset)[0];
    // out
    var drawCmdStorage = std.loadAddr<std.IndirectCommandStorage>(pc.indirectCommandsAddr);

    if (idx == 0)
    {
        drawCmdStorage.count = 0;
    }
    GroupMemoryBarrierWithGroupSync();

    std.VkDrawIndirectCommand drawCmd;
    drawCmd.vertexCount = maxIndices; // full pulling
    drawCmd.instanceCount = mesh.clusterCount;
    drawCmd.firstVertex = 0;
    drawCmd.firstInstance = mesh.clusterOffset;

    // write output
    uint cmdIdx;
    InterlockedAdd(drawCmdStorage.count, 1, cmdIdx);
    drawCmdStorage.commands[cmdIdx] = drawCmd;
}

[shader("vertex")]
std.DeferredVSOutput vertMain(uint vertexID: SV_VulkanVertexID, uint instanceID: SV_DrawIndex, uint gClusterIdx: SV_VulkanInstanceID)
{
    // in
    var sceneViewData = std.loadAddr<std.SceneViewData>(pc.sceneViewDataAddr)[0];
    var instance = std.loadAddr<std.InstanceStorage>(pc.instanceStorageAddr)[instanceID];
    var cluster = std.loadAddr<std.ClusterStorage>(pc.clusterStorageAddr)[gClusterIdx];

    // out
    std.DeferredVSOutput output = {};

    if (vertexID >= cluster.triangleCount)
    {
        output.position = float4(0, 0, 0, 1);
        return output;
    }

    var index = std.loadAddr<uint8_t>(pc.indexBufferAddr, cluster.trianglesBaseOffset)[vertexID];
    var position = std.loadAddr<float3>(pc.positionsBufferAddr, cluster.positionsBaseOffset)[index];

    var worldPos = mul(instance.localTransform, float4(position, 1.0));
    // var normalMatrix = transpose((float3x3)instance.invTransform);
    // var approxNormal = normalize(cross(p1 - p0,  p2 - p0));
    // var worldNormal = normalize(mul(normalMatrix, localNormal));
    // var worldTangent = normalize(mul((float3x3)instance.transform, localTangent));
    output.position = mul(sceneViewData.viewProj, float4(worldPos.xyz, 1.0));
    output.uv = float2(0.0, 0.0);                          // uv;
    output.worldNormal = normalize(float3(0.0, 1.0, 0.0)); // worldNormal;
    output.worldTangent = float4(1.0, 0.0, 0.0, 1.0);      // float4(worldTangent, 1.0);
    output.materialID = 0;                                 // instance.materialIdx;
    output.pickID = instanceID + 1;                        // reserve zero for background

    return output;
}

[shader("fragment")]
std.DeferredPSOutput fragMain(std.DeferredVSOutput input)
{
    return std.deferredFragBase(input);
}
