#include "Common/FullScreenQuad.hlsli"
#include "Common/ShaderConstants.hlsli"

Texture2D gSceneTexture : register(t0);
Texture2D gBloomTexture : register(t1); // 明るい所だけをぼかした絵
Texture2D gDoFTexture : register(t2); // 全体をぼかした絵と、混ぜる割合
Texture2D gVolumetricFogTexture : register(t4);
Texture2D gSSAOTexture : register(t5);

SamplerState gSampler : register(s0);

ConstantBuffer<FinalCompositeSettings> gCompositeSettings : register(b0);

// NarkowiczのACESの近似で明るい色を0~1に収め、係数aからeは元の式の記号のまま使う
float3 ACESFilm(float3 x)
{
    float a = 2.51f;
    float b = 0.03f;
    float c = 2.43f;
    float d = 0.59f;
    float e = 0.14f;
    return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

float4 main(VSOutput input) : SV_TARGET
{
    float3 sceneColor = gSceneTexture.Sample(gSampler, input.uv).rgb;
    float3 combinedScene = sceneColor;

    if (gCompositeSettings.enableDoF != 0)
    {
        float4 dofColor = gDoFTexture.Sample(gSampler, input.uv);
        combinedScene = lerp(combinedScene, dofColor.rgb, dofColor.a * gCompositeSettings.dofStrength);
    }

    if (gCompositeSettings.enableSSAO != 0)
    {
        float ssao = gSSAOTexture.Sample(gSampler, input.uv).r;
        combinedScene *= ssao;
    }

    float3 bloomColor = gBloomTexture.Sample(gSampler, input.uv).rgb;
    float3 result = combinedScene + (bloomColor * gCompositeSettings.bloomIntensity);

    if (gCompositeSettings.enableVolumetricFog != 0)
    {
        float4 vFogData = gVolumetricFogTexture.Sample(gSampler, input.uv);
        float3 vFogIllumination = vFogData.rgb;
        float vFogTransmittance = vFogData.a;

        result = result * vFogTransmittance + vFogIllumination;
    }

    // どこかで0で割ってNaNになっていても、画面には出さない
    if (any(isnan(result)))
    {
        result = float3(0.0f, 0.0f, 0.0f);
    }

    result = ACESFilm(clamp(result, 0.0f, 65504.0f));

    return float4(result, 1.0f);
}
