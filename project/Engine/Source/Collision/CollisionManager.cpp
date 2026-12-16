#include "pch.h"
#include "CollisionManager.h"
#include "Collider.h"
#include "GameObject.h"
#include "DebugDraw.h"
#include "CollisionMath.h"

namespace FS
{

namespace
{

// 持ち主が無いときと、持ち主が有効で消されていないときにtrueを返す
bool IsOwnerAlive(const Collider* collider)
{
    const GameObject* owner = collider->GetOwner();
    return !owner || (owner->IsActive() && !owner->IsDead());
}

}

void CollisionManager::ResetCollisionHistory()
{
    previousCollisionPairs_.clear();
}

void CollisionManager::AddCollider(Collider* collider)
{
    if (collider)
    {
        colliders_.push_back(collider);
    }
}

bool CollisionManager::CheckCollisionPair(Collider* colliderA, Collider* colliderB)
{
    const Vector3 centerA = colliderA->GetWorldPosition();
    const Vector3 centerB = colliderB->GetWorldPosition();
    const bool isSphereA = colliderA->GetType() == CollisionShapeType::Sphere;
    const bool isSphereB = colliderB->GetType() == CollisionShapeType::Sphere;

    if (isSphereA && isSphereB)
    {
        return IsSphereOverlap(centerA, colliderA->GetRadius(), centerB, colliderB->GetRadius());
    }
    if (!isSphereA && !isSphereB)
    {
        return IsBoxOverlap(centerA, colliderA->GetHalfSize(), centerB, colliderB->GetHalfSize());
    }
    if (isSphereA)
    {
        return IsBoxSphereOverlap(centerB, colliderB->GetHalfSize(), centerA, colliderA->GetRadius());
    }
    return IsBoxSphereOverlap(centerA, colliderA->GetHalfSize(), centerB, colliderB->GetRadius());
}

void CollisionManager::CheckAllCollisions()
{
    std::set<CollisionPair> currentCollisionPairs;

    // 同じ組を2回調べないよう、自分より後ろとだけ比べる
    for (size_t i = 0; i < colliders_.size(); ++i)
    {
        Collider* colliderA = colliders_[i];

        if (!colliderA->IsEnable() || colliderA->IsRaycastOnly() || !IsOwnerAlive(colliderA))
        {
            continue;
        }

        for (size_t j = i + 1; j < colliders_.size(); ++j)
        {
            Collider* colliderB = colliders_[j];

            if (!colliderB->IsEnable() || colliderB->IsRaycastOnly() || !IsOwnerAlive(colliderB))
            {
                continue;
            }

            if (((colliderA->GetCollisionLayer() & colliderB->GetCollisionMask()) == 0) ||
                ((colliderB->GetCollisionLayer() & colliderA->GetCollisionMask()) == 0))
            {
                continue;
            }

            if (CheckCollisionPair(colliderA, colliderB))
            {
                // 前のフレームの組と比べられるよう、アドレスの小さい方を先にする
                CollisionPair pair;
                if (colliderA < colliderB)
                {
                    pair = { colliderA, colliderB };
                }
                else
                {
                    pair = { colliderB, colliderA };
                }
                currentCollisionPairs.insert(pair);
            }
        }
    }

    for (const auto& pair : previousCollisionPairs_)
    {
        if (currentCollisionPairs.find(pair) == currentCollisionPairs.end())
        {
            NotifyExit(pair.first, pair.second);
            NotifyExit(pair.second, pair.first);
        }
    }

    for (const auto& pair : currentCollisionPairs)
    {
        if (previousCollisionPairs_.find(pair) != previousCollisionPairs_.end())
        {
            NotifyStay(pair.first, pair.second);
            NotifyStay(pair.second, pair.first);
        }
        else
        {
            NotifyEnter(pair.first, pair.second);
            NotifyEnter(pair.second, pair.first);
        }
    }

    previousCollisionPairs_ = std::move(currentCollisionPairs); 
}

void CollisionManager::RemoveCollider(Collider* collider)
{
    if (!collider) return;

    // 順番は関係ないので、末尾と入れ替えて詰め直しを省く
    auto it = std::find(colliders_.begin(), colliders_.end(), collider);
    if (it != colliders_.end())
    {
        std::swap(*it, colliders_.back());
        colliders_.pop_back();
    }

    // 消えたコライダーは指せないので、前のフレームの組からも外す
    // そのため、この組にはExitが来ない
    for (auto itHistory = previousCollisionPairs_.begin(); itHistory != previousCollisionPairs_.end(); )
    {
        if (itHistory->first == collider || itHistory->second == collider)
        {
            itHistory = previousCollisionPairs_.erase(itHistory);
        }
        else
        {
            ++itHistory;
        }
    }
}

// 先に知らせた中で消された物には、もう知らせない
void CollisionManager::NotifyEnter(Collider* mine, Collider* other)
{
    if (!IsOwnerAlive(mine) || !IsOwnerAlive(other)) return;
    if (GameObject* owner = mine->GetOwner())
    {
        owner->OnCollisionEnter(mine, other);
    }
}

void CollisionManager::NotifyStay(Collider* mine, Collider* other)
{
    if (!IsOwnerAlive(mine) || !IsOwnerAlive(other)) return;
    if (GameObject* owner = mine->GetOwner())
    {
        owner->OnCollisionStay(mine, other);
    }
}

// 相手が消えても、離れたことは知らせる
void CollisionManager::NotifyExit(Collider* mine, Collider* other)
{
    if (!IsOwnerAlive(mine)) return;
    if (GameObject* owner = mine->GetOwner())
    {
        owner->OnCollisionExit(mine, other);
    }
}

void CollisionManager::DrawColliders() const
{
    for (const Collider* collider : colliders_)
    {
        const GameObject* owner = collider->GetOwner();
        if (owner && !owner->IsActive()) continue;

        const Vector3 center = collider->GetWorldPosition();
        if (collider->GetType() == CollisionShapeType::Sphere)
        {
            DebugDraw::DrawSphere(center, collider->GetRadius(), collider->GetColor());
        }
        else
        {
            const Vector3 halfSize = collider->GetHalfSize();
            DebugDraw::DrawAABB(center - halfSize, center + halfSize, collider->GetColor());
        }
    }
}

bool CollisionManager::RaycastSphere(const Vector3& rayOrigin, const Vector3& rayDirection, const Vector3& sphereCenter, float sphereRadius, float& outT, Vector3& outNormal)
{
    // rayDirの長さが1なので、2次方程式のt² の係数が1になり、解の公式が短くなる
    Vector3 oc = rayOrigin - sphereCenter;
    float b = oc.Dot(rayDirection);
    float c = oc.Dot(oc) - sphereRadius * sphereRadius;
    float discriminant = b * b - c;

    if (discriminant < 0.0f) return false;

    float sqrtD = std::sqrt(discriminant);
    float t = -b - sqrtD;

    if (t < 0.0f)
    {
        t = -b + sqrtD;
        if (t < 0.0f) return false;
    }

    outT = t;
    Vector3 hitPoint = rayOrigin + rayDirection * t;
    outNormal = (hitPoint - sphereCenter).Normalize();
    return true;
}

bool CollisionManager::RaycastBox(const Vector3& rayOrigin, const Vector3& rayDirection, const Vector3& boxMin, const Vector3& boxMax, float& outT, Vector3& outNormal)
{
    float tMin = 0.0f;
    float tMax = FLT_MAX;
    Vector3 hitNormal = { 0.0f, 0.0f, 0.0f };

    float origin[3] = { rayOrigin.x, rayOrigin.y, rayOrigin.z };
    float rayDirectionArray[3] = { rayDirection.x, rayDirection.y, rayDirection.z };
    float minB[3] = { boxMin.x, boxMin.y, boxMin.z };
    float maxB[3] = { boxMax.x, boxMax.y, boxMax.z };

    for (int i = 0; i < 3; ++i)
    {
        if (std::abs(rayDirectionArray[i]) < 0.00001f)
        {
            if (origin[i] < minB[i] || origin[i] > maxB[i]) return false;
        }
        else
        {
            float invD = 1.0f / rayDirectionArray[i];
            float t0 = (minB[i] - origin[i]) * invD;
            float t1 = (maxB[i] - origin[i]) * invD;

            Vector3 n0 = { i == 0 ? -1.0f : 0.0f, i == 1 ? -1.0f : 0.0f, i == 2 ? -1.0f : 0.0f };
            Vector3 n1 = { i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f };

            if (invD < 0.0f)
            {
                std::swap(t0, t1);
                std::swap(n0, n1);
            }

            if (t0 > tMin)
            {
                tMin = t0;
                hitNormal = n0;
            }
            if (t1 < tMax)
            {
                tMax = t1;
            }

            if (tMax < tMin) return false;
        }
    }

    outT = tMin;
    outNormal = hitNormal;
    return true;
}

bool CollisionManager::Raycast(
    const Vector3& rayOrigin,
    const Vector3& rayDirection,
    float maxDistance,
    RaycastHit* outHit,
    uint32_t layerMask)
{
    bool hasHit = false;
    float closestT = maxDistance;
    Vector3 normalizedDirection = rayDirection.Normalize();

    for (Collider* collider : colliders_)
    {
        if (!collider || !collider->IsEnable()) continue;
        if (!IsOwnerAlive(collider)) continue;

        if ((collider->GetCollisionLayer() & layerMask) == 0) continue;

        float hitDistance = 0.0f;
        Vector3 normal = { 0.0f, 0.0f, 0.0f };
        bool isHit = false;

        Vector3 colliderPosition = collider->GetWorldPosition();

        if (collider->GetType() == CollisionShapeType::Sphere)
        {
            isHit = RaycastSphere(rayOrigin, normalizedDirection, colliderPosition, collider->GetRadius(), hitDistance, normal);
        }
        else if (collider->GetType() == CollisionShapeType::Box)
        {
            Vector3 size = collider->GetHalfSize();
            Vector3 boxMin = colliderPosition - size;
            Vector3 boxMax = colliderPosition + size;
            isHit = RaycastBox(rayOrigin, normalizedDirection, boxMin, boxMax, hitDistance, normal);
        }

        if (isHit && hitDistance >= 0.0f && hitDistance < closestT)
        {
            closestT = hitDistance;
            hasHit = true;

            if (outHit)
            {
                outHit->hitCollider = collider;
                outHit->hitObject = collider->GetOwner();
                outHit->point = rayOrigin + normalizedDirection * hitDistance;
                outHit->normal = normal;
                outHit->distance = hitDistance;
            }
        }
    }

    return hasHit;
}

// 相手を球の半径だけ太らせて、中心のレイで調べる
bool CollisionManager::SphereCast(
    const Vector3& origin,
    const Vector3& direction,
    float radius,
    float maxDistance,
    RaycastHit* outHit,
    uint32_t layerMask) const
{
    if (direction.LengthSq() <= 0.0f) return false;

    bool hasHit = false;
    float closestT = maxDistance;
    const Vector3 normalizedDirection = direction.Normalize();

    for (Collider* collider : colliders_)
    {
        if (!collider || !collider->IsEnable()) continue;
        if (!IsOwnerAlive(collider)) continue;
        if ((collider->GetCollisionLayer() & layerMask) == 0) continue;

        float hitDistance = 0.0f;
        Vector3 normal = { 0.0f, 0.0f, 0.0f };
        bool isHit = false;
        const Vector3 center = collider->GetWorldPosition();

        // 始めから重なっている相手は、当たった位置と向きが決まらないので数えない
        if (collider->GetType() == CollisionShapeType::Sphere)
        {
            const float expandedRadius = collider->GetRadius() + radius;
            if ((origin - center).LengthSq() < expandedRadius * expandedRadius) continue;
            isHit = RaycastSphere(origin, normalizedDirection, center, expandedRadius, hitDistance, normal);
        }
        else if (collider->GetType() == CollisionShapeType::Box)
        {
            // 角は丸めずに箱のまま太らせるので、角の近くでは少し早く当たる
            const Vector3 halfSize = collider->GetHalfSize() + Vector3(radius, radius, radius);
            if (IsBoxOverlap(center, halfSize, origin, Vector3(0.0f, 0.0f, 0.0f))) continue;
            isHit = RaycastBox(origin, normalizedDirection, center - halfSize, center + halfSize, hitDistance, normal);
        }

        if (isHit && hitDistance >= 0.0f && hitDistance < closestT)
        {
            closestT = hitDistance;
            hasHit = true;

            if (outHit)
            {
                outHit->hitCollider = collider;
                outHit->hitObject = collider->GetOwner();
                outHit->point = origin + normalizedDirection * hitDistance;
                outHit->normal = normal;
                outHit->distance = hitDistance;
            }
        }
    }

    return hasHit;
}

}