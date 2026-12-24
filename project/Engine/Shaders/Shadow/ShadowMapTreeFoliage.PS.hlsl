#include "Common/ShaderConstants.hlsli"
#include "Shadow/ShadowCommon.hlsli"

ConstantBuffer<LeafMaterialData> gMaterial : register(b2);

Texture2D<float4> gAlbedoAlphaTexture : register(t8);

SamplerState gPointSampler : register(s3);

void main(ShadowVSOutput input)
{
    float alpha = gAlbedoAlphaTexture.Sample(gPointSampler, input.texcoord).a;

    // 葉の形に切り抜いた影にするため、アルファがしきい値以下の所は影を落とさない
    clip(alpha - gMaterial.alphaCutoff);
}
