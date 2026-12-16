#pragma once
#include "Vector.h"
#include "Matrix.h"
#include "WorldTransform.h"

namespace FS
{

class PropertyBinder;

/// エディターで、注視点の周りを回って見るカメラ
class DebugCamera
{
public:
    void Initialize();
    void Update();

    void BindProperties(PropertyBinder& binder);
    /// マウスで動かす速さを調整する
    void DebugGui(PropertyBinder& binder);

    Matrix4x4 GetViewMatrix() const;
    Matrix4x4 GetProjectionMatrix() const { return Matrix4x4::MakePerspectiveFov(fovY_, aspectRatio_, nearClip_, farClip_); }

    void SetEnabled(bool enabled) { isEnabled_ = enabled; }
    bool IsEnabled() const { return isEnabled_; }

    Vector3 GetCameraWorldPosition() const { return cameraWorldPosition_; }

private:
    WorldTransform worldTransform_;

    Vector3 target_ = { 0, 0, 0 }; // 注視点
    float distance_ = 0.0f;
    Vector3 cameraWorldPosition_ = { 0, 0, 0 };

    /// 縦と横の回転(ラジアン)
    float currentPitch_ = 0.0f;
    float currentYaw_ = 0.0f;

    float fovY_ = 0.45f;
    float aspectRatio_ = 1280.0f / 720.0f;
    float nearClip_ = 0.1f;
    float farClip_ = 1000.0f;

    float dragSpeed_ = 1.0f;
    float rotateSpeed_ = 1.0f;
    float zoomSpeed_ = 1.0f;

    float minDistance_ = 1.0f;

    bool isEnabled_ = false;
};

}
