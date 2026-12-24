#include "Common/ShaderConstants.hlsli"
#include "Common/DissolveUtils.hlsli"
#include "Shadow/ShadowCommon.hlsli"

ConstantBuffer<MaterialData> gMaterial : register(b5);
Texture2D<float4> gDissolveTexture : register(t4);
SamplerState gSampler : register(s0);

// 4x4のベイヤー配列で、画面の位置ごとに0~1のしきい値を返す
float DitherThreshold4x4(float2 pixelPosition)
{
    const float4x4 thresholdMatrix =
    {
        1.0 / 17.0, 9.0 / 17.0, 3.0 / 17.0, 11.0 / 17.0,
        13.0 / 17.0, 5.0 / 17.0, 15.0 / 17.0, 7.0 / 17.0,
        4.0 / 17.0, 12.0 / 17.0, 2.0 / 17.0, 10.0 / 17.0,
        16.0 / 17.0, 8.0 / 17.0, 14.0 / 17.0, 6.0 / 17.0
    };

    uint2 cell = uint2(pixelPosition) & 3;
    return thresholdMatrix[cell.x][cell.y];
}

void main(ShadowVSOutput input)
{
    // ディゾルブで消えている所は、影も落とさない
    if (gMaterial.enableDissolve != 0)
    {
        float noise = gDissolveTexture.Sample(gSampler, input.texcoord).r;
        noise = CalculateDissolveValue(noise, input.worldY, gMaterial.dissolveMode,
            gMaterial.dissolveHeightMin, gMaterial.dissolveHeightMax);
        if (noise <= gMaterial.dissolveThreshold)
        {
            discard;
        }
    }

    // 半透明の物は、アルファの割合だけ点を抜いて薄い影にする
    float alpha = gMaterial.color.a;

    if (alpha < 1.0f)
    {
        float threshold = DitherThreshold4x4(input.position.xy);

        if (alpha < threshold)
        {
            discard;
        }
    }
}
