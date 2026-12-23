module LettuceRendering;

__include "../shaderShared/std.culling.part.slang";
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
    uint64_t normalsBufferAddr;
    uint64_t indexBufferAddr;
    uint64_t clusterStorageAddr;
    uint64_t meshStorageAddr;
    uint64_t instanceStorageAddr;
    uint64_t drawRecordStorageAddr;
};

[[vk::push_constant]]
PushConstants pc;

// generates GPU work
[require(compute, spirv_1_6)]
[numthreads(computeNumThreadsX, 1, 1)]
void buildDrawRecordsMain(uint3 gid: SV_DispatchThreadID)
{
    var idx = gid.x;
    var sceneViewData = std.loadAddr<std.SceneViewData>(pc.sceneViewDataAddr)[0];
    var drawRecordStorage = std.loadAddr<std.DrawRecordStorage>(pc.drawRecordStorageAddr);
    const var recordCapacity = drawRecordStorage[0].capacity;

    if (idx >= sceneViewData.instanceCount || idx >= recordCapacity)
        return;

    var instance = std.loadAddr<std.InstanceStorage>(pc.instanceStorageAddr)[idx];
    var mesh = std.loadAddr<std.MeshStorage>(pc.meshStorageAddr)[instance.meshIdx];

    // reserve records atomically
    uint baseOffset;
    InterlockedAdd(drawRecordStorage[0].size, mesh.clusterCount, baseOffset);

    if (baseOffset >= recordCapacity)
        return;

    uint writeCount = min(mesh.clusterCount, recordCapacity - baseOffset);

    // write records
    for (uint i = 0; i < writeCount; ++i)
    {
        drawRecordStorage[0].records[baseOffset + i].instanceIdx = idx;
        drawRecordStorage[0].records[baseOffset + i].clusterIdx = mesh.clusterOffset + i;
    }
}

[require(compute, spirv_1_6)]
[numthreads(computeNumThreadsX, 1, 1)]
void buildCommandsMain(uint3 gid: SV_DispatchThreadID)
{
    var idx = gid.x;

    var sceneViewData = std.loadAddr<std.SceneViewData>(pc.sceneViewDataAddr)[0];
    var drawCmdStorage = std.loadAddr<std.IndirectCommandStorage>(pc.indirectCommandsAddr);
    var drawRecordStorage = std.loadAddr<std.DrawRecordStorage>(pc.drawRecordStorageAddr);
    const var recordCount = min(drawRecordStorage[0].size, drawRecordStorage[0].capacity);

    if (idx >= recordCount)
        return;

    if (idx == 0)
    {
        std.loadAddr<std.IndirectCommandStorage>(pc.indirectCommandsAddr).count = min(recordCount, drawRecordStorage[0].capacity);
    }

    var drawRecord = drawRecordStorage[0].records[idx];
    var instance = std.loadAddr<std.InstanceStorage>(pc.instanceStorageAddr)[drawRecord.instanceIdx];
    var cluster = std.loadAddr<std.ClusterStorage>(pc.clusterStorageAddr)[drawRecord.clusterIdx];

    // var culled = frustumCull(cluster.aabbMin.xyz, cluster.aabbMax.xyz, instance.localTransform, sceneViewData.frustrumPlanes);

    // if (!culled)
    //     culled = backfaceCull(cluster, instance, sceneViewData);

    var culled = false;

    std.VkDrawIndirectCommand drawCmd;

    drawCmd.vertexCount = cluster.triangleCount * 3;
    drawCmd.instanceCount = culled ? 0 : 1;
    drawCmd.firstVertex = 0;
    drawCmd.firstInstance = 0;

    std.loadAddr<std.IndirectCommandStorage>(pc.indirectCommandsAddr).commands[idx] = drawCmd;
}

[shader("vertex")]
std.DeferredVSOutput vertMain(uint vertexID: SV_VulkanVertexID, uint drawIdx: SV_DrawIndex)
{
    var sceneViewData = std.loadAddr<std.SceneViewData>(pc.sceneViewDataAddr)[0];
    var drawRecord = std.loadAddr<std.DrawRecordStorage>(pc.drawRecordStorageAddr)[0].records[drawIdx];
    var instance = std.loadAddr<std.InstanceStorage>(pc.instanceStorageAddr)[drawRecord.instanceIdx];
    var cluster = std.loadAddr<std.ClusterStorage>(pc.clusterStorageAddr)[drawRecord.clusterIdx];

    std.DeferredVSOutput output = {};

    if (vertexID >= cluster.triangleCount * 3)
    {
        output.position = float4(0, 0, 0, 1);
        return output;
    }

    var index = std.loadAddr<uint8_t>(pc.indexBufferAddr, cluster.trianglesBaseOffset)[vertexID];
    var position = std.loadAddr<float3>(pc.positionsBufferAddr, cluster.positionsBaseOffset)[index];
    var normal = std.loadAddr<float3>(pc.normalsBufferAddr, cluster.normalsBaseOffset)[index];

    var worldPos = mul(instance.localTransform, float4(position, 1.0));
    var normalMatrix = transpose((float3x3)instance.invLocalTransform);
    var worldNormal = normalize(mul(normalMatrix, normal));

    // var worldTangent = normalize(mul((float3x3)instance.transform, localTangent));
    output.position = mul(sceneViewData.viewProj, float4(worldPos.xyz, 1.0));
    output.uv = float2(0.0, 0.0); // uv;
    output.worldNormal = worldNormal;
    output.worldTangent = float4(1.0, 0.0, 0.0, 1.0); // float4(worldTangent, 1.0);
    output.materialID = 0;                            // instance.materialIdx;
    output.pickID = drawRecord.instanceIdx + 1;       // reserve zero for background

    return output;
}

[shader("fragment")]
std.DeferredPSOutput fragMain(std.DeferredVSOutput input)
{
    return std.deferredFragBase(input);
}
