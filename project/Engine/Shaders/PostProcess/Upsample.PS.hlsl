#include "Common/ShaderConstants.hlsli"
#include "Common/FullScreenQuad.hlsli"

Texture2D gTexture : register(t0); // 1つ下の低い解像度の絵
SamplerState gLinearSampler : register(s0);
ConstantBuffer<BloomSettings> gBloomSettings : register(b0);

float4 main(VSOutput input) : SV_TARGET
{
    float2 uv = input.uv;
    float2 offset = gBloomSettings.texelSize * gBloomSettings.radius;

    float x = offset.x;
    float y = offset.y;

    // 周りの9か所を、真ん中ほど重くして混ぜる
    float4 topLeft = gTexture.Sample(gLinearSampler, uv + float2(-x, -y));
    float4 top = gTexture.Sample(gLinearSampler, uv + float2(0, -y));
    float4 topRight = gTexture.Sample(gLinearSampler, uv + float2(x, -y));
    float4 left = gTexture.Sample(gLinearSampler, uv + float2(-x, 0));
    float4 center = gTexture.Sample(gLinearSampler, uv + float2(0, 0));
    float4 right = gTexture.Sample(gLinearSampler, uv + float2(x, 0));
    float4 bottomLeft = gTexture.Sample(gLinearSampler, uv + float2(-x, y));
    float4 bottom = gTexture.Sample(gLinearSampler, uv + float2(0, y));
    float4 bottomRight = gTexture.Sample(gLinearSampler, uv + float2(x, y));

    float4 upsampleColor = center * 4.0;
    upsampleColor += (top + left + right + bottom) * 2.0;
    upsampleColor += (topLeft + topRight + bottomLeft + bottomRight) * 1.0;
    upsampleColor *= (1.0 / 16.0);

    return upsampleColor;
}
