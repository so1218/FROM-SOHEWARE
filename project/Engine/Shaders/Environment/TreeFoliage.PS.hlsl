#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Common/MathUtils.hlsli"
#include "Common/ShadowUtils.hlsli"

ConstantBuffer<FrameData> gFrameData : register(b0);
cbuffer DirectionalLights : register(b1)
{
    DirectionalLight gDirectionalLights[MAX_DIRECTIONAL_LIGHTS];
};
ConstantBuffer<GlobalEnvironmentData> gEnvironmentData : register(b4);
ConstantBuffer<LeafMaterialData> gMaterial : register(b5);
ConstantBuffer<ShadowData> gShadowData : register(b8);

Texture2DArray<float> gShadowMapArray : register(t2);
Texture2D<float4> gAlbedoAlphaTexture : register(t12);

SamplerComparisonState gShadowSampler : register(s1);
SamplerState gAnisoSampler : register(s3);

struct TreeFoliagePSInput
{
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD;
    float3 normal : NORMAL;
    float3 tangent : TANGENT;
    float3 worldPosition : WORLD_POSITION;
    float ao : COLOR0;
    float lodFade : BLENDWEIGHT;
};

float CalculateFastShadowCSM(float3 worldPosition, float3 normal, float viewDepth);

PixelShaderOutput main(TreeFoliagePSInput input, bool isFrontFace : SV_IsFrontFace)
{
    PixelShaderOutput output;

    float3 toCamera = gFrameData.cameraWorldPosition - input.worldPosition;
    float viewDepth = length(toCamera);

    // カメラのすぐ近くの葉は、視界をふさがないよう消す
    float proximityFade = saturate((viewDepth - gMaterial.nearFadeMinDist) / (gMaterial.nearFadeMaxDist - gMaterial.nearFadeMinDist));

    // 遠くで切り替わる分と近くで消える分の、薄いほうを使う
    float finalFade = min(input.lodFade, proximityFade);

    // 半透明にせず、ディザで点を抜いて消していく
    float dither = InterleavedGradientNoise(input.position.xy);
    clip(finalFade - dither);

    float4 albedoAlpha = gAlbedoAlphaTexture.Sample(gAnisoSampler, input.texcoord);

    clip(albedoAlpha.a - 0.05f);

    albedoAlpha.rgb *= gMaterial.colorTint;
    float ao = gMaterial.baseAO * input.ao;

    float roughness = gMaterial.baseRoughness;

    // 両面ポリゴンなので、裏面は法線を反転する
    float faceSign = isFrontFace ? 1.0f : -1.0f;
    float3 normal = normalize(input.normal * faceSign);

    float3 toEye = toCamera / max(viewDepth, kEpsilon);
    float3 lightDirection = normalize(-gDirectionalLights[0].direction);

    float shadowFactor = CalculateFastShadowCSM(input.worldPosition, normal, viewDepth);
    shadowFactor = lerp(shadowFactor, 1.0f, CalculateShadowDistanceFade(viewDepth, gShadowData.cascadeSplits));
    float3 attenuatedLight = (gDirectionalLights[0].color.rgb * gDirectionalLights[0].intensity) * shadowFactor;

    // 光の裏側も少し明るくする
    float wrap = gMaterial.diffuseWrap;
    float NdotL = saturate((dot(normal, lightDirection) + wrap) / ((1.0f + wrap) * (1.0f + wrap)));
    float3 diffuse = albedoAlpha.rgb * attenuatedLight * NdotL;

    // 逆光のとき、葉を透けた光
    float backLight = saturate(dot(-normal, lightDirection));
    float subsurfaceIntensity = Pow5(backLight) * gMaterial.sssStrength;
    float3 transmission = (albedoAlpha.rgb * gMaterial.sssColor) * attenuatedLight * subsurfaceIntensity;

    // 直接光の鏡面反射
    float3 halfVector = normalize(lightDirection + toEye);
    float NdotH = saturate(dot(normal, halfVector));
    float NdotV = saturate(dot(normal, toEye));

    float roughnessSquared = roughness * roughness;
    float roughnessPow4 = roughnessSquared * roughnessSquared;
    float denominator = (NdotH * NdotH * (roughnessPow4 - 1.0f) + 1.0f);
    float distribution = roughnessPow4 / (kPi * denominator * denominator + kEpsilon);

    float3 F0 = 0.04f.xxx;
    float3 fresnel = F0 + (1.0f.xxx - F0) * Pow5(1.0f - saturate(dot(halfVector, toEye)));

    float3 directSpecular = (distribution * fresnel) * attenuatedLight * NdotL;

    // 空と地面の色による環境光
    float3 reflectDirection = reflect(-toEye, normal);
    float skyWeight = saturate(reflectDirection.y * 0.5f + 0.5f);
    float3 envSkyColor = lerp(gEnvironmentData.ambientGroundColor.rgb, gEnvironmentData.ambientSkyColor.rgb, skyWeight);
    envSkyColor *= (1.0f - roughness * 0.5f);

    float3 environmentFresnel = F0 + (max(1.0f.xxx - roughness, F0) - F0) * Pow5(1.0f - NdotV);
    float3 ambientSpecular = envSkyColor * environmentFresnel * ao;

    float skyLight = saturate(normal.y * 0.5f + 0.5f);
    float3 ambientDiffuse = albedoAlpha.rgb * lerp(gEnvironmentData.ambientGroundColor.rgb, gEnvironmentData.ambientSkyColor.rgb, skyLight) * ao;

    float3 finalColor = diffuse + transmission + directSpecular + ambientDiffuse + ambientSpecular;

    // Alpha to Coverageで葉のふちをなめらかにする
    float outAlpha = (albedoAlpha.a - gMaterial.alphaCutoff) / max(fwidth(albedoAlpha.a), kEpsilon) + 0.5f;

    output.color = float4(finalColor, saturate(outAlpha));
    output.normal = float4(normal, 1.0f);

    return output;
}

