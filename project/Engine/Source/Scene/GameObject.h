#pragma once
#include "Engine.h"

namespace FS
{ 

class Collider;
class CollisionManager;
class GameObjectManager;

class GameObject 
{
public:
    GameObject();
    virtual ~GameObject();

    virtual void Initialize() {}
    virtual void Update() {}
    virtual void Draw() {}
    virtual void DebugGui() {}
    virtual void OnDestroy() {}

    // 生存フラグ
    bool IsDead() const { return isDead_; }
    void Destroy() { isDead_ = true; }

    // タグ
    void SetTag(uint32_t tag) { tag_ = tag; }
    uint32_t GetTag() const { return tag_; }
    bool CompareTag(uint32_t tag) const { return tag_ == tag; }

    // 優先度
    void SetUpdatePriority(int priority);
    int GetUpdatePriority() const { return updatePriority_; }

    // Transform
    WorldTransform& GetTransform() { return transform_; }
    const WorldTransform& GetTransform() const { return transform_; }
    void SetTransform(const WorldTransform& transform) { transform_ = transform; }

    // 衝突コールバック
    virtual void OnCollisionEnter(Collider* mine, Collider* other) {}
    virtual void OnCollisionStay(Collider* mine, Collider* other) {}
    virtual void OnCollisionExit(Collider* mine, Collider* other) {}

    /// 球のコライダーを付ける
    Collider* AddSphereCollider(float radius);
    /// 箱のコライダーを付ける
    Collider* AddBoxCollider(const Vector3& size);
    /// AddCollider で付けたコライダーを外す
    void RemoveCollider(Collider* collider);
    const std::vector<std::unique_ptr<Collider>>& GetColliders() const { return colliders_; }

    /// マネージャーへの追加時に 1 回だけ呼ばれる
    void AttachToManager(GameObjectManager* manager, uint64_t id);

    /// owner が自分で持って Update などを呼ぶ子にする
    void AttachAsChild(const GameObject& owner);

    /// オブジェクトごとに一意な ID 
    uint64_t GetId() const { return id_; }

    /// マネージャー
    GameObjectManager* GetManager() const { return manager_; }

    bool IsActive() const { return isActive_; }
    void SetActive(bool active) { isActive_ = active; }

private:
    Collider* AddColliderWithShape(std::unique_ptr<Collider> collider);
    /// コンストラクタで付けたコライダーも、collisionManager に登録
    void JoinCollisionManager(CollisionManager* collisionManager);

    WorldTransform transform_;
    uint32_t tag_ = 0;
    int updatePriority_ = 50;
    bool isDead_ = false;
    bool isActive_ = true;
    uint64_t id_ = 0;
    GameObjectManager* manager_ = nullptr;
    CollisionManager* collisionManager_ = nullptr;
    std::vector<std::unique_ptr<Collider>> colliders_;
};

}