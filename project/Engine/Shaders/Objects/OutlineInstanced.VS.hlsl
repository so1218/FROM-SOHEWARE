#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"

ConstantBuffer<FrameData> gFrameData : register(b0);
ConstantBuffer<MaterialData> gMaterialData : register(b5);
ConstantBuffer<InstanceOffset> gInstanceOffset : register(b7);
StructuredBuffer<Object3DInstanceData> gInstanceData : register(t10);

struct OutlineVSOutput
{
    float4 position : SV_POSITION;
};

OutlineVSOutput main(VertexShaderInput input, uint instanceID : SV_InstanceID)
{
    OutlineVSOutput output;

    uint index = gInstanceOffset.baseInstanceIndex + instanceID;
    float4x4 worldMatrix = gInstanceData[index].World;
    float4x4 worldViewProjection = mul(worldMatrix, gFrameData.viewProjectionMatrix);

    float4 clipPosition = mul(input.position, worldViewProjection);

    // 角でも線が切れないよう、なめらかにした法線の向きへ押し出す
    float3 normal = normalize(input.smoothNormal);
    float4 clipNormal = mul(float4(normal, 0.0f), worldViewProjection);

    float2 offsetDirection = normalize(clipNormal.xy);
    float2 ndcPixelSize = float2(2.0f, 2.0f) / gFrameData.screenResolution;
    // 遠いほど太くして画面上の太さをそろえ、遠すぎるときは太くしすぎない
    float depthScale = min(clipPosition.w, 20.0f);
    float2 offset = offsetDirection * ndcPixelSize * gMaterialData.outlineWidth * depthScale;

    output.position = clipPosition;
    output.position.xy += offset;

    return output;
}
