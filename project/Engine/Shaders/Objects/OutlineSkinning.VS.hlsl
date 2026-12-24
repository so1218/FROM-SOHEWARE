#include "Common/Object3D.hlsli"
#include "Common/ShaderConstants.hlsli"

struct SkinningVSInput
{
    float4 position : POSITION0;
    float2 texcoord : TEXCOORD0;
    float3 normal : NORMAL0;
    float4 weight : WEIGHT0;
    int4 index : INDEX0;
    float3 tangent : TANGENT0;
    float3 smoothNormal : TEXCOORD1;
};

struct OutlineVSOutput
{
    float4 position : SV_POSITION;
};

ConstantBuffer<FrameData> gFrameData : register(b0);
ConstantBuffer<MaterialData> gMaterialData : register(b5);
ConstantBuffer<TransformationMatrix> gTransformationMatrix : register(b6);
StructuredBuffer<Well> gMatrixPalette : register(t0);

Skinned Skinning(SkinningVSInput input)
{
    Skinned skinned;

    skinned.position = mul(input.position, gMatrixPalette[input.index.x].skeletonSpaceMatrix) * input.weight.x;
    skinned.position += mul(input.position, gMatrixPalette[input.index.y].skeletonSpaceMatrix) * input.weight.y;
    skinned.position += mul(input.position, gMatrixPalette[input.index.z].skeletonSpaceMatrix) * input.weight.z;
    skinned.position += mul(input.position, gMatrixPalette[input.index.w].skeletonSpaceMatrix) * input.weight.w;
    skinned.position.w = 1.0f;

    skinned.normal = mul(input.normal, (float3x3) gMatrixPalette[input.index.x].skeletonSpaceInverseTransposeMatrix) * input.weight.x;
    skinned.normal += mul(input.normal, (float3x3) gMatrixPalette[input.index.y].skeletonSpaceInverseTransposeMatrix) * input.weight.y;
    skinned.normal += mul(input.normal, (float3x3) gMatrixPalette[input.index.z].skeletonSpaceInverseTransposeMatrix) * input.weight.z;
    skinned.normal += mul(input.normal, (float3x3) gMatrixPalette[input.index.w].skeletonSpaceInverseTransposeMatrix) * input.weight.w;
    skinned.normal = normalize(skinned.normal);

    skinned.tangent = mul(input.tangent, (float3x3) gMatrixPalette[input.index.x].skeletonSpaceInverseTransposeMatrix) * input.weight.x;
    skinned.tangent += mul(input.tangent, (float3x3) gMatrixPalette[input.index.y].skeletonSpaceInverseTransposeMatrix) * input.weight.y;
    skinned.tangent += mul(input.tangent, (float3x3) gMatrixPalette[input.index.z].skeletonSpaceInverseTransposeMatrix) * input.weight.z;
    skinned.tangent += mul(input.tangent, (float3x3) gMatrixPalette[input.index.w].skeletonSpaceInverseTransposeMatrix) * input.weight.w;
    skinned.tangent = normalize(skinned.tangent);

    skinned.smoothNormal = mul(input.smoothNormal, (float3x3) gMatrixPalette[input.index.x].skeletonSpaceInverseTransposeMatrix) * input.weight.x;
    skinned.smoothNormal += mul(input.smoothNormal, (float3x3) gMatrixPalette[input.index.y].skeletonSpaceInverseTransposeMatrix) * input.weight.y;
    skinned.smoothNormal += mul(input.smoothNormal, (float3x3) gMatrixPalette[input.index.z].skeletonSpaceInverseTransposeMatrix) * input.weight.z;
    skinned.smoothNormal += mul(input.smoothNormal, (float3x3) gMatrixPalette[input.index.w].skeletonSpaceInverseTransposeMatrix) * input.weight.w;
    skinned.smoothNormal = normalize(skinned.smoothNormal);

    return skinned;
}

OutlineVSOutput main(SkinningVSInput input)
{
    OutlineVSOutput output;

    Skinned skinned = Skinning(input);

    float4 clipPosition = mul(skinned.position, gTransformationMatrix.WVP);

    // 角でも線が切れないよう、なめらかにした法線の向きへ押し出す
    float3 normal = normalize(skinned.smoothNormal);
    float4 clipNormal = mul(float4(normal, 0.0f), gTransformationMatrix.WVP);

    float2 offsetDirection = normalize(clipNormal.xy);
    float2 ndcPixelSize = float2(2.0f, 2.0f) / gFrameData.screenResolution;

    // 遠いほど太くして画面上の太さをそろえ、遠すぎるときは太くしすぎない
    float depthScale = min(clipPosition.w, 20.0f);
    float2 offset = offsetDirection * ndcPixelSize * gMaterialData.outlineWidth * depthScale;

    output.position = clipPosition;
    output.position.xy += offset;

    return output;
}