float CalculateFastShadowCSM(float3 worldPosition, float3 normal, float viewDepth)
{
    // 一番遠いカスケードより遠い所は影が無い
    if (viewDepth > gShadowData.cascadeSplits[MAX_CASCADE_COUNT - 1])
        return 1.0f;

    float3 lightDirection = normalize(-gDirectionalLights[0].direction);
    float NdotL = dot(normal, lightDirection);
    float minShadow = 1.0f - saturate(gMaterial.shadowDensity);

    // 光の裏側は、影の地図を読まずに影にする
    if (NdotL <= 0.0f)
        return minShadow;

    uint cascadeIndex = 0;
    [unroll]
    for (uint i = 0; i < MAX_CASCADE_COUNT - 1; ++i)
    {
        if (viewDepth > gShadowData.cascadeSplits[i])
        {
            cascadeIndex = i + 1;
        }
    }

    // 光から見て斜めな面ほど法線の向きにずらして、縞模様の影を防ぐ
    float biasScale = saturate(1.0f - NdotL);
    float3 biasedWorldPosition = worldPosition + normal * (gMaterial.shadowNormalBias * biasScale);

    float4 shadowCoord = mul(float4(biasedWorldPosition, 1.0f), gShadowData.cascadeLightViewProj[cascadeIndex]);
    float3 shadowMapPosition = shadowCoord.xyz / shadowCoord.w;

    shadowMapPosition.x = shadowMapPosition.x * 0.5f + 0.5f;
    shadowMapPosition.y = -shadowMapPosition.y * 0.5f + 0.5f;

    float currentDepth = shadowMapPosition.z - gMaterial.shadowBias;

    // 影の地図の外は影が無いものとする
    if (any(shadowMapPosition < 0.0f) || any(shadowMapPosition > 1.0f))
    {
        return 1.0f;
    }

    // 比較サンプラーで影の濃さを読み、境目をなめらかにする
    float shadowVisibility = gShadowMapArray.SampleCmpLevelZero(
        gShadowSampler,
        float3(shadowMapPosition.xy, cascadeIndex),
        currentDepth
    );

    return lerp(minShadow, 1.0f, shadowVisibility);
}
