#ifndef SHADOW_UTILS_HLSLI
#define SHADOW_UTILS_HLSLI

#include "Common/ShaderConstants.hlsli"

// 影を落とす距離の手前1割で、影をだんだん消す
float CalculateShadowDistanceFade(float viewDepth, float4 cascadeSplits)
{
    float shadowDistance = cascadeSplits[MAX_CASCADE_COUNT - 1];
    return saturate((viewDepth - shadowDistance * 0.9f) / max(shadowDistance * 0.1f, 0.001f));
}

// 影の境目をぼかすために、円の中に散らした16か所
static const float2 kPoissonDisk[16] =
{
    float2(-0.94201624, -0.39906216), float2(0.94558609, -0.76890725),
    float2(-0.094184101, -0.92938870), float2(0.34495938, 0.29387760),
    float2(-0.91588581, 0.45771432), float2(-0.81544232, -0.87912464),
    float2(-0.38277543, 0.27676845), float2(0.97484398, 0.75648379),
    float2(0.44323325, -0.97511554), float2(0.53742981, -0.47373420),
    float2(-0.26496911, -0.41893023), float2(0.79197514, 0.19090188),
    float2(-0.24188840, 0.99706507), float2(-0.81409955, 0.91437590),
    float2(0.19984126, 0.78641367), float2(0.14383161, -0.14100790)
};

// 1つのカスケードの影の地図から、影になっていない割合を0~1で返す
float SampleSingleCascade(
    float3 worldPosition, float3 normal, uint cascadeIndex, float3 lightDirection,
    float shadowNormalBias, float shadowBias, float shadowSoftness,
    matrix cascadeLightViewProj,
    Texture2DArray<float> shadowMapArray,
    SamplerComparisonState shadowSampler)
{
    float NdotL = dot(normal, lightDirection);

    // 光から見て斜めな面ほど法線の向きにずらして、縞模様の影を防ぐ
    float biasScale = saturate(1.0f - NdotL);
    float worldNormalBias = shadowNormalBias * biasScale;
    float3 biasedWorldPosition = worldPosition + normal * worldNormalBias;

    float4 shadowCoord = mul(float4(biasedWorldPosition, 1.0f), cascadeLightViewProj);
    float3 shadowMapPosition = shadowCoord.xyz / shadowCoord.w;

    shadowMapPosition.x = shadowMapPosition.x * 0.5f + 0.5f;
    shadowMapPosition.y = -shadowMapPosition.y * 0.5f + 0.5f;

    float currentDepth = shadowMapPosition.z - shadowBias;

    // 影の地図の外は影が無いものとする
    if (shadowMapPosition.z < 0.0f || shadowMapPosition.z > 1.0f ||
        shadowMapPosition.x < 0.0f || shadowMapPosition.x > 1.0f ||
        shadowMapPosition.y < 0.0f || shadowMapPosition.y > 1.0f)
    {
        return 1.0f;
    }

    float2 texelSize = 1.0f / SHADOW_MAP_RESOLUTION;
    float softness = max(shadowSoftness, 1.0f);
    float shadow = 0.0f;

    // 散らした16か所を比べて平均し、影の境目をぼかす
    [unroll]
    for (int i = 0; i < 16; ++i)
    {
        float2 offset = kPoissonDisk[i] * texelSize * softness;
        shadow += shadowMapArray.SampleCmpLevelZero(
            shadowSampler,
            float3(shadowMapPosition.xy + offset, cascadeIndex),
            currentDepth
        );
    }

    return shadow * (1.0f / 16.0f);
}

// 距離でカスケードを選んで影を求め、影の明るさを0~1で返す
float CalculateShadowCSM(
    float3 worldPosition, float3 normal, float viewDepth, float3 lightDirection,
    float shadowDensity, float4 cascadeSplits,
    float shadowNormalBias, float shadowBias, float shadowSoftness,
    float4x4 cascadeLightViewProj[MAX_CASCADE_COUNT],
    Texture2DArray<float> shadowMapArray,
    SamplerComparisonState shadowSampler)
{
    // 一番遠いカスケードより遠い所は影が無い
    if (viewDepth > cascadeSplits[MAX_CASCADE_COUNT - 1])
        return 1.0f;

    float minShadow = 1.0f - saturate(shadowDensity);
    float distanceFade = CalculateShadowDistanceFade(viewDepth, cascadeSplits);

    if (dot(normal, lightDirection) <= 0.0f)
        return lerp(minShadow, 1.0f, distanceFade);

    uint cascadeIndex = 0;
    [unroll]
    for (uint i = 0; i < MAX_CASCADE_COUNT - 1; ++i)
    {
        if (viewDepth > cascadeSplits[i])
        {
            cascadeIndex = i + 1;
        }
    }

    float shadowVisibility = SampleSingleCascade(
        worldPosition, normal, cascadeIndex, lightDirection,
        shadowNormalBias, shadowBias, shadowSoftness,
        cascadeLightViewProj[cascadeIndex], shadowMapArray, shadowSampler
    );

    // カスケードが切り替わる所で影の粗さが急に変わらないよう、境目の手前で次のカスケードと混ぜる
    if (cascadeIndex < MAX_CASCADE_COUNT - 1)
    {
        float nextSplitDistance = cascadeSplits[cascadeIndex];
        float blendBand = 2.0f;
        float blendFactor = smoothstep(nextSplitDistance - blendBand, nextSplitDistance, viewDepth);

        if (blendFactor > 0.0f)
        {
            float nextShadowVisibility = SampleSingleCascade(
                worldPosition, normal, cascadeIndex + 1, lightDirection,
                shadowNormalBias, shadowBias, shadowSoftness,
                cascadeLightViewProj[cascadeIndex + 1], shadowMapArray, shadowSampler
            );
            shadowVisibility = lerp(shadowVisibility, nextShadowVisibility, blendFactor);
        }
    }

    return lerp(lerp(minShadow, 1.0f, shadowVisibility), 1.0f, distanceFade);
}

#endif
