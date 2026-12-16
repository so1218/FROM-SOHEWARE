#include "Common/ShaderConstants.hlsli"
#include "Common/MathUtils.hlsli"
#include "Shadow/ShadowCommon.hlsli"
#include "Environment/TreeWind.hlsli"

ConstantBuffer<LeafMaterialData> gMaterial : register(b2);
ConstantBuffer<TreeInstanceOffset> gTreeInstanceOffset : register(b3);
ConstantBuffer<ShadowData> gShadowData : register(b4);
cbuffer CascadeIndexConstants : register(b5)
{
    uint gCascadeIndex;
};
ConstantBuffer<GlobalEnvironmentData> gEnvironmentData : register(b6);

StructuredBuffer<TreeInstanceData> gInstanceData : register(t6);
Texture2D<float> gWindMap : register(t7);

SamplerState gLinearWrapSampler : register(s2);

struct ShadowVSInput
{
    float4 position : POSITION0;
    float2 texcoord : TEXCOORD0;
    float3 normal : NORMAL0;
};

ShadowVSOutput main(ShadowVSInput input, uint instanceID : SV_InstanceID)
{
    TreeInstanceData instance = gInstanceData[instanceID + gTreeInstanceOffset.baseInstanceIndex];

    float3 localPosition = input.position.xyz;
    float3 worldPosition = mul(float4(localPosition, 1.0f), instance.worldMatrix).xyz;
    float3 rootPosition = instance.worldMatrix[3].xyz;

    float heightRatio = saturate((worldPosition.y - rootPosition.y) / max(gMaterial.treeHeight, 0.1f));

    TreeWind wind = EvaluateTreeWind(rootPosition, heightRatio,
        gEnvironmentData.windDirection, gEnvironmentData.windOffset, gEnvironmentData.windSpeed, gEnvironmentData.windTime,
        gMaterial.gustScale, gMaterial.gustStrength, gMaterial.windSpeedMultiplier, gMaterial.trunkFlexibility,
        gWindMap, gLinearWrapSampler);
    float3 bentPosition = rootPosition + mul(worldPosition - rootPosition, wind.bendRotation);

    if (gTreeInstanceOffset.isLeaf != 0)
    {
        float3 worldNormal = normalize(mul(input.normal, (float3x3) instance.worldMatrix));
        worldNormal = mul(worldNormal, wind.bendRotation);
        bentPosition += GetLeafFlutterOffset(wind, localPosition, worldNormal, gMaterial.leafFlutterAmount);
    }

    ShadowVSOutput output;
    output.position = mul(float4(bentPosition, 1.0f), gShadowData.cascadeLightViewProj[gCascadeIndex]);
    output.texcoord = input.texcoord;
    output.worldY = bentPosition.y;
    return output;
}
