#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Environment/TreeWind.hlsli"

ConstantBuffer<FrameData> gFrameData : register(b0);
ConstantBuffer<GlobalEnvironmentData> gEnvironmentData : register(b4);
ConstantBuffer<LeafMaterialData> gMaterial : register(b5);
ConstantBuffer<TreeInstanceOffset> gTreeInstanceOffset : register(b9);

StructuredBuffer<TreeInstanceData> gInstanceData : register(t10);
Texture2D<float> gWindMap : register(t11);

SamplerState gLinearWrapSampler : register(s2);


struct TreeVSInput
{
    float4 position : POSITION0;
    float2 texcoord : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 tangent : TANGENT0;
};

struct TreePSInput
{
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD;
    float3 normal : NORMAL;
    float3 tangent : TANGENT;
    float3 worldPosition : WORLD_POSITION;
    float ao : COLOR0;            // 根元ほど暗くする
    float lodFade : BLENDWEIGHT;
};

TreePSInput main(TreeVSInput input, uint instanceID : SV_InstanceID)
{
    TreeInstanceData instance = gInstanceData[instanceID + gTreeInstanceOffset.baseInstanceIndex];

    float3 localPosition = input.position.xyz;
    float3 worldPosition = mul(float4(localPosition, 1.0f), instance.worldMatrix).xyz;
    float3 rootPosition = instance.worldMatrix[3].xyz;

    // 根元 〜 てっぺん
    float heightRatio = saturate((worldPosition.y - rootPosition.y) / max(gMaterial.treeHeight, 0.1f));

    float3 worldNormal = normalize(mul(input.normal, (float3x3) instance.worldMatrix));
    float3 worldTangent = normalize(mul(input.tangent, (float3x3) instance.worldMatrix));

    TreeWind wind = EvaluateTreeWind(rootPosition, heightRatio,
        gEnvironmentData.windDirection, gEnvironmentData.windOffset, gEnvironmentData.windSpeed, gEnvironmentData.windTime,
        gMaterial.gustScale, gMaterial.gustStrength, gMaterial.windSpeedMultiplier, gMaterial.trunkFlexibility,
        gWindMap, gLinearWrapSampler);
    float3 bentPosition = rootPosition + mul(worldPosition - rootPosition, wind.bendRotation);
    worldNormal = mul(worldNormal, wind.bendRotation);
    worldTangent = mul(worldTangent, wind.bendRotation);

    // 葉だけ細かく揺らす
    if (gTreeInstanceOffset.isLeaf != 0)
    {
        bentPosition += GetLeafFlutterOffset(wind, localPosition, worldNormal, gMaterial.leafFlutterAmount);
    }

    TreePSInput output;
    output.position = mul(float4(bentPosition, 1.0f), gFrameData.viewProjectionMatrix);
    output.worldPosition = bentPosition;
    output.texcoord = input.texcoord;
    output.normal = worldNormal;
    output.tangent = worldTangent;
    output.ao = lerp(0.3f, 1.0f, saturate(heightRatio * 2.0f));
    output.lodFade = instance.lodFade;
    return output;
}
