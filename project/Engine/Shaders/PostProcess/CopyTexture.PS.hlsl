#include "Common/FullScreenQuad.hlsli"

Texture2D gTexture : register(t0);
SamplerState gLinearSampler : register(s0);

float4 main(VSOutput input) : SV_TARGET
{
    return gTexture.Sample(gLinearSampler, input.uv);
}
