#include "pch.h"
#include "Collider.h"
#include "GameObject.h"
#include "DevError.h"

namespace FS
{

namespace
{

// 箱の中にある点を、一番近い面から外へ出し、さらに radius だけ離すベクトル
Vector3 CalculateEscapeVector(const Vector3& point, const Vector3& boxMin, const Vector3& boxMax, float radius)
{
    // 偶数番目は min 側の面、奇数番目は max 側の面までの距離
    const float distances[6] =
    {
        point.x - boxMin.x, boxMax.x - point.x,
        point.y - boxMin.y, boxMax.y - point.y,
        point.z - boxMin.z, boxMax.z - point.z,
    };
    const size_t nearest = static_cast<size_t>(std::min_element(std::begin(distances), std::end(distances)) - std::begin(distances));
    const float amount = (nearest % 2 == 0 ? -1.0f : 1.0f) * (distances[nearest] + radius);

    Vector3 escape = { 0.0f, 0.0f, 0.0f };
    switch (nearest / 2)
    {
    case 0: escape.x = amount; break;
    case 1: escape.y = amount; break;
    default: escape.z = amount; break;
    }
    return escape;
}

}

Collider::Collider(GameObject* owner, CollisionShapeType type) : owner_(owner), type_(type)
{

}

void Collider::SetRadius(float radius, std::source_location location)
{
    if (type_ != CollisionShapeType::Sphere)
    {
        DevError::Report("球ではないコライダーに SetRadius したので、何もしなかった\n箱の大きさは SetSize で指定する", location);
        return;
    }
    radius_ = radius;
}

void Collider::SetSize(const Vector3& size, std::source_location location)
{
    if (type_ != CollisionShapeType::Box)
    {
        DevError::Report("箱ではないコライダーに SetSize したので、何もしなかった\n球の大きさは SetRadius で指定する", location);
        return;
    }
    size_ = size;
}

Vector3 Collider::GetWorldPosition() const
{
    if (!owner_) return centerOffset_;

    const WorldTransform& transform = owner_->GetTransform();
    if (isRotateCenterOffset_)
    {
        return transform.GetWorldPosition() + transform.rotation_.RotateVector(centerOffset_);
    }
    return transform.GetWorldPosition() + centerOffset_;
}

bool Collider::CalculatePushBackVector(Collider* other, FS::Vector3& outPushVector) const
{
    outPushVector = { 0.0f, 0.0f, 0.0f };
    if (!other) return false;

    FS::Vector3 myPos = GetWorldPosition();
    const FS::Vector3 halfSize = GetHalfSize();
    FS::Vector3 otherPos = other->GetWorldPosition();

    // 箱と箱
    if (type_ == CollisionShapeType::Box && other->GetType() == CollisionShapeType::Box)
    {
        FS::Vector3 diff = otherPos - myPos;

        float overlapX = (halfSize.x + other->GetHalfSize().x) - std::abs(diff.x);
        float overlapY = (halfSize.y + other->GetHalfSize().y) - std::abs(diff.y);
        float overlapZ = (halfSize.z + other->GetHalfSize().z) - std::abs(diff.z);

        if (overlapX > 0.0f && overlapY > 0.0f && overlapZ > 0.0f)
        {
            // めり込みが一番浅い軸へ押し出すと、動く量が一番少ない
            if (overlapX <= overlapY && overlapX <= overlapZ)
            {
                outPushVector.x = (diff.x > 0.0f) ? overlapX : -overlapX;
            }
            else if (overlapY <= overlapX && overlapY <= overlapZ) 
            {
                outPushVector.y = (diff.y > 0.0f) ? overlapY : -overlapY;
            }
            else 
            {
                outPushVector.z = (diff.z > 0.0f) ? overlapZ : -overlapZ;
            }
            return true;
        }
    }

    // 自分が球、相手が箱
    else if (type_ == CollisionShapeType::Sphere && other->GetType() == CollisionShapeType::Box)
    {
        FS::Vector3 boxMin = otherPos - other->GetHalfSize();
        FS::Vector3 boxMax = otherPos + other->GetHalfSize();

        // 球の中心に一番近い箱の上の点
        FS::Vector3 closest;
        closest.x = std::clamp(myPos.x, boxMin.x, boxMax.x);
        closest.y = std::clamp(myPos.y, boxMin.y, boxMax.y);
        closest.z = std::clamp(myPos.z, boxMin.z, boxMax.z);

        FS::Vector3 diff = closest - myPos;
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;

        if (distSq < radius_ * radius_)
        {
            if (distSq > 0.0001f)
            {
                float dist = std::sqrt(distSq);
                float overlap = radius_ - dist;
                outPushVector = (diff / dist) * overlap; 
            }
            else
            {
                // 球の中心が箱の中に入ったときは、球が一番近い面から出るのと逆の向きに箱を押す
                outPushVector = -CalculateEscapeVector(myPos, boxMin, boxMax, radius_);
            }
            return true;
        }
    }

    // 自分が箱、相手が球
    else if (type_ == CollisionShapeType::Box && other->GetType() == CollisionShapeType::Sphere)
    {
        FS::Vector3 boxMin = myPos - halfSize;
        FS::Vector3 boxMax = myPos + halfSize;

        // 球の中心に一番近い箱の上の点
        FS::Vector3 closest;
        closest.x = std::clamp(otherPos.x, boxMin.x, boxMax.x);
        closest.y = std::clamp(otherPos.y, boxMin.y, boxMax.y);
        closest.z = std::clamp(otherPos.z, boxMin.z, boxMax.z);

        FS::Vector3 diff = otherPos - closest;
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;

        if (distSq < other->GetRadius() * other->GetRadius())
        {
            if (distSq > 0.0001f) 
            {
                float dist = std::sqrt(distSq);
                float overlap = other->GetRadius() - dist;
                outPushVector = (diff / dist) * overlap;
            }
            else
            {
                // 球の中心が箱の中に入ったときは、一番近い面から外へ押し出す
                outPushVector = CalculateEscapeVector(otherPos, boxMin, boxMax, other->GetRadius());
            }
            return true;
        }
    }

    // 球と球
    else if (type_ == CollisionShapeType::Sphere && other->GetType() == CollisionShapeType::Sphere)
    {
        FS::Vector3 diff = otherPos - myPos;
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
        float minDist = radius_ + other->GetRadius();

        if (distSq < minDist * minDist)
        {
            float dist = std::sqrt(distSq);
            if (dist > 0.0001f)
            {
                float overlap = minDist - dist;
                outPushVector = (diff / dist) * overlap;
            }
            else
            {
                // 中心が重なって向きが決まらないときは、上へ押し出す
                outPushVector = { 0.0f, minDist, 0.0f };
            }
            return true;
        }
    }

    return false;
}

}