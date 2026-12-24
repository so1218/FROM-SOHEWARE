#include "Common/FullScreenQuad.hlsli"
#include "Common/ShaderConstants.hlsli"
#include "Common/MathUtils.hlsli"

Texture2D gTexture : register(t0);
SamplerState gSampler : register(s0);

ConstantBuffer<PostEffectData> gData : register(b0);

float2 ApplyPixelation(float2 uv)
{
    float2 pixelSizeUV = gData.pixelationSize / gData.screenResolution;
    return floor(uv / pixelSizeUV) * pixelSizeUV;
}

float3 ApplyVignette(float3 color, float2 uv)
{
    float2 center = uv - 0.5f;

    // 0で割らないようにする
    float2 scale = max(gData.vignetteEllipseScale, float2(0.001f, 0.001f));
    float ellipseDistance = length(center / scale);

    float fadeLength = max(gData.vignetteSoftness, kEpsilon);
    float darkness = (ellipseDistance - gData.vignetteRadius) / fadeLength;

    darkness = smoothstep(0.0f, 1.0f, darkness);
    darkness *= gData.vignetteAmount;

    // 暗くなる段差が縞に見えないよう、少しだけノイズを足す
    float dither = (InterleavedGradientNoise(uv * gData.screenResolution.xy) - 0.5f) / 255.0f;
    darkness += dither * 2.0f;

    float blendAmount = saturate(darkness);

    return lerp(color, gData.vignetteColor.rgb, blendAmount);
}

float3 ApplyOverlayVignette(float3 color, float2 uv)
{
    float2 center = (uv - 0.5f) * float2(1.2f, 1.0f);
    float end = max(gData.overlayVignetteEnd, gData.overlayVignetteStart + 0.001f);
    float darkness = smoothstep(gData.overlayVignetteStart, end, length(center)) * gData.overlayVignetteAmount;
    return lerp(color, gData.overlayVignetteColor, saturate(darkness));
}

float4 SampleChromaticAberration(float2 uv)
{
    float2 offset = gData.chromaOffset;

    // 赤と青を逆の向きにずらす
    float red = gTexture.Sample(gSampler, saturate(uv + offset)).r;
    float green = gTexture.Sample(gSampler, uv).g;
    float blue = gTexture.Sample(gSampler, saturate(uv - offset)).b;

    return float4(red, green, blue, 1.0f);
}

float4 ApplyRadialBlur(float2 uv)
{
    const int kRadialBlurSampleCount = 12;
    float4 color = float4(0, 0, 0, 0);

    float2 direction = uv - gData.radialBlurCenter;

    // 中心へ向かって少しずつずらした所を読み、平均する
    for (int i = 0; i < kRadialBlurSampleCount; i++)
    {
        float t = float(i) / float(kRadialBlurSampleCount - 1);

        float2 sampleUV = uv - direction * (gData.radialBlurStrength * t);

        color += gTexture.Sample(gSampler, sampleUV);
    }

    return color / float(kRadialBlurSampleCount);
}

float4 main(VSOutput input) : SV_TARGET
{
    float2 uv = input.uv;
    float4 finalColor = float4(0, 0, 0, 1);

    // ピクセル化はUVを変えるので、絵を読む前にする
    if (gData.flag & PIXELATION)
    {
        uv = ApplyPixelation(uv);
    }

    // 色収差とラディアルブラーは、どちらか片方だけをかける
    if (gData.flag & CHROM_ABERRATION)
    {
        finalColor = SampleChromaticAberration(uv);
    }
    else if (gData.flag & RADIAL_BLUR)
    {
        finalColor = ApplyRadialBlur(uv);
    }
    else
    {
        finalColor = gTexture.Sample(gSampler, uv);
    }

    // 色を変える効果は、絵を読んだあとに重ねる
    if (gData.flag & VIGNETTE)
        finalColor.rgb = ApplyVignette(finalColor.rgb, uv);

    if (gData.overlayVignetteAmount > 0.0f)
        finalColor.rgb = ApplyOverlayVignette(finalColor.rgb, uv);

    if (gData.flag & SCREEN_NOISE)
    {
        float2 scaledUV = uv * gData.screenResolution.xy * gData.noiseScale;
        float2 timeOffset = float2(gData.totalTime * gData.noiseSpeed, gData.totalTime * gData.noiseSpeed * 1.7f);

        float3 noiseColor = Hash33(float3(scaledUV + timeOffset, gData.totalTime)) * 0.5f;
        finalColor.rgb += noiseColor * gData.noiseAmount;
    }

    return finalColor;
}
