#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"

ConstantBuffer<FrameData> gFrameData : register(b0);
cbuffer DirectionalLights : register(b1)
{
    DirectionalLight gDirectionalLights[MAX_DIRECTIONAL_LIGHTS];
};
ConstantBuffer<InstanceOffset> gInstanceOffset : register(b7);

StructuredBuffer<Object3DInstanceData> gInstanceData : register(t10);

VertexShaderOutput main(Object3DVSInputInstanced input)
{
    VertexShaderOutput output;

    uint index = input.instanceID + gInstanceOffset.baseInstanceIndex;
    Object3DInstanceData instance = gInstanceData[index];

    float4 worldPosition = mul(input.position, instance.World);
    output.worldPosition = worldPosition.xyz;
    output.position = mul(worldPosition, gFrameData.viewProjectionMatrix);

    output.texcoord = input.texcoord;
    output.normal = normalize(mul(input.normal, (float3x3) instance.WorldInverseTranspose));
    output.tangent = normalize(mul(input.tangent, (float3x3) instance.World));
    output.worldColor = instance.WorldColor;

    return output;
}
