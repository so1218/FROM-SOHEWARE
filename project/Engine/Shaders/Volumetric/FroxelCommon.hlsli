#ifndef FROXEL_COMMON_HLSLI
#define FROXEL_COMMON_HLSLI

#include "Common/CameraUtils.hlsli"

// フロクセルの奥行きは、近いほど細かくなるように指数で分ける
float GetFroxelNearDistance(float nearClip)
{
    return max(nearClip, kMinNearClip);
}

float GetFroxelFarDistance(float farClip, float maxDistance)
{
    return min(farClip, maxDistance);
}

// スライス番号から距離へ
float FroxelSliceToDistance(float slice, float sliceCount, float nearDistance, float farDistance)
{
    return nearDistance * pow(farDistance / nearDistance, slice / sliceCount);
}

// 距離から 0~1 の奥行き座標へ
float FroxelDistanceToDepthUV(float distance, float nearDistance, float farDistance)
{
    return log2(distance / nearDistance) / log2(farDistance / nearDistance);
}

// 画面の UV から、カメラが見ている方向
float3 GetViewRayDirection(float2 screenUV, float4x4 inverseViewProjection, float3 cameraPosition)
{
    float2 clipXY = float2(screenUV.x * 2.0f - 1.0f, (1.0f - screenUV.y) * 2.0f - 1.0f);
    float4 farPoint = mul(float4(clipXY, 1.0f, 1.0f), inverseViewProjection);
    return normalize(farPoint.xyz / farPoint.w - cameraPosition);
}

// 深度から、カメラから物までの距離
float CalculateSceneDistance(float2 screenUV, float sceneDepth, float4x4 inverseViewProjection, float3 cameraPosition)
{
    float4 sceneWorld = mul(float4(screenUV.x * 2.0f - 1.0f, (1.0f - screenUV.y) * 2.0f - 1.0f, sceneDepth, 1.0f), inverseViewProjection);
    return length(sceneWorld.xyz / sceneWorld.w - cameraPosition);
}

// 通った跡の地図の UV
float2 CalculateTrailUV(float3 worldPosition, float2 trailCenter, float trailWorldSize)
{
    return (worldPosition.xz - trailCenter) / trailWorldSize + 0.5f;
}

// 跡の強さを、体の近くだけに絞った 0 ~ 1 にする
float NormalizeTrailStrength(float trail, float threshold)
{
    return saturate((trail - threshold) / max(1.0f - threshold, 1e-3f));
}

// 高さの霧が一番濃い高さ
float EvaluateFogReferenceHeight(float3 position, float baseHeight, uint hasTerrain, float terrainFollow,
    float2 terrainTexcoordOrigin, float2 terrainTexcoordScale, float terrainBaseY, float terrainMaxHeight, float terrainFogOffset,
    Texture2D<float> terrainHeightMap, SamplerState heightSampler)
{
    if (hasTerrain == 0 || terrainFollow <= 0.0f)
    {
        return baseHeight;
    }

    float2 terrainUV = (position.xz - terrainTexcoordOrigin) * terrainTexcoordScale;
    // 地形の外では、端へ向かって世界の高さの霧に戻す
    float2 distanceToEdge = min(terrainUV, 1.0f - terrainUV);
    float insideRatio = saturate(min(distanceToEdge.x, distanceToEdge.y) * 20.0f);
    if (insideRatio <= 0.0f)
    {
        return baseHeight;
    }

    float heightRatio = terrainHeightMap.SampleLevel(heightSampler, terrainUV, 0);
    float groundHeight = terrainBaseY + (heightRatio - 0.5f) * terrainMaxHeight;
    return lerp(baseHeight, groundHeight + terrainFogOffset, saturate(terrainFollow) * insideRatio);
}

#endif
