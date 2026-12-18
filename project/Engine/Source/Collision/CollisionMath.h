#pragma once
#include "MathUtils.h"

namespace FS
{

inline bool IsSphereOverlap(const Vector3& centerA, float radiusA, const Vector3& centerB, float radiusB)
{
    const float radiusSum = radiusA + radiusB;
    return (centerB - centerA).LengthSq() < radiusSum * radiusSum;
}

/// halfSizeは中心から面までの距離
inline bool IsBoxOverlap(const Vector3& centerA, const Vector3& halfSizeA, const Vector3& centerB, const Vector3& halfSizeB)
{
    const Vector3 offset = centerB - centerA;
    return std::abs(offset.x) < halfSizeA.x + halfSizeB.x
        && std::abs(offset.y) < halfSizeA.y + halfSizeB.y
        && std::abs(offset.z) < halfSizeA.z + halfSizeB.z;
}

inline bool IsBoxSphereOverlap(const Vector3& boxCenter, const Vector3& halfSize, const Vector3& sphereCenter, float radius)
{
    // 球の中心に一番近い箱の上の点
    const Vector3 boxMin = boxCenter - halfSize;
    const Vector3 boxMax = boxCenter + halfSize;
    const Vector3 closest =
    {
        std::clamp(sphereCenter.x, boxMin.x, boxMax.x),
        std::clamp(sphereCenter.y, boxMin.y, boxMax.y),
        std::clamp(sphereCenter.z, boxMin.z, boxMax.z),
    };
    return (sphereCenter - closest).LengthSq() < radius * radius;
}

}
