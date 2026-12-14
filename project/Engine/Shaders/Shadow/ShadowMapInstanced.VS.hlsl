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
    
    uint index = gInstanceOffset.gBaseInstanceIndex + instanceID;
    float4x4 worldMatrix = gInstanceData[index].World;

    // World行列を適用
    float4 worldPos = mul(input.position, worldMatrix);

    // ライトビュープロジェクションを適用
    output.position = mul(worldPos, gShadowData.cascadeLightViewProj[gCascadeConstant.cascadeIndex]);
    output.texcoord = input.texcoord;
    output.worldY = worldPos.y;

    return output;
}