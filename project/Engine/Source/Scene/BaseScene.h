#pragma once
#include "Engine.h"
#include "Camera.h"
#include "CollisionManager.h"
#include "CameraManager.h"
#include "GameObjectManager.h"
#include "PropertyBinder.h"

namespace FS
{

class SceneManager;

/// GameObjectと当たり判定とカメラを持ち、シーンごとの処理はOnInitializeなどを上書きして書く
class BaseScene
{
public:
    /// カメラとポストエフェクトとライトの設定は、settingsGroupNameのグループに保存する
    /// 空ならシーン名のグループに保存する
    BaseScene(Engine* engine, const std::string& sceneName, const std::string& settingsGroupName = "");
    virtual ~BaseScene() = default;

    /// OnInitializeのあとで、カメラとポストエフェクトとライトに保存した値を読む
    void Initialize();
    /// OnUpdate、GameObjectのUpdate、当たり判定、カメラの順に進める
    void Update();
    void Draw();
    void DebugGui();
    void Finalize();

    void SetSceneManager(SceneManager* sceneManager) { sceneManager_ = sceneManager; }

    const std::string& GetSceneName() const { return sceneName_; }

    Camera* GetActiveCamera() const { return camera_.get(); }

protected:
    virtual void OnInitialize() {}
    virtual void OnUpdate() {}
    virtual void OnDraw() {}
    virtual void OnDebugGui() {}
    virtual void OnFinalize() {}

private:
    std::string sceneName_;
    /// GameObjectのデストラクタがコライダーを外すので、objectManager_より後に消えるよう前に書く
    std::unique_ptr<CollisionManager> collisionManager_;
    bool isColliderVisible_ = true;

protected:
    // 派生したシーンから使うもの
    Engine* engine_ = nullptr;
    std::unique_ptr<Camera> camera_;
    SceneManager* sceneManager_ = nullptr;
    GameObjectManager objectManager_;
    std::unique_ptr<CameraManager> cameraManager_;
    std::unique_ptr<PropertyBinder> binder_;
};

}
