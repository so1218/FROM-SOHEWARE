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

class BaseScene
{
public:
    /// カメラ・ポストエフェクト・ライトの設定は settingsGroupName のグループに保存する
    BaseScene(Engine* engine, const std::string& sceneName, const std::string& settingsGroupName = "");
    virtual ~BaseScene() = default;

    void Initialize();
    void Update();
    void Draw();
    void DebugGui();
    void Finalize();

    /// SceneManagerをセット
    void SetSceneManager(SceneManager* sceneManager) { sceneManager_ = sceneManager; }

    /// シーン名のゲッター
    const std::string& GetSceneName() const { return sceneName_; }

    /// エンジンが情報を取りに来れるように
    Camera* GetActiveCamera() const { return camera_.get(); }

protected:
    virtual void OnInitialize() {}
    virtual void OnUpdate() {}
    virtual void OnDraw() {}
    virtual void OnDebugGui() {}
    virtual void OnFinalize() {}

private:
    std::string sceneName_;
    /// メンバーは書いた順の逆に消える
    /// GameObject のデストラクタがコライダーを外すので、
    /// objectManager_ より前に書いて、GameObject より後に消えるようにする
    std::unique_ptr<CollisionManager> collisionManager_;
    bool isColliderVisible_ = true;

protected:
    /// 派生したシーンから使うもの
    Engine* engine_ = nullptr;
    std::unique_ptr<Camera> camera_;
    SceneManager* sceneManager_ = nullptr;
    GameObjectManager objectManager_;
    std::unique_ptr<CameraManager> cameraManager_;
    std::unique_ptr<PropertyBinder> binder_;
};

}
