implementing LettuceRendering;

__include "std.part.slang";

bool frustumCull(float3 aabbMin, float3 aabbMax, float4x4 localTransform, float4 frustumPlanes[6])
{
    var center = (aabbMin + aabbMax) * 0.5;
    var extents = (aabbMax - aabbMin) * 0.5;
    var transposeTransform = transpose(localTransform);

    [unroll]
    for (uint i = 0; i < 6; ++i)
    {
        var plane = frustumPlanes[i];

        var normal = plane.xyz;
        var distance = plane.w;

        var projectedRadius = dot(abs(normal), extents);
        var signedDistance = dot(normal, center) + distance;

        if (signedDistance + projectedRadius < 0.0)
            return true;
    }

    return false;
}

bool backfaceCull(std.ClusterStorage cluster, std.InstanceStorage instance, std.SceneViewData sceneViewData)
{
    var localAxis = cluster.cone.xyz;

    // Transform the cone axis using the inverse transpose
    var normalMatrix = transpose((float3x3)instance.invLocalTransform);
    var worldAxis = normalize(mul(normalMatrix, localAxis));
    var worldCentroid = mul(instance.localTransform, float4(cluster.centroid.xyz, 1.0)).xyz;
    var viewDirection = normalize(sceneViewData.cameraPosition - worldCentroid);

    // cone.w = cos(theta), theta = cone half-angle
    var sinTheta = sqrt(max(0.0, 1.0 - cluster.cone.w * cluster.cone.w));

    // All normals in the cone point away from the camera
    return dot(worldAxis, viewDirection) < -sinTheta;
}
