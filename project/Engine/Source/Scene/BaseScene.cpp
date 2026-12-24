#include "pch.h"
#include "BaseScene.h"
#include "ParticleSystemObject.h"
#include "Inspector.h"
#include "TimeManager.h"
#include "DebugCamera.h"
#include "PostEffectManager.h"
#include "LightManager.h"

namespace FS
{

BaseScene::BaseScene(Engine* engine, const std::string& sceneName, const std::string& settingsGroupName)
    : sceneName_(sceneName), engine_(engine)
{
    collisionManager_ = std::make_unique<CollisionManager>();
    objectManager_.SetCollisionManager(collisionManager_.get());

    camera_ = std::make_unique<Camera>();
    cameraManager_ = std::make_unique<CameraManager>(camera_.get());

    objectManager_.Create<ParticleSystemObject>(engine);

    binder_ = std::make_unique<PropertyBinder>(engine_, settingsGroupName.empty() ? sceneName_ : settingsGroupName);
}

void BaseScene::Initialize()
{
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
    OnUpdate();

    objectManager_.Update();

    collisionManager_->CheckAllCollisions();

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
    // 撃つなどの左クリックとぶつからないよう、一時停止中かデバッグカメラのときだけクリックで選ぶ
    const DebugCamera* debugCamera = engine_->GetDebugCamera();
    const bool canPick = TimeManager::GetInstance().IsPaused() || (debugCamera && debugCamera->IsEnabled());
    Inspector::UpdatePicking(collisionManager_.get(), canPick);

    objectManager_.DebugGui();
    if (cameraManager_)
    {
        cameraManager_->DebugGui();
    }

    if (camera_ && Inspector::Begin(InspectorCategory::kCamera, "シーンのカメラ", binder_.get()))
    {
        camera_->DebugGui(*binder_);
        Inspector::End();
    }
    if (PostEffectManager* postEffectManager = engine_->GetPostEffectManager())
    {
        if (Inspector::Begin(InspectorCategory::kRendering, "ポストエフェクト", binder_.get()))
        {
            postEffectManager->DebugGui(*binder_);
            Inspector::End();
        }
        postEffectManager->DrawFogVolumeShapes();
    }
    if (LightManager* lightManager = engine_->GetLightManager())
    {
        if (Inspector::Begin(InspectorCategory::kRendering, "ライトと影", binder_.get()))
        {
            lightManager->DebugGui(*binder_);
            Inspector::End();
        }
    }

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
