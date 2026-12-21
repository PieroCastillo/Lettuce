implementing LettuceRendering;

namespace std
{
struct ClusterStorage
{
    float4 cone;
    float4 aabbMin;
    float4 aabbMax;
    float4 centroid;

    uint32_t materialHeap;
    uint32_t materialID;

    uint32_t positionsBaseOffset;
    uint32_t positionsCount;
    uint32_t normalsBaseOffset;
    uint32_t normalsCount;
    uint32_t tangentsBaseOffset;
    uint32_t tangentsCount;
    uint32_t texCoords0BaseOffset;
    uint32_t texCoords0Count;

    uint32_t trianglesBaseOffset;
    uint32_t triangleCount;
    uint32_t clusterID;
};

struct MeshStorage
{
    float3 aabbMin;
    float3 aabbMax;
    uint32_t clusterOffset;
    uint32_t clusterCount;
};

struct InstanceStorage
{
    float4x4 localTransform;
    float4x4 invLocalTransform;
    uint32_t meshIdx;
};
};