#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Shadow/ShadowCommon.hlsli"

ConstantBuffer<TransformationMatrix> gTransformationMatrix : register(b6);
ConstantBuffer<ShadowData> gShadowData : register(b8);
ConstantBuffer<CascadeConstant> gCascadeConstant : register(b9);
// 骨ごとのスキニングの行列
StructuredBuffer<Well> gMatrixPalette : register(t0);

struct SkinningVertexShaderInput
{
    float4 position : POSITION0;
    float2 texcoord : TEXCOORD0;
    float3 normal : NORMAL0;
    float4 weight : WEIGHT0;
    int4 index : INDEX0;
};

// 影には法線が要らないので、位置だけをスキニングする
float4 SkinningPosition(float4 position, float4 weight, int4 index)
{
    float4 skinnedPosition =
        mul(position, gMatrixPalette[index.x].skeletonSpaceMatrix) * weight.x +
        mul(position, gMatrixPalette[index.y].skeletonSpaceMatrix) * weight.y +
        mul(position, gMatrixPalette[index.z].skeletonSpaceMatrix) * weight.z +
        mul(position, gMatrixPalette[index.w].skeletonSpaceMatrix) * weight.w;

    skinnedPosition.w = 1.0f;
    return skinnedPosition;
}

ShadowVSOutput main(SkinningVertexShaderInput input)
{
    ShadowVSOutput output;

    float4 skinnedPosition = SkinningPosition(input.position, input.weight, input.index);

    float4 worldPosition = mul(skinnedPosition, gTransformationMatrix.World);

    // 今描いているカスケードの、ライトから見た位置にする
    output.position = mul(worldPosition, gShadowData.cascadeLightViewProj[gCascadeConstant.cascadeIndex]);

    output.texcoord = input.texcoord;
    output.worldY = worldPosition.y;

    return output;
}
