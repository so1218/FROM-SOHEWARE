#ifndef CAMERA_UTILS_HLSLI
#define CAMERA_UTILS_HLSLI

static const float kMinNearClip = 0.1f;

// 深度バッファの値を、カメラからの距離に直す
float LinearizeDepth(float depth, float nearClip, float farClip)
{
    return (nearClip * farClip) / (farClip - depth * (farClip - nearClip));
}

// 画面のUVと深度から、カメラから見た位置を求める
float3 GetViewPosition(float2 uv, float depth, float4x4 inverseProjectionMatrix)
{
    float x = uv.x * 2.0f - 1.0f;
    float y = (1.0f - uv.y) * 2.0f - 1.0f;
    float4 clipPosition = float4(x, y, depth, 1.0f);
    float4 viewPosition = mul(clipPosition, inverseProjectionMatrix);
    return viewPosition.xyz / viewPosition.w;
}

#endif
