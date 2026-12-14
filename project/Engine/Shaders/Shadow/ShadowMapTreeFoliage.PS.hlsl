#include "Common/ShaderConstants.hlsli"
#include "Shadow/ShadowCommon.hlsli"

ConstantBuffer<LeafMaterialData> gMaterial : register(b2);

Texture2D<float4> gAlbedoAlphaTex : register(t8);

SamplerState gPointSampler : register(s3);

void main(ShadowVSOutput input)
{
    float alpha = gAlbedoAlphaTex.Sample(gPointSampler, input.texcoord).a;
    
    // アルファカットオフ以下のピクセルは影を落とさない
    clip(alpha - gMaterial.alphaCutoff);
}