#pragma once
#include "Vector.h"
#include "Matrix.h"
#include "WorldTransform.h"

namespace FS
{

class PropertyBinder;

// デバッグカメラ
class DebugCamera
{
public:
    void Initialize();
    void Update();

    void BindProperties(PropertyBinder& binder);
    void DebugGui(PropertyBinder& binder);

    // ビュー射影行列取得
    Matrix4x4 GetViewMatrix() const;
    Matrix4x4 GetProjectionMatrix() const { return Matrix4x4::MakePerspectiveFov(fovY_, aspectRatio_, nearClip_, farClip_); }

    void SetEnabled(bool enabled) { isEnabled_ = enabled; }
    bool IsEnabled() const { return isEnabled_; }

    Vector3 GetCameraWorldPosition() const { return cameraWorldPosition_; }

private:
    // ワールド変換
    WorldTransform worldTransform_;

    // カメラ制御パラメータ
    Vector3 target_ = { 0, 0, 0 }; // 注視点
    float distance_ = 0.0f;
    Vector3 cameraWorldPosition_ = { 0, 0, 0 };

    float currentPitch_ = 0.0f;
    float currentYaw_ = 0.0f;

    // パラメータ
    float fovY_ = 0.45f;
    float aspectRatio_ = 1280.0f / 720.0f;
    float nearClip_ = 0.1f;
    float farClip_ = 1000.0f;

    float dragSpeed_ = 1.0f;
    float rotateSpeed_ = 1.0f;
    float zoomSpeed_ = 1.0f;

    float minDistance_ = 1.0f;

    // デバッグカメラの有効/無効フラグ
    bool isEnabled_ = false;
};

}
