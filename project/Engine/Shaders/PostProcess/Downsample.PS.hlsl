#include "Common/ShaderConstants.hlsli"
#include "Common/FullScreenQuad.hlsli"

Texture2D gTexture : register(t0);
SamplerState gLinearSampler : register(s0);
ConstantBuffer<BloomSettings> gBloomSettings : register(b0);

float4 main(VSOutput input) : SV_TARGET
{
    float2 uv = input.uv;
    float2 texelSize = gBloomSettings.texelSize;

    // 13か所を重みを付けて混ぜ、縮めたときに明るい点がちらつかないようにする
    float4 outerTopLeft = gTexture.Sample(gLinearSampler, uv + float2(-2.0, -2.0) * texelSize);
    float4 outerTop = gTexture.Sample(gLinearSampler, uv + float2(0.0, -2.0) * texelSize);
    float4 outerTopRight = gTexture.Sample(gLinearSampler, uv + float2(2.0, -2.0) * texelSize);
    float4 outerLeft = gTexture.Sample(gLinearSampler, uv + float2(-2.0, 0.0) * texelSize);
    float4 center = gTexture.Sample(gLinearSampler, uv + float2(0.0, 0.0) * texelSize);
    float4 outerRight = gTexture.Sample(gLinearSampler, uv + float2(2.0, 0.0) * texelSize);
    float4 outerBottomLeft = gTexture.Sample(gLinearSampler, uv + float2(-2.0, 2.0) * texelSize);
    float4 outerBottom = gTexture.Sample(gLinearSampler, uv + float2(0.0, 2.0) * texelSize);
    float4 outerBottomRight = gTexture.Sample(gLinearSampler, uv + float2(2.0, 2.0) * texelSize);
    float4 innerTopLeft = gTexture.Sample(gLinearSampler, uv + float2(-1.0, -1.0) * texelSize);
    float4 innerTopRight = gTexture.Sample(gLinearSampler, uv + float2(1.0, -1.0) * texelSize);
    float4 innerBottomLeft = gTexture.Sample(gLinearSampler, uv + float2(-1.0, 1.0) * texelSize);
    float4 innerBottomRight = gTexture.Sample(gLinearSampler, uv + float2(1.0, 1.0) * texelSize);

    float4 color = center * 0.125;
    color += (outerTopLeft + outerTopRight + outerBottomLeft + outerBottomRight) * 0.03125;
    color += (outerTop + outerLeft + outerRight + outerBottom) * 0.0625;
    color += (innerTopLeft + innerTopRight + innerBottomLeft + innerBottomRight) * 0.125;

    return color;
}
