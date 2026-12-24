#include "pch.h"
#include "CameraManager.h"

namespace FS
{

CameraManager::CameraManager(Camera* camera) : mainCamera_(camera)
{
}

void CameraManager::ChangeController(ICameraController* controller)
{
    currentController_ = controller;
}

void CameraManager::Update()
{
    if (!currentController_ || !mainCamera_) return;

    currentController_->UpdateCamera(mainCamera_);

    shake_.Update();

    // コントローラーが毎フレーム位置を決め直すので、揺れは足すだけで戻さなくていい
    if (shake_.IsActive())
    {
        Vector3 currentPosition = mainCamera_->GetTranslation();
        mainCamera_->SetTranslation(currentPosition + shake_.GetOffset());
    }
}

void CameraManager::RequestShake(float duration, float intensity)
{
    shake_.Start(duration, intensity);
}

void CameraManager::DebugGui()
{
    if (currentController_)
    {
        currentController_->DebugGui();
    }
}

void CameraManager::Draw()
{
    if (currentController_)
    {
        currentController_->Draw();
    }
}

}
