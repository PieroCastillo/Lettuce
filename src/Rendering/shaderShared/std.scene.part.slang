implementing LettuceRendering;

namespace std
{
struct SceneViewData
{
    float4 frustrumPlanes[6];
    float4x4 viewProj;
    float4x4 invViewProj;
    float3 cameraPosition;
    uint32_t instanceCount;
    float3 cameraForward;
    uint32_t skyboxTextureIdx; // on sampled images Heap
};

struct MaterialShadingData
{
    uint32_t depthTextureIdx;
    uint32_t gbufferTextureIdx;
};
};