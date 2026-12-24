#ifndef PBR_UTILS_HLSLI
#define PBR_UTILS_HLSLI

#include "ShaderConstants.hlsli"
#include "MathUtils.hlsli"
#include "CameraUtils.hlsli"

// GGXの分布で、ハイライトの形と強さ
float DistributionGGX(float3 normal, float3 halfVector, float roughness)
{
    float roughnessSquared = roughness * roughness;
    float roughnessPow4 = roughnessSquared * roughnessSquared;
    float NdotH = max(dot(normal, halfVector), 0.0f);
    float NdotHSquared = NdotH * NdotH;

    float numerator = roughnessPow4;
    float denominator = (NdotHSquared * (roughnessPow4 - 1.0f) + 1.0f);
    denominator = kPi * denominator * denominator;

    return numerator / max(denominator, kEpsilon);
}

// 表面の細かい凹凸が光を遮る割合
float GeometrySchlickGGX(float NdotV, float roughness)
{
    float remappedRoughness = (roughness + 1.0f);
    float directLightK = (remappedRoughness * remappedRoughness) / 8.0f;

    float numerator = NdotV;
    float denominator = NdotV * (1.0f - directLightK) + directLightK;

    return numerator / max(denominator, kEpsilon);
}

float GeometrySmith(float3 normal, float3 toEye, float3 toLight, float roughness)
{
    float NdotV = max(dot(normal, toEye), 0.0f);
    float NdotL = max(dot(normal, toLight), 0.0f);
    float viewGeometry = GeometrySchlickGGX(NdotV, roughness);
    float lightGeometry = GeometrySchlickGGX(NdotL, roughness);

    return viewGeometry * lightGeometry;
}

// 粗さを考慮したFresnel
float3 FresnelSchlickRoughness(float cosTheta, float3 F0, float roughness)
{
    // 粗い材質ほど、最大反射率を下げる
    float maxReflectance = 1.0f - roughness;
    float3 F90 = max(float3(maxReflectance, maxReflectance, maxReflectance), F0);

    return F0 + (F90 - F0) * pow(clamp(1.0f - cosTheta, 0.0f, 1.0f), 5.0f);
}

// 1つのライトのPBRの明るさを、Cook-TorranceのBRDFで求める
float3 CalculatePBR(
    float3 albedo,
    float3 normal,
    float3 toEye,
    float3 toLight,
    float3 lightColor,
    float lightIntensity,
    float roughness,
    float metalness)
{
    float3 halfVector = normalize(toEye + toLight); // ハーフベクトル

    float3 F0 = float3(0.04f, 0.04f, 0.04f);
    F0 = lerp(F0, albedo, metalness);

    float distribution = DistributionGGX(normal, halfVector, roughness);
    float geometry = GeometrySmith(normal, toEye, toLight, roughness);
    float3 fresnel = FresnelSchlickRoughness(max(dot(halfVector, toEye), 0.0f), F0, roughness);

    float3 numerator = distribution * geometry * fresnel;
    float NdotL = max(dot(normal, toLight), 0.0f);
    float NdotV = max(dot(normal, toEye), 0.0f);
    float denominator = max(4.0f * NdotV * NdotL, kEpsilon);
    float3 specular = numerator / denominator;

    // 鏡面反射した分は拡散反射しない
    float3 specularRatio = fresnel;
    float3 diffuseRatio = float3(1.0f, 1.0f, 1.0f) - specularRatio;

    // 金属は拡散反射を持たない
    diffuseRatio *= 1.0f - metalness;

    return (diffuseRatio * albedo / kPi + specular) * lightColor * lightIntensity * NdotL;
}

#endif
