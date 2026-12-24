#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Common/ShadowUtils.hlsli"
#include "Common/LightingUtils.hlsli"
#include "Common/NormalUtils.hlsli"
#include "Common/PBRUtils.hlsli"

ConstantBuffer<FrameData> gFrameData : register(b0);

cbuffer DirectionalLights : register(b1)
{
    DirectionalLight gDirectionalLights[MAX_DIRECTIONAL_LIGHTS];
};

cbuffer PointLights : register(b2)
{
    PointLight gPointLights[MAX_POINT_LIGHTS];
};

cbuffer SpotLights : register(b3)
{
    SpotLight gSpotLights[MAX_SPOT_LIGHTS];
};

ConstantBuffer<GlobalEnvironmentData> gEnvironmentData : register(b4);
ConstantBuffer<TrunkMaterialData> gMaterial : register(b6);
ConstantBuffer<ShadowData> gShadowData : register(b8);

Texture2D<float4> gTexture : register(t0);
Texture2DArray<float> gShadowMapArray : register(t2);
Texture2D<float4> gNormalTexture : register(t5);

SamplerState gSampler : register(s0);
SamplerComparisonState gShadowSampler : register(s1);

struct TreeTrunkPSInput
{
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD;
    float3 normal : NORMAL;
    float3 tangent : TANGENT;
    float3 worldPosition : WORLD_POSITION;
    float ao : COLOR0;
    float lodFade : BLENDWEIGHT;
};

PixelShaderOutput main(TreeTrunkPSInput input)
{
    PixelShaderOutput output;

    float3 toCamera = gFrameData.cameraWorldPosition - input.worldPosition;
    float viewDepth = length(toCamera);

    // カメラのすぐ近くの幹は、視界をふさがないよう消す
    float proximityFade = saturate((viewDepth - gMaterial.nearFadeMinDist) / max(gMaterial.nearFadeMaxDist - gMaterial.nearFadeMinDist, kEpsilon));

    // 遠くで切り替わる分と近くで消える分の、薄いほうを使う
    float finalFade = min(input.lodFade, proximityFade);

    // 半透明にせず、ディザで点を抜いて消していく
    float dither = InterleavedGradientNoise(input.position.xy);
    clip(finalFade - dither);

    float4 textureColor = gTexture.Sample(gSampler, input.texcoord);
    float3 baseColor = textureColor.rgb * gMaterial.color.rgb;

    float wetness = gEnvironmentData.surfaceWetness;

    // 雨で濡れると暗く、つるつるになる
    baseColor *= lerp(1.0f, gEnvironmentData.wetDarkening, wetness);
    float baseRoughness = clamp(gMaterial.roughness, 0.05f, 1.0f);
    float roughness = min(baseRoughness, lerp(baseRoughness, gEnvironmentData.wetRoughness, wetness));

    float3 worldNormal = normalize(input.normal);
    float3 worldTangent = normalize(input.tangent);

    float3 normal = CalculateNormalFromMap(worldNormal, worldTangent, input.texcoord, gMaterial.normalIntensity, gNormalTexture, gSampler);

    float3 toEyeWorld = normalize(gFrameData.cameraWorldPosition - input.worldPosition);

    float shadowFactor = 1.0f;
    if (gDirectionalLights[0].enable)
    {
        float viewDepth = distance(gFrameData.cameraWorldPosition, input.worldPosition);
        float3 lightDirection = normalize(-gDirectionalLights[0].direction);
        shadowFactor = CalculateShadowCSM(
            input.worldPosition, normal, viewDepth, lightDirection,
            gMaterial.shadowDensity, gShadowData.cascadeSplits,
            gMaterial.shadowNormalBias, gMaterial.shadowBias, gMaterial.shadowSoftness,
            gShadowData.cascadeLightViewProj, gShadowMapArray, gShadowSampler);
    }

    SurfaceData surface;
    surface.albedo = baseColor;
    surface.pbrAlbedo = baseColor;
    surface.specularColor = 0.0f.xxx;
    surface.normal = normal;
    surface.roughness = roughness;
    surface.metalness = 0.0f;
    surface.shininess = 1.0f;
    surface.diffuseReflection = 1.0f;
    surface.lightMode = SHADING_MODEL_PBR;

    float3 finalColor = ApplyDirectionalLightsPBR(surface, toEyeWorld, shadowFactor, gDirectionalLights);
    finalColor += ApplyPointLights(surface, input.worldPosition, toEyeWorld, gPointLights);
    finalColor += ApplySpotLights(surface, input.worldPosition, toEyeWorld, gSpotLights);

    float NdotV = max(dot(surface.normal, toEyeWorld), 0.0f);

    // 濡れているほど水の反射率に近づける
    float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), float3(0.02f, 0.02f, 0.02f), wetness);

    float3 specularRatio = FresnelSchlickRoughness(NdotV, F0, surface.roughness);
    float3 diffuseRatio = float3(1.0f, 1.0f, 1.0f) - specularRatio;

    // 空と地面の色による環境光
    float3 reflectDirection = reflect(-toEyeWorld, surface.normal);
    float skyWeight = saturate(reflectDirection.y * 0.5f + 0.5f);
    float3 envSkyColor = lerp(gEnvironmentData.ambientGroundColor.rgb, gEnvironmentData.ambientSkyColor.rgb, skyWeight);

    float3 ambientSpecular = envSkyColor * specularRatio;

    float skyLight = saturate(surface.normal.y * 0.5f + 0.5f);
    float3 ambientDiffuse = diffuseRatio * surface.pbrAlbedo * lerp(gEnvironmentData.ambientGroundColor.rgb, gEnvironmentData.ambientSkyColor.rgb, skyLight);

    float3 ambient = (ambientDiffuse + ambientSpecular) * gMaterial.environmentMapIntensity;
    finalColor += ambient * input.ao;

    output.color = float4(finalColor, 1.0f);
    output.normal = float4(normal, 1.0f);

    return output;
}
