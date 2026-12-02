#include "pch.h"
#include "BaseScene.h"
#include "ParticleSystemWrapper.h"

namespace FS
{

BaseScene::BaseScene(Engine* engine, const std::string& sceneName, const std::string& settingsGroupName)
    : sceneName_(sceneName), engine_(engine)
{
    collisionManager_ = std::make_unique<CollisionManager>();
    objectManager_.SetCollisionManager(collisionManager_.get());

    camera_ = std::make_unique<Camera>();
    cameraManager_ = std::make_unique<CameraManager>(camera_.get());

    objectManager_.Create<ParticleSystemWrapper>(engine);

    binder_ = std::make_unique<PropertyBinder>(engine_, settingsGroupName.empty() ? sceneName_ : settingsGroupName);
}

void BaseScene::Initialize()
{
    // 共通の初期化
    OnInitialize();

    if (camera_)
    {
        camera_->BindProperties(*binder_, "Camera");
    }
    if (engine_->GetPostEffectManager())
    {
        engine_->GetPostEffectManager()->BindProperties(*binder_, "PostEffect");
    }
    if (engine_->GetLightManager())
    {
        engine_->GetLightManager()->BindProperties(*binder_, "Light");
    }

    objectManager_.Initialize();
}

void BaseScene::Update()
{
    // シーンごとの独自処理
    OnUpdate();

    // 全オブジェクト更新
    objectManager_.Update();

    // 衝突判定
    collisionManager_->CheckAllCollisions();

    // カメラを更新
    if (cameraManager_)
    {
        cameraManager_->Update();
    }
}

void BaseScene::Draw()
{
    objectManager_.Draw();
    if (isColliderVisible_)
    {
        collisionManager_->DrawColliders();
    }
    if (cameraManager_)
    {
        cameraManager_->Draw();
    }
    OnDraw();
}

void BaseScene::DebugGui()
{
    objectManager_.DebugGui();
    if (cameraManager_)
    {
        cameraManager_->DebugGui();
    }

    ImGui::Begin(sceneName_.c_str());
    if (camera_)
    {
        camera_->DebugGui(*binder_);
    }
    if (engine_->GetPostEffectManager())
    {
        engine_->GetPostEffectManager()->DebugGui(*binder_);
    }
    if (engine_->GetLightManager())
    {
        engine_->GetLightManager()->DebugGui(*binder_);
    }
    ImGui::End();

    OnDebugGui();
}

void BaseScene::Finalize()
{
    if (collisionManager_)
    {
        collisionManager_->ResetCollisionHistory();
    }

    if (engine_ && engine_->GetRendererManager())
    {
        engine_->GetRendererManager()->ClearSceneRenderStates();
    }

    OnFinalize();
}

}
