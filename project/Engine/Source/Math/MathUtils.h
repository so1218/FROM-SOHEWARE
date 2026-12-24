#pragma once
#include "Matrix.h"
#include "Vector.h"

namespace FS
{

class WorldTransform;

namespace Math
{

inline constexpr float PI = std::numbers::pi_v<float>;

/// ワールド座標をビューポートのピクセル座標にしてzに深度を入れるが、カメラの後ろの点は正しい位置にならない
Vector3 Project(const Vector3 worldPosition,
    float viewportX, float viewportY,
    float viewportWidth, float viewportHeight,
    const Matrix4x4& viewProjection);

// colorは0xRRGGBBAA
Vector4 Uint32ToColorVector(uint32_t color);
uint32_t ColorVectorToUint32(const Vector4& color);

// RandomFloatはmaxを含まず、RandomIntは含む
// min >= maxのときはminを返す
float RandomFloat(float min, float max);
int RandomInt(int min, int max);

float ToRadians(float degrees);

/// カメラの後ろの点は(-10000, -10000)を返す
Vector2 WorldToScreen(const Vector3& worldPosition, const Matrix4x4& viewProjection, float screenWidth, float screenHeight);

template <typename T>
inline T Lerp(const T& a, const T& b, float t)
{
    return a * (1.0f - t) + b * t;
}

/// edge0からedge1の間を0~1にして、両端がなめらかになるようにつなぐ
inline float SmoothStep(float edge0, float edge1, float value)
{
    const float ratio = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return ratio * ratio * (3.0f - 2.0f * ratio);
}

}
}
