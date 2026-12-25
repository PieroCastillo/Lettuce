implementing LettuceRendering;

__include "std.part.slang";

bool frustumCull(float3 aabbMin, float3 aabbMax, float4x4 localTransform, float4 frustumPlanes[6])
{
    var localCenter = (aabbMin + aabbMax) * 0.5;
    var localExtents = (aabbMax - aabbMin) * 0.5;
    var worldCenter = mul(localTransform, float4(localCenter, 1.0)).xyz;
    var m = (float3x3)localTransform;
    
    var worldExtents = float3(
        dot(abs(m[0]), localExtents),
        dot(abs(m[1]), localExtents),
        dot(abs(m[2]), localExtents)
    );

    [unroll]
    for (uint i = 0; i < 6; ++i)
    {
        var plane = frustumPlanes[i];
        var normal = plane.xyz;
        var distance = plane.w;

        var projectedRadius = dot(abs(normal), worldExtents);
        var signedDistance = dot(normal, worldCenter) + distance;

        if (signedDistance + projectedRadius < 0.0)
            return true;
    }

    return false;
}

bool backfaceCull(std.ClusterStorage cluster, std.InstanceStorage instance, std.SceneViewData sceneViewData)
{
    if (cluster.cone.w >= 1.0)
        return false;

    var localAxis = cluster.cone.xyz;
    var normalMatrix = transpose((float3x3)instance.invLocalTransform);
    var worldAxis = normalize(mul(normalMatrix, localAxis));

    var worldCenter = mul(instance.localTransform, float4(cluster.centroid.xyz, 1.0)).xyz;
    var m = (float3x3)instance.localTransform;
    var maxScale = max(length(m[0]), max(length(m[1]), length(m[2])));
    var worldRadius = cluster.centroid.w * maxScale;

    var toCenter = worldCenter - sceneViewData.cameraPosition;
    var dist = length(toCenter);

    // meshoptimizer formula
    // dot(center - camera_position, cone_axis) >= cone_cutoff * length(center - camera_position) + radius
    return dot(toCenter, worldAxis) >= cluster.cone.w * dist + worldRadius;
}