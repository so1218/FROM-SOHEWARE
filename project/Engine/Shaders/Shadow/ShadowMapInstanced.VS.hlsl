#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Shadow/ShadowCommon.hlsli"

ConstantBuffer<InstanceOffset> gInstanceOffset : register(b7);
ConstantBuffer<ShadowData> gShadowData : register(b8);
ConstantBuffer<CascadeConstant> gCascadeConstant : register(b9);
StructuredBuffer<Object3DInstanceData> gInstanceData : register(t10);

ShadowVSOutput main(VertexShaderInput input, uint instanceID : SV_InstanceID)
{
    ShadowVSOutput output;

    uint index = gInstanceOffset.baseInstanceIndex + instanceID;
    float4x4 worldMatrix = gInstanceData[index].World;

    float4 worldPosition = mul(input.position, worldMatrix);

    // 今描いているカスケードの、ライトから見た位置にする
    output.position = mul(worldPosition, gShadowData.cascadeLightViewProj[gCascadeConstant.cascadeIndex]);
    output.texcoord = input.texcoord;
    output.worldY = worldPosition.y;

    return output;
}
