#pragma once
#include "Terrain.h"
#include "GameRandom.h"
#include "MathUtils.h"

namespace FieldPoint
{

/// originの周りのランダムな点のうち、地形の端からedgeMargin以上内側のものを探す
inline bool PickAround(const FS::Terrain* terrain, const FS::Vector3& origin, float minDistance, float maxDistance,
    float edgeMargin, int attemptCount, FS::Vector3& outPoint)
{
    if (!terrain)
    {
        return false;
    }

    const FS::Vector2 center = terrain->GetCenterXZ();
    const FS::Vector2 halfSize = terrain->GetSizeXZ() * 0.5f - FS::Vector2(edgeMargin, edgeMargin);
    for (int attempt = 0; attempt < attemptCount; ++attempt)
    {
        const float angle = GameRandom::Range(0.0f, FS::Math::PI * 2.0f);
        const float distance = GameRandom::Range(minDistance, maxDistance);
        const FS::Vector3 candidate = { origin.x + std::cos(angle) * distance, 0.0f, origin.z + std::sin(angle) * distance };
        if (std::abs(candidate.x - center.x) <= halfSize.x && std::abs(candidate.z - center.y) <= halfSize.y)
        {
            outPoint = candidate;
            return true;
        }
    }
    return false;
}

}
