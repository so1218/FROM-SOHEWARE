#include "Common/ShaderConstants.hlsli"
#include "Common/MathUtils.hlsli"

ConstantBuffer<FrameData> gFrameData : register(b0);
ConstantBuffer<InteractionConstants> gInteractionConstants : register(b1);
StructuredBuffer<InteractionEntity> gEntities : register(t0);
Texture2D<float> gTerrainHeightMap : register(t1);
Texture2D<float4> gPreviousInteractionMap : register(t2);
SamplerState gLinearSampler : register(s0);
SamplerState gPointSampler : register(s1);

RWTexture2D<float4> gOutputInteractionMap : register(u0);

float2 CalculateTerrainUV(float2 worldXZ)
{
    float u = (worldXZ.x - gInteractionConstants.terrainCenter.x) / gInteractionConstants.terrainSize.x + 0.5f;
    float v = (worldXZ.y - gInteractionConstants.terrainCenter.y) / gInteractionConstants.terrainSize.y + 0.5f;
    return float2(u, v);
}

[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    uint2 pixelPosition = dispatchThreadID.xy;
    uint width, height;
    gOutputInteractionMap.GetDimensions(width, height);
    if (pixelPosition.x >= width || pixelPosition.y >= height)
        return;

    float2 uv = (pixelPosition + 0.5f) / float2(width, height);
    float2 worldXZ = gInteractionConstants.centerWorldPos + (uv - 0.5f) * gInteractionConstants.worldSize;

    float2 terrainUV = CalculateTerrainUV(worldXZ);
    float rawHeight = gTerrainHeightMap.SampleLevel(gLinearSampler, terrainUV, 0).r;
    float terrainHeight = (rawHeight - 0.5f) * gInteractionConstants.terrainHeightScale;

    // 地図の中心は動くので、前のフレームの跡をずらして読み、だんだん薄くする
    float2 worldDelta = gInteractionConstants.centerWorldPos - gInteractionConstants.prevCenterWorldPos;
    float2 previousUV = uv + (worldDelta / gInteractionConstants.worldSize);

    float fadedTrail = 0.0f;
    if (all(previousUV >= 0.0f) && all(previousUV <= 1.0f))
    {
        float4 previousData = gPreviousInteractionMap.SampleLevel(gPointSampler, previousUV, 0);
        fadedTrail = max(0.0f, previousData.a - (gFrameData.deltaTime / gInteractionConstants.trailDuration));

        // 地図の端では跡を薄くして、外へ出たときに急に消えないようにする
        float2 edgeFade = smoothstep(0.0f, 0.05f, previousUV) * smoothstep(1.0f, 0.95f, previousUV);
        fadedTrail *= (edgeFade.x * edgeFade.y);
    }

    float maxCurrentStrength = 0.0f;
    float2 totalPushDirection = float2(0.0f, 0.0f);

    // 近くにいるプレイヤーなどが押す向きと強さを足していく
    for (uint i = 0; i < gInteractionConstants.entityCount; ++i)
    {
        InteractionEntity entity = gEntities[i];

        float heightDifference = abs(entity.position.y - terrainHeight);
        if (heightDifference > entity.maxVerticalDist)
            continue;

        float2 differenceXZ = worldXZ - entity.position.xz;
        float distanceXZ = length(differenceXZ);

        if (distanceXZ < entity.radius)
        {
            float verticalFactor = smoothstep(1.0f, 0.0f, saturate(heightDifference / entity.maxVerticalDist));
            float horizontalFactor = smoothstep(1.0f, 0.0f, saturate(distanceXZ / entity.radius));
            float strength = horizontalFactor * verticalFactor * entity.forceMultiplier;

            maxCurrentStrength = max(maxCurrentStrength, strength);

            float2 radialDirection = (distanceXZ > kEpsilon) ? (differenceXZ / distanceXZ) : float2(0.0f, 1.0f);
            float2 entityPushDirection = float2(0.0f, 0.0f);

            float speedSq = dot(entity.velocity.xz, entity.velocity.xz);
            float2 moveDirection = (speedSq > 0.01f) ? normalize(entity.velocity.xz) : radialDirection;

            // 進む向きと外向きを混ぜて、船の引き波のように押しのける
            float2 wakeDirection = normalize(moveDirection * 0.4f + radialDirection * 0.6f);
            entityPushDirection = wakeDirection * strength;

            totalPushDirection += entityPushDirection;
        }
    }

    // 押す向きは0~1に詰めて書く
    float directionLengthSquared = dot(totalPushDirection, totalPushDirection);
    float2 finalPushDirection = (directionLengthSquared > kEpsilon) ? (totalPushDirection * rsqrt(directionLengthSquared)) : float2(0.0f, 0.0f);
    float2 encodedDirection = finalPushDirection * 0.5f + 0.5f;

    gOutputInteractionMap[pixelPosition] = float4(encodedDirection, maxCurrentStrength, max(maxCurrentStrength, fadedTrail));
}
