#include "pch.h"
#include "Camera.h"
#include "PropertyBinder.h"

namespace FS
{

void Camera::Initialize()
{
    worldTransform_.Initialize();
    worldTransform_.translation_ = { 0.0f, 5.0f, -50.0f };
    UpdateViewProjectionMatrix();
}

void Camera::BindProperties(PropertyBinder& binder, const std::string& prefix)
{
    prefix_ = prefix; 
    std::string p = prefix_.empty() ? "" : prefix_ + "/";

    binder.Bind(p + "Position", &worldTransform_.translation_, worldTransform_.translation_, 0.1f, 0.0f, 0.0f,
        [this]() { UpdateViewProjectionMatrix(); });

    // クォータニオンは BindRotation が更新済み
    binder.BindRotation(p + "RotationEuler", &worldTransform_.rotation_, 0.1f,
        [this]() { UpdateViewProjectionMatrix(); });

    binder.Bind(p + "FOV", &fovY_, fovY_, 0.01f, 0.01f, 3.14f,
        [this]() { UpdateViewProjectionMatrix(); });

    binder.Bind(p + "NearClip", &nearClip_, nearClip_, 0.01f, 0.001f, 100.0f,
        [this]() { UpdateViewProjectionMatrix(); });

    binder.Bind(p + "FarClip", &farClip_, farClip_, 1.0f, 1.0f, 10000.0f,
        [this]() { UpdateViewProjectionMatrix(); });

    UpdateViewProjectionMatrix();
}

void Camera::DebugGui(PropertyBinder& binder)
{
    std::string p = prefix_.empty() ? "" : prefix_ + "/";

    if (ImGui::CollapsingHeader("メインカメラ設定"))
    {
        binder.Draw(p + "Position", "座標 (World)");
        binder.Draw(p + "RotationEuler", "回転 (World)");
        binder.Draw(p + "FOV", "視野角 (FOV)");
        binder.Draw(p + "NearClip", "ニアクリップ");
        binder.Draw(p + "FarClip", "ファークリップ");
    }
}

}
