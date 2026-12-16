#include "pch.h"
#include "GameObjectManager.h"
#include "CollisionManager.h" 
#include "Collider.h"

namespace FS
{

void GameObjectManager::Initialize()
{
    isInitialized_ = true;

    const size_t count = objects_.size();
    for (size_t i = 0; i < count; ++i)
    {
        SetupNewObject(objects_[i].get());
    }
}

void GameObjectManager::SetupNewObject(GameObject* object)
{
    object->Initialize();
}

void GameObjectManager::Update()
{
    isIterating_ = true;

    if (isSortNeeded_)
    {
        std::stable_sort(objects_.begin(), objects_.end(),
            [](const std::unique_ptr<GameObject>& a, const std::unique_ptr<GameObject>& b)
            {
                return a->GetUpdatePriority() < b->GetUpdatePriority();
            });
        isSortNeeded_ = false;
    }

    for (size_t i = 0; i < objects_.size(); ++i)
    {
        if (IsAlive(objects_[i].get()))
        {
            objects_[i]->Update();
        }
    }

    for (size_t i = 0; i < objects_.size(); ++i)
    {
        if (objects_[i]->IsDead()) 
        {
            objects_[i]->OnDestroy();
        }
    }

    isIterating_ = false;

    RemoveDeadObjects();
    MergePendingObjects();
}

void GameObjectManager::RemoveDeadObjects()
{
    auto it = std::remove_if(objects_.begin(), objects_.end(),
        [](const std::unique_ptr<GameObject>& object) { return object->IsDead(); });

    // 消すと物が壊れるので、先にIDの登録を外す
    for (auto i = it; i != objects_.end(); ++i)
    {
        idMap_.erase((*i)->GetId());
    }

    objects_.erase(it, objects_.end());
}

void GameObjectManager::MergePendingObjects()
{
    std::vector<std::unique_ptr<GameObject>> pending;
    pending.swap(pendingObjects_);

    for (auto& object : pending)
    {
        // 作ったフレームのうちにDestroyされた物は、足さずに捨てる
        if (object->IsDead())
        {
            object->OnDestroy();
            idMap_.erase(object->GetId());
            continue;
        }

        GameObject* raw = object.get();
        objects_.push_back(std::move(object));
        isSortNeeded_ = true;
        SetupNewObject(raw);
    }
}

void GameObjectManager::Draw()
{
    const bool wasIterating = isIterating_;
    isIterating_ = true;
    for (auto& object : objects_)
    {
        if (object->IsActive() && !object->IsDead())
        {
            object->Draw();
        }
    }
    isIterating_ = wasIterating;
}

void GameObjectManager::DebugGui()
{
    // エディターのボタンで物を作っても、回している配列には足さない
    const bool wasIterating = isIterating_;
    isIterating_ = true;
    for (auto& object : objects_)
    {
        if (object->IsActive() && !object->IsDead())
        {
            object->DebugGui();
        }
    }
    isIterating_ = wasIterating;
}

void GameObjectManager::AddObject(std::unique_ptr<GameObject> object)
{
    object->AttachToManager(this, nextId_++);
    idMap_[object->GetId()] = object.get();

    if (isIterating_)
    {
        pendingObjects_.push_back(std::move(object)); // 回している最中は待機リストへ、次のUpdateの最後に足す
        return;
    }

    GameObject* raw = object.get();
    objects_.push_back(std::move(object));
    isSortNeeded_ = true;

    if (isInitialized_)
    {
        SetupNewObject(raw); // シーン開始後に追加されたものはすぐ初期化
    }
}

GameObject* GameObjectManager::FindObjectWithTag(uint32_t tag)
{
    for (auto& object : objects_)
    {
        if (IsAlive(object.get()) && object->CompareTag(tag))
        {
            return object.get();
        }
    }
    return nullptr;
}

std::vector<GameObject*> GameObjectManager::FindObjectsWithTag(uint32_t tag)
{
    std::vector<GameObject*> result;
    for (auto& object : objects_)
    {
        if (IsAlive(object.get()) && object->CompareTag(tag))
        {
            result.push_back(object.get());
        }
    }
    return result;
}

}