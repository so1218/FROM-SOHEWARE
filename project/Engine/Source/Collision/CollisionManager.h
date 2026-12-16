#pragma once
#include "GameObject.h"

namespace FS
{

class Collider;

/// RaycastとSphereCastで当たったもの
struct RaycastHit
{
    Collider* hitCollider = nullptr;
    GameObject* hitObject = nullptr;
    /// 当たった位置のワールド座標
    Vector3 point = { 0.0f, 0.0f, 0.0f };
    Vector3 normal = { 0.0f, 0.0f, 1.0f };
    /// 始点からの距離
    float distance = 0.0f;
};

/// 重なったGameObjectにOnCollisionを呼ぶ
class CollisionManager
{
public:
    /// GameObjectがコライダーを作ったときと消したときに呼ぶので、自分では呼ばない
    void AddCollider(Collider* collider);
    void RemoveCollider(Collider* collider);

    /// 呼んだあとは、重なっている物にEnterがもう一度来る
    void ResetCollisionHistory();

    /// OnCollisionの中で消した物には、そのフレームはもう当たらない
    void CheckAllCollisions();

    void DrawColliders() const;

    /// rayDirectionは正規化しなくてよい
    bool Raycast(
        const Vector3& rayOrigin,
        const Vector3& rayDirection,
        float maxDistance,
        RaycastHit* outHit,
        uint32_t layerMask = 0xFFFFFFFF
    );

    /// 始めから重なっている物には当たらない
    bool SphereCast(
        const Vector3& origin,
        const Vector3& direction,
        float radius,
        float maxDistance,
        RaycastHit* outHit,
        uint32_t layerMask = 0xFFFFFFFF
    ) const;

private:
    std::vector<Collider*> colliders_;

    bool CheckCollisionPair(Collider* colliderA, Collider* colliderB);

    void NotifyEnter(Collider* mine, Collider* other);
    void NotifyStay(Collider* mine, Collider* other);
    void NotifyExit(Collider* mine, Collider* other);

    using CollisionPair = std::pair<Collider*, Collider*>;

    /// 前のフレームで重なっていた組
    std::set<CollisionPair> previousCollisionPairs_;

    /// rayDirectionは正規化しておく
    static bool RaycastSphere(const Vector3& rayOrigin, const Vector3& rayDirection, const Vector3& sphereCenter, float sphereRadius, float& outDistance, Vector3& outNormal);
    /// スラブ法で調べる
    static bool RaycastBox(const Vector3& rayOrigin, const Vector3& rayDirection, const Vector3& boxMin, const Vector3& boxMax, float& outDistance, Vector3& outNormal);
};

}
