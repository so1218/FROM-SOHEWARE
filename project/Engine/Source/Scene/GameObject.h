#pragma once
#include "Engine.h"

namespace FS
{

class Collider;
class CollisionManager;
class GameObjectManager;

/// シーンに置く物の土台で、GameObjectManagerに足すと毎フレームUpdateとDrawが呼ばれる
class GameObject
{
public:
    GameObject();
    virtual ~GameObject();

    /// シーンが始まるときに呼ばれ、始まったあとに足した物は足したときに呼ばれる
    virtual void Initialize() {}
    virtual void Update() {}
    virtual void Draw() {}
    virtual void DebugGui() {}
    /// Destroyしたフレームで、全員のUpdateが終わったあとに呼ばれる
    virtual void OnDestroy() {}

    // Destroyすると、そのフレームのUpdateの終わりにマネージャーから消える
    bool IsDead() const { return isDead_; }
    void Destroy() { isDead_ = true; }

    void SetTag(uint32_t tag) { tag_ = tag; }
    uint32_t GetTag() const { return tag_; }
    bool CompareTag(uint32_t tag) const { return tag_ == tag; }

    /// 小さいほど先にUpdateする
    void SetUpdatePriority(int priority);
    int GetUpdatePriority() const { return updatePriority_; }

    WorldTransform& GetTransform() { return transform_; }
    const WorldTransform& GetTransform() const { return transform_; }
    void SetTransform(const WorldTransform& transform) { transform_ = transform; }

    virtual void OnCollisionEnter(Collider* mine, Collider* other) {}
    virtual void OnCollisionStay(Collider* mine, Collider* other) {}
    virtual void OnCollisionExit(Collider* mine, Collider* other) {}

    Collider* AddSphereCollider(float radius);
    Collider* AddBoxCollider(const Vector3& size);
    /// AddSphereColliderなどで付けたコライダーを外す
    void RemoveCollider(Collider* collider);
    const std::vector<std::unique_ptr<Collider>>& GetColliders() const { return colliders_; }

    /// マネージャーへの追加時に1回だけ呼ばれる
    void AttachToManager(GameObjectManager* manager, uint64_t id);

    /// ownerをマネージャーに足したあとに呼び、ownerが自分でUpdateなどを呼ぶ子にする
    void AttachAsChild(const GameObject& owner);
    /// AttachAsChildで渡した持ち主で、子でなければnullptr
    const GameObject* GetParent() const { return parent_; }

    /// マネージャーに足す前と、AttachAsChildした子は0
    uint64_t GetId() const { return id_; }

    GameObjectManager* GetManager() const { return manager_; }

    /// falseの間はUpdateとDrawが呼ばれず、Findでも見つからない
    bool IsActive() const { return isActive_; }
    void SetActive(bool isActive) { isActive_ = isActive; }

private:
    Collider* AddColliderWithShape(std::unique_ptr<Collider> collider);
    /// コンストラクタで付けたコライダーも、collisionManagerに登録
    void JoinCollisionManager(CollisionManager* collisionManager);

    WorldTransform transform_;
    uint32_t tag_ = 0;
    int updatePriority_ = 50;
    bool isDead_ = false;
    bool isActive_ = true;
    uint64_t id_ = 0;
    GameObjectManager* manager_ = nullptr;
    const GameObject* parent_ = nullptr;
    CollisionManager* collisionManager_ = nullptr;
    std::vector<std::unique_ptr<Collider>> colliders_;
};

}
