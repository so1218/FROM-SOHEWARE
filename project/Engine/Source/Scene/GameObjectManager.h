#pragma once
#include "GameObject.h"

namespace FS
{

class CollisionManager;

/// シーンのGameObjectを持ち、優先度の順にUpdateする
class GameObjectManager
{
public:
    void Initialize();
    void Update();
    void Draw();
    void DebugGui();

    /// Updateなどの最中に足した物は、そのUpdateの終わりに加わる
    void AddObject(std::unique_ptr<GameObject> object);

    /// 作ってマネージャーに足し、ポインタを返す
    template <typename T, typename... Args>
    T* Create(Args&&... args)
    {
        auto object = std::make_unique<T>(std::forward<Args>(args)...);
        T* rawObject = object.get();
        AddObject(std::move(object));
        return rawObject;
    }

    // タグで探す
    GameObject* FindObjectWithTag(uint32_t tag);
    std::vector<GameObject*> FindObjectsWithTag(uint32_t tag);

    /// タグで探して、型付きで返す
    template <typename T>
    T* FindObjectWithTag(uint32_t tag)
    {
        return dynamic_cast<T*>(FindObjectWithTag(tag));
    }

    /// 型で探し、最初に見つかった物を返す
    template <typename T>
    T* FindObject()
    {
        for (auto& object : objects_)
        {
            if (!IsAlive(object.get())) continue;
            if (auto* p = dynamic_cast<T*>(object.get())) return p;
        }
        return nullptr;
    }

    template <typename T>
    std::vector<T*> FindObjects()
    {
        std::vector<T*> result;
        for (auto& object : objects_)
        {
            if (!IsAlive(object.get())) continue;
            if (auto* p = dynamic_cast<T*>(object.get()))
            {
                result.push_back(p);
            }
        }
        return result;
    }

    /// Destroyした物はnullptrを返す
    template <typename T = GameObject>
    T* Get(uint64_t id) const
    {
        auto it = idMap_.find(id);
        if (it == idMap_.end() || it->second->IsDead()) return nullptr;
        return dynamic_cast<T*>(it->second);
    }

    void SetCollisionManager(CollisionManager* cm) { collisionManager_ = cm; }
    CollisionManager* GetCollisionManager() const { return collisionManager_; }

    void RequestSort() { isSortNeeded_ = true; }

private:
    static bool IsAlive(const GameObject* object) { return !object->IsDead() && object->IsActive(); }

    void SetupNewObject(GameObject* object);
    void RemoveDeadObjects();
    void MergePendingObjects();

    std::vector<std::unique_ptr<GameObject>> objects_;
    std::vector<std::unique_ptr<GameObject>> pendingObjects_;
    std::unordered_map<uint64_t, GameObject*> idMap_;
    uint64_t nextId_ = 1;                              

    /// UpdateとDrawとDebugGuiでobjects_を回している間はtrueで、その間に作られた物はpendingObjects_に入れる
    bool isIterating_ = false;
    bool isSortNeeded_ = false;
    bool isInitialized_ = false; // シーンのInitializeが済んだか
    CollisionManager* collisionManager_ = nullptr;
};

}