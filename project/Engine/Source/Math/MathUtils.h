#pragma once
#include "Matrix.h"
#include "Vector.h"

namespace FS
{

class WorldTransform;

namespace Math
{

inline constexpr float PI = std::numbers::pi_v<float>;

/// ワールド座標をビューポート座標へ変換
Vector3 Project(const Vector3 worldPosition,
    float viewportX, float viewportY,
    float viewportWidth, float viewportHeight,
    const Matrix4x4 viewProjection);

// 色変換
Vector4 Uint32ToColorVector(uint32_t color);
uint32_t ColorVectorToUint32(const Vector4& color);

// 指定範囲の乱数生成
float RandomFloat(float min, float max);
int RandomInt(int min, int max);

/// 度数法から弧度法への変換
float ToRadians(float degrees);

/// ワールド座標をスクリーン座標へ変換
Vector2 WorldToScreen(const Vector3& worldPos, const Matrix4x4& viewProjection, float screenWidth, float screenHeight);

/// 線形補間
template <typename T>
inline T Lerp(const T& a, const T& b, float t)
{
    return a * (1.0f - t) + b * t;
}

}
}