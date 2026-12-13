#ifndef BUFFER_VIEW_HLSLI
#define BUFFER_VIEW_HLSLI

#include "Common/ShaderConstants.hlsli"

// バッファビューアーで、読んだ値を表示用の色に直す
ConstantBuffer<BufferViewConstants> gBufferView : register(b0);
RWTexture2D<float4> gOutput : register(u0);

// 表示用の 1 ピクセルが、元のどのピクセルに当たるか
// 拡大も縮小も最も近いピクセルを読む
uint2 CalculateSourceCoord(uint2 outputCoord, uint2 sourceSize)
{
    float2 uv = (float2(outputCoord) + 0.5f) / float2(gBufferView.outputWidth, gBufferView.outputHeight);
    return min(uint2(uv * float2(sourceSize)), sourceSize - 1);
}

float RemapRange(float value)
{
    return saturate((value - gBufferView.rangeMin) / max(gBufferView.rangeMax - gBufferView.rangeMin, 1e-6f));
}

float3 Visualize(float4 value)
{
    if (gBufferView.mode == BUFFER_VIEW_MODE_LINEAR_DEPTH)
    {
        // 深度は奥ほど値が詰まって見分けにくいので、カメラからの距離に直す
        float nearClip = gBufferView.nearClip;
        float farClip = gBufferView.farClip;
        float viewDistance = nearClip * farClip / max(farClip - value.r * (farClip - nearClip), 1e-6f);
        return saturate(viewDistance / max(gBufferView.rangeMax, 1e-6f)).xxx;
    }
    if (gBufferView.mode == BUFFER_VIEW_MODE_NORMAL)
    {
        // a が 0 の所は何も描いていない
        return value.a > 0.0f ? value.rgb * 0.5f + 0.5f : float3(0.0f, 0.0f, 0.0f);
    }
    if (gBufferView.mode == BUFFER_VIEW_MODE_RANGE)
    {
        return RemapRange(value.r).xxx;
    }
    if (gBufferView.mode == BUFFER_VIEW_MODE_COLOR)
    {
        float3 color = max(value.rgb, 0.0f) * gBufferView.rangeMax;
        return color / (1.0f + color);
    }
    return RemapRange(value.a).xxx;
}

bool IsOutsideOutput(uint2 outputCoord)
{
    return outputCoord.x >= gBufferView.outputWidth || outputCoord.y >= gBufferView.outputHeight;
}

void WriteVisualized(uint2 outputCoord, float4 value)
{
    // そのままの値は a も透明度として残す
    if (gBufferView.mode == BUFFER_VIEW_MODE_RAW)
    {
        gOutput[outputCoord] = saturate(value);
        return;
    }
    gOutput[outputCoord] = float4(Visualize(value), 1.0f);
}

#endif
