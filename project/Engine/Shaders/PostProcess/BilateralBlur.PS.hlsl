#include "Common/FullScreenQuad.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Common/CameraUtils.hlsli"
#include "Common/MathUtils.hlsli"

ConstantBuffer<BilateralBlurSettings> gBilateralBlurSettings : register(b0);
ConstantBuffer<FrameData> gFrameData : register(b1);

Texture2D<float> gInputTexture : register(t0);
Texture2D<float> gDepthTexture : register(t1);
Texture2D<float4> gNormalTexture : register(t2);

SamplerState gClampSampler : register(s0);

float4 main(VSOutput input) : SV_TARGET
{
    float centerDepth = gDepthTexture.SampleLevel(gClampSampler, input.uv, 0);

    // 空は何も遮らないので、遮りなしの白にする
    if (centerDepth >= 1.0f)
        return float4(1.0f, 1.0f, 1.0f, 1.0f);

    float centerZ = LinearizeDepth(centerDepth, gFrameData.nearClip, gFrameData.farClip);
    float3 centerNormal = gNormalTexture.SampleLevel(gClampSampler, input.uv, 0).xyz;
    float centerColor = gInputTexture.SampleLevel(gClampSampler, input.uv, 0);

    float totalWeight = 1.0f;
    float totalColor = centerColor;

    // 離れたピクセル数ごとのガウスの重み
    float spatialWeights[5] = { 0.227027f, 0.1945946f, 0.1216216f, 0.054054f, 0.016216f };

    int blurRadius = 4; // directionの向きに、前後4ピクセルずつ読む

    for (int i = -blurRadius; i <= blurRadius; ++i)
    {
        if (i == 0)
            continue; // 中心は最初に足してある

        float2 sampleUV = input.uv + (gBilateralBlurSettings.direction * gBilateralBlurSettings.texelSize * (float) i);

        float sampleColor = gInputTexture.SampleLevel(gClampSampler, sampleUV, 0);
        float sampleDepth = gDepthTexture.SampleLevel(gClampSampler, sampleUV, 0);
        float3 sampleNormal = gNormalTexture.SampleLevel(gClampSampler, sampleUV, 0).xyz;
        float sampleZ = LinearizeDepth(sampleDepth, gFrameData.nearClip, gFrameData.farClip);

        // 離れているほど弱める
        float spatialWeight = spatialWeights[abs(i)];

        // 奥行きの差が大きいほど弱め、物の境目をまたいでぼかさない
        float depthDifference = abs(centerZ - sampleZ);
        float depthToleranceSquared = gBilateralBlurSettings.depthTolerance * gBilateralBlurSettings.depthTolerance;
        float depthWeight = 1.0f / (1.0f + (depthDifference * depthDifference) / max(depthToleranceSquared, kEpsilon));

        // 面の向きが違うほど弱める
        float normalWeight = pow(max(dot(centerNormal, sampleNormal), 0.0f), gBilateralBlurSettings.normalTolerance);

        float weight = spatialWeight * depthWeight * normalWeight;

        totalColor += sampleColor * weight;
        totalWeight += weight;
    }

    float finalColor = totalColor / totalWeight;

    return float4(finalColor, finalColor, finalColor, 1.0f);
}
