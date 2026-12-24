#include "pch.h"
#include "Collider.h"
#include "GameObject.h"
#include "DevError.h"

namespace FS
{

namespace
{

// 箱の中にある点を、一番近い面から外へ出し、さらにradiusだけ離すベクトル
Vector3 CalculateEscapeVector(const Vector3& point, const Vector3& boxMin, const Vector3& boxMax, float radius)
{
    // 偶数番目はmin側の面、奇数番目はmax側の面までの距離
    const float distances[6] =
    {
        point.x - boxMin.x, boxMax.x - point.x,
        point.y - boxMin.y, boxMax.y - point.y,
        point.z - boxMin.z, boxMax.z - point.z,
    };
    const size_t nearestFaceIndex = static_cast<size_t>(std::min_element(std::begin(distances), std::end(distances)) - std::begin(distances));
    const float amount = (nearestFaceIndex % 2 == 0 ? -1.0f : 1.0f) * (distances[nearestFaceIndex] + radius);

    Vector3 escape = { 0.0f, 0.0f, 0.0f };
    switch (nearestFaceIndex / 2)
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

    FS::Vector3 myPosition = GetWorldPosition();
    const FS::Vector3 halfSize = GetHalfSize();
    FS::Vector3 otherPosition = other->GetWorldPosition();

    // 箱と箱
    if (type_ == CollisionShapeType::Box && other->GetType() == CollisionShapeType::Box)
    {
        FS::Vector3 offset = otherPosition - myPosition;

        float overlapX = (halfSize.x + other->GetHalfSize().x) - std::abs(offset.x);
        float overlapY = (halfSize.y + other->GetHalfSize().y) - std::abs(offset.y);
        float overlapZ = (halfSize.z + other->GetHalfSize().z) - std::abs(offset.z);

        if (overlapX > 0.0f && overlapY > 0.0f && overlapZ > 0.0f)
        {
            // めり込みが一番浅い軸へ押し出すと、動く量が一番少ない
            if (overlapX <= overlapY && overlapX <= overlapZ)
            {
                outPushVector.x = (offset.x > 0.0f) ? overlapX : -overlapX;
            }
            else if (overlapY <= overlapX && overlapY <= overlapZ)
            {
                outPushVector.y = (offset.y > 0.0f) ? overlapY : -overlapY;
            }
            else
            {
                outPushVector.z = (offset.z > 0.0f) ? overlapZ : -overlapZ;
            }
            return true;
        }
    }

    // 自分が球、相手が箱
    else if (type_ == CollisionShapeType::Sphere && other->GetType() == CollisionShapeType::Box)
    {
        FS::Vector3 boxMin = otherPosition - other->GetHalfSize();
        FS::Vector3 boxMax = otherPosition + other->GetHalfSize();

        // 球の中心に一番近い箱の上の点
        FS::Vector3 closest;
        closest.x = std::clamp(myPosition.x, boxMin.x, boxMax.x);
        closest.y = std::clamp(myPosition.y, boxMin.y, boxMax.y);
        closest.z = std::clamp(myPosition.z, boxMin.z, boxMax.z);

        FS::Vector3 offset = closest - myPosition;
        float distanceSquared = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;

        if (distanceSquared < radius_ * radius_)
        {
            if (distanceSquared > 0.0001f)
            {
                float distance = std::sqrt(distanceSquared);
                float overlap = radius_ - distance;
                outPushVector = (offset / distance) * overlap;
            }
            else
            {
                // 球の中心が箱の中に入ったときは、球が一番近い面から出るのと逆の向きに箱を押す
                outPushVector = -CalculateEscapeVector(myPosition, boxMin, boxMax, radius_);
            }
            return true;
        }
    }

    // 自分が箱、相手が球
    else if (type_ == CollisionShapeType::Box && other->GetType() == CollisionShapeType::Sphere)
    {
        FS::Vector3 boxMin = myPosition - halfSize;
        FS::Vector3 boxMax = myPosition + halfSize;

        // 球の中心に一番近い箱の上の点
        FS::Vector3 closest;
        closest.x = std::clamp(otherPosition.x, boxMin.x, boxMax.x);
        closest.y = std::clamp(otherPosition.y, boxMin.y, boxMax.y);
        closest.z = std::clamp(otherPosition.z, boxMin.z, boxMax.z);

        FS::Vector3 offset = otherPosition - closest;
        float distanceSquared = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;

        if (distanceSquared < other->GetRadius() * other->GetRadius())
        {
            if (distanceSquared > 0.0001f)
            {
                float distance = std::sqrt(distanceSquared);
                float overlap = other->GetRadius() - distance;
                outPushVector = (offset / distance) * overlap;
            }
            else
            {
                // 球の中心が箱の中に入ったときは、一番近い面から外へ押し出す
                outPushVector = CalculateEscapeVector(otherPosition, boxMin, boxMax, other->GetRadius());
            }
            return true;
        }
    }

    // 球と球
    else if (type_ == CollisionShapeType::Sphere && other->GetType() == CollisionShapeType::Sphere)
    {
        FS::Vector3 offset = otherPosition - myPosition;
        float distanceSquared = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
        float minDistance = radius_ + other->GetRadius();

        if (distanceSquared < minDistance * minDistance)
        {
            float distance = std::sqrt(distanceSquared);
            if (distance > 0.0001f)
            {
                float overlap = minDistance - distance;
                outPushVector = (offset / distance) * overlap;
            }
            else
            {
                // 中心が重なって向きが決まらないときは、上へ押し出す
                outPushVector = { 0.0f, minDistance, 0.0f };
            }
            return true;
        }
    }

    return false;
}

}
