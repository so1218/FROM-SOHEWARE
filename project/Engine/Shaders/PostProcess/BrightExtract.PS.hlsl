#include "Common/FullScreenQuad.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Common/MathUtils.hlsli"

Texture2D gTexture : register(t0);
SamplerState gLinearSampler : register(s0);

ConstantBuffer<BrightExtractSettings> gBrightExtractSettings : register(b0);

float4 main(VSOutput input) : SV_TARGET
{
    float3 color = gTexture.Sample(gLinearSampler, input.uv).rgb;

    float brightness = max(color.r, max(color.g, color.b));
    float threshold = gBrightExtractSettings.threshold;
    float knee = 0.1f;

    // しきい値の少し手前からなめらかに取り出し、明るい所の境目で急に切り替わらないようにする
    float soft = brightness - threshold + knee;
    soft = clamp(soft, 0.0, 2.0 * knee);
    soft = (soft * soft) / max(4.0f * knee, kEpsilon);

    float contribution = max(soft, brightness - threshold) / max(brightness, kEpsilon);
    float3 extractColor = color * contribution;

    extractColor = min(extractColor, float3(10.0f, 10.0f, 10.0f));
    return float4(extractColor * gBrightExtractSettings.intensity, 1.0f);
}
