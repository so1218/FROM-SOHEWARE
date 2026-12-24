#pragma once
#include "Vector.h"

namespace FS
{

class GameObject;

/// コライダーの形
enum class CollisionShapeType
{
    Sphere,
    Box,
};

/// レイヤーとマスクの初期値
constexpr uint32_t kDefaultCollisionLayer = 1u << 0;

/// GameObjectに付ける、球か箱の当たり判定
class Collider
{
public:
    Collider(GameObject* owner, CollisionShapeType type);

    CollisionShapeType GetType() const { return type_; }

    void SetRadius(float radius, std::source_location location = std::source_location::current());
    float GetRadius() const { return radius_; }

    /// 箱の辺の長さで、中心から面までの距離の2倍
    void SetSize(const Vector3& size, std::source_location location = std::source_location::current());
    const Vector3& GetSize() const { return size_; }
    Vector3 GetHalfSize() const { return size_ * 0.5f; }

    /// 持ち主の位置から、コライダーの中心までのずれ
    void SetCenterOffset(const Vector3& offset) { centerOffset_ = offset; }
    const Vector3& GetCenterOffset() const { return centerOffset_; }

    /// 中心のずれを持ち主の回転に合わせて回すかで、箱そのものは回らない
    void SetRotateCenterOffset(bool isRotate) { isRotateCenterOffset_ = isRotate; }
    bool IsRotateCenterOffset() const { return isRotateCenterOffset_; }

    /// 持ち主の位置に、中心のずれを足した位置
    Vector3 GetWorldPosition() const;

    /// 自分が属するレイヤー
    void SetCollisionLayer(uint32_t layer) { collisionLayer_ = layer; }
    uint32_t GetCollisionLayer() const { return collisionLayer_; }
    /// 当たる相手のレイヤーで、お互いのマスクに相手のレイヤーが入っているときだけ当たる
    void SetCollisionMask(uint32_t mask) { collisionMask_ = mask; }
    uint32_t GetCollisionMask() const { return collisionMask_; }

    /// trueにすると、ほかのコライダーとは判定せず、レイだけに当たる
    void SetRaycastOnly(bool isRaycastOnly) { isRaycastOnly_ = isRaycastOnly; }
    bool IsRaycastOnly() const { return isRaycastOnly_; }

    /// 無効にすると、判定にもレイにも当たらない
    void SetEnable(bool isEnable) { isEnable_ = isEnable; }
    bool IsEnable() const { return isEnable_; }

    /// デバッグ表示の色
    void SetColor(const Vector4& color) { color_ = color; }
    const Vector4& GetColor() const { return color_; }

    GameObject* GetOwner() const { return owner_; }

    /// outPushVectorを相手の位置に足すと、重ならない所まで離れる
    bool CalculatePushBackVector(Collider* other, FS::Vector3& outPushVector) const;

private:
    GameObject* owner_ = nullptr;
    CollisionShapeType type_ = CollisionShapeType::Sphere;

    float radius_ = 0.5f;
    Vector3 size_ = { 1.0f, 1.0f, 1.0f };
    Vector3 centerOffset_ = { 0.0f, 0.0f, 0.0f };
    bool isRotateCenterOffset_ = true;

    uint32_t collisionLayer_ = kDefaultCollisionLayer;
    uint32_t collisionMask_ = kDefaultCollisionLayer;
    bool isRaycastOnly_ = false;
    bool isEnable_ = true;

    Vector4 color_ = { 0.0f, 1.0f, 1.0f, 1.0f };
};

}
