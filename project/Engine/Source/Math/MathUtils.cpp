#include "pch.h"
#include "MathUtils.h"
#include "WorldTransform.h"

namespace FS
{
namespace Math
{

namespace
{

std::mt19937& GetRandomEngine()
{
    thread_local std::mt19937 engine{ std::random_device{}() };
    return engine;
}

}

Vector3 Project(
    const Vector3 worldPosition,
    float viewportX, float viewportY, float viewportWidth, float viewportHeight,
    const Matrix4x4& viewProjection)
{
    Vector4 clipPosition = viewProjection * Vector4(worldPosition.x, worldPosition.y, worldPosition.z, 1.0f);

    Vector3 ndcPosition;
    if (clipPosition.w != 0.0f)
    {
        ndcPosition.x = clipPosition.x / clipPosition.w;
        ndcPosition.y = clipPosition.y / clipPosition.w;
        ndcPosition.z = clipPosition.z / clipPosition.w;
    }
    else
    {
        return Vector3(-FLT_MAX, -FLT_MAX, 0.0f);
    }

    Vector3 screenPosition;
    screenPosition.x = (ndcPosition.x + 1.0f) * 0.5f * viewportWidth + viewportX;
    screenPosition.y = (1.0f - ndcPosition.y) * 0.5f * viewportHeight + viewportY; // 画面は下が正なのでYを反転する
    screenPosition.z = ndcPosition.z;

    return screenPosition;
}

Vector4 Uint32ToColorVector(uint32_t color)
{
    float r = ((color >> 24) & 0xFF) / 255.0f;
    float g = ((color >> 16) & 0xFF) / 255.0f;
    float b = ((color >> 8) & 0xFF) / 255.0f;
    float a = (color & 0xFF) / 255.0f;

    return { r, g, b, a };
}

uint32_t ColorVectorToUint32(const Vector4& color)
{
    uint32_t r = static_cast<uint32_t>(color.x * 255.0f) & 0xFF;
    uint32_t g = static_cast<uint32_t>(color.y * 255.0f) & 0xFF;
    uint32_t b = static_cast<uint32_t>(color.z * 255.0f) & 0xFF;
    uint32_t a = static_cast<uint32_t>(color.w * 255.0f) & 0xFF;

    return (r << 24) | (g << 16) | (b << 8) | a;
}

float RandomFloat(float min, float max)
{
    if (min >= max)
    {
        return min;
    }

    return std::uniform_real_distribution<float>(min, max)(GetRandomEngine());
}

int RandomInt(int min, int max)
{
    if (min >= max)
    {
        return min;
    }

    return std::uniform_int_distribution<int>(min, max)(GetRandomEngine());
}

float ToRadians(float degrees)
{
    return degrees * (float(Math::PI) / 180.0f);
}

Vector2 WorldToScreen(const Vector3& worldPosition, const Matrix4x4& viewProjection, float screenWidth, float screenHeight)
{
    Vector4 clipPosition = viewProjection * Vector4(worldPosition.x, worldPosition.y, worldPosition.z, 1.0f);

    if (clipPosition.w <= 0.0f)
    {
        return { -10000.0f, -10000.0f };
    }

    Vector3 ndcPosition =
    {
        clipPosition.x / clipPosition.w,
        clipPosition.y / clipPosition.w,
        clipPosition.z / clipPosition.w
    };

    float screenX = (ndcPosition.x + 1.0f) * 0.5f * screenWidth;
    float screenY = (1.0f - ndcPosition.y) * 0.5f * screenHeight;

    return { screenX, screenY };
}

}
}
